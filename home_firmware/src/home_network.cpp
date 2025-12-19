#include "home_network.h"
#include "home_config.h"
#include "log_manager.h"
#include "led_controller.h"
#include <WiFi.h>
#include <WiFiMulti.h>
#include <esp_wifi.h>

HomeNetwork::HomeNetwork() : 
    status(NETWORK_DISCONNECTED),
    previous_status(NETWORK_DISCONNECTED),
    wifi_multi(nullptr),
    ap_active(false),
    sta_active(false),
    last_scan_time(0),
    scan_in_progress(false),
    connection_attempts(0),
    last_connection_attempt(0),
    dhcp_timeout(30000),
    initialized(false) {
    
    // مقداردهی اولیه آمار
    stats = NetworkStats();
}

HomeNetwork::~HomeNetwork() {
    if (wifi_multi != nullptr) {
        delete wifi_multi;
    }
    
    // غیرفعال کردن WiFi
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
}

bool HomeNetwork::begin(const HomeConfig::WiFiConfig& config) {
    if (initialized) {
        logManager.warning("HomeNetwork already initialized", "HomeNetwork");
        return true;
    }
    
    this->config = config;
    
    logManager.info("Initializing Home Network...", "HomeNetwork");
    logManager.info("Hostname: " + config.hostname, "HomeNetwork");
    logManager.info("SSID: " + config.ssid, "HomeNetwork");
    logManager.info("DHCP: " + String(config.dhcp_enabled ? "Enabled" : "Disabled"), "HomeNetwork");
    
    // تنظیم hostname
    WiFi.setHostname(config.hostname.c_str());
    
    // تنظیم mode اولیه
    WiFi.mode(WIFI_STA);
    
    // تنظیمات WiFi
    WiFi.setAutoReconnect(true);
    WiFi.persistent(true);
    
    // اگر DHCP غیرفعال است، تنظیمات استاتیک را اعمال کن
    if (!config.dhcp_enabled) {
        if (!config.static_ip || !config.static_gateway || !config.static_subnet) {
            logManager.error("Static IP configuration incomplete", "HomeNetwork");
            return false;
        }
        
        if (!WiFi.config(config.static_ip, config.static_gateway, 
                        config.static_subnet, config.dns1, config.dns2)) {
            logManager.error("Failed to set static IP configuration", "HomeNetwork");
            return false;
        }
        
        logManager.info("Static IP configured: " + config.static_ip.toString(), "HomeNetwork");
    }
    
    // ایجاد WiFiMulti برای مدیریت چند شبکه
    wifi_multi = new WiFiMulti();
    if (wifi_multi == nullptr) {
        logManager.error("Failed to create WiFiMulti", "HomeNetwork");
        return false;
    }
    
    // افزودن شبکه‌های شناخته شده
    if (!config.ssid.isEmpty()) {
        wifi_multi->addAP(config.ssid.c_str(), config.password.c_str());
        logManager.info("Added WiFi network: " + config.ssid, "HomeNetwork");
    }
    
    // اضافه کردن شبکه‌های ذخیره شده از NVS
    loadSavedNetworks();
    
    initialized = true;
    status = NETWORK_DISCONNECTED;
    stats.start_time = millis();
    
    logManager.info("Home Network initialized successfully", "HomeNetwork");
    return true;
}

void HomeNetwork::update() {
    if (!initialized) return;
    
    unsigned long current_time = millis();
    
    // به‌روزرسانی وضعیت
    updateStatus();
    
    // مدیریت اسکن
    if (scan_in_progress) {
        updateScan();
    }
    
    // مدیریت اتصال
    switch (status) {
        case NETWORK_DISCONNECTED:
            handleDisconnected();
            break;
            
        case NETWORK_CONNECTING:
            handleConnecting();
            break;
            
        case NETWORK_CONNECTED:
            handleConnected();
            break;
            
        case NETWORK_ERROR:
            handleError();
            break;
            
        default:
            break;
    }
    
    // به‌روزرسانی آمار
    updateStats(current_time);
    
    // پاکسازی دوره‌ای
    if (current_time - last_cleanup_time > CLEANUP_INTERVAL) {
        cleanup();
        last_cleanup_time = current_time;
    }
}

