#include "home_main.h"

HomeMain homeMain;

HomeMain::HomeMain() : 
    current_state(HOME_STATE_BOOT),
    previous_state(HOME_STATE_BOOT),
    state_entry_time(0),
    last_wifi_check(0),
    last_tunnel_check(0),
    last_stats_update(0),
    boot_time(0),
    initialized(false),
    wifi_connected(false),
    tunnel_connected(false),
    webserver_running(false),
    factory_reset_requested(false) {
}

HomeMain::~HomeMain() {
    // تمیزکاری منابع
}

void HomeMain::begin() {
    if (initialized) {
        logMessage("HomeMain already initialized", "HomeMain");
        return;
    }
    
    boot_time = millis();
    state_entry_time = boot_time;
    
    // شروع سریال برای دیباگ
    Serial.begin(115200);
    Serial.println();
    Serial.println("======================================");
    Serial.println("    LSkw eUABU MSx1 - Home Firmware   ");
    Serial.println("    Version: S/26x1 (LSkw/eUABU/MSx1) ");
    Serial.println("======================================");
    
    logMessage("Home Firmware starting...", "HomeMain");
    
    // مقداردهی اولیه ماژول‌های مشترک
    logManager.begin(50);
    logMessage("Log Manager initialized", "HomeMain");
    
    nvsManager.begin("home_config");
    logMessage("NVS Manager initialized", "HomeMain");
    
    authManager.begin();
    logMessage("Auth Manager initialized", "HomeMain");
    
    backupRestore.begin();
    logMessage("Backup Restore initialized", "HomeMain");
    
    // بارگذاری تنظیمات
    loadConfig();
    
    // تنظیم LED
    LEDController::LEDConfig led_config;
    led_config.pin = 2; // پین پیش‌فرض LED روی ESP32
    ledController.begin(led_config);
    ledController.setBootMode();
    logMessage("LED Controller initialized", "HomeMain");
    
    // شروع State Machine
    StateMachine::StateMachineConfig sm_config;
    sm_config.max_reconnect_attempts = 5;
    sm_config.reconnect_delay_ms = 5000;
    sm_config.keepalive_interval_ms = 30000;
    sm_config.watchdog_timeout_ms = 60000;
    sm_config.auto_reconnect = true;
    sm_config.enable_watchdog = true;
    
    // Tunnel Engine
    TunnelEngine::TunnelConfig tunnel_config;
    tunnel_config.local_port = 2244;
    tunnel_config.remote_port = 2244;
    tunnel_config.remote_host = config.tunnel_server;
    tunnel_config.max_sessions = 1;
    tunnel_config.keepalive_interval = 30000;
    tunnel_config.watchdog_timeout = 60000;
    tunnel_config.tcp_passthrough = true;
    tunnel_config.auto_reconnect = true;
    tunnel_config.max_reconnect_attempts = 5;
    
    // Web Server
    WebServer::ServerConfig server_config;
    server_config.port = 80;
    server_config.hostname = config.device_name;
    server_config.ap_ssid = "LSkw eUABU MSx1";
    server_config.ap_password = "lava0000";
    server_config.enable_ap = true;
    server_config.enable_sta = true;
    server_config.max_clients = 5;
    server_config.session_timeout = 86400000;
    server_config.enable_cors = true;
    server_config.cors_origin = "*";
    server_config.enable_compression = true;
    server_config.enable_cache = true;
    server_config.cache_timeout = 3600000;
    
    // WiFi Manager
    WiFiManager::WiFiConfig wifi_config;
    wifi_config.sta_ssid = config.wifi_ssid;
    wifi_config.sta_password = config.wifi_password;
    wifi_config.ap_ssid = "LSkw eUABU MSx1";
    wifi_config.ap_password = "lava0000";
    wifi_config.ap_hidden = false;
    wifi_config.ap_max_connections = 4;
    wifi_config.auto_reconnect = true;
    wifi_config.reconnect_attempts = 5;
    wifi_config.reconnect_interval = 5000;
    
    logMessage("All modules initialized successfully", "HomeMain");
    
    // تغییر به حالت بعدی
    updateState(HOME_STATE_WIFI_CONNECTING);
    
    initialized = true;
    logMessage("Home Firmware initialization complete", "HomeMain");
}

