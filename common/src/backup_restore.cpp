#include "backup_restore.h"
#include "log_manager.h"
#include <LittleFS.h>

BackupRestore backupRestore;

BackupRestore::BackupRestore() : initialized(false) {}

BackupRestore::~BackupRestore() {
    if (LittleFS.begin()) {
        LittleFS.end();
    }
}

bool BackupRestore::begin() {
    // Initialize LittleFS for backup storage
    if (!LittleFS.begin(true)) {
        Serial.println("[BACKUP] Failed to mount LittleFS");
        return false;
    }
    
    // Create backup directory if it doesn't exist
    if (!LittleFS.exists(BACKUP_DIR)) {
        if (!LittleFS.mkdir(BACKUP_DIR)) {
            Serial.println("[BACKUP] Failed to create backup directory");
            return false;
        }
    }
    
    initialized = true;
    Serial.println("[BACKUP] Backup system initialized");
    return true;
}

String BackupRestore::createBackup() {
    if (!initialized) {
        logManager.error("Backup system not initialized", "BackupRestore");
        return "";
    }
    
    BackupData data;
    
    // Set metadata
    data.version = BACKUP_VERSION;
    data.timestamp = getCurrentTimestamp();
    data.device_id = generateDeviceID();
    
    // Load configuration from NVS
    if (!loadConfigToBackup(data)) {
        logManager.error("Failed to load config for backup", "BackupRestore");
        return "";
    }
    
    // Create JSON document
    DynamicJsonDocument doc(4096);
    
    // Metadata
    doc["metadata"]["version"] = data.version;
    doc["metadata"]["timestamp"] = data.timestamp;
    doc["metadata"]["device_id"] = data.device_id;
    doc["metadata"]["firmware_type"] = "LSkw_eUABU_MSx1";
    
    // System configuration
    doc["system"]["selected_unit"] = data.selected_unit;
    doc["system"]["unit_ip"] = data.unit_ip;
    doc["system"]["unit_subnet"] = data.unit_subnet;
    doc["system"]["unit_gateway"] = data.unit_gateway;
    
    // Network configuration
    doc["network"]["wifi_ssid"] = data.wifi_ssid;
    doc["network"]["dhcp_enabled"] = data.dhcp_enabled;
    doc["network"]["static_ip"] = data.static_ip;
    doc["network"]["static_subnet"] = data.static_subnet;
    doc["network"]["static_gateway"] = data.static_gateway;
    
    // Tunnel configuration
    doc["tunnel"]["sessions"] = data.tunnel_sessions;
    doc["tunnel"]["keepalive_enabled"] = data.keepalive_enabled;
    doc["tunnel"]["keepalive_interval"] = data.keepalive_interval;
    
    // UI configuration
    doc["ui"]["mode"] = data.ui_mode;
    doc["ui"]["auto_connect"] = data.auto_connect;
    
    // Convert to JSON string
    String json_string;
    serializeJsonPretty(doc, json_string);
    
    logManager.info("Backup created successfully", "BackupRestore");
    return json_string;
}

bool BackupRestore::saveBackupToFile(const String &filename) {
    String backup_data = createBackup();
    if (backup_data.isEmpty()) {
        return false;
    }
    
    String full_filename = BACKUP_DIR + "/" + filename + BACKUP_EXT;
    
    File file = LittleFS.open(full_filename, "w");
    if (!file) {
        logManager.error("Failed to open backup file: " + full_filename, "BackupRestore");
        return false;
    }
    
    size_t bytes_written = file.write((const uint8_t*)backup_data.c_str(), backup_data.length());
    file.close();
    
    if (bytes_written != backup_data.length()) {
        logManager.error("Failed to write backup file", "BackupRestore");
        return false;
    }
    
    logManager.info("Backup saved to file: " + full_filename, "BackupRestore");
    return true;
}

