#include "wifi_manager.h"
#include "log_manager.h"
#include "nvs_manager.h"
#include <WiFi.h>

WiFiManager* WiFiManager::instance = nullptr;
WiFiManager wifiManager;

WiFiManager::WiFiManager() : 
    status(WIFI_DISCONNECTED),
    previous_status(WIFI_DISCONNECTED),
    scan_in_progress(false),
    scan_start_time(0),
    last_reconnect_attempt(0),
    connection_start_time(0),
    last_connection_time(0),
    initialized(false),
    auto_reconnect(true) {
    
    // تنظیمات پیش‌فرض
    config.mode = WIFI_MODE_AP_STA;
    config.ap_ssid = "LSkw eUABU MSx1";
    config.ap_password = "lava0000";
    config.ap_channel = 1;
    config.ap_hidden = false;
    config.ap_max_connections = 4;
    config.connection_timeout = 10000;
    config.reconnect_interval = 5000;
    config.max_reconnect_attempts = 5;
    
    instance = this;
}

WiFiManager::~WiFiManager() {
    if (initialized) {
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    }
    instance = nullptr;
}

bool WiFiManager::begin(const WiFiConfig &config) {
    if (initialized) {
        logMessage("WiFiManager already initialized", "WiFiManager");
        return true;
    }
    
    this->config = config;
    
    // بارگذاری تنظیمات از NVS
    loadConfig();
    
    logMessage("WiFiManager initializing...", "WiFiManager");
    logMessage("Mode: " + getModeString(), "WiFiManager");
    logMessage("AP SSID: " + config.ap_ssid, "WiFiManager");
    logMessage("STA SSID: " + config.sta_ssid, "WiFiManager");
    
    // تنظیم event handler
    WiFi.onEvent(WiFiManager::WiFiEvent);
    
    // راه‌اندازی WiFi
    initWiFi();
    
    initialized = true;
    
    logMessage("WiFiManager initialized successfully", "WiFiManager");
    return true;
}

bool WiFiManager::begin(WiFiMode mode, const String &ap_ssid, const String &ap_password) {
    WiFiConfig config;
    config.mode = mode;
    config.ap_ssid = ap_ssid;
    config.ap_password = ap_password;
    
    return begin(config);
}

void WiFiManager::update() {
    if (!initialized) return;
    
    unsigned long current_time = millis();
    
    // بررسی وضعیت اتصال
    if (status == WIFI_CONNECTED) {
        // بررسی RSSI
        stats.current_rssi = WiFi.RSSI();
        
        // به‌روزرسانی زمان اتصال
        stats.connection_time = current_time - connection_start_time;
    }
    
    // بررسی اسکن شبکه
    if (scan_in_progress) {
        if (current_time - scan_start_time > SCAN_TIMEOUT) {
            scan_in_progress = false;
            logMessage("Network scan timeout", "WiFiManager");
        } else if (WiFi.scanComplete() >= 0) {
            processScanResults();
        }
    }
    
    // تلاش برای اتصال مجدد
    if (auto_reconnect && status == WIFI_DISCONNECTED && !config.sta_ssid.isEmpty()) {
        if (current_time - last_reconnect_attempt >= config.reconnect_interval) {
            attemptReconnect();
        }
    }
}

bool WiFiManager::connect() {
    if (!initialized) {
        logMessage("Cannot connect: WiFiManager not initialized", "WiFiManager");
        return false;
    }
    
    if (config.sta_ssid.isEmpty()) {
        logMessage("Cannot connect: STA SSID not set", "WiFiManager");
        return false;
    }
    
    logMessage("Connecting to WiFi: " + config.sta_ssid, "WiFiManager");
    
    updateStatus(WIFI_CONNECTING);
    
    // اتصال به شبکه
    WiFi.begin(config.sta_ssid.c_str(), config.sta_password.c_str());
    
    connection_start_time = millis();
    last_reconnect_attempt = millis();
    
    return true;
}

bool WiFiManager::disconnect() {
    if (!initialized) return false;
    
    logMessage("Disconnecting from WiFi", "WiFiManager");
    
    WiFi.disconnect();
    updateStatus(WIFI_DISCONNECTED);
    
    stats.last_disconnect_time = millis();
    
    return true;
}