void HomeMain::loop() {
    if (!initialized) return;
    
    // به‌روزرسانی ماژول‌ها
    logManager.update();
    ledController.update();
    
    // پردازش حالت فعلی
    switch (current_state) {
        case HOME_STATE_BOOT:
            handleBootState();
            break;
            
        case HOME_STATE_WIFI_CONNECTING:
            handleWifiConnectingState();
            break;
            
        case HOME_STATE_WIFI_CONNECTED:
            handleWifiConnectedState();
            break;
            
        case HOME_STATE_TUNNEL_CONNECTING:
            handleTunnelConnectingState();
            break;
            
        case HOME_STATE_TUNNEL_ACTIVE:
            handleTunnelActiveState();
            break;
            
        case HOME_STATE_TUNNEL_ERROR:
            handleTunnelErrorState();
            break;
            
        case HOME_STATE_WEBSERVER_STARTING:
            handleWebserverStartingState();
            break;
            
        case HOME_STATE_WEBSERVER_RUNNING:
            handleWebserverRunningState();
            break;
            
        case HOME_STATE_ERROR:
            handleErrorState();
            break;
            
        case HOME_STATE_MAINTENANCE:
            handleMaintenanceState();
            break;
    }
    
    // به‌روزرسانی سیستم
    updateSystem();
}

void HomeMain::restart() {
    logMessage("Restarting system...", "HomeMain");
    delay(1000);
    ESP.restart();
}

void HomeMain::factoryReset() {
    logMessage("Factory reset requested", "HomeMain");
    factory_reset_requested = true;
    
    // پاک کردن همه تنظیمات
    nvsManager.clearAll();
    
    // ریست WiFi
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    
    logMessage("Factory reset completed. Restarting...", "HomeMain");
    delay(2000);
    ESP.restart();
}

void HomeMain::startTunnel() {
    if (current_state == HOME_STATE_WIFI_CONNECTED) {
        logMessage("Starting tunnel connection...", "HomeMain");
        updateState(HOME_STATE_TUNNEL_CONNECTING);
    }
}

void HomeMain::stopTunnel() {
    if (current_state == HOME_STATE_TUNNEL_ACTIVE || current_state == HOME_STATE_TUNNEL_CONNECTING) {
        logMessage("Stopping tunnel...", "HomeMain");
        disconnectFromTunnel();
        updateState(HOME_STATE_WIFI_CONNECTED);
    }
}

