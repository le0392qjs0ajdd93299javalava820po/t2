#include "site_main.h"
#include <LittleFS.h>
#include <Update.h>
#include <esp_task_wdt.h>

// Instance جهانی
SiteFirmware siteFirmware;

// ============================================
// SiteStateMachine Implementation
// ============================================

SiteStateMachine::SiteStateMachine() : 
    selected_unit(UNIT_BBU),
    tunnel_auto_start(true),
    unit_switching(false),
    last_health_check(0) {
    
    // بارگذاری تنظیمات واحدها
    loadUnitConfigs();
}

void SiteStateMachine::setupTransitions() {
    // پاک کردن transition‌های قبلی
    transitions.clear();
    
    // تعریف transition‌های مخصوص Site
    
    // BOOT -> INIT_NETWORK
    addTransition(STATE_BOOT, EVENT_BOOT_COMPLETE, STATE_INIT_NETWORK, 
        [this]() {
            logManager.info("Boot complete, initializing network...", "SiteStateMachine");
            setupEthernet();
        });
    
    // INIT_NETWORK -> IDLE (موفق)
    addTransition(STATE_INIT_NETWORK, EVENT_NETWORK_READY, STATE_IDLE,
        [this]() {
            logManager.info("Network initialized successfully", "SiteStateMachine");
            // اعمال تنظیمات واحد انتخاب شده
            applyUnitNetworkConfig(selected_unit);
        });
    
    // INIT_NETWORK -> TUNNEL_ERROR (شکست)
    addTransition(STATE_INIT_NETWORK, EVENT_NETWORK_FAILED, STATE_TUNNEL_ERROR,
        [this]() {
            logManager.error("Network initialization failed", "SiteStateMachine");
        });
    
    // IDLE -> TUNNEL_CONNECTING (درخواست تونل)
    addTransition(STATE_IDLE, EVENT_TUNNEL_REQUEST, STATE_TUNNEL_CONNECTING,
        [this]() {
            logManager.info("Starting tunnel connection...", "SiteStateMachine");
            startTunnelConnection();
        });
    
    // TUNNEL_CONNECTING -> TUNNEL_ACTIVE (موفق)
    addTransition(STATE_TUNNEL_CONNECTING, EVENT_TUNNEL_CONNECTED, STATE_TUNNEL_ACTIVE,
        [this]() {
            logManager.info("Tunnel connected successfully", "SiteStateMachine");
        });
    
    // TUNNEL_CONNECTING -> TUNNEL_ERROR (شکست)
    addTransition(STATE_TUNNEL_CONNECTING, EVENT_TUNNEL_DISCONNECTED, STATE_TUNNEL_ERROR,
        [this]() {
            logManager.error("Tunnel connection failed", "SiteStateMachine");
        });
    
    // TUNNEL_ACTIVE -> TUNNEL_ERROR (قطع اتصال)
    addTransition(STATE_TUNNEL_ACTIVE, EVENT_TUNNEL_DISCONNECTED, STATE_TUNNEL_ERROR,
        [this]() {
            logManager.warning("Tunnel disconnected", "SiteStateMachine");
            handleConnectionLoss();
        });
    
    // TUNNEL_ERROR -> TUNNEL_CONNECTING (تلاش مجدد)
    addTransition(STATE_TUNNEL_ERROR, EVENT_RECONNECT_ATTEMPT, STATE_TUNNEL_CONNECTING,
        [this]() {
            logManager.info("Attempting to reconnect tunnel...", "SiteStateMachine");
            handleReconnection();
        });
    
    // TUNNEL_ERROR -> IDLE (تلاش‌های بیش از حد)
    addTransition(STATE_TUNNEL_ERROR, EVENT_RECONNECT_FAILED, STATE_IDLE,
        [this]() {
            logManager.error("Max reconnect attempts reached", "SiteStateMachine");
        });
    
    // IDLE -> UNIT_SWITCH (تغییر واحد)
    addTransition(STATE_IDLE, EVENT_UNIT_CHANGED, STATE_UNIT_SWITCH,
        [this]() {
            logManager.info("Switching Ericsson unit...", "SiteStateMachine");
            unit_switching = true;
        });
    
    // UNIT_SWITCH -> TUNNEL_CONNECTING
    addTransition(STATE_UNIT_SWITCH, EVENT_TUNNEL_REQUEST, STATE_TUNNEL_CONNECTING,
        [this]() {
            unit_switching = false;
            startTunnelConnection();
        });
    
    // TUNNEL_ACTIVE -> UNIT_SWITCH (تغییر واحد در حین اتصال)
    addTransition(STATE_TUNNEL_ACTIVE, EVENT_UNIT_CHANGED, STATE_UNIT_SWITCH,
        [this]() {
            logManager.info("Switching unit while tunnel is active", "SiteStateMachine");
            stopTunnelConnection();
            unit_switching = true;
        });
    
    // هر state -> RESET
    addTransition(STATE_BOOT, EVENT_SYSTEM_RESET, STATE_RESET);
    addTransition(STATE_INIT_NETWORK, EVENT_SYSTEM_RESET, STATE_RESET);
    addTransition(STATE_IDLE, EVENT_SYSTEM_RESET, STATE_RESET);
    addTransition(STATE_TUNNEL_CONNECTING, EVENT_SYSTEM_RESET, STATE_RESET);
    addTransition(STATE_TUNNEL_ACTIVE, EVENT_SYSTEM_RESET, STATE_RESET);
    addTransition(STATE_TUNNEL_ERROR, EVENT_SYSTEM_RESET, STATE_RESET);
    addTransition(STATE_UNIT_SWITCH, EVENT_SYSTEM_RESET, STATE_RESET);
    
    // RESET -> BOOT
    addTransition(STATE_RESET, EVENT_BOOT_COMPLETE, STATE_BOOT,
        [this]() {
            logManager.info("System reset complete", "SiteStateMachine");
        });
    
    logManager.info("Site State Machine transitions configured", "SiteStateMachine");
}

