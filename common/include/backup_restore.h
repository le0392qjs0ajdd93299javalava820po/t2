#ifndef BACKUP_RESTORE_H
#define BACKUP_RESTORE_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "nvs_manager.h"

class BackupRestore {
public:
    struct BackupData {
        String version;
        String timestamp;
        String device_id;
        
        // System configuration
        String selected_unit;
        String unit_ip;
        String unit_subnet;
        String unit_gateway;
        
        // Network configuration
        String wifi_ssid;
        bool dhcp_enabled;
        String static_ip;
        String static_subnet;
        String static_gateway;
        
        // Tunnel configuration
        int tunnel_sessions;
        bool keepalive_enabled;
        int keepalive_interval;
        
        // UI configuration
        String ui_mode; // "dark" or "light"
        bool auto_connect;
        
        // Security (hashes are not included for security)
    };

    BackupRestore();
    ~BackupRestore();
    
    // Initialize backup system
    bool begin();
    
    // Create backup
    String createBackup();
    bool saveBackupToFile(const String &filename);
    
    // Restore from backup
    bool restoreFromBackup(const String &backup_data);
    bool restoreFromFile(const String &filename);
    
    // Backup management
    bool deleteBackup(const String &filename);
    String listBackups();
    
    // Get backup info
    BackupData getBackupInfo(const String &backup_data);
    
    // Export/Import
    String exportToJSON();
    bool importFromJSON(const String &json_data);
    
    // Validate backup
    bool validateBackup(const String &backup_data);
    
private:
    // Generate device ID
    String generateDeviceID();
    
    // Get current timestamp
    String getCurrentTimestamp();
    
    // Load configuration from NVS
    bool loadConfigToBackup(BackupData &data);
    
    // Save configuration from backup
    bool saveConfigFromBackup(const BackupData &data);
    
    // File operations
    bool fileExists(const String &filename);
    String readFile(const String &filename);
    bool writeFile(const String &filename, const String &content);
    bool deleteFile(const String &filename);
    
    // Backup directory
    const String BACKUP_DIR = "/backups";
    const String BACKUP_EXT = ".lskwsxql";
    const String BACKUP_VERSION = "1.0";
    
    bool initialized;
};

extern BackupRestore backupRestore;

#endif // BACKUP_RESTORE_H