bool BackupRestore::restoreFromBackup(const String &backup_data) {
    if (!initialized) {
        logManager.error("Backup system not initialized", "BackupRestore");
        return false;
    }
    
    if (!validateBackup(backup_data)) {
        logManager.error("Invalid backup data", "BackupRestore");
        return false;
    }
    
    // Parse JSON
    DynamicJsonDocument doc(4096);
    DeserializationError error = deserializeJson(doc, backup_data);
    
    if (error) {
        logManager.error("Failed to parse backup JSON: " + String(error.c_str()), "BackupRestore");
        return false;
    }
    
    BackupData data;
    
    // Extract data from JSON
    data.version = doc["metadata"]["version"].as<String>();
    data.timestamp = doc["metadata"]["timestamp"].as<String>();
    data.device_id = doc["metadata"]["device_id"].as<String>();
    
    data.selected_unit = doc["system"]["selected_unit"].as<String>();
    data.unit_ip = doc["system"]["unit_ip"].as<String>();
    data.unit_subnet = doc["system"]["unit_subnet"].as<String>();
    data.unit_gateway = doc["system"]["unit_gateway"].as<String>();
    
    data.wifi_ssid = doc["network"]["wifi_ssid"].as<String>();
    data.dhcp_enabled = doc["network"]["dhcp_enabled"].as<bool>();
    data.static_ip = doc["network"]["static_ip"].as<String>();
    data.static_subnet = doc["network"]["static_subnet"].as<String>();
    data.static_gateway = doc["network"]["static_gateway"].as<String>();
    
    data.tunnel_sessions = doc["tunnel"]["sessions"].as<int>();
    data.keepalive_enabled = doc["tunnel"]["keepalive_enabled"].as<bool>();
    data.keepalive_interval = doc["tunnel"]["keepalive_interval"].as<int>();
    
    data.ui_mode = doc["ui"]["mode"].as<String>();
    data.auto_connect = doc["ui"]["auto_connect"].as<bool>();
    
    // Save configuration to NVS
    if (!saveConfigFromBackup(data)) {
        logManager.error("Failed to save config from backup", "BackupRestore");
        return false;
    }
    
    logManager.info("Backup restored successfully", "BackupRestore");
    logManager.info("Device ID: " + data.device_id, "BackupRestore");
    logManager.info("Backup timestamp: " + data.timestamp, "BackupRestore");
    
    return true;
}

bool BackupRestore::restoreFromFile(const String &filename) {
    String full_filename = BACKUP_DIR + "/" + filename + BACKUP_EXT;
    
    if (!fileExists(full_filename)) {
        logManager.error("Backup file not found: " + full_filename, "BackupRestore");
        return false;
    }
    
    String backup_data = readFile(full_filename);
    if (backup_data.isEmpty()) {
        return false;
    }
    
    return restoreFromBackup(backup_data);
}

bool BackupRestore::deleteBackup(const String &filename) {
    String full_filename = BACKUP_DIR + "/" + filename + BACKUP_EXT;
    
    if (!fileExists(full_filename)) {
        logManager.error("Backup file not found: " + full_filename, "BackupRestore");
        return false;
    }
    
    if (!deleteFile(full_filename)) {
        logManager.error("Failed to delete backup file: " + full_filename, "BackupRestore");
        return false;
    }
    
    logManager.info("Backup deleted: " + full_filename, "BackupRestore");
    return true;
}

String BackupRestore::listBackups() {
    if (!initialized) {
        return "Backup system not initialized";
    }
    
    String result = "Available backups:\n";
    File dir = LittleFS.open(BACKUP_DIR);
    
    if (!dir) {
        return "Failed to open backup directory";
    }
    
    File file = dir.openNextFile();
    int count = 0;
    
    while (file) {
        if (!file.isDirectory()) {
            String filename = file.name();
            if (filename.endsWith(BACKUP_EXT)) {
                result += String(++count) + ". " + filename + " (" + String(file.size()) + " bytes)\n";
            }
        }
        file = dir.openNextFile();
    }
    
    dir.close();
    
    if (count == 0) {
        result = "No backups found";
    }
    
    return result;
}

BackupRestore::BackupData BackupRestore::getBackupInfo(const String &backup_data) {
    BackupData data;
    
    if (!validateBackup(backup_data)) {
        return data;
    }
    
    DynamicJsonDocument doc(4096);
    DeserializationError error = deserializeJson(doc, backup_data);
    
    if (!error) {
        data.version = doc["metadata"]["version"].as<String>();
        data.timestamp = doc["metadata"]["timestamp"].as<String>();
        data.device_id = doc["metadata"]["device_id"].as<String>();
    }
    
    return data;
}

String BackupRestore::exportToJSON() {
    return createBackup();
}

bool BackupRestore::importFromJSON(const String &json_data) {
    return restoreFromBackup(json_data);
}