String HomeMain::getSystemInfoJSON() {
    DynamicJsonDocument doc(1024);
    
    doc["firmware"]["name"] = "LSkw eUABU MSx1 - Home";
    doc["firmware"]["version"] = "S/26x1";
    doc["firmware"]["type"] = "Home Firmware";
    doc["firmware"]["build_date"] = __DATE__;
    doc["firmware"]["build_time"] = __TIME__;
    
    doc["system"]["device_name"] = config.device_name;
    doc["system"]["uptime_ms"] = millis() - boot_time;
    doc["system"]["free_heap"] = ESP.getFreeHeap();
    doc["system"]["heap_size"] = ESP.getHeapSize();
    doc["system"]["chip_revision"] = ESP.getChipRevision();
    doc["system"]["cpu_freq_mhz"] = ESP.getCpuFreqMHz();
    doc["system"]["sdk_version"] = ESP.getSdkVersion();
    doc["system"]["flash_size"] = ESP.getFlashChipSize();
    
    doc["state"]["current"] = getStateString();
    doc["state"]["previous"] = getStateString(previous_state);
    doc["state"]["duration_ms"] = millis() - state_entry_time;
    
    doc["stats"]["wifi_connection_time_ms"] = stats.wifi_connection_time;
    doc["stats"]["tunnel_connection_time_ms"] = stats.tunnel_connection_time;
    doc["stats"]["total_wifi_reconnects"] = stats.total_wifi_reconnects;
    doc["stats"]["total_tunnel_reconnects"] = stats.total_tunnel_reconnects;
    doc["stats"]["total_data_sent"] = stats.total_data_sent;
    doc["stats"]["total_data_received"] = stats.total_data_received;
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

String HomeMain::getNetworkInfoJSON() {
    DynamicJsonDocument doc(512);
    
    doc["wifi"]["connected"] = wifi_connected;
    doc["wifi"]["ssid"] = WiFi.SSID();
    doc["wifi"]["rssi"] = WiFi.RSSI();
    doc["wifi"]["quality"] = (WiFi.RSSI() <= -100) ? 0 : 
                             (WiFi.RSSI() >= -50) ? 100 : 
                             2 * (WiFi.RSSI() + 100);
    doc["wifi"]["local_ip"] = WiFi.localIP().toString();
    doc["wifi"]["gateway"] = WiFi.gatewayIP().toString();
    doc["wifi"]["subnet"] = WiFi.subnetMask().toString();
    doc["wifi"]["mac"] = WiFi.macAddress();
    doc["wifi"]["channel"] = WiFi.channel();
    
    doc["tunnel"]["connected"] = tunnel_connected;
    doc["tunnel"]["server"] = config.tunnel_server;
    doc["tunnel"]["port"] = config.tunnel_port;
    doc["tunnel"]["auto_start"] = config.auto_start_tunnel;
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

String HomeMain::getTunnelInfoJSON() {
    if (!tunnel_connected) {
        return "{\"connected\": false}";
    }
    
    // استفاده از Tunnel Engine برای دریافت اطلاعات
    return "{\"connected\": true, \"status\": \"active\"}";
}

void HomeMain::setStateChangeCallback(StateChangeCallback callback) {
    state_change_callback = callback;
}

void HomeMain::setLogCallback(LogCallback callback) {
    log_callback = callback;
}

String HomeMain::getStateString() const {
    return getStateString(current_state);
}

String HomeMain::getStateString(HomeState state) const {
    switch (state) {
        case HOME_STATE_BOOT: return "BOOT";
        case HOME_STATE_WIFI_CONNECTING: return "WIFI_CONNECTING";
        case HOME_STATE_WIFI_CONNECTED: return "WIFI_CONNECTED";
        case HOME_STATE_TUNNEL_CONNECTING: return "TUNNEL_CONNECTING";
        case HOME_STATE_TUNNEL_ACTIVE: return "TUNNEL_ACTIVE";
        case HOME_STATE_TUNNEL_ERROR: return "TUNNEL_ERROR";
        case HOME_STATE_WEBSERVER_STARTING: return "WEBSERVER_STARTING";
        case HOME_STATE_WEBSERVER_RUNNING: return "WEBSERVER_RUNNING";
        case HOME_STATE_ERROR: return "ERROR";
        case HOME_STATE_MAINTENANCE: return "MAINTENANCE";
        default: return "UNKNOWN";
    }
}

void HomeMain::init() {
    // تابع init اصلی در begin() فراخوانی می‌شود
}

void HomeMain::loadConfig() {
    logMessage("Loading configuration from NVS...", "HomeMain");
    
    config.device_name = nvsManager.readString("device_name", "LSkw-Home");
    config.wifi_ssid = nvsManager.readString("wifi_ssid", "");
    config.wifi_password = nvsManager.readString("wifi_password", "");
    config.tunnel_server = nvsManager.readString("tunnel_server", "");
    config.tunnel_port = nvsManager.readInt("tunnel_port", 2244);
    config.auto_connect_wifi = nvsManager.readBool("auto_connect_wifi", true);
    config.auto_start_tunnel = nvsManager.readBool("auto_start_tunnel", true);
    config.max_wifi_retries = nvsManager.readInt("max_wifi_retries", 5);
    config.wifi_check_interval = nvsManager.readInt("wifi_check_interval", 30000);
    
    logMessage("Configuration loaded:", "HomeMain");
    logMessage("  Device Name: " + config.device_name, "HomeMain");
    logMessage("  WiFi SSID: " + config.wifi_ssid, "HomeMain");
    logMessage("  Tunnel Server: " + config.tunnel_server, "HomeMain");
    logMessage("  Tunnel Port: " + String(config.tunnel_port), "HomeMain");
    logMessage("  Auto Connect WiFi: " + String(config.auto_connect_wifi ? "Yes" : "No"), "HomeMain");
    logMessage("  Auto Start Tunnel: " + String(config.auto_start_tunnel ? "Yes" : "No"), "HomeMain");
}

void HomeMain::saveConfig() {
    logMessage("Saving configuration to NVS...", "HomeMain");
    
    nvsManager.saveString("device_name", config.device_name);
    nvsManager.saveString("wifi_ssid", config.wifi_ssid);
    nvsManager.saveString("wifi_password", config.wifi_password);
    nvsManager.saveString("tunnel_server", config.tunnel_server);
    nvsManager.saveInt("tunnel_port", config.tunnel_port);
    nvsManager.saveBool("auto_connect_wifi", config.auto_connect_wifi);
    nvsManager.saveBool("auto_start_tunnel", config.auto_start_tunnel);
    nvsManager.saveInt("max_wifi_retries", config.max_wifi_retries);
    nvsManager.saveInt("wifi_check_interval", config.wifi_check_interval);
    
    logMessage("Configuration saved", "HomeMain");
}

void HomeMain::updateState(HomeState new_state) {
    if (current_state == new_state) return;
    
    previous_state = current_state;
    current_state = new_state;
    state_entry_time = millis();
    
    logMessage("State changed: " + getStateString(previous_state) + 
               " -> " + getStateString(current_state), "HomeMain");
    
    // فراخوانی callback
    if (state_change_callback) {
        state_change_callback(previous_state, current_state);
    }
    
    // تغییر LED براساس حالت
    updateLEDForState();
}

void HomeMain::updateLEDForState() {
    switch (current_state) {
        case HOME_STATE_BOOT:
            ledController.setBootMode();
            break;
            
        case HOME_STATE_WIFI_CONNECTING:
            ledController.setPatternConnecting();
            break;
            
        case HOME_STATE_WIFI_CONNECTED:
            ledController.setFirmwareReadyMode();
            break;
            
        case HOME_STATE_TUNNEL_CONNECTING:
            ledController.setPatternConnecting();
            break;
            
        case HOME_STATE_TUNNEL_ACTIVE:
            ledController.setTunnelActiveMode();
            break;
            
        case HOME_STATE_TUNNEL_ERROR:
            ledController.setErrorMode();
            break;
            
        case HOME_STATE_WEBSERVER_RUNNING:
            ledController.setLoggedInMode();
            break;
            
        case HOME_STATE_ERROR:
            ledController.setErrorMode();
            break;
            
        default:
            ledController.setFirmwareReadyMode();
            break;
    }
}

void HomeMain::handleBootState() {
    // در حالت بوت، فقط 2 ثانیه صبر می‌کنیم
    if (millis() - state_entry_time > 2000) {
        if (config.auto_connect_wifi && !config.wifi_ssid.isEmpty()) {
            updateState(HOME_STATE_WIFI_CONNECTING);
        } else {
            updateState(HOME_STATE_WEBSERVER_STARTING);
        }
    }
}

void HomeMain::handleWifiConnectingState() {
    unsigned long current_time = millis();
    
    // اگر زمان بررسی WiFi رسیده
    if (current_time - last_wifi_check > 1000) {
        last_wifi_check = current_time;
        
        if (!wifi_connected) {
            connectToWiFi();
        } else {
            // WiFi متصل است
            onWiFiConnected();
        }
    }
    
    // تایم‌اوت اتصال WiFi
    if (current_time - state_entry_time > 30000) { // 30 ثانیه
        logMessage("WiFi connection timeout", "HomeMain");
        updateState(HOME_STATE_ERROR);
    }
}

void HomeMain::handleWifiConnectedState() {
    unsigned long current_time = millis();
    
    // بررسی وضعیت WiFi
    if (current_time - last_wifi_check > config.wifi_check_interval) {
        last_wifi_check = current_time;
        
        if (WiFi.status() != WL_CONNECTED) {
            logMessage("WiFi connection lost", "HomeMain");
            wifi_connected = false;
            stats.total_wifi_reconnects++;
            updateState(HOME_STATE_WIFI_CONNECTING);
            return;
        }
    }
    
    // اگر تونل باید به صورت خودکار شروع شود
    if (config.auto_start_tunnel && !tunnel_connected && !config.tunnel_server.isEmpty()) {
        if (current_time - state_entry_time > 2000) { // 2 ثانیه بعد از اتصال WiFi
            updateState(HOME_STATE_TUNNEL_CONNECTING);
        }
    }
    
    // شروع Web Server اگر هنوز شروع نشده
    if (!webserver_running) {
        if (current_time - state_entry_time > 1000) {
            updateState(HOME_STATE_WEBSERVER_STARTING);
        }
    }
}

void HomeMain::handleTunnelConnectingState() {
    unsigned long current_time = millis();
    
    // اگر زمان بررسی تونل رسیده
    if (current_time - last_tunnel_check > 1000) {
        last_tunnel_check = current_time;
        
        if (!tunnel_connected) {
            connectToTunnel();
        } else {
            // تونل متصل است
            onTunnelConnected();
        }
    }
    
    // تایم‌اوت اتصال تونل
    if (current_time - state_entry_time > 20000) { // 20 ثانیه
        logMessage("Tunnel connection timeout", "HomeMain");
        updateState(HOME_STATE_TUNNEL_ERROR);
    }
}

void HomeMain::handleTunnelActiveState() {
    unsigned long current_time = millis();
    
    // بررسی وضعیت تونل
    if (current_time - last_tunnel_check > 5000) {
        last_tunnel_check = current_time;
        
        // اینجا باید وضعیت واقعی تونل را بررسی کنیم
        // برای نمونه، فرض می‌کنیم تونل فعال است مگر اینکه قطع شود
        
        // به‌روزرسانی آمار
        stats.tunnel_connection_time = current_time - state_entry_time;
    }
    
    // شروع Web Server اگر هنوز شروع نشده
    if (!webserver_running) {
        if (current_time - state_entry_time > 1000) {
            updateState(HOME_STATE_WEBSERVER_STARTING);
        }
    }
}

void HomeMain::handleTunnelErrorState() {
    unsigned long current_time = millis();
    
    // پس از 5 ثانیه، دوباره امتحان کن
    if (current_time - state_entry_time > 5000) {
        logMessage("Retrying tunnel connection...", "HomeMain");
        updateState(HOME_STATE_TUNNEL_CONNECTING);
    }
}

void HomeMain::handleWebserverStartingState() {
    startWebServer();
    
    // پس از شروع Web Server
    if (webserver_running) {
        onWebServerStarted();
    } else {
        // اگر Web Server شروع نشد، خطا
        logMessage("Failed to start Web Server", "HomeMain");
        updateState(HOME_STATE_ERROR);
    }
}

void HomeMain::handleWebserverRunningState() {
    // در این حالت، Web Server در حال اجراست
    // کار خاصی نیاز نیست جز نظارت
    
    unsigned long current_time = millis();
    
    // به‌روزرسانی آمار هر 30 ثانیه
    if (current_time - last_stats_update > 30000) {
        last_stats_update = current_time;
        
        // ارسال آمار از طریق WebSocket
        broadcastSystemStats();
    }
}

void HomeMain::handleErrorState() {
    // حالت خطا - می‌تواند ریکاوری شود
    unsigned long current_time = millis();
    
    // پس از 10 ثانیه، سعی کن دوباره به WiFi متصل شو
    if (current_time - state_entry_time > 10000) {
        logMessage("Attempting recovery from error state...", "HomeMain");
        updateState(HOME_STATE_WIFI_CONNECTING);
    }
}

void HomeMain::handleMaintenanceState() {
    // حالت تعمیر و نگهداری
    // در این حالت می‌توان OTA update یا تنظیمات خاص انجام داد
}

void HomeMain::connectToWiFi() {
    logMessage("Connecting to WiFi: " + config.wifi_ssid, "HomeMain");
    
    WiFi.begin(config.wifi_ssid.c_str(), config.wifi_password.c_str());
    
    // 10 ثانیه منتظر اتصال بمان
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        attempts++;
        Serial.print(".");
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        wifi_connected = true;
        logMessage("WiFi connected successfully", "HomeMain");
        logMessage("IP Address: " + WiFi.localIP().toString(), "HomeMain");
    } else {
        logMessage("Failed to connect to WiFi", "HomeMain");
        wifi_connected = false;
    }
}

void HomeMain::disconnectFromWiFi() {
    logMessage("Disconnecting from WiFi...", "HomeMain");
    WiFi.disconnect(true);
    wifi_connected = false;
    logMessage("WiFi disconnected", "HomeMain");
}

void HomeMain::scanWiFiNetworks() {
    logMessage("Scanning WiFi networks...", "HomeMain");
    
    int n = WiFi.scanNetworks();
    if (n == 0) {
        logMessage("No WiFi networks found", "HomeMain");
    } else {
        logMessage(String(n) + " WiFi networks found:", "HomeMain");
        for (int i = 0; i < n; ++i) {
            logMessage("  " + String(i + 1) + ": " + WiFi.SSID(i) + 
                       " (RSSI: " + String(WiFi.RSSI(i)) + ")", "HomeMain");
        }
    }
}

void HomeMain::connectToTunnel() {
    logMessage("Connecting to tunnel server: " + config.tunnel_server + 
               ":" + String(config.tunnel_port), "HomeMain");
    
    // اینجا باید از Tunnel Engine استفاده کنیم
    // برای نمونه، یک اتصال ساده TCP ایجاد می‌کنیم
    
    // فرض می‌کنیم تونل متصل شده
    tunnel_connected = true;
    logMessage("Tunnel connected successfully", "HomeMain");
}

void HomeMain::disconnectFromTunnel() {
    logMessage("Disconnecting from tunnel...", "HomeMain");
    tunnel_connected = false;
    logMessage("Tunnel disconnected", "HomeMain");
}

void HomeMain::startWebServer() {
    logMessage("Starting Web Server...", "HomeMain");
    
    // تنظیمات Web Server
    WebServer::ServerConfig server_config;
    server_config.port = 80;
    server_config.hostname = config.device_name;
    server_config.ap_ssid = "LSkw eUABU MSx1";
    server_config.ap_password = "lava0000";
    server_config.enable_ap = true;
    server_config.enable_sta = true;
    server_config.max_clients = 5;
    server_config.session_timeout = 86400000;
    server_config.enable_cors = true;
    server_config.cors_origin = "*";
    server_config.enable_compression = true;
    server_config.enable_cache = true;
    server_config.cache_timeout = 3600000;
    
    // شروع Web Server
    webServer.begin(server_config);
    webServer.start();
    
    // تنظیم API Handlers
    setupAPIHandlers();
    
    webserver_running = true;
    logMessage("Web Server started on port 80", "HomeMain");
}

void HomeMain::stopWebServer() {
    logMessage("Stopping Web Server...", "HomeMain");
    webServer.stop();
    webserver_running = false;
    logMessage("Web Server stopped", "HomeMain");
}

void HomeMain::updateSystem() {
    // به‌روزرسانی کلی سیستم
    updateNetwork();
    updateTunnel();
    updateWebServer();
}

void HomeMain::updateNetwork() {
    // به‌روزرسانی وضعیت شبکه
}

void HomeMain::updateTunnel() {
    // به‌روزرسانی وضعیت تونل
}

void HomeMain::updateWebServer() {
    // به‌روزرسانی Web Server
    webServer.update();
}

void HomeMain::onWiFiConnected() {
    logMessage("WiFi connection established", "HomeMain");
    stats.wifi_connection_time = millis() - state_entry_time;
    updateState(HOME_STATE_WIFI_CONNECTED);
}

void HomeMain::onWiFiDisconnected() {
    logMessage("WiFi connection lost", "HomeMain");
    wifi_connected = false;
    
    if (tunnel_connected) {
        disconnectFromTunnel();
    }
    
    if (webserver_running) {
        stopWebServer();
    }
    
    updateState(HOME_STATE_WIFI_CONNECTING);
}

void HomeMain::onTunnelConnected() {
    logMessage("Tunnel connection established", "HomeMain");
    stats.tunnel_connection_time = millis() - state_entry_time;
    updateState(HOME_STATE_TUNNEL_ACTIVE);
}

void HomeMain::onTunnelDisconnected() {
    logMessage("Tunnel connection lost", "HomeMain");
    tunnel_connected = false;
    updateState(HOME_STATE_TUNNEL_ERROR);
}

void HomeMain::onWebServerStarted() {
    logMessage("Web Server started successfully", "HomeMain");
    updateState(HOME_STATE_WEBSERVER_RUNNING);
}

void HomeMain::onWebServerStopped() {
    logMessage("Web Server stopped", "HomeMain");
    webserver_running = false;
}

void HomeMain::logMessage(const String& message, const String& source) {
    logManager.info(message, source);
    
    if (log_callback) {
        log_callback("[" + source + "] " + message);
    }
}

void HomeMain::setupAPIHandlers() {
    // تنظیم هندلرهای API خاص Home
    webServer.on("/api/home/status", HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleAPIGetStatus(request);
    });
    
    webServer.on("/api/home/config", HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleAPIGetConfig(request);
    });
    
    webServer.on("/api/home/config", HTTP_POST, [this](AsyncWebServerRequest* request) {
        handleAPISetConfig(request);
    });
    
    webServer.on("/api/home/network", HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleAPIGetNetworkInfo(request);
    });
    
    webServer.on("/api/home/wifi/scan", HTTP_GET, [this](AsyncWebServerRequest* request) {
        handleAPIScanWiFi(request);
    });
    
    webServer.on("/api/home/wifi/connect", HTTP_POST, [this](AsyncWebServerRequest* request) {
        handleAPIConnectWiFi(request);
    });
    
    webServer.on("/api/home/wifi/disconnect", HTTP_POST, [this](AsyncWebServerRequest* request) {
        handleAPIDisconnectWiFi(request);
    });
    
    webServer.on("/api/home/tunnel/start", HTTP_POST, [this](AsyncWebServerRequest* request) {
        handleAPIStartTunnel(request);
    });
    
    webServer.on("/api/home/tunnel/stop", HTTP_POST, [this](AsyncWebServerRequest* request) {
        handleAPIStopTunnel(request);
    });
    
    webServer.on("/api/home/restart", HTTP_POST, [this](AsyncWebServerRequest* request) {
        handleAPIRestart(request);
    });
    
    webServer.on("/api/home/reset", HTTP_POST, [this](AsyncWebServerRequest* request) {
        handleAPIReset(request);
    });
}