void HomeNetwork::connect() {
    if (!initialized || wifi_multi == nullptr) {
        logManager.error("Network not initialized", "HomeNetwork");
        return;
    }
    
    if (status == NETWORK_CONNECTED) {
        logManager.debug("Already connected to network", "HomeNetwork");
        return;
    }
    
    logManager.info("Connecting to WiFi network...", "HomeNetwork");
    
    connection_attempts++;
    last_connection_attempt = millis();
    
    // تغییر LED به حالت اتصال
    ledController.setPatternConnecting();
    
    // تلاش برای اتصال
    int result = wifi_multi->run(config.connect_timeout * 1000);
    
    if (result == WL_CONNECTED) {
        // اتصال موفق
        handleConnectionSuccess();
    } else {
        // اتصال ناموفق
        handleConnectionFailure(result);
    }
}

void HomeNetwork::disconnect() {
    logManager.info("Disconnecting from WiFi...", "HomeNetwork");
    
    WiFi.disconnect(true);
    
    connection_attempts = 0;
    setStatus(NETWORK_DISCONNECTED);
    sta_active = false;
    
    logManager.info("WiFi disconnected", "HomeNetwork");
    ledController.setFirmwareReadyMode();
}

void HomeNetwork::reconnect() {
    logManager.info("Reconnecting WiFi...", "HomeNetwork");
    disconnect();
    delay(2000);
    connect();
}

void HomeNetwork::startAP() {
    if (ap_active) {
        logManager.debug("AP is already active", "HomeNetwork");
        return;
    }
    
    logManager.info("Starting Access Point...", "HomeNetwork");
    
    // توقف STA اگر فعال است
    if (sta_active) {
        WiFi.disconnect();
    }
    
    // تنظیم AP
    WiFi.mode(WIFI_AP);
    
    if (!WiFi.softAP(config.ap_ssid.c_str(), config.ap_password.c_str(), 
                     config.ap_channel, config.ap_hidden, config.ap_max_connections)) {
        logManager.error("Failed to start Access Point", "HomeNetwork");
        return;
    }
    
    ap_active = true;
    
    logManager.info("Access Point started: " + config.ap_ssid, "HomeNetwork");
    logManager.info("AP IP: " + WiFi.softAPIP().toString(), "HomeNetwork");
    
    ledController.setLoggedInMode();
}

void HomeNetwork::stopAP() {
    if (!ap_active) {
        return;
    }
    
    logManager.info("Stopping Access Point...", "HomeNetwork");
    
    WiFi.softAPdisconnect(true);
    ap_active = false;
    
    // بازگشت به mode قبلی
    if (sta_active) {
        WiFi.mode(WIFI_STA);
    } else {
        WiFi.mode(WIFI_OFF);
    }
    
    logManager.info("Access Point stopped", "HomeNetwork");
}

void HomeNetwork::startScan() {
    if (scan_in_progress) {
        logManager.debug("Scan already in progress", "HomeNetwork");
        return;
    }
    
    logManager.info("Starting WiFi scan...", "HomeNetwork");
    
    // توقف اتصال موقت
    bool was_connected = (status == NETWORK_CONNECTED);
    if (was_connected) {
        WiFi.disconnect();
    }
    
    // شروع اسکن
    int scan_result = WiFi.scanNetworks(true, true, false, 300);
    
    if (scan_result == WIFI_SCAN_RUNNING) {
        scan_in_progress = true;
        scan_start_time = millis();
        ledController.setPatternConnecting();
        
        logManager.debug("WiFi scan started", "HomeNetwork");
    } else {
        logManager.error("Failed to start scan: " + String(scan_result), "HomeNetwork");
        
        // بازیابی اتصال اگر قبلاً متصل بودیم
        if (was_connected) {
            reconnect();
        }
    }
}