bool BackupRestore::validateBackup(const String &backup_data) {
    if (backup_data.isEmpty()) {
        return false;
    }
    
    DynamicJsonDocument doc(4096);
    DeserializationError error = deserializeJson(doc, backup_data);
    
    if (error) {
        logManager.error("JSON validation failed: " + String(error.c_str()), "BackupRestore");
        return false;
    }
    
    // Check required fields
    if (!doc.containsKey("metadata") || 
        !doc.containsKey("system") || 
        !doc.containsKey("network") ||
        !doc.containsKey("tunnel") ||
        !doc.containsKey("ui")) {
        logManager.error("Missing required sections in backup", "BackupRestore");
        return false;
    }
    
    // Check version
    String version = doc["metadata"]["version"].as<String>();
    if (version != BACKUP_VERSION) {
        logManager.error("Unsupported backup version: " + version, "BackupRestore");
        return false;
    }
    
    return true;
}

String BackupRestore::generateDeviceID() {
    // Generate unique device ID based on MAC address
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    
    char device_id[13];
    sprintf(device_id, "%02X%02X%02X%02X%02X%02X", 
            mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    
    return String(device_id);
}

String BackupRestore::getCurrentTimestamp() {
    // Get current time (simplified - in real implementation use NTP)
    time_t now;
    time(&now);
    
    char timestamp[20];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%dT%H:%M:%SZ", gmtime(&now));
    
    return String(timestamp);
}

bool BackupRestore::loadConfigToBackup(BackupData &data) {
    // Load system configuration
    data.selected_unit = nvsManager.readString("selected_unit", "BBU");
    data.unit_ip = nvsManager.readString("unit_ip", "169.254.2.3");
    data.unit_subnet = nvsManager.readString("unit_subnet", "255.255.0.0");
    data.unit_gateway = nvsManager.readString("unit_gateway", "169.254.2.2");
    
    // Load network configuration
    data.wifi_ssid = nvsManager.readString("wifi_ssid", "");
    data.dhcp_enabled = nvsManager.readBool("dhcp_enabled", true);
    data.static_ip = nvsManager.readString("static_ip", "");
    data.static_subnet = nvsManager.readString("static_subnet", "");
    data.static_gateway = nvsManager.readString("static_gateway", "");
    
    // Load tunnel configuration
    data.tunnel_sessions = nvsManager.readInt("tunnel_sessions", 1);
    data.keepalive_enabled = nvsManager.readBool("keepalive_enabled", true);
    data.keepalive_interval = nvsManager.readInt("keepalive_interval", 30000);
    
    // Load UI configuration
    data.ui_mode = nvsManager.readString("ui_mode", "dark");
    data.auto_connect = nvsManager.readBool("auto_connect", false);
    
    return true;
}

bool BackupRestore::saveConfigFromBackup(const BackupData &data) {
    // Save system configuration
    nvsManager.saveString("selected_unit", data.selected_unit);
    nvsManager.saveString("unit_ip", data.unit_ip);
    nvsManager.saveString("unit_subnet", data.unit_subnet);
    nvsManager.saveString("unit_gateway", data.unit_gateway);
    
    // Save network configuration
    nvsManager.saveString("wifi_ssid", data.wifi_ssid);
    nvsManager.saveBool("dhcp_enabled", data.dhcp_enabled);
    nvsManager.saveString("static_ip", data.static_ip);
    nvsManager.saveString("static_subnet", data.static_subnet);
    nvsManager.saveString("static_gateway", data.static_gateway);
    
    // Save tunnel configuration
    nvsManager.saveInt("tunnel_sessions", data.tunnel_sessions);
    nvsManager.saveBool("keepalive_enabled", data.keepalive_enabled);
    nvsManager.saveInt("keepalive_interval", data.keepalive_interval);
    
    // Save UI configuration
    nvsManager.saveString("ui_mode", data.ui_mode);
    nvsManager.saveBool("auto_connect", data.auto_connect);
    
    return true;
}

bool BackupRestore::fileExists(const String &filename) {
    return LittleFS.exists(filename);
}

String BackupRestore::readFile(const String &filename) {
    File file = LittleFS.open(filename, "r");
    if (!file) {
        logManager.error("Failed to open file: " + filename, "BackupRestore");
        return "";
    }
    
    String content = file.readString();
    file.close();
    
    return content;
}

bool BackupRestore::writeFile(const String &filename, const String &content) {
    File file = LittleFS.open(filename, "w");
    if (!file) {
        logManager.error("Failed to open file for writing: " + filename, "BackupRestore");
        return false;
    }
    
    size_t bytes_written = file.write((const uint8_t*)content.c_str(), content.length());
    file.close();
    
    return (bytes_written == content.length());
}

bool BackupRestore::deleteFile(const String &filename) {
    return LittleFS.remove(filename);
}