bool WiFiManager::reconnect() {
    logMessage("Attempting to reconnect...", "WiFiManager");
    
    disconnect();
    delay(1000);
    return connect();
}

bool WiFiManager::isConnected() {
    return status == WIFI_CONNECTED && WiFi.status() == WL_CONNECTED;
}

std::vector<WiFiManager::WiFiNetwork> WiFiManager::scanNetworks(bool async, bool showHidden) {
    if (!initialized) {
        logMessage("Cannot scan: WiFiManager not initialized", "WiFiManager");
        return std::vector<WiFiNetwork>();
    }
    
    if (scan_in_progress) {
        logMessage("Scan already in progress", "WiFiManager");
        return getScanResults();
    }
    
    logMessage("Starting network scan...", "WiFiManager");
    
    scan_in_progress = true;
    scan_start_time = millis();
    scan_results.clear();
    
    // شروع اسکن
    int numNetworks = WiFi.scanNetworks(async, showHidden);
    
    if (!async && numNetworks >= 0) {
        processScanResults();
    }
    
    return getScanResults();
}

void WiFiManager::startScan() {
    scanNetworks(true, false);
}

bool WiFiManager::isScanComplete() {
    return !scan_in_progress;
}

std::vector<WiFiManager::WiFiNetwork> WiFiManager::getScanResults() {
    return scan_results;
}

void WiFiManager::setConfig(const WiFiConfig &config) {
    this->config = config;
    saveConfig();
    
    logMessage("WiFi configuration updated", "WiFiManager");
    
    // اعمال تنظیمات جدید
    if (initialized) {
        initWiFi();
    }
}