void HomeNetwork::updateStatus() {
    NetworkStatus new_status = status;
    
    wl_status_t wifi_status = WiFi.status();
    
    switch (wifi_status) {
        case WL_NO_SHIELD:
            new_status = NETWORK_ERROR;
            break;
            
        case WL_IDLE_STATUS:
            new_status = NETWORK_IDLE;
            break;
            
        case WL_NO_SSID_AVAIL:
            new_status = NETWORK_NO_SSID;
            break;
            
        case WL_SCAN_COMPLETED:
            new_status = NETWORK_SCANNING;
            break;
            
        case WL_CONNECTED:
            new_status = NETWORK_CONNECTED;
            break;
            
        case WL_CONNECT_FAILED:
            new_status = NETWORK_ERROR;
            break;
            
        case WL_CONNECTION_LOST:
            new_status = NETWORK_DISCONNECTED;
            break;
            
        case WL_DISCONNECTED:
            new_status = NETWORK_DISCONNECTED;
            break;
            
        default:
            new_status = NETWORK_UNKNOWN;
            break;
    }
    
    // به‌روزرسانی وضعیت AP
    if (ap_active && WiFi.softAPgetStationNum() > 0) {
        new_status = NETWORK_AP_ACTIVE;
    }
    
    if (new_status != status) {
        setStatus(new_status);
    }
}

void HomeNetwork::setStatus(NetworkStatus new_status) {
    if (status == new_status) return;
    
    previous_status = status;
    status = new_status;
    
    logManager.info("Network status changed: " + getStatusString(previous_status) + 
                   " -> " + getStatusString(status), "HomeNetwork");
    
    // ثبت تغییر وضعیت
    stats.status_changes++;
    
    // به‌روزرسانی زمان‌ها
    unsigned long now = millis();
    if (previous_status < NETWORK_STATUS_COUNT) {
        stats.status_durations[previous_status] += (now - last_status_change_time);
    }
    last_status_change_time = now;
    
    // رویداد تغییر وضعیت
    onStatusChanged(previous_status, status);
}

void HomeNetwork::handleDisconnected() {
    unsigned long now = millis();
    
    // اگر زمان اتصال مجدد رسیده
    if (now - last_connection_attempt > config.reconnect_delay) {
        if (connection_attempts < config.max_retries) {
            connect();
        } else {
            logManager.warning("Max connection attempts reached", "HomeNetwork");
            setStatus(NETWORK_ERROR);
        }
    }
}

void HomeNetwork::handleConnecting() {
    // بررسی تایم‌اوت اتصال
    unsigned long now = millis();
    if (now - last_connection_attempt > (config.connect_timeout * 1000)) {
        logManager.warning("Connection timeout", "HomeNetwork");
        setStatus(NETWORK_DISCONNECTED);
    }
}

void HomeNetwork::handleConnected() {
    // بررسی کیفیت اتصال
    checkConnectionQuality();
    
    // بررسی DHCP (اگر فعال است)
    if (config.dhcp_enabled) {
        checkDHCP();
    }
    
    // ذخیره شبکه موفق
    if (!current_ssid.isEmpty() && current_ssid != last_saved_ssid) {
        saveNetwork(current_ssid, current_password);
        last_saved_ssid = current_ssid;
    }
}

void HomeNetwork::handleError() {
    // در حالت خطا، بعد از مدتی تلاش مجدد کنیم
    unsigned long now = millis();
    if (now - last_connection_attempt > ERROR_RETRY_DELAY) {
        logManager.info("Retrying after error...", "HomeNetwork");
        connection_attempts = 0;
        setStatus(NETWORK_DISCONNECTED);
    }
}

void HomeNetwork::handleConnectionSuccess() {
    connection_attempts = 0;
    sta_active = true;
    
    // ذخیره اطلاعات اتصال
    current_ssid = WiFi.SSID();
    current_bssid = WiFi.BSSIDstr();
    current_rssi = WiFi.RSSI();
    
    logManager.info("WiFi connected successfully!", "HomeNetwork");
    logManager.info("SSID: " + current_ssid, "HomeNetwork");
    logManager.info("BSSID: " + current_bssid, "HomeNetwork");
    logManager.info("IP: " + WiFi.localIP().toString(), "HomeNetwork");
    logManager.info("RSSI: " + String(current_rssi) + " dBm", "HomeNetwork");
    logManager.info("Channel: " + String(WiFi.channel()), "HomeNetwork");
    
    setStatus(NETWORK_CONNECTED);
    ledController.setLoggedInMode();
    
    // رویداد اتصال موفق
    onConnected();
}

