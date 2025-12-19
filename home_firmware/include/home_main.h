#ifndef HOME_MAIN_H
#define HOME_MAIN_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <Update.h>
#include <WiFi.h>
#include <WiFiClient.h>

// ماژول‌های مشترک
#include "auth_manager.h"
#include "backup_restore.h"
#include "config.h"
#include "led_controller.h"
#include "log_manager.h"
#include "nvs_manager.h"
#include "state_machine.h"
#include "tunnel_engine.h"
#include "web_server.h"
#include "wifi_manager.h"

// حالت‌های مخصوص Home Firmware
enum HomeState {
    HOME_STATE_BOOT = 0,
    HOME_STATE_WIFI_CONNECTING,
    HOME_STATE_WIFI_CONNECTED,
    HOME_STATE_TUNNEL_CONNECTING,
    HOME_STATE_TUNNEL_ACTIVE,
    HOME_STATE_TUNNEL_ERROR,
    HOME_STATE_WEBSERVER_STARTING,
    HOME_STATE_WEBSERVER_RUNNING,
    HOME_STATE_ERROR,
    HOME_STATE_MAINTENANCE
};

// کلاس اصلی Home Firmware
class HomeMain {
public:
    HomeMain();
    ~HomeMain();

    // شروع کار firmware
    void begin();
    
    // حلقه اصلی (در loop() فراخوانی شود)
    void loop();

    // دریافت وضعیت فعلی
    HomeState getCurrentState() const { return current_state; }
    String getStateString() const;
    
    // کنترل سیستم
    void restart();
    void factoryReset();
    void startTunnel();
    void stopTunnel();
    
    // اطلاعات سیستم
    String getSystemInfoJSON();
    String getNetworkInfoJSON();
    String getTunnelInfoJSON();
    
    // Callback‌ها
    typedef std::function<void(HomeState, HomeState)> StateChangeCallback;
    typedef std::function<void(const String&)> LogCallback;
    
    void setStateChangeCallback(StateChangeCallback callback);
    void setLogCallback(LogCallback callback);

private:
    // وضعیت فعلی
    HomeState current_state;
    HomeState previous_state;
    
    // زمان‌ها
    unsigned long state_entry_time;
    unsigned long last_wifi_check;
    unsigned long last_tunnel_check;
    unsigned long last_stats_update;
    unsigned long boot_time;
    
    // تنظیمات
    struct HomeConfig {
        String device_name;
        String wifi_ssid;
        String wifi_password;
        String tunnel_server;
        uint16_t tunnel_port;
        bool auto_connect_wifi;
        bool auto_start_tunnel;
        uint8_t max_wifi_retries;
        uint32_t wifi_check_interval;
        
        HomeConfig() : 
            device_name("LSkw-Home"),
            wifi_ssid(""),
            wifi_password(""),
            tunnel_server(""),
            tunnel_port(2244),
            auto_connect_wifi(true),
            auto_start_tunnel(true),
            max_wifi_retries(5),
            wifi_check_interval(30000) {}
    };
    
    HomeConfig config;
    
    // Callback‌ها
    StateChangeCallback state_change_callback;
    LogCallback log_callback;
    
    // پرچم‌ها
    bool initialized;
    bool wifi_connected;
    bool tunnel_connected;
    bool webserver_running;
    bool factory_reset_requested;
    
    // توابع داخلی
    void init();
    void loadConfig();
    void saveConfig();
    void updateState(HomeState new_state);
    
    // مدیریت حالت‌ها
    void handleBootState();
    void handleWifiConnectingState();
    void handleWifiConnectedState();
    void handleTunnelConnectingState();
    void handleTunnelActiveState();
    void handleTunnelErrorState();
    void handleWebserverStartingState();
    void handleWebserverRunningState();
    void handleErrorState();
    void handleMaintenanceState();
    
    // عملکردهای خاص
    void connectToWiFi();
    void disconnectFromWiFi();
    void scanWiFiNetworks();
    void connectToTunnel();
    void disconnectFromTunnel();
    void startWebServer();
    void stopWebServer();
    
    // به‌روزرسانی سیستم
    void updateSystem();
    void updateNetwork();
    void updateTunnel();
    void updateWebServer();
    
    // واکنش به رویدادها
    void onWiFiConnected();
    void onWiFiDisconnected();
    void onTunnelConnected();
    void onTunnelDisconnected();
    void onWebServerStarted();
    void onWebServerStopped();
    
    // لاگینگ
    void logMessage(const String& message, const String& source = "HomeMain");
    
    // آمار
    struct HomeStats {
        unsigned long wifi_connection_time;
        unsigned long tunnel_connection_time;
        unsigned long total_wifi_reconnects;
        unsigned long total_tunnel_reconnects;
        unsigned long total_data_sent;
        unsigned long total_data_received;
        
        HomeStats() : 
            wifi_connection_time(0),
            tunnel_connection_time(0),
            total_wifi_reconnects(0),
            total_tunnel_reconnects(0),
            total_data_sent(0),
            total_data_received(0) {}
    };
    
    HomeStats stats;
    
    // API Handlers (برای Web Server)
    void setupAPIHandlers();
    void handleAPIGetStatus(AsyncWebServerRequest* request);
    void handleAPIGetConfig(AsyncWebServerRequest* request);
    void handleAPISetConfig(AsyncWebServerRequest* request);
    void handleAPIGetNetworkInfo(AsyncWebServerRequest* request);
    void handleAPIScanWiFi(AsyncWebServerRequest* request);
    void handleAPIConnectWiFi(AsyncWebServerRequest* request);
    void handleAPIDisconnectWiFi(AsyncWebServerRequest* request);
    void handleAPIStartTunnel(AsyncWebServerRequest* request);
    void handleAPIStopTunnel(AsyncWebServerRequest* request);
    void handleAPIRestart(AsyncWebServerRequest* request);
    void handleAPIReset(AsyncWebServerRequest* request);
};

// Instance اصلی
extern HomeMain homeMain;

#endif // HOME_MAIN_H