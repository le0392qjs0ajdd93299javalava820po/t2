#ifndef WEB_SERVER_H
#define WEB_SERVER_H

#include <Arduino.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <LittleFS.h>
#include <Update.h>

class WebServer {
public:
    // وضعیت سرور
    enum ServerStatus {
        SERVER_STOPPED = 0,
        SERVER_STARTING,
        SERVER_RUNNING,
        SERVER_ERROR,
        SERVER_MAINTENANCE
    };

    // رویدادهای سرور
    enum ServerEvent {
        EVENT_CLIENT_CONNECTED = 0,
        EVENT_CLIENT_DISCONNECTED,
        EVENT_API_CALL,
        EVENT_FILE_SERVED,
        EVENT_UPLOAD_STARTED,
        EVENT_UPLOAD_COMPLETED,
        EVENT_OTA_STARTED,
        EVENT_OTA_COMPLETED,
        EVENT_AUTH_SUCCESS,
        EVENT_AUTH_FAILED
    };

    // پیکربندی سرور
    struct ServerConfig {
        uint16_t port;
        String hostname;
        String ap_ssid;
        String ap_password;
        bool enable_ap;
        bool enable_sta;
        uint8_t max_clients;
        uint32_t session_timeout;
        bool enable_cors;
        String cors_origin;
        bool enable_compression;
        bool enable_cache;
        uint32_t cache_timeout;
        
        ServerConfig() : 
            port(80),
            hostname("lskw-euabu"),
            ap_ssid("LSkw eUABU MSx1"),
            ap_password("lava0000"),
            enable_ap(true),
            enable_sta(true),
            max_clients(5),
            session_timeout(86400000), // 24 ساعت
            enable_cors(true),
            cors_origin("*"),
            enable_compression(true),
            enable_cache(true),
            cache_timeout(3600000) {} // 1 ساعت
    };

    // اطلاعات کلاینت
    struct ClientInfo {
        String ip_address;
        String user_agent;
        String session_id;
        unsigned long connect_time;
        unsigned long last_activity;
        bool authenticated;
        bool is_admin;
        
        ClientInfo() : 
            connect_time(0),
            last_activity(0),
            authenticated(false),
            is_admin(false) {}
    };

    // آمار سرور
    struct ServerStats {
        unsigned long total_requests;
        unsigned long total_api_calls;
        unsigned long total_file_serves;
        unsigned long total_errors;
        unsigned long total_clients;
        unsigned long active_clients;
        unsigned long uptime_ms;
        unsigned long total_bytes_sent;
        unsigned long total_bytes_received;
        
        // API statistics
        unsigned long api_auth_calls;
        unsigned long api_config_calls;
        unsigned long api_tunnel_calls;
        unsigned long api_system_calls;
        unsigned long api_log_calls;
        
        ServerStats() : 
            total_requests(0),
            total_api_calls(0),
            total_file_serves(0),
            total_errors(0),
            total_clients(0),
            active_clients(0),
            uptime_ms(0),
            total_bytes_sent(0),
            total_bytes_received(0),
            api_auth_calls(0),
            api_config_calls(0),
            api_tunnel_calls(0),
            api_system_calls(0),
            api_log_calls(0) {}
    };

    // Callback types
    typedef std::function<void(AsyncWebServerRequest*)> RequestHandler;
    typedef std::function<void(ServerEvent, const String&)> EventCallback;
    typedef std::function<bool(AsyncWebServerRequest*)> AuthMiddleware;
    typedef std::function<String(const String&)> TemplateProcessor;

    WebServer();
    ~WebServer();

    // مقداردهی اولیه
    bool begin(const ServerConfig &config = ServerConfig());
    bool begin(uint16_t port, const String &hostname = "lskw-euabu");
    
    // مدیریت سرور
    void start();
    void stop();
    void restart();
    
    // به‌روزرسانی (در loop اصلی فراخوانی شود)
    void update();
    
    // مدیریت مسیرها (Routes)
    void on(const String &uri, WebRequestMethod method, RequestHandler handler);
    void on(const String &uri, WebRequestMethod method, RequestHandler handler, TemplateProcessor processor);
    
    // API endpoints
    void setupAPIRoutes();
    void setupStaticRoutes();
    void setupWebSocketRoutes();
    
    // مدیریت جلسات (Sessions)
    String createSession(const String &username, bool admin = false);
    bool validateSession(const String &session_id);
    void invalidateSession(const String &session_id);
    void cleanupSessions();
    
    // فایل سیستم
    bool serveStaticFile(AsyncWebServerRequest *request, const String &path);
    bool fileExists(const String &path);
    String getMimeType(const String &filename);
    
    // پاسخ‌های API
    void sendJSONResponse(AsyncWebServerRequest *request, int code, const String &message, 
                         const JsonDocument &data = DynamicJsonDocument(0));
    void sendErrorResponse(AsyncWebServerRequest *request, int code, const String &message);
    void sendSuccessResponse(AsyncWebServerRequest *request, const String &message = "OK", 
                            const JsonDocument &data = DynamicJsonDocument(0));
    
    // آپلود فایل
    void handleFileUpload(AsyncWebServerRequest *request, const String &filename, 
                         size_t index, uint8_t *data, size_t len, bool final);
    
    // OTA Update
    void handleOTAUpdate(AsyncWebServerRequest *request, const String &filename, 
                        size_t index, uint8_t *data, size_t len, bool final);
    
