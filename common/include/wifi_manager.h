#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <vector>

class WiFiManager {
public:
    enum WiFiMode {
        WIFI_MODE_NONE = 0,
        WIFI_MODE_STA,      // Station (Client)
        WIFI_MODE_AP,       // Access Point
        WIFI_MODE_AP_STA    // Both AP and Station
    };

    enum WiFiStatus {
        WIFI_DISCONNECTED = 0,
        WIFI_CONNECTING,
        WIFI_CONNECTED,
        WIFI_ERROR
    };

    struct WiFiNetwork {
        String ssid;
        int32_t rssi;
        uint8_t encryptionType;
        uint32_t channel;
        bool isHidden;
        
        WiFiNetwork() : ssid(""), rssi(0), encryptionType(0), channel(0), isHidden(false) {}
        WiFiNetwork(String s, int32_t r, uint8_t e, uint32_t c, bool h) 
            : ssid(s), rssi(r), encryptionType(e), channel(c), isHidden(h) {}
    };

    struct WiFiConfig {
        WiFiMode mode;
        String sta_ssid;
        String sta_password;
        String ap_ssid;
        String ap_password;
        uint8_t ap_channel;
        bool ap_hidden;
        uint8_t ap_max_connections;
        uint32_t connection_timeout;
        uint32_t reconnect_interval;
        uint8_t max_reconnect_attempts;
        
        WiFiConfig() : 
            mode(WIFI_MODE_AP_STA),
            sta_ssid(""),
            sta_password(""),
            ap_ssid("LSkw eUABU MSx1"),
            ap_password("lava0000"),
            ap_channel(1),
            ap_hidden(false),
            ap_max_connections(4),
            connection_timeout(10000),
            reconnect_interval(5000),
            max_reconnect_attempts(5) {}
    };

    struct WiFiStats {
        unsigned long connection_time;
        unsigned long last_disconnect_time;
        unsigned long reconnect_attempts;
        unsigned long total_reconnects;
        int32_t current_rssi;
        String local_ip;
        String gateway_ip;
        String subnet_mask;
        String mac_address;
        
        WiFiStats() : 
            connection_time(0),
            last_disconnect_time(0),
            reconnect_attempts(0),
            total_reconnects(0),
            current_rssi(0),
            local_ip(""),
            gateway_ip(""),
            subnet_mask(""),
            mac_address("") {}
    };

    WiFiManager();
    ~WiFiManager();

    // Initialization
    bool begin(const WiFiConfig &config = WiFiConfig());
    bool begin(WiFiMode mode, const String &ap_ssid = "LSkw eUABU MSx1", 
               const String &ap_password = "lava0000");
    
    // Main update (call in loop)
    void update();
    
    // WiFi Control
    bool connect();
    bool disconnect();
    bool reconnect();
    bool isConnected();
    
    // Network Scanning
    std::vector<WiFiNetwork> scanNetworks(bool async = false, bool showHidden = false);
    void startScan();
    bool isScanComplete();
    std::vector<WiFiNetwork> getScanResults();
    
    // Configuration
    void setConfig(const WiFiConfig &config);
    WiFiConfig getConfig() const { return config; }
    
    // Status
    WiFiStatus getStatus() const { return status; }
    String getStatusString() const;
    String getModeString() const;
    
    // Statistics
    WiFiStats getStats() const { return stats; }
    String getStatsJSON() const;
    
    // Network Information
    String getLocalIP();
    String getGatewayIP();
    String getSubnetMask();
    String getMACAddress();
    int32_t getRSSI();
    
    // Callbacks
    typedef std::function<void(WiFiStatus, WiFiStatus)> StatusChangeCallback;
    typedef std::function<void(const std::vector<WiFiNetwork>&)> ScanCompleteCallback;
    typedef std::function<void(const String&)> LogCallback;
    
    void setStatusChangeCallback(StatusChangeCallback callback);
    void setScanCompleteCallback(ScanCompleteCallback callback);
    void setLogCallback(LogCallback callback);
    
    // Save/Load Configuration
    void saveConfig();
    void loadConfig();

private:
    WiFiConfig config;
    WiFiStatus status;
    WiFiStatus previous_status;
    WiFiStats stats;
    
    // Scanning
    std::vector<WiFiNetwork> scan_results;
    bool scan_in_progress;
    unsigned long scan_start_time;
    const unsigned long SCAN_TIMEOUT = 10000; // 10 seconds
    
    // Reconnection
    unsigned long last_reconnect_attempt;
    unsigned long connection_start_time;
    unsigned long last_connection_time;
    
    // Callbacks
    StatusChangeCallback status_change_callback;
    ScanCompleteCallback scan_complete_callback;
    LogCallback log_callback;
    
    // Internal state
    bool initialized;
    bool auto_reconnect;
    
    // Internal methods
    void initWiFi();
    void setMode(WiFiMode mode);
    void updateStatus(WiFiStatus new_status);
    
    // Event handlers
    void onWiFiEvent(WiFiEvent_t event);
    static void WiFiEvent(WiFiEvent_t event);
    static WiFiManager* instance;
    
    // Scanning
    void processScanResults();
    
    // Reconnection logic
    void attemptReconnect();
    
    // Logging
    void logMessage(const String &message, const String &source = "");
    
    // Utility
    String encryptionTypeToString(uint8_t encryptionType);
};

extern WiFiManager wifiManager;

#endif // WIFI_MANAGER_H