void HomeNetwork::handleConnectionFailure(int reason) {
    logManager.warning("WiFi connection failed (Reason: " + String(reason) + 
                      ", Attempt: " + String(connection_attempts) + ")", "HomeNetwork");
    
    if (connection_attempts >= config.max_retries) {
        logManager.error("Max connection attempts reached", "HomeNetwork");
        setStatus(NETWORK_ERROR);
        ledController.setErrorMode();
        
        // رویداد خطای اتصال
        onConnectionFailed(reason);
    } else {
        setStatus(NETWORK_DISCONNECTED);
    }
}

void HomeNetwork::checkConnectionQuality() {
    int rssi = WiFi.RSSI();
    
    // به‌روزرسانی آمار RSSI
    if (rssi < stats.min_rssi) stats.min_rssi = rssi;
    if (rssi > stats.max_rssi) stats.max_rssi = rssi;
    stats.avg_rssi = (stats.avg_rssi * stats.rssi_samples + rssi) / (stats.rssi_samples + 1);
    stats.rssi_samples++;
    
    // بررسی کیفیت سیگنال
    if (rssi < config.rssi_threshold) {
        logManager.warning("Low WiFi signal: " + String(rssi) + 
                          " dBm (Threshold: " + String(config.rssi_threshold) + ")", "HomeNetwork");
        stats.low_signal_count++;
        
        // اگر سیگنال خیلی ضعیف است، اتصال مجدد را در نظر بگیر
        if (rssi < -85 && connection_attempts < config.max_retries) {
            logManager.warning("Very low signal, considering reconnect...", "HomeNetwork");
        }
    }
}

void HomeNetwork::checkDHCP() {
    // بررسی تخصیص IP توسط DHCP
    if (WiFi.localIP() == IPAddress(0, 0, 0, 0)) {
        unsigned long dhcp_wait = millis() - last_connection_attempt;
        
        if (dhcp_wait > dhcp_timeout) {
            logManager.error("DHCP timeout, no IP assigned", "HomeNetwork");
            reconnect();
        }
    }
}

void HomeNetwork::updateScan() {
    int scan_status = WiFi.scanComplete();
    
    if (scan_status == WIFI_SCAN_RUNNING) {
        // اسکن هنوز در جریان است
        return;
    }
    
    scan_in_progress = false;
    scan_duration = millis() - scan_start_time;
    
    if (scan_status == WIFI_SCAN_FAILED) {
        logManager.error("WiFi scan failed", "HomeNetwork");
    } else {
        // پردازش نتایج اسکن
        processScanResults(scan_status);
    }
    
    // پاکسازی نتایج اسکن
    WiFi.scanDelete();
    
    // بازیابی اتصال قبلی
    if (previous_status == NETWORK_CONNECTED) {
        reconnect();
    }
    
    ledController.setFirmwareReadyMode();
}

void HomeNetwork::processScanResults(int network_count) {
    logManager.info("WiFi scan completed: " + String(network_count) + 
                   " networks found (" + String(scan_duration) + "ms)", "HomeNetwork");
    
    // پاکسازی نتایج قبلی
    scan_results.clear();
    
    for (int i = 0; i < network_count; i++) {
        NetworkInfo network;
        network.ssid = WiFi.SSID(i);
        network.bssid = WiFi.BSSIDstr(i);
        network.rssi = WiFi.RSSI(i);
        network.channel = WiFi.channel(i);
        network.encryption = getEncryptionString(WiFi.encryptionType(i));
        network.hidden = WiFi.isHidden(i);
        
        scan_results.push_back(network);
        
        // لاگ شبکه‌های با سیگنال خوب
        if (network.rssi > -60) {
            logManager.debug("Found: " + network.ssid + " (" + 
                           String(network.rssi) + "dBm, Ch:" + 
                           String(network.channel) + ")", "HomeNetwork");
        }
    }
    
    stats.scans_completed++;
    stats.last_scan_count = network_count;
    
    // رویداد تکمیل اسکن
    onScanComplete(scan_results);
}