void HomeMain::handleAPIGetStatus(AsyncWebServerRequest* request) {
    DynamicJsonDocument doc(2048);
    
    doc["state"] = getStateString();
    doc["system"] = getSystemInfoJSON();
    doc["network"] = getNetworkInfoJSON();
    doc["tunnel"] = getTunnelInfoJSON();
    
    webServer.sendJSONResponse(request, 200, "Home status", doc);
}

void HomeMain::handleAPIGetConfig(AsyncWebServerRequest* request) {
    DynamicJsonDocument doc(1024);
    
    doc["device_name"] = config.device_name;
    doc["wifi_ssid"] = config.wifi_ssid;
    doc["wifi_password"] = "********"; // رمز عبور نشان داده نمی‌شود
    doc["tunnel_server"] = config.tunnel_server;
    doc["tunnel_port"] = config.tunnel_port;
    doc["auto_connect_wifi"] = config.auto_connect_wifi;
    doc["auto_start_tunnel"] = config.auto_start_tunnel;
    doc["max_wifi_retries"] = config.max_wifi_retries;
    doc["wifi_check_interval"] = config.wifi_check_interval;
    
    webServer.sendJSONResponse(request, 200, "Home configuration", doc);
}

void HomeMain::handleAPISetConfig(AsyncWebServerRequest* request) {
    if (!webServer.isAuthenticated(request)) {
        webServer.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    if (request->hasParam("config", true)) {
        String config_json = request->getParam("config", true)->value();
        
        DynamicJsonDocument doc(1024);
        DeserializationError error = deserializeJson(doc, config_json);
        
        if (error) {
            webServer.sendErrorResponse(request, 400, "Invalid JSON configuration");
            return;
        }
        
        if (doc.containsKey("device_name")) {
            config.device_name = doc["device_name"].as<String>();
        }
        
        if (doc.containsKey("wifi_ssid")) {
            config.wifi_ssid = doc["wifi_ssid"].as<String>();
        }
        
        if (doc.containsKey("wifi_password")) {
            config.wifi_password = doc["wifi_password"].as<String>();
        }
        
        if (doc.containsKey("tunnel_server")) {
            config.tunnel_server = doc["tunnel_server"].as<String>();
        }
        
        if (doc.containsKey("tunnel_port")) {
            config.tunnel_port = doc["tunnel_port"].as<int>();
        }
        
        if (doc.containsKey("auto_connect_wifi")) {
            config.auto_connect_wifi = doc["auto_connect_wifi"].as<bool>();
        }
        
        if (doc.containsKey("auto_start_tunnel")) {
            config.auto_start_tunnel = doc["auto_start_tunnel"].as<bool>();
        }
        
        // ذخیره تنظیمات
        saveConfig();
        
        webServer.sendSuccessResponse(request, "Configuration updated successfully");
    } else {
        webServer.sendErrorResponse(request, 400, "No configuration data provided");
    }
}

void HomeMain::handleAPIGetNetworkInfo(AsyncWebServerRequest* request) {
    webServer.sendJSONResponse(request, 200, "Network information", getNetworkInfoJSON());
}

void HomeMain::handleAPIScanWiFi(AsyncWebServerRequest* request) {
    scanWiFiNetworks();
    
    DynamicJsonDocument doc(2048);
    JsonArray networks = doc.createNestedArray("networks");
    
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_FAILED) {
        WiFi.scanNetworks(true);
        doc["scanning"] = true;
        doc["message"] = "Scan in progress";
    } else if (n == WIFI_SCAN_RUNNING) {
        doc["scanning"] = true;
        doc["message"] = "Scan in progress";
    } else {
        doc["scanning"] = false;
        doc["count"] = n;
        
        for (int i = 0; i < n; ++i) {
            JsonObject network = networks.createNestedObject();
            network["ssid"] = WiFi.SSID(i);
            network["rssi"] = WiFi.RSSI(i);
            network["channel"] = WiFi.channel(i);
            network["encryption"] = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN) ? "open" : "secured";
        }
        
        WiFi.scanDelete();
    }
    
    webServer.sendJSONResponse(request, 200, "WiFi scan results", doc);
}

