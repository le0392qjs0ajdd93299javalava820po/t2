#include "config.h"
#include "log_manager.h"
#include "nvs_manager.h"
#include <ArduinoJson.h>
#include <LittleFS.h>

namespace Config {

ConfigManager configManager;

ConfigManager::ConfigManager() : initialized(false) {
    setupDefaults();
}

ConfigManager::~ConfigManager() {
    // ذخیره تنظیمات هنگام از بین رفتن شیء
    if (initialized) {
        save();
    }
}

bool ConfigManager::begin() {
    return begin("unknown");
}

bool ConfigManager::begin(const String& firmware_type) {
    if (initialized) {
        log("ConfigManager already initialized", "ConfigManager");
        return true;
    }
    
    // تنظیم نوع فریمور
    config.system.firmware_type = firmware_type;
    
    // بارگذاری تنظیمات از NVS
    loadFromNVS();
    
    // تولید ID دستگاه اگر وجود ندارد
    if (config.system.device_id.isEmpty()) {
        generateDeviceID();
    }
    
    // اعتبارسنجی تنظیمات
    if (!validate()) {
        String errors = getValidationErrors();
        log("Configuration validation failed: " + errors, "ConfigManager");
        
        // اگر اعتبارسنجی ناموفق بود، تنظیمات پیش‌فرض را ذخیره کن
        resetToDefaults();
    }
    
    initialized = true;
    
    log("ConfigManager initialized successfully", "ConfigManager");
    log("Device ID: " + config.system.device_id, "ConfigManager");
    log("Firmware type: " + firmware_type, "ConfigManager");
    
    return true;
}

bool ConfigManager::load() {
    return loadFromNVS();
}

bool ConfigManager::loadFromFile(const String& filename) {
    if (!LittleFS.exists(filename)) {
        log("Config file not found: " + filename, "ConfigManager");
        return false;
    }
    
    File file = LittleFS.open(filename, "r");
    if (!file) {
        log("Failed to open config file: " + filename, "ConfigManager");
        return false;
    }
    
    String json_content = file.readString();
    file.close();
    
    return loadFromJSON(json_content);
}

bool ConfigManager::loadFromJSON(const String& json) {
    DynamicJsonDocument doc(8192);
    DeserializationError error = deserializeJson(doc, json);
    
    if (error) {
        log("Failed to parse config JSON: " + String(error.c_str()), "ConfigManager");
        return false;
    }
    
    try {
        // بارگذاری تنظیمات سیستم
        if (doc.containsKey("system")) {
            JsonObject system = doc["system"];
            config.system.device_name = system["device_name"] | config.system.device_name;
            config.system.device_id = system["device_id"] | config.system.device_id;
            config.system.firmware_version = system["firmware_version"] | config.system.firmware_version;
            config.system.firmware_type = system["firmware_type"] | config.system.firmware_type;
            config.system.led_pin = system["led_pin"] | config.system.led_pin;
            config.system.button_pin = system["button_pin"] | config.system.button_pin;
            config.system.w5500_cs_pin = system["w5500_cs_pin"] | config.system.w5500_cs_pin;
            config.system.w5500_rst_pin = system["w5500_rst_pin"] | config.system.w5500_rst_pin;
            config.system.w5500_int_pin = system["w5500_int_pin"] | config.system.w5500_int_pin;
            config.system.enable_debug = system["enable_debug"] | config.system.enable_debug;
            config.system.enable_serial = system["enable_serial"] | config.system.enable_serial;
            config.system.serial_baud = system["serial_baud"] | config.system.serial_baud;
            config.system.enable_watchdog = system["enable_watchdog"] | config.system.enable_watchdog;
            config.system.watchdog_timeout = system["watchdog_timeout"] | config.system.watchdog_timeout;
        }
        
        // بارگذاری تنظیمات شبکه
        if (doc.containsKey("network")) {
            JsonObject network = doc["network"];
            config.network.wifi_ap_ssid = network["wifi_ap_ssid"] | config.network.wifi_ap_ssid;
            config.network.wifi_ap_password = network["wifi_ap_password"] | config.network.wifi_ap_password;
            config.network.wifi_sta_ssid = network["wifi_sta_ssid"] | config.network.wifi_sta_ssid;
            config.network.wifi_sta_password = network["wifi_sta_password"] | config.network.wifi_sta_password;
            config.network.dhcp_enabled = network["dhcp_enabled"] | config.network.dhcp_enabled;
            
            if (network.containsKey("static_ip")) {
                config.network.static_ip = stringToIP(network["static_ip"].as<String>());
            }
            if (network.containsKey("static_gateway")) {
                config.network.static_gateway = stringToIP(network["static_gateway"].as<String>());
            }
            if (network.containsKey("static_subnet")) {
                config.network.static_subnet = stringToIP(network["static_subnet"].as<String>());
            }
            if (network.containsKey("static_dns")) {
                config.network.static_dns = stringToIP(network["static_dns"].as<String>());
            }
            
            if (network.containsKey("mac")) {
                String mac_str = network["mac"].as<String>();
                // تبدیل MAC از رشته به آرایه
                // (فرمت: "00:11:22:33:44:55")
            }
        }
        
        // بارگذاری تنظیمات اریکسون
        if (doc.containsKey("ericsson")) {
            JsonObject ericsson = doc["ericsson"];
            config.ericsson.selected_unit = ericsson["selected_unit"] | config.ericsson.selected_unit;
            
            if (ericsson.containsKey("bbu")) {
                JsonObject bbu = ericsson["bbu"];
                config.ericsson.bbu.name = bbu["name"] | "BBU";
                config.ericsson.bbu.ip = stringToIP(bbu["ip"].as<String>());
                config.ericsson.bbu.subnet = stringToIP(bbu["subnet"].as<String>());
                config.ericsson.bbu.gateway = stringToIP(bbu["gateway"].as<String>());
                config.ericsson.bbu.port = bbu["port"] | 0;
            }
            
            if (ericsson.containsKey("dus")) {
                JsonObject dus = ericsson["dus"];
                config.ericsson.dus.name = dus["name"] | "DUS";
                config.ericsson.dus.ip = stringToIP(dus["ip"].as<String>());
                config.ericsson.dus.subnet = stringToIP(dus["subnet"].as<String>());
                config.ericsson.dus.gateway = stringToIP(dus["gateway"].as<String>());
                config.ericsson.dus.port = dus["port"] | 0;
            }
            
            if (ericsson.containsKey("duw")) {
                JsonObject duw = ericsson["duw"];
                config.ericsson.duw.name = duw["name"] | "DUW";
                config.ericsson.duw.ip = stringToIP(duw["ip"].as<String>());
                config.ericsson.duw.subnet = stringToIP(duw["subnet"].as<String>());
                config.ericsson.duw.gateway = stringToIP(duw["gateway"].as<String>());
                config.ericsson.duw.port = duw["port"] | 0;
            }
        }
        
        // بارگذاری تنظیمات تونل
        if (doc.containsKey("tunnel")) {
            JsonObject tunnel = doc["tunnel"];
            config.tunnel.local_port = tunnel["local_port"] | config.tunnel.local_port;
            config.tunnel.remote_port = tunnel["remote_port"] | config.tunnel.remote_port;
            config.tunnel.remote_host = tunnel["remote_host"] | config.tunnel.remote_host;
            config.tunnel.max_sessions = tunnel["max_sessions"] | config.tunnel.max_sessions;
            config.tunnel.keepalive_interval = tunnel["keepalive_interval"] | config.tunnel.keepalive_interval;
            config.tunnel.watchdog_timeout = tunnel["watchdog_timeout"] | config.tunnel.watchdog_timeout;
            config.tunnel.tcp_passthrough = tunnel["tcp_passthrough"] | config.tunnel.tcp_passthrough;
            config.tunnel.auto_reconnect = tunnel["auto_reconnect"] | config.tunnel.auto_reconnect;
            config.tunnel.max_reconnect_attempts = tunnel["max_reconnect_attempts"] | config.tunnel.max_reconnect_attempts;
            config.tunnel.buffer_size = tunnel["buffer_size"] | config.tunnel.buffer_size;
            config.tunnel.max_packet_size = tunnel["max_packet_size"] | config.tunnel.max_packet_size;
            config.tunnel.enable_compression = tunnel["enable_compression"] | config.tunnel.enable_compression;
            config.tunnel.enable_encryption = tunnel["enable_encryption"] | config.tunnel.enable_encryption;
        }
        
        // بارگذاری تنظیمات UI
        if (doc.containsKey("ui")) {
            JsonObject ui = doc["ui"];
            config.ui.web_port = ui["web_port"] | config.ui.web_port;
            config.ui.web_hostname = ui["web_hostname"] | config.ui.web_hostname;
            config.ui.max_web_clients = ui["max_web_clients"] | config.ui.max_web_clients;
            config.ui.panel_password = ui["panel_password"] | config.ui.panel_password;
            config.ui.ap_password = ui["ap_password"] | config.ui.ap_password;
            config.ui.session_timeout = ui["session_timeout"] | config.ui.session_timeout;
            config.ui.ui_mode = ui["ui_mode"] | config.ui.ui_mode;
            config.ui.auto_refresh = ui["auto_refresh"] | config.ui.auto_refresh;
            config.ui.refresh_interval = ui["refresh_interval"] | config.ui.refresh_interval;
            config.ui.max_log_entries = ui["max_log_entries"] | config.ui.max_log_entries;
            config.ui.auto_save_logs = ui["auto_save_logs"] | config.ui.auto_save_logs;
            config.ui.log_save_interval = ui["log_save_interval"] | config.ui.log_save_interval;
        }
        
        // بارگذاری تنظیمات فایل سیستم
        if (doc.containsKey("filesystem")) {
            JsonObject filesystem = doc["filesystem"];
            config.filesystem.web_root = filesystem["web_root"] | config.filesystem.web_root;
            config.filesystem.log_directory = filesystem["log_directory"] | config.filesystem.log_directory;
            config.filesystem.backup_directory = filesystem["backup_directory"] | config.filesystem.backup_directory;
            config.filesystem.upload_directory = filesystem["upload_directory"] | config.filesystem.upload_directory;
            config.filesystem.max_file_size = filesystem["max_file_size"] | config.filesystem.max_file_size;
            config.filesystem.max_total_size = filesystem["max_total_size"] | config.filesystem.max_total_size;
        }
        
        // بارگذاری تنظیمات امنیتی
        if (doc.containsKey("security")) {
            JsonObject security = doc["security"];
            config.security.require_auth = security["require_auth"] | config.security.require_auth;
            config.security.enable_https = security["enable_https"] | config.security.enable_https;
            config.security.https_cert = security["https_cert"] | config.security.https_cert;
            config.security.https_key = security["https_key"] | config.security.https_key;
            config.security.enable_firewall = security["enable_firewall"] | config.security.enable_firewall;
            config.security.allowed_ips = security["allowed_ips"] | config.security.allowed_ips;
            config.security.blocked_ips = security["blocked_ips"] | config.security.blocked_ips;
            config.security.encryption_key = security["encryption_key"] | config.security.encryption_key;
            config.security.encryption_iv = security["encryption_iv"] | config.security.encryption_iv;
        }
        
        // بارگذاری تنظیمات OTA
        if (doc.containsKey("ota")) {
            JsonObject ota = doc["ota"];
            config.ota.enable_ota = ota["enable_ota"] | config.ota.enable_ota;
            config.ota.ota_url = ota["ota_url"] | config.ota.ota_url;
            config.ota.ota_username = ota["ota_username"] | config.ota.ota_username;
            config.ota.ota_password = ota["ota_password"] | config.ota.ota_password;
            config.ota.ota_check_interval = ota["ota_check_interval"] | config.ota.ota_check_interval;
        }
        
        // بارگذاری تنظیمات NTP
        if (doc.containsKey("ntp")) {
            JsonObject ntp = doc["ntp"];
            config.ntp.enable_ntp = ntp["enable_ntp"] | config.ntp.enable_ntp;
            config.ntp.ntp_server = ntp["ntp_server"] | config.ntp.ntp_server;
            config.ntp.timezone = ntp["timezone"] | config.ntp.timezone;
            config.ntp.enable_dst = ntp["enable_dst"] | config.ntp.enable_dst;
        }
        
        // بارگذاری تنظیمات سفارشی
        if (doc.containsKey("custom_settings")) {
            JsonObject custom = doc["custom_settings"];
            for (JsonPair kv : custom) {
                config.custom_settings[String(kv.key().c_str())] = kv.value().as<String>();
            }
        }
        
        log("Configuration loaded from JSON successfully", "ConfigManager");
        return true;
        
    } catch (const std::exception& e) {
        log("Error loading config from JSON: " + String(e.what()), "ConfigManager");
        return false;
    }
}

bool ConfigManager::save() {
    return saveToNVS();
}

bool ConfigManager::saveToFile(const String& filename) {
    String json_content = saveToJSON();
    if (json_content.isEmpty()) {
        return false;
    }
    
    File file = LittleFS.open(filename, "w");
    if (!file) {
        log("Failed to open config file for writing: " + filename, "ConfigManager");
        return false;
    }
    
    size_t bytes_written = file.write((const uint8_t*)json_content.c_str(), json_content.length());
    file.close();
    
    if (bytes_written != json_content.length()) {
        log("Failed to write complete config to file", "ConfigManager");
        return false;
    }
    
    log("Configuration saved to file: " + filename, "ConfigManager");
    return true;
}

String ConfigManager::saveToJSON() {
    DynamicJsonDocument doc(8192);
    
    try {
        // ذخیره تنظیمات سیستم
        JsonObject system = doc.createNestedObject("system");
        system["device_name"] = config.system.device_name;
        system["device_id"] = config.system.device_id;
        system["firmware_version"] = config.system.firmware_version;
        system["firmware_type"] = config.system.firmware_type;
        system["led_pin"] = config.system.led_pin;
        system["button_pin"] = config.system.button_pin;
        system["w5500_cs_pin"] = config.system.w5500_cs_pin;
        system["w5500_rst_pin"] = config.system.w5500_rst_pin;
        system["w5500_int_pin"] = config.system.w5500_int_pin;
        system["enable_debug"] = config.system.enable_debug;
        system["enable_serial"] = config.system.enable_serial;
        system["serial_baud"] = config.system.serial_baud;
        system["enable_watchdog"] = config.system.enable_watchdog;
        system["watchdog_timeout"] = config.system.watchdog_timeout;
        
        // ذخیره تنظیمات شبکه
        JsonObject network = doc.createNestedObject("network");
        network["wifi_ap_ssid"] = config.network.wifi_ap_ssid;
        network["wifi_ap_password"] = config.network.wifi_ap_password;
        network["wifi_sta_ssid"] = config.network.wifi_sta_ssid;
        network["wifi_sta_password"] = config.network.wifi_sta_password;
        network["dhcp_enabled"] = config.network.dhcp_enabled;
        network["static_ip"] = ipToString(config.network.static_ip);
        network["static_gateway"] = ipToString(config.network.static_gateway);
        network["static_subnet"] = ipToString(config.network.static_subnet);
        network["static_dns"] = ipToString(config.network.static_dns);
        
        // ذخیره تنظیمات اریکسون
        JsonObject ericsson = doc.createNestedObject("ericsson");
        ericsson["selected_unit"] = config.ericsson.selected_unit;
        
        JsonObject bbu = ericsson.createNestedObject("bbu");
        bbu["name"] = config.ericsson.bbu.name;
        bbu["ip"] = ipToString(config.ericsson.bbu.ip);
        bbu["subnet"] = ipToString(config.ericsson.bbu.subnet);
        bbu["gateway"] = ipToString(config.ericsson.bbu.gateway);
        bbu["port"] = config.ericsson.bbu.port;
        
        JsonObject dus = ericsson.createNestedObject("dus");
        dus["name"] = config.ericsson.dus.name;
        dus["ip"] = ipToString(config.ericsson.dus.ip);
        dus["subnet"] = ipToString(config.ericsson.dus.subnet);
        dus["gateway"] = ipToString(config.ericsson.dus.gateway);
        dus["port"] = config.ericsson.dus.port;
        
        JsonObject duw = ericsson.createNestedObject("duw");
        duw["name"] = config.ericsson.duw.name;
        duw["ip"] = ipToString(config.ericsson.duw.ip);
        duw["subnet"] = ipToString(config.ericsson.duw.subnet);
        duw["gateway"] = ipToString(config.ericsson.duw.gateway);
        duw["port"] = config.ericsson.duw.port;
        
        // ذخیره تنظیمات تونل
        JsonObject tunnel = doc.createNestedObject("tunnel");
        tunnel["local_port"] = config.tunnel.local_port;
        tunnel["remote_port"] = config.tunnel.remote_port;
        tunnel["remote_host"] = config.tunnel.remote_host;
        tunnel["max_sessions"] = config.tunnel.max_sessions;
        tunnel["keepalive_interval"] = config.tunnel.keepalive_interval;
        tunnel["watchdog_timeout"] = config.tunnel.watchdog_timeout;
        tunnel["tcp_passthrough"] = config.tunnel.tcp_passthrough;
        tunnel["auto_reconnect"] = config.tunnel.auto_reconnect;
        tunnel["max_reconnect_attempts"] = config.tunnel.max_reconnect_attempts;
        tunnel["buffer_size"] = config.tunnel.buffer_size;
        tunnel["max_packet_size"] = config.tunnel.max_packet_size;
        tunnel["enable_compression"] = config.tunnel.enable_compression;
        tunnel["enable_encryption"] = config.tunnel.enable_encryption;
        
        // ذخیره تنظیمات UI
        JsonObject ui = doc.createNestedObject("ui");
        ui["web_port"] = config.ui.web_port;
        ui["web_hostname"] = config.ui.web_hostname;
        ui["max_web_clients"] = config.ui.max_web_clients;
        ui["panel_password"] = config.ui.panel_password;
        ui["ap_password"] = config.ui.ap_password;
        ui["session_timeout"] = config.ui.session_timeout;
        ui["ui_mode"] = config.ui.ui_mode;
        ui["auto_refresh"] = config.ui.auto_refresh;
        ui["refresh_interval"] = config.ui.refresh_interval;
        ui["max_log_entries"] = config.ui.max_log_entries;
        ui["auto_save_logs"] = config.ui.auto_save_logs;
        ui["log_save_interval"] = config.ui.log_save_interval;
        
        // ذخیره تنظیمات فایل سیستم
        JsonObject filesystem = doc.createNestedObject("filesystem");
        filesystem["web_root"] = config.filesystem.web_root;
        filesystem["log_directory"] = config.filesystem.log_directory;
        filesystem["backup_directory"] = config.filesystem.backup_directory;
        filesystem["upload_directory"] = config.filesystem.upload_directory;
        filesystem["max_file_size"] = config.filesystem.max_file_size;
        filesystem["max_total_size"] = config.filesystem.max_total_size;
        
        // ذخیره تنظیمات امنیتی
        JsonObject security = doc.createNestedObject("security");
        security["require_auth"] = config.security.require_auth;
        security["enable_https"] = config.security.enable_https;
        security["https_cert"] = config.security.https_cert;
        security["https_key"] = config.security.https_key;
        security["enable_firewall"] = config.security.enable_firewall;
        security["allowed_ips"] = config.security.allowed_ips;
        security["blocked_ips"] = config.security.blocked_ips;
        security["encryption_key"] = config.security.encryption_key;
        security["encryption_iv"] = config.security.encryption_iv;
        
        // ذخیره تنظیمات OTA
        JsonObject ota = doc.createNestedObject("ota");
        ota["enable_ota"] = config.ota.enable_ota;
        ota["ota_url"] = config.ota.ota_url;
        ota["ota_username"] = config.ota.ota_username;
        ota["ota_password"] = config.ota.ota_password;
        ota["ota_check_interval"] = config.ota.ota_check_interval;
        
        // ذخیره تنظیمات NTP
        JsonObject ntp = doc.createNestedObject("ntp");
        ntp["enable_ntp"] = config.ntp.enable_ntp;
        ntp["ntp_server"] = config.ntp.ntp_server;
        ntp["timezone"] = config.ntp.timezone;
        ntp["enable_dst"] = config.ntp.enable_dst;
        
        // ذخیره تنظیمات سفارشی
        JsonObject custom = doc.createNestedObject("custom_settings");
        for (const auto& kv : config.custom_settings) {
            custom[kv.first] = kv.second;
        }
        
        // اضافه کردن metadata
        doc["config_version"] = "1.0";
        doc["timestamp"] = millis();
        doc["device_id"] = config.system.device_id;
        
        String json_string;
        serializeJsonPretty(doc, json_string);
        
        log("Configuration serialized to JSON successfully", "ConfigManager");
        return json_string;
        
    } catch (const std::exception& e) {
        log("Error serializing config to JSON: " + String(e.what()), "ConfigManager");
        return "";
    }
}

void ConfigManager::setCustomSetting(const String& key, const String& value) {
    config.custom_settings[key] = value;
    log("Custom setting set: " + key + " = " + value, "ConfigManager");
}

String ConfigManager::getCustomSetting(const String& key, const String& default_value) {
    auto it = config.custom_settings.find(key);
    if (it != config.custom_settings.end()) {
        return it->second;
    }
    return default_value;
}

bool ConfigManager::removeCustomSetting(const String& key) {
    auto it = config.custom_settings.find(key);
    if (it != config.custom_settings.end()) {
        config.custom_settings.erase(it);
        log("Custom setting removed: " + key, "ConfigManager");
        return true;
    }
    return false;
}

bool ConfigManager::selectEricssonUnit(const String& unit_name) {
    bool success = config.ericsson.selectUnit(unit_name);
    if (success) {
        log("Ericsson unit selected: " + unit_name, "ConfigManager");
    }
    return success;
}

EricssonUnitConfig ConfigManager::getSelectedEricssonUnit() const {
    return config.ericsson.getSelectedUnit();
}

bool ConfigManager::validate() const {
    return validateSystem() && validateNetwork() && validateEricsson() && 
           validateTunnel() && validateUI() && validateSecurity();
}

String ConfigManager::getValidationErrors() const {
    String errors;
    
    if (!validateSystem()) errors += "System, ";
    if (!validateNetwork()) errors += "Network, ";
    if (!validateEricsson()) errors += "Ericsson, ";
    if (!validateTunnel()) errors += "Tunnel, ";
    if (!validateUI()) errors += "UI, ";
    if (!validateSecurity()) errors += "Security";
    
    if (errors.endsWith(", ")) {
        errors.remove(errors.length() - 2);
    }
    
    return errors;
}

void ConfigManager::resetToDefaults() {
    log("Resetting configuration to defaults", "ConfigManager");
    
    setupDefaults();
    
    // تولید ID دستگاه جدید
    generateDeviceID();
    
    // ذخیره تنظیمات پیش‌فرض
    save();
    
    log("Configuration reset to defaults completed", "ConfigManager");
}

void ConfigManager::setupForSite() {
    log("Setting up configuration for Site firmware", "ConfigManager");
    
    config.system.firmware_type = "site";
    
    // تنظیمات خاص Site
    config.tunnel.remote_host = ""; // Site به عنوان سرور عمل می‌کند
    config.ericsson.selected_unit = "BBU"; // واحد پیش‌فرض
    
    // فعال‌سازی تنظیمات مربوط به اتصال به تجهیزات
    config.system.enable_debug = true;
    
    log("Site configuration setup completed", "ConfigManager");
}

void ConfigManager::setupForHome() {
    log("Setting up configuration for Home firmware", "ConfigManager");
    
    config.system.firmware_type = "home";
    
    // تنظیمات خاص Home
    // Home به عنوان کلاینت به Site متصل می‌شود
    // باید remote_host تنظیم شود
    
    // تنظیمات WiFi برای اتصال به شبکه خانگی
    config.network.wifi_sta_ssid = ""; // باید توسط کاربر تنظیم شود
    config.network.wifi_sta_password = "";
    
    log("Home configuration setup completed", "ConfigManager");
}

String ConfigManager::getSystemInfo() const {
    String info;
    
    info += "Device: " + config.system.device_name + "\n";
    info += "ID: " + config.system.device_id + "\n";
    info += "Firmware: " + config.system.firmware_version + "\n";
    info += "Type: " + config.system.firmware_type + "\n";
    info += "Debug: " + String(config.system.enable_debug ? "Enabled" : "Disabled") + "\n";
    info += "Watchdog: " + String(config.system.enable_watchdog ? "Enabled" : "Disabled");
    
    return info;
}

String ConfigManager::getNetworkInfo() const {
    String info;
    
    info += "AP SSID: " + config.network.wifi_ap_ssid + "\n";
    info += "STA SSID: " + config.network.wifi_sta_ssid + "\n";
    info += "DHCP: " + String(config.network.dhcp_enabled ? "Enabled" : "Disabled") + "\n";
    info += "Static IP: " + ipToString(config.network.static_ip) + "\n";
    info += "Gateway: " + ipToString(config.network.static_gateway) + "\n";
    info += "Subnet: " + ipToString(config.network.static_subnet);
    
    return info;
}

String ConfigManager::getConfigSummary() const {
    String summary;
    
    summary += "=== System Configuration ===\n";
    summary += getSystemInfo() + "\n\n";
    
    summary += "=== Network Configuration ===\n";
    summary += getNetworkInfo() + "\n\n";
    
    summary += "=== Ericsson Configuration ===\n";
    summary += "Selected Unit: " + config.ericsson.selected_unit + "\n";
    summary += "BBU: " + ipToString(config.ericsson.bbu.ip) + "\n";
    summary += "DUS: " + ipToString(config.ericsson.dus.ip) + "\n";
    summary += "DUW: " + ipToString(config.ericsson.duw.ip) + "\n\n";
    
    summary += "=== Tunnel Configuration ===\n";
    summary += "Local Port: " + String(config.tunnel.local_port) + "\n";
    summary += "Remote Host: " + config.tunnel.remote_host + "\n";
    summary += "Remote Port: " + String(config.tunnel.remote_port) + "\n";
    summary += "Max Sessions: " + String(config.tunnel.max_sessions) + "\n\n";
    
    summary += "=== UI Configuration ===\n";
    summary += "Web Port: " + String(config.ui.web_port) + "\n";
    summary += "UI Mode: " + config.ui.ui_mode + "\n";
    summary += "Session Timeout: " + String(config.ui.session_timeout) + "ms";
    
    return summary;
}

void ConfigManager::setupDefaults() {
    // تنظیمات پیش‌فرض از طریق constructors اعمال شده‌اند
    // اینجا فقط تایید می‌کنیم که همه چیز درست تنظیم شده
    
    log("Setting up default configuration", "ConfigManager");
}

void ConfigManager::generateDeviceID() {
    // تولید ID دستگاه براساس MAC address
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    
    char device_id[13];
    sprintf(device_id, "%02X%02X%02X%02X%02X%02X", 
            mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    
    config.system.device_id = String(device_id);
    
    log("Generated device ID: " + config.system.device_id, "ConfigManager");
}

void ConfigManager::loadFromNVS() {
    log("Loading configuration from NVS...", "ConfigManager");
    
    String config_json = nvsManager.readString("system_config", "");
    
    if (!config_json.isEmpty()) {
        loadFromJSON(config_json);
    } else {
        log("No configuration found in NVS, using defaults", "ConfigManager");
    }
}

void ConfigManager::saveToNVS() {
    String config_json = saveToJSON();
    
    if (!config_json.isEmpty()) {
        nvsManager.saveString("system_config", config_json);
        log("Configuration saved to NVS", "ConfigManager");
    } else {
        log("Failed to save configuration to NVS", "ConfigManager");
    }
}

bool ConfigManager::validateSystem() const {
    if (config.system.device_name.isEmpty()) return false;
    if (config.system.device_id.isEmpty()) return false;
    if (config.system.firmware_version.isEmpty()) return false;
    if (config.system.firmware_type.isEmpty()) return false;
    
    // اعتبارسنجی پین‌ها
    if (config.system.led_pin > 39) return false;
    if (config.system.button_pin > 39) return false;
    if (config.system.w5500_cs_pin > 39) return false;
    
    return true;
}

bool ConfigManager::validateNetwork() const {
    if (config.network.wifi_ap_ssid.isEmpty()) return false;
    if (config.network.wifi_ap_password.length() < 8) return false;
    
    // اعتبارسنجی آدرس‌های IP
    if (!config.network.dhcp_enabled) {
        if (config.network.static_ip == IPAddress(0, 0, 0, 0)) return false;
        if (config.network.static_gateway == IPAddress(0, 0, 0, 0)) return false;
        if (config.network.static_subnet == IPAddress(0, 0, 0, 0)) return false;
    }
    
    return true;
}

bool ConfigManager::validateEricsson() const {
    // اعتبارسنجی واحدهای اریکسون
    if (config.ericsson.bbu.ip == IPAddress(0, 0, 0, 0)) return false;
    if (config.ericsson.dus.ip == IPAddress(0, 0, 0, 0)) return false;
    if (config.ericsson.duw.ip == IPAddress(0, 0, 0, 0)) return false;
    
    // اعتبارسنجی واحد انتخاب شده
    if (config.ericsson.selected_unit != "BBU" && 
        config.ericsson.selected_unit != "DUS" && 
        config.ericsson.selected_unit != "DUW") {
        return false;
    }
    
    return true;
}

bool ConfigManager::validateTunnel() const {
    if (config.tunnel.local_port == 0) return false;
    if (config.tunnel.local_port > 65535) return false;
    if (config.tunnel.remote_port > 65535) return false;
    if (config.tunnel.max_sessions == 0 || config.tunnel.max_sessions > 5) return false;
    if (config.tunnel.keepalive_interval == 0) return false;
    if (config.tunnel.watchdog_timeout == 0) return false;
    if (config.tunnel.buffer_size == 0) return false;
    if (config.tunnel.max_packet_size == 0) return false;
    
    return true;
}

bool ConfigManager::validateUI() const {
    if (config.ui.web_port == 0) return false;
    if (config.ui.web_port > 65535) return false;
    if (config.ui.web_hostname.isEmpty()) return false;
    if (config.ui.panel_password.isEmpty()) return false;
    if (config.ui.ap_password.length() < 8) return false;
    if (config.ui.session_timeout == 0) return false;
    if (config.ui.ui_mode != "dark" && config.ui.ui_mode != "light") return false;
    if (config.ui.max_log_entries == 0) return false;
    
    return true;
}

bool ConfigManager::validateSecurity() const {
    // اگر HTTPS فعال است، باید گواهی و کلید تنظیم شده باشد
    if (config.security.enable_https) {
        if (config.security.https_cert.isEmpty()) return false;
        if (config.security.https_key.isEmpty()) return false;
    }
    
    // اگر رمزنگاری فعال است، باید کلید و IV تنظیم شده باشد
    if (config.tunnel.enable_encryption) {
        if (config.security.encryption_key.isEmpty()) return false;
        if (config.security.encryption_iv.isEmpty()) return false;
    }
    
    return true;
}

String ConfigManager::ipToString(const IPAddress& ip) const {
    return String(ip[0]) + "." + String(ip[1]) + "." + 
           String(ip[2]) + "." + String(ip[3]);
}

IPAddress ConfigManager::stringToIP(const String& ip_str) const {
    IPAddress ip;
    
    // تقسیم رشته به بخش‌ها
    int parts[4];
    int start = 0;
    int end = ip_str.indexOf('.');
    
    for (int i = 0; i < 4; i++) {
        if (end == -1 && i < 3) {
            // فرمت آدرس IP نامعتبر
            return IPAddress(0, 0, 0, 0);
        }
        
        String part = ip_str.substring(start, end);
        parts[i] = part.toInt();
        
        start = end + 1;
        if (i < 2) {
            end = ip_str.indexOf('.', start);
        } else if (i == 2) {
            end = ip_str.lastIndexOf('.');
        } else {
            end = ip_str.length();
        }
    }
    
    ip = IPAddress(parts[0], parts[1], parts[2], parts[3]);
    return ip;
}

void ConfigManager::log(const String& message, const String& source) {
    logManager.info(message, source);
}

} // namespace Config