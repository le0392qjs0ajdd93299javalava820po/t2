#ifndef SITE_MAIN_H
#define SITE_MAIN_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "site_config.h"
#include "w5500_driver.h"
#include "../common/include/state_machine.h"
#include "../common/include/tunnel_engine.h"
#include "../common/include/web_server.h"
#include "../common/include/auth_manager.h"
#include "../common/include/log_manager.h"
#include "../common/include/nvs_manager.h"
#include "../common/include/led_controller.h"
#include "../common/include/backup_restore.h"

// کلاس State Machine مخصوص Site
class SiteStateMachine : public StateMachine {
public:
    SiteStateMachine();
    
    // setupTransitions باید پیاده‌سازی شود
    void setupTransitions() override;
    
    // توابع مخصوص Site
    void onStateEnter(SystemState new_state) override;
    void onStateExit(SystemState old_state) override;
    void onStateUpdate(SystemState state) override;
    
    // مدیریت واحدهای Ericsson
    enum EricssonUnit {
        UNIT_BBU = 0,
        UNIT_DUS,
        UNIT_DUW,
        UNIT_COUNT
    };
    
    struct UnitConfig {
        String name;
        String ip_address;
        String subnet_mask;
        String gateway;
        uint16_t lmt_port;
        bool enabled;
        
        UnitConfig() : 
            name(""),
            ip_address(""),
            subnet_mask(""),
            gateway(""),
            lmt_port(0),
            enabled(false) {}
    };
    
    void selectUnit(EricssonUnit unit);
    EricssonUnit getSelectedUnit() const { return selected_unit; }
    UnitConfig getUnitConfig(EricssonUnit unit);
    String getUnitString(EricssonUnit unit);
    
    // کنترل تونل
    void startTunnelConnection();
    void stopTunnelConnection();
    void checkTunnelHealth();
    
    // مدیریت شبکه Ethernet
    void setupEthernet();
    bool isEthernetConnected();
    String getEthernetStatus();
    
    // سیستم Boot
    void handleBootSequence();
    void handleBootButton();
    
private:
    EricssonUnit selected_unit;
    UnitConfig unit_configs[UNIT_COUNT];
    
    // حالت‌های اضافی برای Site
    bool tunnel_auto_start;
    bool unit_switching;
    unsigned long last_health_check;
    
    // تنظیمات واحدهای Ericsson
    void loadUnitConfigs();
    void saveUnitConfigs();
    void applyUnitNetworkConfig(EricssonUnit unit);
    
    // توابع کمکی
    void logStateChange(SystemState from, SystemState to);
    void updateLEDBasedOnState();
    
    // کنترل اتصال
    void handleConnectionLoss();
    void handleReconnection();
    
    // مانیتورینگ
    void monitorSystemHealth();
    void checkNetworkConnectivity();
};

// کلاس اصلی Site Firmware
class SiteFirmware {
public:
    SiteFirmware();
    ~SiteFirmware();
    
    // متدهای اصلی
    void begin();
    void update();
    void stop();
    
    // مدیریت سیستم
    void reboot();
    void factoryReset();
    void enterMaintenanceMode();
    
    // اطلاعات سیستم
    String getSystemInfo();
    String getNetworkInfo();
    String getTunnelInfo();
    String getUnitInfo();
    
    // کنترل از طریق API
    void handleAPICommand(const String &command, const JsonDocument &data, AsyncWebServerRequest *request);
    
    // وضعیت سیستم
    bool isRunning() const { return running; }
    bool isTunnelActive() const;
    bool isAuthenticated() const;
    
    // تنظیمات
    void loadConfiguration();
    void saveConfiguration();
    void applyConfiguration();
    
    // Callback‌ها
    typedef std::function<void(const String &event, const String &data)> EventCallback;
    void setEventCallback(EventCallback callback);
    
private:
    // اشیاء ماژول‌ها
    SiteStateMachine state_machine;
    TunnelEngine tunnel_engine;
    WebServer web_server;
    W5500Driver w5500_driver;
    
    // تنظیمات
    SiteConfig config;
    
    // پرچم‌ها
    bool initialized;
    bool running;
    bool maintenance_mode;
    
    // زمان‌ها
    unsigned long startup_time;
    unsigned long last_update_time;
    unsigned long last_health_check_time;
    
    // Callback
    EventCallback event_callback;
    
    // توابع داخلی
    void initializeModules();
    void initializeNetworking();
    void initializeWebServer();
    void initializeTunnel();
    
    void setupWebServerRoutes();
    void setupWebServerCallbacks();
    void setupTunnelCallbacks();
    void setupStateMachineCallbacks();
    
    // هندلرهای API
    void handleAPIStatus(AsyncWebServerRequest *request);
    void handleAPIUnitSelect(AsyncWebServerRequest *request);
    void handleAPITunnelControl(AsyncWebServerRequest *request);
    void handleAPISystemControl(AsyncWebServerRequest *request);
    void handleAPIConfigGet(AsyncWebServerRequest *request);
    void handleAPIConfigSet(AsyncWebServerRequest *request);
    void handleAPILogs(AsyncWebServerRequest *request);
    void handleAPIMetrics(AsyncWebServerRequest *request);
    
    // مدیریت رویدادها
    void onStateChange(SystemState from, SystemState to);
    void onTunnelStatusChange(TunnelEngine::TunnelStatus from, TunnelEngine::TunnelStatus to);
    void onWebServerEvent(WebServer::ServerEvent event, const String &data);
    
    // مانیتورینگ سیستم
    void monitorSystem();
    void checkSystemHealth();
    void updateSystemMetrics();
    void handleErrors();
    
    // ابزارهای کمکی
    void logEvent(const String &event, const String &details = "");
    void sendEvent(const String &event, const String &data = "");
    
    // امنیت
    void validateAPIAccess(AsyncWebServerRequest *request);
    void checkSecurity();
    
    // Backup/Restore
    void handleBackupRequest(AsyncWebServerRequest *request);
    void handleRestoreRequest(AsyncWebServerRequest *request);
    
    // OTA Update
    void handleOTAUpdate(AsyncWebServerRequest *request);
    
    // مدیریت حافظه
    void checkMemoryUsage();
    void cleanupResources();
};

// Instance جهانی
extern SiteFirmware siteFirmware;

#endif // SITE_MAIN_H