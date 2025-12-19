#ifndef TUNNEL_ENGINE_H
#define TUNNEL_ENGINE_H

#include <Arduino.h>
#include <vector>
#include <WiFi.h>
#include <Ethernet.h>
#include <EthernetClient.h>
#include <ArduinoJson.h>

class TunnelEngine {
public:
    // وضعیت‌های تونل
    enum TunnelStatus {
        TUNNEL_DISCONNECTED = 0,
        TUNNEL_CONNECTING,
        TUNNEL_CONNECTED,
        TUNNEL_ERROR,
        TUNNEL_RECONNECTING,
        TUNNEL_LISTENING  // فقط برای سرور
    };

    // جهت تونل
    enum TunnelDirection {
        DIRECTION_UNKNOWN = 0,
        DIRECTION_SITE_TO_HOME,  // Site به Home
        DIRECTION_HOME_TO_SITE   // Home به Site
    };

    // پیکربندی تونل
    struct TunnelConfig {
        uint16_t local_port;          // پورت محلی
        uint16_t remote_port;         // پورت ریموت
        String remote_host;           // هاست ریموت
        uint8_t max_sessions;         // حداکثر سشن‌ها (1-5)
        uint32_t keepalive_interval;  // فاصله کیپ‌الایو (ms)
        uint32_t watchdog_timeout;    // تایم‌اوت واچ‌داگ (ms)
        bool tcp_passthrough;         // فعال‌سازی TCP Passthrough
        bool auto_reconnect;          // اتصال مجدد خودکار
        uint8_t max_reconnect_attempts; // حداکثر تلاش برای اتصال مجدد
        
        TunnelConfig() : 
            local_port(2244),
            remote_port(2244),
            remote_host(""),
            max_sessions(1),
            keepalive_interval(30000),  // 30 ثانیه
            watchdog_timeout(60000),    // 60 ثانیه
            tcp_passthrough(true),
            auto_reconnect(true),
            max_reconnect_attempts(5) {}
    };

    // اطلاعات سشن
    struct TunnelSession {
        uint8_t id;
        WiFiClient client;
        EthernetClient eth_client;
        TunnelDirection direction;
        unsigned long last_activity;
        unsigned long bytes_sent;
        unsigned long bytes_received;
        bool active;
        bool is_ethernet;
        
        TunnelSession() : 
            id(0),
            direction(DIRECTION_UNKNOWN),
            last_activity(0),
            bytes_sent(0),
            bytes_received(0),
            active(false),
            is_ethernet(false) {}
    };

    // آمار تونل
    struct TunnelStats {
        unsigned long total_sessions;
        unsigned long active_sessions;
        unsigned long total_bytes_sent;
        unsigned long total_bytes_received;
        unsigned long connection_time;
        unsigned long last_connection_time;
        unsigned long reconnect_attempts;
        unsigned long total_errors;
        TunnelStatus current_status;
        
        TunnelStats() : 
            total_sessions(0),
            active_sessions(0),
            total_bytes_sent(0),
            total_bytes_received(0),
            connection_time(0),
            last_connection_time(0),
            reconnect_attempts(0),
            total_errors(0),
            current_status(TUNNEL_DISCONNECTED) {}
    };

    TunnelEngine();
    ~TunnelEngine();

    // مقداردهی اولیه
    bool begin(const TunnelConfig &config);
    bool beginServer();  // برای Site (سرور)
    bool beginClient();  // برای Home (کلاینت)
    
    // به‌روزرسانی تونل (در loop اصلی فراخوانی شود)
    void update();
    
    // مدیریت اتصال
    bool connect();
    bool disconnect();
    bool reconnect();
    
    // ارسال و دریافت داده
    int sendData(const uint8_t *data, size_t length, uint8_t session_id = 0);
    int receiveData(uint8_t *buffer, size_t max_length, uint8_t session_id = 0);
    int sendString(const String &data, uint8_t session_id = 0);
    String receiveString(uint8_t session_id = 0, size_t max_length = 1024);
    