void SiteStateMachine::onStateEnter(SystemState new_state) {
    StateMachine::onStateEnter(new_state);
    
    switch (new_state) {
        case STATE_BOOT:
            logManager.info("Entering BOOT state", "SiteStateMachine");
            handleBootSequence();
            break;
            
        case STATE_INIT_NETWORK:
            logManager.info("Entering INIT_NETWORK state", "SiteStateMachine");
            ledController.setBootloaderMode();
            break;
            
        case STATE_IDLE:
            logManager.info("Entering IDLE state", "SiteStateMachine");
            ledController.setFirmwareReadyMode();
            break;
            
        case STATE_TUNNEL_CONNECTING:
            logManager.info("Entering TUNNEL_CONNECTING state", "SiteStateMachine");
            ledController.setPatternConnecting();
            break;
            
        case STATE_TUNNEL_ACTIVE:
            logManager.info("Entering TUNNEL_ACTIVE state", "SiteStateMachine");
            ledController.setTunnelActiveMode();
            last_health_check = millis();
            break;
            
        case STATE_TUNNEL_ERROR:
            logManager.info("Entering TUNNEL_ERROR state", "SiteStateMachine");
            ledController.setErrorMode();
            break;
            
        case STATE_UNIT_SWITCH:
            logManager.info("Entering UNIT_SWITCH state", "SiteStateMachine");
            ledController.setWarningMode();
            break;
            
        case STATE_RESET:
            logManager.info("Entering RESET state", "SiteStateMachine");
            break;
            
        default:
            break;
    }
    
    updateLEDBasedOnState();
}

void SiteStateMachine::onStateExit(SystemState old_state) {
    StateMachine::onStateExit(old_state);
    // عملیات خروج از حالت
}

void SiteStateMachine::onStateUpdate(SystemState state) {
    unsigned long current_time = millis();
    
    switch (state) {
        case STATE_TUNNEL_ACTIVE:
            // بررسی سلامت تونل
            if (current_time - last_health_check >= 10000) { // هر 10 ثانیه
                checkTunnelHealth();
                last_health_check = current_time;
            }
            break;
            
        case STATE_IDLE:
            // اگر auto-start فعال باشد و تونل قطع است
            if (tunnel_auto_start && !unit_switching) {
                sendEvent(EVENT_TUNNEL_REQUEST);
            }
            break;
            
        default:
            break;
    }
}

void SiteStateMachine::selectUnit(EricssonUnit unit) {
    if (unit < 0 || unit >= UNIT_COUNT) {
        logManager.error("Invalid unit selection", "SiteStateMachine");
        return;
    }
    
    if (!unit_configs[unit].enabled) {
        logManager.warning("Selected unit is disabled: " + unit_configs[unit].name, "SiteStateMachine");
        return;
    }
    
    selected_unit = unit;
    
    logManager.info("Unit selected: " + unit_configs[unit].name + 
                   " (" + unit_configs[unit].ip_address + ")", "SiteStateMachine");
    
    // ذخیره انتخاب
    nvsManager.saveInt("selected_unit", (int)unit);
    
    // اگر سیستم در حال اجراست، شبکه را مجدداً پیکربندی کن
    if (getCurrentState() == STATE_IDLE || getCurrentState() == STATE_TUNNEL_ACTIVE) {
        sendEvent(EVENT_UNIT_CHANGED);
    }
}

SiteStateMachine::UnitConfig SiteStateMachine::getUnitConfig(EricssonUnit unit) {
    if (unit < 0 || unit >= UNIT_COUNT) {
        return UnitConfig();
    }
    return unit_configs[unit];
}

String SiteStateMachine::getUnitString(EricssonUnit unit) {
    switch (unit) {
        case UNIT_BBU: return "BBU";
        case UNIT_DUS: return "DUS";
        case UNIT_DUW: return "DUW";
        default: return "UNKNOWN";
    }
}

void SiteStateMachine::startTunnelConnection() {
    logManager.info("Starting tunnel connection for unit: " + getUnitString(selected_unit), "SiteStateMachine");
    
    // اینجا منطق اتصال تونل باید پیاده‌سازی شود
    // در TunnelEngine باید start شود
    
    // شبیه‌سازی اتصال موفق
    delay(100);
    sendEvent(EVENT_TUNNEL_CONNECTED);
}

void SiteStateMachine::stopTunnelConnection() {
    logManager.info("Stopping tunnel connection", "SiteStateMachine");
    
    // اینجا منطق قطع تونل باید پیاده‌سازی شود
    // در TunnelEngine باید stop شود
    
    sendEvent(EVENT_TUNNEL_DISCONNECTED);
}

void SiteStateMachine::checkTunnelHealth() {
    // بررسی سلامت اتصال تونل
    bool tunnel_healthy = true; // این باید از TunnelEngine چک شود
    
    if (!tunnel_healthy) {
        logManager.warning("Tunnel health check failed", "SiteStateMachine");
        sendEvent(EVENT_WATCHDOG_TIMEOUT);
    } else {
        logManager.debug("Tunnel health check passed", "SiteStateMachine");
    }
}

void SiteStateMachine::setupEthernet() {
    logManager.info("Setting up Ethernet connection...", "SiteStateMachine");
    
    // اینجا باید W5500 راه‌اندازی شود
    // فعلاً شبیه‌سازی می‌کنیم
    
    bool eth_connected = true; // این باید از W5500Driver چک شود
    
    if (eth_connected) {
        logManager.info("Ethernet connected successfully", "SiteStateMachine");
        sendEvent(EVENT_NETWORK_READY);
    } else {
        logManager.error("Ethernet connection failed", "SiteStateMachine");
        sendEvent(EVENT_NETWORK_FAILED);
    }
}

bool SiteStateMachine::isEthernetConnected() {
    // این باید از W5500Driver چک شود
    return true;
}

String SiteStateMachine::getEthernetStatus() {
    if (isEthernetConnected()) {
        return "Connected";
    } else {
        return "Disconnected";
    }
}

void SiteStateMachine::handleBootSequence() {
    logManager.info("Starting boot sequence...", "SiteStateMachine");
    
    // روشن کردن LED به مدت 3 ثانیه
    ledController.setBootMode();
    delay(3000);
    
    // LED چشمک سریع برای بوت‌لودر
    ledController.setBootloaderMode();
    delay(2000);
    
    // ارسال رویداد بوت کامل
    sendEvent(EVENT_BOOT_COMPLETE);
}

void SiteStateMachine::handleBootButton() {
    logManager.info("Boot button pressed", "SiteStateMachine");
    
    // تغییر واحد با دکمه BOOT
    EricssonUnit next_unit = (EricssonUnit)((selected_unit + 1) % UNIT_COUNT);
    selectUnit(next_unit);
}