void HomeNetwork::updateStats(unsigned long current_time) {
    if (status == NETWORK_CONNECTED) {
        stats.connected_time += (current_time - last_update_time);
    } else if (status == NETWORK_DISCONNECTED) {
        stats.disconnected_time += (current_time - last_update_time);
    } else if (status == NETWORK_AP_ACTIVE) {
        stats.ap_active_time += (current_time - last_update_time);
    }
    
    stats.bytes_received = WiFi.totalBytesReceived();
    stats.bytes_sent = WiFi.totalBytesSent();
    
    last_update_time = current_time;
}

void HomeNetwork::cleanup() {
    // پاکسازی نتایج اسکن قدیمی
    if (!scan_in_progress && scan_results.size() > MAX_SCAN_RESULTS) {
        scan_results.clear();
        logManager.debug("Cleared old scan results", "HomeNetwork");
    }
}

void HomeNetwork::loadSavedNetworks() {
    // بارگذاری شبکه‌های ذخیره شده از NVS
    String networks_json = nvsManager.readString("saved_networks", "");
    
    if (!networks_json.isEmpty()) {
        DynamicJsonDocument doc(2048);
        DeserializationError error = deserializeJson(doc, networks_json);
        
        if (!error) {
            JsonArray networks = doc.as<JsonArray>();
            for (JsonObject network : networks) {
                String ssid = network["ssid"].as<String>();
                String password = network["password"].as<String>();
                
                if (!ssid.isEmpty()) {
                    wifi_multi->addAP(ssid.c_str(), password.c_str());
                    logManager.info("Loaded saved network: " + ssid, "HomeNetwork");
                }
            }
        }
    }
}

void HomeNetwork::saveNetwork(const String& ssid, const String& password) {
    // ذخیره شبکه در NVS
    DynamicJsonDocument doc(2048);
    JsonArray networks = doc.to<JsonArray>();
    
    // بارگذاری شبکه‌های موجود
    String existing_json = nvsManager.readString("saved_networks", "");
    if (!existing_json.isEmpty()) {
        DeserializationError error = deserializeJson(doc, existing_json);
        if (error) {
            networks = doc.to<JsonArray>();
        }
    }
    
    // بررسی وجود شبکه
    bool exists = false;
    for (JsonObject network : networks) {
        if (network["ssid"].as<String>() == ssid) {
            network["password"] = password;
            network["last_used"] = millis();
            exists = true;
            break;
        }
    }
    
    // اگر شبکه وجود ندارد، اضافه کن
    if (!exists) {
        JsonObject network = networks.createNestedObject();
        network["ssid"] = ssid;
        network["password"] = password;
        network["last_used"] = millis();
    }
    
    // ذخیره در NVS
    String json_str;
    serializeJson(doc, json_str);
    nvsManager.saveString("saved_networks", json_str);
    
    logManager.debug("Saved network to NVS: " + ssid, "HomeNetwork");
}

void HomeNetwork::onStatusChanged(NetworkStatus old_status, NetworkStatus new_status) {
    // می‌توانید این تابع را برای handle رویدادها override کنید
    logManager.debug("Network status callback: " + 
                    getStatusString(old_status) + " -> " + 
                    getStatusString(new_status), "HomeNetwork");
}

void HomeNetwork::onConnected() {
    // callback اتصال موفق
}

void HomeNetwork::onConnectionFailed(int reason) {
    // callback خطای اتصال
}

void HomeNetwork::onScanComplete(const std::vector<NetworkInfo>& results) {
    // callback تکمیل اسکن
}

String HomeNetwork::getStatusString(NetworkStatus status) {
    switch (status) {
        case NETWORK_DISCONNECTED: return "DISCONNECTED";
        case NETWORK_CONNECTING: return "CONNECTING";
        case NETWORK_CONNECTED: return "CONNECTED";
        case NETWORK_SCANNING: return "SCANNING";
        case NETWORK_ERROR: return "ERROR";
        case NETWORK_IDLE: return "IDLE";
        case NETWORK_NO_SSID: return "NO_SSID";
        case NETWORK_AP_ACTIVE: return "AP_ACTIVE";
        case NETWORK_UNKNOWN: return "UNKNOWN";
        default: return "INVALID";
    }
}