    // WebSocket
    void handleWebSocketMessage(void *arg, uint8_t *data, size_t len);
    void broadcastWebSocketMessage(const String &message, const String &type = "update");
    
    // Callback‌ها
    void setEventCallback(EventCallback callback);
    void setAuthMiddleware(AuthMiddleware middleware);
    void setTemplateProcessor(TemplateProcessor processor);
    
    // وضعیت
    ServerStatus getStatus() const { return status; }
    String getStatusString() const;
    bool isRunning() const { return status == SERVER_RUNNING; }
    
    // آمار
    ServerStats getStats() const { return stats; }
    String getStatsJSON() const;
    std::vector<ClientInfo> getConnectedClients();
    
    // تنظیمات
    void setConfig(const ServerConfig &config);
    ServerConfig getConfig() const { return config; }
    
    // اعتبارسنجی
    bool authenticateRequest(AsyncWebServerRequest *request);
    bool isAuthenticated(AsyncWebServerRequest *request);
    
    // ابزارهای کمکی
    String getClientIP(AsyncWebServerRequest *request);
    String getUserAgent(AsyncWebServerRequest *request);
    String getRequestPath(AsyncWebServerRequest *request);
    
    // مدیریت کش
    void clearCache();
    void addToCache(const String &key, const String &content);
    String getFromCache(const String &key);

private:
    // اشیاء سرور
    AsyncWebServer *server;
    AsyncWebSocket *web_socket;
    
    // تنظیمات
    ServerConfig config;
    ServerStatus status;
    ServerStatus previous_status;
    ServerStats stats;
    
    // جلسات
    struct Session {
        String id;
        String username;
        unsigned long created;
        unsigned long last_activity;
        String ip_address;
        bool admin;
        
        Session(const String &sid, const String &user, const String &ip, bool adm = false) : 
            id(sid), username(user), created(millis()), last_activity(millis()), 
            ip_address(ip), admin(adm) {}
    };
    
    std::vector<Session> sessions;
    unsigned long session_cleanup_last;
    const unsigned long SESSION_CLEANUP_INTERVAL = 600000; // هر 10 دقیقه
    
    // کش
    struct CacheEntry {
        String content;
        unsigned long timestamp;
        unsigned long ttl;
        
        CacheEntry(const String &cnt, unsigned long ttl_ms = 3600000) : 
            content(cnt), timestamp(millis()), ttl(ttl_ms) {}
        
        bool isExpired() const { return (millis() - timestamp) > ttl; }
    };
    
    std::map<String, CacheEntry> cache;
    
    // Callback‌ها
    EventCallback event_callback;
    AuthMiddleware auth_middleware;
    TemplateProcessor template_processor;
    
    // زمان‌ها
    unsigned long server_start_time;
    unsigned long last_update_time;
    
    // WebSocket clients
    std::vector<uint32_t> ws_clients;
    
    // پرچم‌ها
    bool initialized;
    bool ota_in_progress;
    bool file_upload_in_progress;
    
    // توابع داخلی
    void initServer();
    void setupDefaultRoutes();
    void setupErrorHandlers();
    void setupMiddlewares();
    
    // API Handlers
    void handleAPILogin(AsyncWebServerRequest *request);
    void handleAPILogout(AsyncWebServerRequest *request);
    void handleAPIAuthCheck(AsyncWebServerRequest *request);
    void handleAPISystemInfo(AsyncWebServerRequest *request);
    void handleAPIReboot(AsyncWebServerRequest *request);
    void handleAPIReset(AsyncWebServerRequest *request);
    void handleAPIConfigGet(AsyncWebServerRequest *request);
    void handleAPIConfigSet(AsyncWebServerRequest *request);
    void handleAPIStatus(AsyncWebServerRequest *request);
    void handleAPILogs(AsyncWebServerRequest *request);
    void handleAPIMetrics(AsyncWebServerRequest *request);
    
    // File handlers
    void handleFileServe(AsyncWebServerRequest *request);
    void handleFileList(AsyncWebServerRequest *request);
    void handleFileDelete(AsyncWebServerRequest *request);
    
    // WebSocket handlers
    void handleWebSocketEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, 
                             AwsEventType type, void *arg, uint8_t *data, size_t len);
    
    // Session management
    Session* findSession(const String &session_id);
    Session* findSessionByRequest(AsyncWebServerRequest *request);
    void updateSessionActivity(const String &session_id);
    String generateSessionId();
    
    // Authentication
    bool checkAPIAuth(AsyncWebServerRequest *request);
    String extractAuthToken(AsyncWebServerRequest *request);
    
    // Event logging
    void logEvent(ServerEvent event, const String &details = "");
    
    // Statistics
    void updateStats();
    void incrementStat(ServerStats &target, const String &stat_name, unsigned long value = 1);
    
    // Utilities
    String processTemplate(const String &template_str);
    String readFileToString(const String &path);
    bool writeStringToFile(const String &path, const String &content);
    
    // Compression
    String compressContent(const String &content);
    String decompressContent(const String &compressed);
    
    // Headers
    void setSecurityHeaders(AsyncWebServerResponse *response);
    void setCORSHeaders(AsyncWebServerResponse *response);
    
    // Cleanup
    void cleanupCache();
    void cleanupWebSocketClients();
    
    // Error handling
    void handleServerError(AsyncWebServerRequest *request, int code, const String &message);
    
    // Middleware execution
    bool executeAuthMiddleware(AsyncWebServerRequest *request);
};

extern WebServer webServer;

#endif // WEB_SERVER_H