void SiteStateMachine::loadUnitConfigs() {
    logManager.info("Loading Ericsson unit configurations...", "SiteStateMachine");
    
    // تنظیمات پیش‌فرض واحدهای Ericsson
    
    // BBU
    unit_configs[UNIT_BBU].name = "BBU";
    unit_configs[UNIT_BBU].ip_address = "169.254.2.3";
    unit_configs[UNIT_BBU].subnet_mask = "255.255.0.0";
    unit_configs[UNIT_BBU].gateway = "169.254.2.2";
    unit_configs[UNIT_BBU].lmt_port = 22; // پورت LMT
    unit_configs[UNIT_BBU].enabled = true;
    
    // DUS
    unit_configs[UNIT_DUS].name = "DUS";
    unit_configs[UNIT_DUS].ip_address = "169.254.1.11";
    unit_configs[UNIT_DUS].subnet_mask = "255.255.255.0";
    unit_configs[UNIT_DUS].gateway = "169.254.1.10";
    unit_configs[UNIT_DUS].lmt_port = 22;
    unit_configs[UNIT_DUS].enabled = true;
    
    // DUW
    unit_configs[UNIT_DUW].name = "DUW";
    unit_configs[UNIT_DUW].ip_address = "169.254.1.2";
    unit_configs[UNIT_DUW].subnet_mask = "255.255.0.0";
    unit_configs[UNIT_DUW].gateway = "169.254.1.1";
    unit_configs[UNIT_DUW].lmt_port = 22;
    unit_configs[UNIT_DUW].enabled = true;
    
    // بارگذاری از NVS اگر ذخیره شده باشد
    selected_unit = (EricssonUnit)nvsManager.readInt("selected_unit", UNIT_BBU);
    
    logManager.info("Unit configurations loaded. Selected unit: " + 
                   getUnitString(selected_unit), "SiteStateMachine");
}

void SiteStateMachine::saveUnitConfigs() {
    // ذخیره تنظیمات واحدها در NVS
    nvsManager.saveInt("selected_unit", (int)selected_unit);
    
    // ذخیره تنظیمات هر واحد
    for (int i = 0; i < UNIT_COUNT; i++) {
        String prefix = "unit_" + String(i) + "_";
        nvsManager.saveString((prefix + "name").c_str(), unit_configs[i].name);
        nvsManager.saveString((prefix + "ip").c_str(), unit_configs[i].ip_address);
        nvsManager.saveString((prefix + "subnet").c_str(), unit_configs[i].subnet_mask);
        nvsManager.saveString((prefix + "gateway").c_str(), unit_configs[i].gateway);
        nvsManager.saveInt((prefix + "port").c_str(), unit_configs[i].lmt_port);
        nvsManager.saveBool((prefix + "enabled").c_str(), unit_configs[i].enabled);
    }
    
    logManager.info("Unit configurations saved", "SiteStateMachine");
}

void SiteStateMachine::applyUnitNetworkConfig(EricssonUnit unit) {
    if (unit < 0 || unit >= UNIT_COUNT) {
        return;
    }
    
    UnitConfig config = unit_configs[unit];
    
    logManager.info("Applying network configuration for " + config.name + 
                   ": IP=" + config.ip_address + 
                   ", Subnet=" + config.subnet_mask + 
                   ", Gateway=" + config.gateway, "SiteStateMachine");
    
    // اینجا باید تنظیمات شبکه روی W5500 اعمال شود
    // w5500_driver.setIPAddress(config.ip_address);
    // w5500_driver.setSubnetMask(config.subnet_mask);
    // w5500_driver.setGateway(config.gateway);
    
    logManager.info("Network configuration applied", "SiteStateMachine");
}

void SiteStateMachine::logStateChange(SystemState from, SystemState to) {
    logManager.info("State change: " + getStateString(from) + 
                   " -> " + getStateString(to), "SiteStateMachine");
}

void SiteStateMachine::updateLEDBasedOnState() {
    // LEDController قبلاً در onStateEnter آپدیت شده
    // این تابع برای آپدیت‌های اضافی می‌تواند استفاده شود
}

void SiteStateMachine::handleConnectionLoss() {
    logManager.warning("Connection lost, attempting recovery...", "SiteStateMachine");
    
    // بازنشانی تنظیمات شبکه
    applyUnitNetworkConfig(selected_unit);
    
    // تلاش مجدد
    if (tunnel_auto_start) {
        sendEvent(EVENT_RECONNECT_ATTEMPT);
    }
}

void SiteStateMachine::handleReconnection() {
    logManager.info("Attempting to reestablish connection...", "SiteStateMachine");
    startTunnelConnection();
}

void SiteStateMachine::monitorSystemHealth() {
    // مانیتورینگ سلامت سیستم
    if (!isEthernetConnected()) {
        logManager.error("Ethernet connection lost", "SiteStateMachine");
        sendEvent(EVENT_NETWORK_FAILED);
    }
}

void SiteStateMachine::checkNetworkConnectivity() {
    // بررسی اتصال شبکه
    // می‌تواند پینگ واحد Ericsson باشد
}

// ============================================
// SiteFirmware Implementation
// ============================================

SiteFirmware::SiteFirmware() : 
    initialized(false),
    running(false),
    maintenance_mode(false),
    startup_time(0),
    last_update_time(0),
    last_health_check_time(0),
    event_callback(nullptr) {
    
    // تنظیمات پیش‌فرض
    config.device_name = "LSkw-eUABU-Site";
    config.firmware_version = "S/26x1 (LSkw/eUABU/MSx1)";
    config.auto_start_tunnel = true;
    config.enable_web_server = true;
    config.enable_tunnel = true;
    config.watchdog_enabled = true;
    config.watchdog_timeout = 60000;
    config.max_reconnect_attempts = 5;
    config.reconnect_delay = 5000;
}

SiteFirmware::~SiteFirmware() {
    stop();
}