String HomeNetwork::getEncryptionString(wifi_auth_mode_t encryption) {
    switch (encryption) {
        case WIFI_AUTH_OPEN: return "OPEN";
        case WIFI_AUTH_WEP: return "WEP";
        case WIFI_AUTH_WPA_PSK: return "WPA";
        case WIFI_AUTH_WPA2_PSK: return "WPA2";
        case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2";
        case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-Enterprise";
        case WIFI_AUTH_WPA3_PSK: return "WPA3";
        case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
        default: return "UNKNOWN";
    }
}

HomeNetwork::NetworkStats HomeNetwork::getStats() const {
    return stats;
}

String HomeNetwork::getStatsJSON() const {
    DynamicJsonDocument doc(2048);
    
    doc["status"] = getStatusString(status);
    doc["status_code"] = (int)status;
    doc["connected"] = isConnected();
    
    doc["current_ssid"] = current_ssid;
    doc["current_bssid"] = current_bssid;
    doc["current_rssi"] = current_rssi;
    doc["current_ip"] = WiFi.localIP().toString();
    doc["current_gateway"] = WiFi.gatewayIP().toString();
    doc["current_subnet"] = WiFi.subnetMask().toString();
    doc["current_dns"] = WiFi.dnsIP().toString();
    doc["current_mac"] = WiFi.macAddress();
    
    doc["stats"]["uptime_ms"] = millis() - stats.start_time;
    doc["stats"]["connected_time_ms"] = stats.connected_time;
    doc["stats"]["disconnected_time_ms"] = stats.disconnected_time;
    doc["stats"]["ap_active_time_ms"] = stats.ap_active_time;
    doc["stats"]["status_changes"] = stats.status_changes;
    doc["stats"]["connection_attempts"] = connection_attempts;
    doc["stats"]["scans_completed"] = stats.scans_completed;
    doc["stats"]["last_scan_count"] = stats.last_scan_count;
    doc["stats"]["low_signal_count"] = stats.low_signal_count;
    doc["stats"]["bytes_received"] = stats.bytes_received;
    doc["stats"]["bytes_sent"] = stats.bytes_sent;
    
    doc["stats"]["rssi"]["current"] = WiFi.RSSI();
    doc["stats"]["rssi"]["average"] = stats.avg_rssi;
    doc["stats"]["rssi"]["minimum"] = stats.min_rssi;
    doc["stats"]["rssi"]["maximum"] = stats.max_rssi;
    doc["stats"]["rssi"]["samples"] = stats.rssi_samples;
    
    doc["config"]["ssid"] = config.ssid;
    doc["config"]["hostname"] = config.hostname;
    doc["config"]["dhcp_enabled"] = config.dhcp_enabled;
    doc["config"]["static_ip"] = config.static_ip.toString();
    doc["config"]["rssi_threshold"] = config.rssi_threshold;
    doc["config"]["max_retries"] = config.max_retries;
    doc["config"]["connect_timeout"] = config.connect_timeout;
    
    String json_str;
    serializeJson(doc, json_str);
    return json_str;
}

std::vector<HomeNetwork::NetworkInfo> HomeNetwork::getScanResults() const {
    return scan_results;
}

bool HomeNetwork::isConnected() const {
    return (status == NETWORK_CONNECTED);
}

String HomeNetwork::getIPAddress() const {
    if (!isConnected()) return "";
    return WiFi.localIP().toString();
}

String HomeNetwork::getSSID() const {
    if (!isConnected()) return "";
    return WiFi.SSID();
}

int HomeNetwork::getRSSI() const {
    if (!isConnected()) return -100;
    return WiFi.RSSI();
}

bool HomeNetwork::isAPActive() const {
    return ap_active;
}

String HomeNetwork::getAPIP() const {
    if (!ap_active) return "";
    return WiFi.softAPIP().toString();
}