String WiFiManager::getStatusString() const {
    switch (status) {
        case WIFI_DISCONNECTED: return "DISCONNECTED";
        case WIFI_CONNECTING: return "CONNECTING";
        case WIFI_CONNECTED: return "CONNECTED";
        case WIFI_ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}

String WiFiManager::getModeString() const {
    switch (config.mode) {
        case WIFI_MODE_NONE: return "NONE";
        case WIFI_MODE_STA: return "STA";
        case WIFI_MODE_AP: return "AP";
        case WIFI_MODE_AP_STA: return "AP+STA";
        default: return "UNKNOWN";
    }
}

String WiFiManager::getStatsJSON() const {
    DynamicJsonDocument doc(1024);
    
    doc["status"] = getStatusString();
    doc["mode"] = getModeString();
    doc["connection_time_ms"] = stats.connection_time;
    doc["last_disconnect_time"] = stats.last_disconnect_time;
    doc["reconnect_attempts"] = stats.reconnect_attempts;
    doc["total_reconnects"] = stats.total_reconnects;
    doc["rssi"] = stats.current_rssi;
    doc["local_ip"] = stats.local_ip;
    doc["gateway_ip"] = stats.gateway_ip;
    doc["subnet_mask"] = stats.subnet_mask;
    doc["mac_address"] = stats.mac_address;
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

String WiFiManager::getLocalIP() {
    if (!initialized) return "";
    return WiFi.localIP().toString();
}

String WiFiManager::getGatewayIP() {
    if (!initialized) return "";
    return WiFi.gatewayIP().toString();
}

String WiFiManager::getSubnetMask() {
    if (!initialized) return "";
    return WiFi.subnetMask().toString();
}

String WiFiManager::getMACAddress() {
    if (!initialized) return "";
    return WiFi.macAddress();
}

int32_t WiFiManager::getRSSI() {
    if (!initialized || !isConnected()) return 0;
    return WiFi.RSSI();
}

void WiFiManager::setStatusChangeCallback(StatusChangeCallback callback) {
    status_change_callback = callback;
}

void WiFiManager::setScanCompleteCallback(ScanCompleteCallback callback) {
    scan_complete_callback = callback;
}

void WiFiManager::setLogCallback(LogCallback callback) {
    log_callback = callback;
}

void WiFiManager::saveConfig() {
    nvsManager.saveInt("wifi_mode", (int)config.mode);
    nvsManager.saveString("wifi_sta_ssid", config.sta_ssid);
    nvsManager.saveString("wifi_sta_password", config.sta_password);
    nvsManager.saveString("wifi_ap_ssid", config.ap_ssid);
    nvsManager.saveString("wifi_ap_password", config.ap_password);
    nvsManager.saveInt("wifi_ap_channel", config.ap_channel);
    nvsManager.saveBool("wifi_ap_hidden", config.ap_hidden);
    nvsManager.saveInt("wifi_ap_max_conn", config.ap_max_connections);
    nvsManager.saveInt("wifi_conn_timeout", config.connection_timeout);
    nvsManager.saveInt("wifi_reconnect_interval", config.reconnect_interval);
    nvsManager.saveInt("wifi_max_reconnect", config.max_reconnect_attempts);
    
    logMessage("WiFi configuration saved to NVS", "WiFiManager");
}

void WiFiManager::loadConfig() {
    config.mode = (WiFiMode)nvsManager.readInt("wifi_mode", (int)config.mode);
    config.sta_ssid = nvsManager.readString("wifi_sta_ssid", config.sta_ssid);
    config.sta_password = nvsManager.readString("wifi_sta_password", config.sta_password);
    config.ap_ssid = nvsManager.readString("wifi_ap_ssid", config.ap_ssid);
    config.ap_password = nvsManager.readString("wifi_ap_password", config.ap_password);
    config.ap_channel = nvsManager.readInt("wifi_ap_channel", config.ap_channel);
    config.ap_hidden = nvsManager.readBool("wifi_ap_hidden", config.ap_hidden);
    config.ap_max_connections = nvsManager.readInt("wifi_ap_max_conn", config.ap_max_connections);
    config.connection_timeout = nvsManager.readInt("wifi_conn_timeout", config.connection_timeout);
    config.reconnect_interval = nvsManager.readInt("wifi_reconnect_interval", config.reconnect_interval);
    config.max_reconnect_attempts = nvsManager.readInt("wifi_max_reconnect", config.max_reconnect_attempts);
    
    logMessage("WiFi configuration loaded from NVS", "WiFiManager");
}

void WiFiManager::initWiFi() {
    // تنظیم حالت WiFi
    setMode(config.mode);
    
    // تنظیمات AP
    if (config.mode == WIFI_MODE_AP || config.mode == WIFI_MODE_AP_STA) {
        WiFi.softAP(config.ap_ssid.c_str(), config.ap_password.c_str(), 
                    config.ap_channel, config.ap_hidden, config.ap_max_connections);
        
        logMessage("AP started: " + config.ap_ssid + " (IP: " + 
                   WiFi.softAPIP().toString() + ")", "WiFiManager");
    }
    
    // اگر حالت STA فعال است و SSID تنظیم شده، اتصال برقرار کن
    if ((config.mode == WIFI_MODE_STA || config.mode == WIFI_MODE_AP_STA) && 
        !config.sta_ssid.isEmpty()) {
        connect();
    }
}

void WiFiManager::setMode(WiFiMode mode) {
    switch (mode) {
        case WIFI_MODE_NONE:
            WiFi.mode(WIFI_OFF);
            break;
        case WIFI_MODE_STA:
            WiFi.mode(WIFI_STA);
            break;
        case WIFI_MODE_AP:
            WiFi.mode(WIFI_AP);
            break;
        case WIFI_MODE_AP_STA:
            WiFi.mode(WIFI_AP_STA);
            break;
    }
    
    logMessage("WiFi mode set to: " + getModeString(), "WiFiManager");
}

void WiFiManager::updateStatus(WiFiStatus new_status) {
    if (status == new_status) return;
    
    previous_status = status;
    status = new_status;
    
    logMessage("WiFi status changed: " + getStatusString(), "WiFiManager");
    
    // فراخوانی callback
    if (status_change_callback) {
        status_change_callback(previous_status, status);
    }
    
    // به‌روزرسانی آمار
    if (status == WIFI_CONNECTED) {
        connection_start_time = millis();
        last_connection_time = millis();
        stats.total_reconnects++;
        
        // به‌روزرسانی اطلاعات شبکه
        stats.local_ip = getLocalIP();
        stats.gateway_ip = getGatewayIP();
        stats.subnet_mask = getSubnetMask();
        stats.mac_address = getMACAddress();
    } else if (status == WIFI_DISCONNECTED) {
        stats.last_disconnect_time = millis();
    }
}

void WiFiManager::onWiFiEvent(WiFiEvent_t event) {
    if (instance == nullptr) return;
    
    switch (event) {
        case ARDUINO_EVENT_WIFI_STA_CONNECTED:
            instance->logMessage("STA connected to AP", "WiFiManager");
            instance->updateStatus(WIFI_CONNECTED);
            break;
            
        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            instance->logMessage("STA got IP: " + WiFi.localIP().toString(), "WiFiManager");
            instance->stats.local_ip = WiFi.localIP().toString();
            instance->stats.gateway_ip = WiFi.gatewayIP().toString();
            instance->stats.subnet_mask = WiFi.subnetMask().toString();
            break;
            
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            instance->logMessage("STA disconnected from AP", "WiFiManager");
            instance->updateStatus(WIFI_DISCONNECTED);
            instance->stats.reconnect_attempts = 0;
            break;
            
        case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
            instance->logMessage("Client connected to AP", "WiFiManager");
            break;
            
        case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
            instance->logMessage("Client disconnected from AP", "WiFiManager");
            break;
            
        default:
            break;
    }
}

void WiFiManager::WiFiEvent(WiFiEvent_t event) {
    if (instance != nullptr) {
        instance->onWiFiEvent(event);
    }
}

void WiFiManager::processScanResults() {
    int numNetworks = WiFi.scanComplete();
    
    if (numNetworks < 0) {
        logMessage("Scan failed or not complete", "WiFiManager");
        return;
    }
    
    logMessage("Scan completed: " + String(numNetworks) + " networks found", "WiFiManager");
    
    scan_results.clear();
    
    for (int i = 0; i < numNetworks; i++) {
        WiFiNetwork network;
        network.ssid = WiFi.SSID(i);
        network.rssi = WiFi.RSSI(i);
        network.encryptionType = WiFi.encryptionType(i);
        network.channel = WiFi.channel(i);
        network.isHidden = false; // WiFi library doesn't provide this info directly
        
        scan_results.push_back(network);
    }
    
    WiFi.scanDelete();
    scan_in_progress = false;
    
    // فراخوانی callback
    if (scan_complete_callback) {
        scan_complete_callback(scan_results);
    }
}

void WiFiManager::attemptReconnect() {
    if (stats.reconnect_attempts >= config.max_reconnect_attempts) {
        logMessage("Max reconnect attempts reached", "WiFiManager");
        auto_reconnect = false;
        return;
    }
    
    stats.reconnect_attempts++;
    last_reconnect_attempt = millis();
    
    logMessage("Reconnect attempt " + String(stats.reconnect_attempts) + 
               " of " + String(config.max_reconnect_attempts), "WiFiManager");
    
    connect();
}

void WiFiManager::logMessage(const String &message, const String &source) {
    String full_message = "[" + source + "] " + message;
    
    // استفاده از LogManager
    logManager.info(message, source);
    
    // فراخوانی Log Callback
    if (log_callback) {
        log_callback(full_message);
    }
}

String WiFiManager::encryptionTypeToString(uint8_t encryptionType) {
    switch (encryptionType) {
        case WIFI_AUTH_OPEN: return "OPEN";
        case WIFI_AUTH_WEP: return "WEP";
        case WIFI_AUTH_WPA_PSK: return "WPA_PSK";
        case WIFI_AUTH_WPA2_PSK: return "WPA2_PSK";
        case WIFI_AUTH_WPA_WPA2_PSK: return "WPA_WPA2_PSK";
        case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2_ENTERPRISE";
        case WIFI_AUTH_WPA3_PSK: return "WPA3_PSK";
        case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2_WPA3_PSK";
        default: return "UNKNOWN";
    }
}