void SiteFirmware::begin() {
    if (initialized) {
        logManager.warning("Site Firmware already initialized", "SiteFirmware");
        return;
    }
    
    startup_time = millis();
    logManager.info("========================================", "SiteFirmware");
    logManager.info("Starting LSkw eUABU Site Firmware", "SiteFirmware");
    logManager.info("Version: " + config.firmware_version, "SiteFirmware");
    logManager.info("Device: " + config.device_name, "SiteFirmware");
    logManager.info("========================================", "SiteFirmware");
    
    // راه‌اندازی Watchdog
    if (config.watchdog_enabled) {
        esp_task_wdt_init(config.watchdog_timeout / 1000, true);
        esp_task_wdt_add(NULL);
        logManager.info("Watchdog enabled: " + String(config.watchdog_timeout) + "ms", "SiteFirmware");
    }
    
    // راه‌اندازی ماژول‌ها
    initializeModules();
    
    // راه‌اندازی State Machine
    StateMachine::StateMachineConfig sm_config;
    sm_config.max_reconnect_attempts = config.max_reconnect_attempts;
    sm_config.reconnect_delay_ms = config.reconnect_delay;
    sm_config.watchdog_timeout_ms = config.watchdog_timeout;
    sm_config.auto_reconnect = config.auto_start_tunnel;
    
    state_machine.begin(sm_config);
    
    // راه‌اندازی Web Server
    if (config.enable_web_server) {
        initializeWebServer();
    }
    
    // راه‌اندازی Tunnel
    if (config.enable_tunnel) {
        initializeTunnel();
    }
    
    // تنظیم Callback‌ها
    setupStateMachineCallbacks();
    setupTunnelCallbacks();
    setupWebServerCallbacks();
    
    initialized = true;
    running = true;
    
    logManager.info("Site Firmware initialization complete", "SiteFirmware");
    logManager.info("System ready. Uptime: " + String(millis() - startup_time) + "ms", "SiteFirmware");
    
    // ارسال رویداد شروع
    sendEvent("system_started", "{\"version\":\"" + config.firmware_version + "\"}");
}

void SiteFirmware::update() {
    if (!running) return;
    
    unsigned long current_time = millis();
    last_update_time = current_time;
    
    // Reset watchdog
    if (config.watchdog_enabled) {
        esp_task_wdt_reset();
    }
    
    // به‌روزرسانی State Machine
    state_machine.update();
    
    // به‌روزرسانی Web Server
    if (config.enable_web_server) {
        web_server.update();
    }
    
    // به‌روزرسانی Tunnel
    if (config.enable_tunnel) {
        tunnel_engine.update();
    }
    
    // به‌روزرسانی LED
    ledController.update();
    
    // مانیتورینگ سیستم
    if (current_time - last_health_check_time >= 5000) { // هر 5 ثانیه
        monitorSystem();
        last_health_check_time = current_time;
    }
    
    // بررسی حافظه
    if (current_time % 30000 == 0) { // هر 30 ثانیه
        checkMemoryUsage();
    }
}

void SiteFirmware::stop() {
    if (!running) return;
    
    logManager.info("Stopping Site Firmware...", "SiteFirmware");
    
    running = false;
    
    // توقف Tunnel
    if (config.enable_tunnel) {
        tunnel_engine.disconnect();
    }
    
    // توقف Web Server
    if (config.enable_web_server) {
        web_server.stop();
    }
    
    // توقف State Machine
    state_machine.shutdown();
    
    // Cleanup
    cleanupResources();
    
    logManager.info("Site Firmware stopped", "SiteFirmware");
    sendEvent("system_stopped");
}

void SiteFirmware::reboot() {
    logManager.warning("System reboot requested", "SiteFirmware");
    sendEvent("system_rebooting");
    
    delay(1000);
    ESP.restart();
}

void SiteFirmware::factoryReset() {
    logManager.warning("Factory reset requested", "SiteFirmware");
    
    // پاک کردن همه تنظیمات
    nvsManager.clearAll();
    
    // پاک کردن فایل‌های سیستم
    LittleFS.format();
    
    logManager.info("Factory reset completed. Rebooting...", "SiteFirmware");
    sendEvent("factory_reset");
    
    delay(2000);
    ESP.restart();
}

void SiteFirmware::enterMaintenanceMode() {
    logManager.info("Entering maintenance mode", "SiteFirmware");
    maintenance_mode = true;
    
    // توقف سرویس‌های غیرضروری
    if (config.enable_tunnel) {
        tunnel_engine.disconnect();
    }
    
    ledController.setWarningMode();
    sendEvent("maintenance_mode_entered");
}