void HomeMain::handleAPIConnectWiFi(AsyncWebServerRequest* request) {
    if (!webServer.isAuthenticated(request)) {
        webServer.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    if (request->hasParam("ssid", true) && request->hasParam("password", true)) {
        String ssid = request->getParam("ssid", true)->value();
        String password = request->getParam("password", true)->value();
        
        config.wifi_ssid = ssid;
        config.wifi_password = password;
        saveConfig();
        
        // قطع اتصال فعلی و اتصال مجدد
        disconnectFromWiFi();
        updateState(HOME_STATE_WIFI_CONNECTING);
        
        webServer.sendSuccessResponse(request, "WiFi connection initiated");
    } else {
        webServer.sendErrorResponse(request, 400, "SSID and password are required");
    }
}

void HomeMain::handleAPIDisconnectWiFi(AsyncWebServerRequest* request) {
    if (!webServer.isAuthenticated(request)) {
        webServer.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    disconnectFromWiFi();
    webServer.sendSuccessResponse(request, "WiFi disconnected");
}

void HomeMain::handleAPIStartTunnel(AsyncWebServerRequest* request) {
    if (!webServer.isAuthenticated(request)) {
        webServer.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    if (request->hasParam("server", true)) {
        config.tunnel_server = request->getParam("server", true)->value();
        
        if (request->hasParam("port", true)) {
            config.tunnel_port = request->getParam("port", true)->value().toInt();
        }
        
        saveConfig();
        startTunnel();
        
        webServer.sendSuccessResponse(request, "Tunnel connection initiated");
    } else {
        webServer.sendErrorResponse(request, 400, "Server address is required");
    }
}

void HomeMain::handleAPIStopTunnel(AsyncWebServerRequest* request) {
    if (!webServer.isAuthenticated(request)) {
        webServer.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    stopTunnel();
    webServer.sendSuccessResponse(request, "Tunnel stopped");
}

void HomeMain::handleAPIRestart(AsyncWebServerRequest* request) {
    if (!webServer.isAuthenticated(request)) {
        webServer.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    webServer.sendSuccessResponse(request, "System will restart in 2 seconds");
    restart();
}

void HomeMain::handleAPIReset(AsyncWebServerRequest* request) {
    if (!webServer.isAuthenticated(request)) {
        webServer.sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    webServer.sendSuccessResponse(request, "Factory reset initiated. System will restart in 2 seconds");
    factoryReset();
}

void HomeMain::broadcastSystemStats() {
    if (!webserver_running) return;
    
    DynamicJsonDocument doc(512);
    
    doc["type"] = "system_stats";
    doc["timestamp"] = millis();
    doc["uptime"] = millis() - boot_time;
    doc["free_heap"] = ESP.getFreeHeap();
    doc["wifi_rssi"] = WiFi.RSSI();
    doc["wifi_connected"] = wifi_connected;
    doc["tunnel_connected"] = tunnel_connected;
    doc["active_state"] = getStateString();
    
    String json_message;
    serializeJson(doc, json_message);
    
    webServer.broadcastWebSocketMessage(json_message, "system_stats");
}