    // مدیریت سشن‌ها
    bool createSession();
    bool closeSession(uint8_t session_id);
    bool isSessionActive(uint8_t session_id);
    uint8_t getActiveSessionCount();
    
    // تنظیمات
    void setConfig(const TunnelConfig &config);
    TunnelConfig getConfig() const { return config; }
    
    // وضعیت
    TunnelStatus getStatus() const { return status; }
    String getStatusString() const;
    bool isConnected() const { return status == TUNNEL_CONNECTED; }
    bool isListening() const { return status == TUNNEL_LISTENING; }
    
    // آمار
    TunnelStats getStats() const { return stats; }
    String getStatsJSON() const;
    TunnelSession getSessionInfo(uint8_t session_id);
    
    // Keepalive و Watchdog
    void sendKeepalive();
    void resetWatchdog();
    bool isWatchdogExpired() const;
    
    // مدیریت خطا
    void handleError(const String &error_message);
    void clearErrors();
    
    // Callback‌ها
    typedef std::function<void(TunnelStatus, TunnelStatus)> StatusChangeCallback;
    typedef std::function<void(uint8_t, const uint8_t*, size_t)> DataReceivedCallback;
    typedef std::function<void(const String&)> LogCallback;
    typedef std::function<void(uint8_t, bool)> SessionChangeCallback;
    
    void setStatusChangeCallback(StatusChangeCallback callback);
    void setDataReceivedCallback(DataReceivedCallback callback);
    void setLogCallback(LogCallback callback);
    void setSessionChangeCallback(SessionChangeCallback callback);
    
    // تست و دیباگ
    void runSelfTest();
    void enableDebug(bool enable) { debug_enabled = enable; }

private:
    // متغیرهای تونل
    TunnelConfig config;
    TunnelStatus status;
    TunnelStatus previous_status;
    TunnelStats stats;
    
    // سشن‌ها
    std::vector<TunnelSession> sessions;
    WiFiServer *tcp_server;
    EthernetServer *eth_server;
    
    // تایمرها
    unsigned long last_keepalive_time;
    unsigned long last_watchdog_reset;
    unsigned long last_activity_time;
    unsigned long connection_start_time;
    unsigned long last_reconnect_attempt;
    
    // مدیریت اتصال مجدد
    uint8_t reconnect_attempts;
    
    // Callback‌ها
    StatusChangeCallback status_change_callback;
    DataReceivedCallback data_received_callback;
    LogCallback log_callback;
    SessionChangeCallback session_change_callback;
    
    // وضعیت دیباگ
    bool debug_enabled;
    bool initialized;
    
    // توابع داخلی سرور (Site)
    void updateServer();
    void handleNewConnections();
    void processServerData();
    void checkServerClients();
    
    // توابع داخلی کلاینت (Home)
    void updateClient();
    void maintainClientConnection();
    void processClientData();
    
    // توابع مشترک
    void updateSessions();
    void cleanupInactiveSessions();
    void sendKeepaliveToSessions();
    void checkWatchdog();
    
    // مدیریت سشن
    TunnelSession* getSession(uint8_t session_id);
    uint8_t findFreeSessionId();
    void updateSessionActivity(uint8_t session_id);
    
    // لاگینگ
    void logMessage(const String &message, const String &source = "");
    
    // کار با شبکه
    bool setupServer();
    bool setupClient();
    
    // ارسال/دریافت ساده
    int sendToSession(TunnelSession &session, const uint8_t *data, size_t length);
    int receiveFromSession(TunnelSession &session, uint8_t *buffer, size_t max_length);
    
    // Keepalive
    void processKeepalive();
    
    // تبدیل‌ها
    String statusToString(TunnelStatus status) const;
};

#endif // TUNNEL_ENGINE_H