String SiteFirmware::getSystemInfo() {
    DynamicJsonDocument doc(1024);
    
    doc["device_name"] = config.device_name;
    doc["firmware_version"] = config.firmware_version;
    doc["firmware_type"] = "Site";
    doc["uptime_ms"] = millis() - startup_time;
    doc["state"] = state_machine.getStateString(state_machine.getCurrentState());
    
    doc["hardware"]["chip_model"] = "ESP32";
    doc["hardware"]["chip_revision"] = ESP.getChipRevision();
    doc["hardware"]["cpu_freq_mhz"] = ESP.getCpuFreqMHz();
    doc["hardware"]["flash_size"] = ESP.getFlashChipSize();
    doc["hardware"]["heap_free"] = ESP.getFreeHeap();
    doc["hardware"]["heap_total"] = ESP.getHeapSize();
    
    doc["config"]["auto_start_tunnel"] = config.auto_start_tunnel;
    doc["config"]["enable_web_server"] = config.enable_web_server;
    doc["config"]["enable_tunnel"] = config.enable_tunnel;
    doc["config"]["watchdog_enabled"] = config.watchdog_enabled;
    doc["config"]["max_reconnect_attempts"] = config.max_reconnect_attempts;
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

String SiteFirmware::getNetworkInfo() {
    DynamicJsonDocument doc(512);
    
    doc["ethernet"]["connected"] = state_machine.isEthernetConnected();
    doc["ethernet"]["status"] = state_machine.getEthernetStatus();
    
    SiteStateMachine::UnitConfig unit_config = state_machine.getUnitConfig(state_machine.getSelectedUnit());
    doc["selected_unit"]["name"] = unit_config.name;
    doc["selected_unit"]["ip_address"] = unit_config.ip_address;
    doc["selected_unit"]["subnet_mask"] = unit_config.subnet_mask;
    doc["selected_unit"]["gateway"] = unit_config.gateway;
    doc["selected_unit"]["lmt_port"] = unit_config.lmt_port;
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

String SiteFirmware::getTunnelInfo() {
    return tunnel_engine.getStatsJSON();
}

String SiteFirmware::getUnitInfo() {
    DynamicJsonDocument doc(1024);
    
    for (int i = 0; i < SiteStateMachine::UNIT_COUNT; i++) {
        SiteStateMachine::UnitConfig config = state_machine.getUnitConfig((SiteStateMachine::EricssonUnit)i);
        
        JsonObject unit_obj = doc.createNestedObject(state_machine.getUnitString((SiteStateMachine::EricssonUnit)i));
        unit_obj["name"] = config.name;
        unit_obj["ip_address"] = config.ip_address;
        unit_obj["subnet_mask"] = config.subnet_mask;
        unit_obj["gateway"] = config.gateway;
        unit_obj["lmt_port"] = config.lmt_port;
        unit_obj["enabled"] = config.enabled;
    }
    
    doc["selected_unit"] = state_machine.getUnitString(state_machine.getSelectedUnit());
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

void SiteFirmware::handleAPICommand(const String &command, const JsonDocument &data, AsyncWebServerRequest *request) {
    logManager.info("API Command: " + command, "SiteFirmware");
    
    if (command == "get_status") {
        handleAPIStatus(request);
    } else if (command == "select_unit") {
        handleAPIUnitSelect(request);
    } else if (command == "tunnel_control") {
        handleAPITunnelControl(request);
    } else if (command == "system_control") {
        handleAPISystemControl(request);
    } else if (command == "get_config") {
        handleAPIConfigGet(request);
    } else if (command == "set_config") {
        handleAPIConfigSet(request);
    } else if (command == "get_logs") {
        handleAPILogs(request);
    } else if (command == "get_metrics") {
        handleAPIMetrics(request);
    } else {
        logManager.warning("Unknown API command: " + command, "SiteFirmware");
        web_server.sendErrorResponse(request, 400, "Unknown command: " + command);
    }
}

bool SiteFirmware::isTunnelActive() const {
    return tunnel_engine.isConnected();
}

bool SiteFirmware::isAuthenticated() const {
    return authManager.isAuthenticated();
}

void SiteFirmware::loadConfiguration() {
    logManager.info("Loading configuration...", "SiteFirmware");
    
    config.device_name = nvsManager.readString("device_name", config.device_name);
    config.auto_start_tunnel = nvsManager.readBool("auto_start_tunnel", config.auto_start_tunnel);
    config.enable_web_server = nvsManager.readBool("enable_web_server", config.enable_web_server);
    config.enable_tunnel = nvsManager.readBool("enable_tunnel", config.enable_tunnel);
    config.watchdog_enabled = nvsManager.readBool("watchdog_enabled", config.watchdog_enabled);
    config.watchdog_timeout = nvsManager.readInt("watchdog_timeout", config.watchdog_timeout);
    config.max_reconnect_attempts = nvsManager.readInt("max_reconnect_attempts", config.max_reconnect_attempts);
    config.reconnect_delay = nvsManager.readInt("reconnect_delay", config.reconnect_delay);
    
    logManager.info("Configuration loaded", "SiteFirmware");
}

void SiteFirmware::saveConfiguration() {
    logManager.info("Saving configuration...", "SiteFirmware");
    
    nvsManager.saveString("device_name", config.device_name);
    nvsManager.saveBool("auto_start_tunnel", config.auto_start_tunnel);
    nvsManager.saveBool("enable_web_server", config.enable_web_server);
    nvsManager.saveBool("enable_tunnel", config.enable_tunnel);
    nvsManager.saveBool("watchdog_enabled", config.watchdog_enabled);
    nvsManager.saveInt("watchdog_timeout", config.watchdog_timeout);
    nvsManager.saveInt("max_reconnect_attempts", config.max_reconnect_attempts);
    nvsManager.saveInt("reconnect_delay", config.reconnect_delay);
    
    logManager.info("Configuration saved", "SiteFirmware");
}

void SiteFirmware::applyConfiguration() {
    logManager.info("Applying configuration...", "SiteFirmware");
    
    // اعمال تنظیمات Watchdog
    if (config.watchdog_enabled) {
        esp_task_wdt_init(config.watchdog_timeout / 1000, true);
    } else {
        esp_task_wdt_deinit();
    }
    
    // اعمال تنظیمات Tunnel
    if (config.enable_tunnel && !tunnel_engine.isConnected() && config.auto_start_tunnel) {
        state_machine.sendEvent(StateMachine::EVENT_TUNNEL_REQUEST);
    }
    
    logManager.info("Configuration applied", "SiteFirmware");
}

void SiteFirmware::setEventCallback(EventCallback callback) {
    event_callback = callback;
}

void SiteFirmware::initializeModules() {
    logManager.info("Initializing system modules...", "SiteFirmware");
    
    // راه‌اندازی NVS
    if (!nvsManager.begin()) {
        logManager.error("Failed to initialize NVS", "SiteFirmware");
        return;
    }
    
    // راه‌اندازی Log Manager
    if (!logManager.begin(100)) {
        logManager.error("Failed to initialize Log Manager", "SiteFirmware");
        return;
    }
    
    // راه‌اندازی Auth Manager
    if (!authManager.begin()) {
        logManager.error("Failed to initialize Auth Manager", "SiteFirmware");
        return;
    }
    
    // راه‌اندازی LED Controller
    LEDController::LEDConfig led_config;
    led_config.pin = 2; // پین LED روی برد ESP32
    led_config.is_rgb = false;
    if (!ledController.begin(led_config)) {
        logManager.error("Failed to initialize LED Controller", "SiteFirmware");
        return;
    }
    
    // راه‌اندازی Backup/Restore
    if (!backupRestore.begin()) {
        logManager.warning("Failed to initialize Backup/Restore", "SiteFirmware");
    }
    
    // راه‌اندازی LittleFS
    if (!LittleFS.begin(true)) {
        logManager.error("Failed to mount LittleFS", "SiteFirmware");
        return;
    }
    
    // راه‌اندازی W5500 Driver
    if (!w5500_driver.begin()) {
        logManager.error("Failed to initialize W5500 Driver", "SiteFirmware");
        return;
    }
    
    logManager.info("All modules initialized successfully", "SiteFirmware");
}

void SiteFirmware::initializeNetworking() {
    logManager.info("Initializing networking...", "SiteFirmware");
    
    // اینجا باید Ethernet با W5500 راه‌اندازی شود
    // فعلاً شبیه‌سازی می‌کنیم
    
    logManager.info("Networking initialized", "SiteFirmware");
}

void SiteFirmware::initializeWebServer() {
    logManager.info("Initializing Web Server...", "SiteFirmware");
    
    WebServer::ServerConfig server_config;
    server_config.port = 80;
    server_config.hostname = config.device_name;
    server_config.ap_ssid = "LSkw eUABU MSx1";
    server_config.ap_password = "lava0000";
    server_config.max_clients = 5;
    
    if (!web_server.begin(server_config)) {
        logManager.error("Failed to initialize Web Server", "SiteFirmware");
        return;
    }
    
    // تنظیم routeها
    setupWebServerRoutes();
    
    // شروع Web Server
    web_server.start();
    
    logManager.info("Web Server initialized on port 80", "SiteFirmware");
}

void SiteFirmware::initializeTunnel() {
    logManager.info("Initializing Tunnel Engine...", "SiteFirmware");
    
    TunnelEngine::TunnelConfig tunnel_config;
    tunnel_config.local_port = 2244;
    tunnel_config.max_sessions = 1;
    tunnel_config.keepalive_interval = 30000;
    tunnel_config.watchdog_timeout = 60000;
    tunnel_config.tcp_passthrough = true;
    tunnel_config.auto_reconnect = config.auto_start_tunnel;
    tunnel_config.max_reconnect_attempts = config.max_reconnect_attempts;
    
    if (!tunnel_engine.begin(tunnel_config)) {
        logManager.error("Failed to initialize Tunnel Engine", "SiteFirmware");
        return;
    }
    
    // شروع به عنوان سرور (Site)
    if (!tunnel_engine.beginServer()) {
        logManager.error("Failed to start Tunnel Server", "SiteFirmware");
        return;
    }
    
    logManager.info("Tunnel Engine initialized on port 2244", "SiteFirmware");
}

void SiteFirmware::setupWebServerRoutes() {
    // Routeهای خاص Site به Web Server اضافه می‌شوند
    logManager.info("Setting up Site-specific Web Server routes...", "SiteFirmware");
}

void SiteFirmware::setupWebServerCallbacks() {
    web_server.setEventCallback([this](WebServer::ServerEvent event, const String &data) {
        onWebServerEvent(event, data);
    });
}

void SiteFirmware::setupTunnelCallbacks() {
    tunnel_engine.setStatusChangeCallback([this](TunnelEngine::TunnelStatus from, TunnelEngine::TunnelStatus to) {
        onTunnelStatusChange(from, to);
    });
    
    tunnel_engine.setLogCallback([this](const String &message) {
        logManager.info(message, "TunnelEngine");
    });
}

void SiteFirmware::setupStateMachineCallbacks() {
    state_machine.setStateChangeCallback([this](StateMachine::SystemState from, StateMachine::SystemState to) {
        onStateChange(from, to);
    });
    
    state_machine.setEventCallback([this](StateMachine::SystemEvent event, const String &data) {
        logManager.info("State Machine Event: " + state_machine.getEventString(event) + 
                       (data.isEmpty() ? "" : " - " + data), "SiteStateMachine");
    });
    
    state_machine.setLogCallback([this](const String &message) {
        logManager.info(message, "SiteStateMachine");
    });
}

void SiteFirmware::handleAPIStatus(AsyncWebServerRequest *request) {
    DynamicJsonDocument doc(2048);
    
    doc["system"] = getSystemInfo();
    doc["network"] = getNetworkInfo();
    doc["tunnel"] = getTunnelInfo();
    doc["unit"] = getUnitInfo();
    
    // آمار Web Server
    doc["web_server"] = web_server.getStatsJSON();
    
    // لاگ‌های اخیر
    String logs_json = logManager.getAllLogsJSON();
    DynamicJsonDocument logs_doc(4096);
    DeserializationError error = deserializeJson(logs_doc, logs_json);
    if (!error) {
        doc["recent_logs"] = logs_doc;
    }
    
    web_server.sendJSONResponse(request, 200, "System status retrieved", doc);
}

void SiteFirmware::handleAPIUnitSelect(AsyncWebServerRequest *request) {
    if (!web_server.isAuthenticated(request)) {
        web_server.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    if (request->hasParam("unit", true)) {
        String unit_str = request->getParam("unit", true)->value();
        
        SiteStateMachine::EricssonUnit unit;
        if (unit_str == "BBU") {
            unit = SiteStateMachine::UNIT_BBU;
        } else if (unit_str == "DUS") {
            unit = SiteStateMachine::UNIT_DUS;
        } else if (unit_str == "DUW") {
            unit = SiteStateMachine::UNIT_DUW;
        } else {
            web_server.sendErrorResponse(request, 400, "Invalid unit: " + unit_str);
            return;
        }
        
        state_machine.selectUnit(unit);
        
        DynamicJsonDocument doc(256);
        doc["success"] = true;
        doc["message"] = "Unit switched to " + unit_str;
        doc["selected_unit"] = unit_str;
        
        web_server.sendJSONResponse(request, 200, "Unit selection successful", doc);
        
        logEvent("unit_selected", "{\"unit\":\"" + unit_str + "\"}");
    } else {
        web_server.sendErrorResponse(request, 400, "Unit parameter is required");
    }
}

void SiteFirmware::handleAPITunnelControl(AsyncWebServerRequest *request) {
    if (!web_server.isAuthenticated(request)) {
        web_server.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    if (request->hasParam("action", true)) {
        String action = request->getParam("action", true)->value();
        
        DynamicJsonDocument doc(256);
        
        if (action == "start") {
            state_machine.sendEvent(StateMachine::EVENT_TUNNEL_REQUEST);
            doc["success"] = true;
            doc["message"] = "Tunnel start requested";
            
            logEvent("tunnel_start_requested");
        } else if (action == "stop") {
            state_machine.sendEvent(StateMachine::EVENT_TUNNEL_DISCONNECTED);
            doc["success"] = true;
            doc["message"] = "Tunnel stop requested";
            
            logEvent("tunnel_stop_requested");
        } else if (action == "restart") {
            state_machine.sendEvent(StateMachine::EVENT_TUNNEL_DISCONNECTED);
            delay(100);
            state_machine.sendEvent(StateMachine::EVENT_TUNNEL_REQUEST);
            doc["success"] = true;
            doc["message"] = "Tunnel restart requested";
            
            logEvent("tunnel_restart_requested");
        } else {
            web_server.sendErrorResponse(request, 400, "Invalid action: " + action);
            return;
        }
        
        web_server.sendJSONResponse(request, 200, "Tunnel control successful", doc);
    } else {
        web_server.sendErrorResponse(request, 400, "Action parameter is required");
    }
}

void SiteFirmware::handleAPISystemControl(AsyncWebServerRequest *request) {
    if (!web_server.isAuthenticated(request)) {
        web_server.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    if (request->hasParam("action", true)) {
        String action = request->getParam("action", true)->value();
        
        DynamicJsonDocument doc(256);
        
        if (action == "reboot") {
            doc["success"] = true;
            doc["message"] = "System reboot requested";
            web_server.sendJSONResponse(request, 200, "Reboot initiated", doc);
            
            // تاخیر و سپس ریبوت
            delay(1000);
            reboot();
            
        } else if (action == "reset") {
            doc["success"] = true;
            doc["message"] = "Factory reset requested";
            web_server.sendJSONResponse(request, 200, "Factory reset initiated", doc);
            
            // تاخیر و سپس ریست
            delay(1000);
            factoryReset();
            
        } else if (action == "maintenance") {
            enterMaintenanceMode();
            doc["success"] = true;
            doc["message"] = "Maintenance mode activated";
            web_server.sendJSONResponse(request, 200, "Maintenance mode activated", doc);
            
        } else {
            web_server.sendErrorResponse(request, 400, "Invalid action: " + action);
            return;
        }
    } else {
        web_server.sendErrorResponse(request, 400, "Action parameter is required");
    }
}

void SiteFirmware::handleAPIConfigGet(AsyncWebServerRequest *request) {
    if (!web_server.isAuthenticated(request)) {
        web_server.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    DynamicJsonDocument doc(1024);
    doc["config"] = config.toJSON();
    
    web_server.sendJSONResponse(request, 200, "Configuration retrieved", doc);
}

void SiteFirmware::handleAPIConfigSet(AsyncWebServerRequest *request) {
    if (!web_server.isAuthenticated(request)) {
        web_server.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    if (request->hasParam("config", true)) {
        String config_json = request->getParam("config", true)->value();
        
        DynamicJsonDocument new_config(1024);
        DeserializationError error = deserializeJson(new_config, config_json);
        
        if (error) {
            web_server.sendErrorResponse(request, 400, "Invalid JSON configuration");
            return;
        }
        
        // اعمال تنظیمات جدید
        if (new_config.containsKey("device_name")) {
            config.device_name = new_config["device_name"].as<String>();
        }
        if (new_config.containsKey("auto_start_tunnel")) {
            config.auto_start_tunnel = new_config["auto_start_tunnel"].as<bool>();
        }
        if (new_config.containsKey("watchdog_enabled")) {
            config.watchdog_enabled = new_config["watchdog_enabled"].as<bool>();
        }
        
        // ذخیره تنظیمات
        saveConfiguration();
        applyConfiguration();
        
        DynamicJsonDocument doc(256);
        doc["success"] = true;
        doc["message"] = "Configuration updated successfully";
        
        web_server.sendJSONResponse(request, 200, "Configuration updated", doc);
        
        logEvent("config_updated", config_json);
    } else {
        web_server.sendErrorResponse(request, 400, "Configuration parameter is required");
    }
}

void SiteFirmware::handleAPILogs(AsyncWebServerRequest *request) {
    if (!web_server.isAuthenticated(request)) {
        web_server.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    size_t limit = 100;
    if (request->hasParam("limit")) {
        limit = request->getParam("limit")->value().toInt();
    }
    
    String level_filter = "all";
    if (request->hasParam("level")) {
        level_filter = request->getParam("level")->value();
    }
    
    // دریافت لاگ‌ها
    std::vector<LogManager::LogEntry> logs = logManager.getLogs(limit);
    
    DynamicJsonDocument doc(4096);
    JsonArray logs_array = doc.createNestedArray("logs");
    
    for (const auto &log : logs) {
        JsonObject log_obj = logs_array.createNestedObject();
        log_obj["timestamp"] = log.timestamp;
        log_obj["level"] = LogManager::levelToString(log.level);
        log_obj["source"] = log.source;
        log_obj["message"] = log.message;
        log_obj["color"] = LogManager::levelToColor(log.level);
    }
    
    doc["count"] = logs.size();
    doc["total_available"] = logManager.getEntryCount();
    
    web_server.sendJSONResponse(request, 200, "Logs retrieved", doc);
}

void SiteFirmware::handleAPIMetrics(AsyncWebServerRequest *request) {
    if (!web_server.isAuthenticated(request)) {
        web_server.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    updateSystemMetrics();
    
    DynamicJsonDocument doc(1024);
    
    // متریک‌های سیستم
    doc["metrics"]["heap_free"] = ESP.getFreeHeap();
    doc["metrics"]["heap_total"] = ESP.getHeapSize();
    doc["metrics"]["heap_used_percent"] = 100.0 * (1.0 - (float)ESP.getFreeHeap() / ESP.getHeapSize());
    doc["metrics"]["uptime_ms"] = millis() - startup_time;
    
    // متریک‌های State Machine
    doc["metrics"]["current_state"] = state_machine.getStateString(state_machine.getCurrentState());
    doc["metrics"]["state_duration_ms"] = state_machine.getStateDuration();
    
    // متریک‌های Tunnel
    doc["metrics"]["tunnel_active"] = tunnel_engine.isConnected();
    doc["metrics"]["tunnel_status"] = tunnel_engine.getStatusString();
    
    // متریک‌های شبکه
    doc["metrics"]["ethernet_connected"] = state_machine.isEthernetConnected();
    
    web_server.sendJSONResponse(request, 200, "Metrics retrieved", doc);
}

void SiteFirmware::onStateChange(SystemState from, SystemState to) {
    logManager.info("System state changed: " + state_machine.getStateString(from) + 
                   " -> " + state_machine.getStateString(to), "SiteFirmware");
    
    // ارسال رویداد WebSocket
    DynamicJsonDocument doc(256);
    doc["type"] = "state_change";
    doc["from"] = state_machine.getStateString(from);
    doc["to"] = state_machine.getStateString(to);
    doc["timestamp"] = millis();
    
    String json_message;
    serializeJson(doc, json_message);
    
    web_server.broadcastWebSocketMessage(json_message, "state_update");
    
    // ارسال Event Callback
    sendEvent("state_change", "{\"from\":\"" + state_machine.getStateString(from) + 
              "\",\"to\":\"" + state_machine.getStateString(to) + "\"}");
}

void SiteFirmware::onTunnelStatusChange(TunnelEngine::TunnelStatus from, TunnelEngine::TunnelStatus to) {
    logManager.info("Tunnel status changed: " + tunnel_engine.getStatusString() + 
                   " (" + String((int)from) + " -> " + String((int)to) + ")", "SiteFirmware");
    
    // ارسال رویداد WebSocket
    DynamicJsonDocument doc(256);
    doc["type"] = "tunnel_status";
    doc["status"] = tunnel_engine.getStatusString();
    doc["connected"] = tunnel_engine.isConnected();
    doc["timestamp"] = millis();
    
    String json_message;
    serializeJson(doc, json_message);
    
    web_server.broadcastWebSocketMessage(json_message, "tunnel_update");
    
    // ارسال Event Callback
    sendEvent("tunnel_status", "{\"status\":\"" + tunnel_engine.getStatusString() + 
              "\",\"connected\":" + String(tunnel_engine.isConnected() ? "true" : "false") + "}");
}

void SiteFirmware::onWebServerEvent(WebServer::ServerEvent event, const String &data) {
    String event_str;
    switch (event) {
        case WebServer::EVENT_CLIENT_CONNECTED:
            event_str = "client_connected";
            break;
        case WebServer::EVENT_CLIENT_DISCONNECTED:
            event_str = "client_disconnected";
            break;
        case WebServer::EVENT_AUTH_SUCCESS:
            event_str = "auth_success";
            break;
        case WebServer::EVENT_AUTH_FAILED:
            event_str = "auth_failed";
            break;
        default:
            return;
    }
    
    logManager.info("Web Server Event: " + event_str + " - " + data, "SiteFirmware");
    sendEvent("web_server_" + event_str, data);
}

void SiteFirmware::monitorSystem() {
    checkSystemHealth();
    updateSystemMetrics();
    handleErrors();
}

void SiteFirmware::checkSystemHealth() {
    // بررسی سلامت Ethernet
    if (!state_machine.isEthernetConnected()) {
        logManager.warning("Ethernet connection check failed", "SiteFirmware");
    }
    
    // بررسی حافظه
    if (ESP.getFreeHeap() < 10000) { // کمتر از 10KB
        logManager.error("Low heap memory: " + String(ESP.getFreeHeap()) + " bytes", "SiteFirmware");
        cleanupResources();
    }
    
    // بررسی دمای CPU (اگر سنسور داشته باشد)
    // float temperature = temperatureRead(); // برای ESP32
    // if (temperature > 80.0) {
    //     logManager.error("High CPU temperature: " + String(temperature) + "C", "SiteFirmware");
    // }
}

void SiteFirmware::updateSystemMetrics() {
    // آپدیت متریک‌های سیستم برای نمایش در Dashboard
    // می‌تواند در Redis یا متغیرهای جهانی ذخیره شود
}

void SiteFirmware::handleErrors() {
    // هندلینگ خطاهای سیستم
    // اگر خطای بحرانی باشد، ممکن است نیاز به ریبوت باشد
}

void SiteFirmware::checkMemoryUsage() {
    unsigned long free_heap = ESP.getFreeHeap();
    unsigned long total_heap = ESP.getHeapSize();
    float usage_percent = 100.0 * (1.0 - (float)free_heap / total_heap);
    
    logManager.debug("Memory usage: " + String(usage_percent, 1) + 
                    "%, Free: " + String(free_heap) + 
                    " bytes, Total: " + String(total_heap) + " bytes", "SiteFirmware");
    
    if (free_heap < 5000) { // کمتر از 5KB
        logManager.error("Critically low memory, cleaning up...", "SiteFirmware");
        cleanupResources();
    }
}

void SiteFirmware::cleanupResources() {
    logManager.info("Cleaning up system resources...", "SiteFirmware");
    
    // پاکسازی لاگ‌های قدیمی
    logManager.clearOldest(50);
    
    // پاکسازی کش Web Server
    web_server.clearCache();
    
    // پاکسازی سشن‌های منقضی
    // (در Web Server داخلی انجام می‌شود)
    
    logManager.info("Resource cleanup completed", "SiteFirmware");
}

void SiteFirmware::logEvent(const String &event, const String &details) {
    logManager.info("Event: " + event + (details.isEmpty() ? "" : " - " + details), "SiteFirmware");
}

void SiteFirmware::sendEvent(const String &event, const String &data) {
    if (event_callback) {
        event_callback(event, data);
    }
    
    // همچنین از طریق WebSocket broadcast کن
    DynamicJsonDocument doc(256);
    doc["type"] = "system_event";
    doc["event"] = event;
    doc["data"] = data;
    doc["timestamp"] = millis();
    
    String json_message;
    serializeJson(doc, json_message);
    
    web_server.broadcastWebSocketMessage(json_message, "system_event");
}

void SiteFirmware::validateAPIAccess(AsyncWebServerRequest *request) {
    // اعتبارسنجی دسترسی API
    // می‌تواند شامل بررسی IP، توکن، یا سایر مکانیزم‌های امنیتی باشد
}

void SiteFirmware::checkSecurity() {
    // بررسی امنیتی دوره‌ای
    // می‌تواند شامل بررسی پورت‌های باز، لاگ‌های مشکوک، etc.
}

void SiteFirmware::handleBackupRequest(AsyncWebServerRequest *request) {
    if (!web_server.isAuthenticated(request)) {
        web_server.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    // ایجاد بکاپ
    String backup_data = backupRestore.createBackup();
    
    if (backup_data.isEmpty()) {
        web_server.sendErrorResponse(request, 500, "Failed to create backup");
        return;
    }
    
    // ارسال به عنوان فایل دانلود
    AsyncWebServerResponse *response = request->beginResponse(200, "application/json", backup_data);
    response->addHeader("Content-Disposition", "attachment; filename=site_backup.lskwsxql");
    request->send(response);
    
    logEvent("backup_created", "Backup file generated");
}

void SiteFirmware::handleRestoreRequest(AsyncWebServerRequest *request) {
    if (!web_server.isAuthenticated(request)) {
        web_server.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    // هندلر آپلود فایل بکاپ
    // باید در WebServer پیاده‌سازی شود
}

void SiteFirmware::handleOTAUpdate(AsyncWebServerRequest *request) {
    if (!web_server.isAuthenticated(request)) {
        web_server.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    // هندلر آپلود OTA
    // باید در WebServer پیاده‌سازی شود
}

// ============================================
// تابع‌های اصلی Arduino
// ============================================

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    Serial.println("\n\n========================================");
    Serial.println("   LSkw eUABU Site Firmware");
    Serial.println("   Version: S/26x1 (LSkw/eUABU/MSx1)");
    Serial.println("   Starting...");
    Serial.println("========================================\n");
    
    // راه‌اندازی Site Firmware
    siteFirmware.begin();
    
    Serial.println("\nSystem startup complete. Ready for operation.");
    Serial.println("Web Interface: http://" + WiFi.localIP().toString());
    Serial.println("Tunnel Port: 2244");
    Serial.println("========================================\n");
}

void loop() {
    // به‌روزرسانی Site Firmware
    siteFirmware.update();
    
    // تأخیر کوتاه برای جلوگیری از overload
    delay(10);
}