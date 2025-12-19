#include "web_server.h"
#include "auth_manager.h"
#include "log_manager.h"
#include "nvs_manager.h"
#include "backup_restore.h"
#include "led_controller.h"
#include <MD5Builder.h>

WebServer webServer;

WebServer::WebServer() : 
    server(nullptr),
    web_socket(nullptr),
    status(SERVER_STOPPED),
    previous_status(SERVER_STOPPED),
    server_start_time(0),
    last_update_time(0),
    session_cleanup_last(0),
    initialized(false),
    ota_in_progress(false),
    file_upload_in_progress(false) {
    
    // تنظیمات پیش‌فرض
    config.port = 80;
    config.hostname = "lskw-euabu";
    config.ap_ssid = "LSkw eUABU MSx1";
    config.ap_password = "lava0000";
    config.enable_ap = true;
    config.enable_sta = true;
    config.max_clients = 5;
    config.session_timeout = 86400000; // 24 ساعت
    config.enable_cors = true;
    config.cors_origin = "*";
    config.enable_compression = true;
    config.enable_cache = true;
    config.cache_timeout = 3600000; // 1 ساعت
}

WebServer::~WebServer() {
    stop();
    
    if (server != nullptr) {
        delete server;
        server = nullptr;
    }
    
    if (web_socket != nullptr) {
        delete web_socket;
        web_socket = nullptr;
    }
    
    sessions.clear();
    cache.clear();
    ws_clients.clear();
}

bool WebServer::begin(const ServerConfig &config) {
    this->config = config;
    
    // بارگذاری تنظیمات از NVS
    loadConfigFromNVS();
    
    logManager.info("Web Server initializing...", "WebServer");
    logManager.info("Port: " + String(config.port), "WebServer");
    logManager.info("Hostname: " + config.hostname, "WebServer");
    logManager.info("AP SSID: " + config.ap_ssid, "WebServer");
    logManager.info("Max clients: " + String(config.max_clients), "WebServer");
    
    // تنظیم hostname برای شبکه
    WiFi.setHostname(config.hostname.c_str());
    
    initialized = true;
    status = SERVER_STARTING;
    
    logManager.info("Web Server initialized successfully", "WebServer");
    return true;
}

bool WebServer::begin(uint16_t port, const String &hostname) {
    config.port = port;
    config.hostname = hostname;
    return begin(config);
}

void WebServer::start() {
    if (!initialized) {
        logManager.error("Cannot start: Web Server not initialized", "WebServer");
        return;
    }
    
    if (status == SERVER_RUNNING) {
        logManager.warning("Web Server is already running", "WebServer");
        return;
    }
    
    logManager.info("Starting Web Server...", "WebServer");
    
    // ایجاد اشیاء سرور
    if (server != nullptr) {
        delete server;
    }
    
    server = new AsyncWebServer(config.port);
    if (server == nullptr) {
        logManager.error("Failed to create AsyncWebServer", "WebServer");
        status = SERVER_ERROR;
        return;
    }
    
    // ایجاد WebSocket
    if (web_socket != nullptr) {
        delete web_socket;
    }
    
    web_socket = new AsyncWebSocket("/ws");
    if (web_socket == nullptr) {
        logManager.error("Failed to create WebSocket", "WebServer");
        status = SERVER_ERROR;
        return;
    }
    
    // راه‌اندازی سرور
    initServer();
    
    // شروع سرور
    server->begin();
    server_start_time = millis();
    status = SERVER_RUNNING;
    
    logManager.info("Web Server started on port " + String(config.port), "WebServer");
    logEvent(EVENT_SERVER_STARTED, "Port: " + String(config.port));
    
    // تغییر LED به حالت مناسب
    ledController.setLoggedInMode();
}

void WebServer::stop() {
    if (status != SERVER_RUNNING) {
        return;
    }
    
    logManager.info("Stopping Web Server...", "WebServer");
    
    // توقف WebSocket
    if (web_socket != nullptr) {
        web_socket->closeAll();
        web_socket->cleanupClients();
    }
    
    // توقف سرور
    if (server != nullptr) {
        server->end();
    }
    
    status = SERVER_STOPPED;
    
    logManager.info("Web Server stopped", "WebServer");
    logEvent(EVENT_SERVER_STOPPED);
}

void WebServer::restart() {
    logManager.info("Restarting Web Server...", "WebServer");
    stop();
    delay(1000);
    start();
}

void WebServer::update() {
    if (!initialized || status != SERVER_RUNNING) {
        return;
    }
    
    unsigned long current_time = millis();
    
    // به‌روزرسانی WebSocket
    if (web_socket != nullptr) {
        web_socket->cleanupClients();
    }
    
    // پاکسازی جلسات منقضی
    if (current_time - session_cleanup_last >= SESSION_CLEANUP_INTERVAL) {
        cleanupSessions();
        session_cleanup_last = current_time;
    }
    
    // پاکسازی کش منقضی
    cleanupCache();
    
    // به‌روزرسانی آمار
    updateStats();
    
    last_update_time = current_time;
}

void WebServer::on(const String &uri, WebRequestMethod method, RequestHandler handler) {
    if (server == nullptr) return;
    
    server->on(uri.c_str(), method, [this, handler](AsyncWebServerRequest *request) {
        // اجرای middleware اعتبارسنجی
        if (!executeAuthMiddleware(request)) {
            return;
        }
        
        // افزایش آمار
        stats.total_requests++;
        
        // ثبت لاگ
        logManager.debug("Request: " + String(methodToString(method)) + " " + uri, "WebServer");
        
        // اجرای هندلر
        handler(request);
    });
}

void WebServer::on(const String &uri, WebRequestMethod method, RequestHandler handler, TemplateProcessor processor) {
    if (server == nullptr) return;
    
    server->on(uri.c_str(), method, [this, handler, processor](AsyncWebServerRequest *request) {
        // اجرای middleware اعتبارسنجی
        if (!executeAuthMiddleware(request)) {
            return;
        }
        
        // افزایش آمار
        stats.total_requests++;
        
        // ثبت لاگ
        logManager.debug("Request with template: " + String(methodToString(method)) + " " + uri, "WebServer");
        
        // پردازش تمپلیت اگر وجود دارد
        if (processor) {
            // خواندن فایل تمپلیت
            String template_content = readFileToString(uri);
            if (!template_content.isEmpty()) {
                String processed_content = processor(template_content);
                request->send(200, "text/html", processed_content);
                return;
            }
        }
        
        // اجرای هندلر
        handler(request);
    });
}

void WebServer::setupAPIRoutes() {
    if (server == nullptr) return;
    
    logManager.info("Setting up API routes...", "WebServer");
    
    // Authentication
    server->on("/api/login", HTTP_POST, [this](AsyncWebServerRequest *request) {
        handleAPILogin(request);
    });
    
    server->on("/api/logout", HTTP_POST, [this](AsyncWebServerRequest *request) {
        handleAPILogout(request);
    });
    
    server->on("/api/auth/check", HTTP_GET, [this](AsyncWebServerRequest *request) {
        handleAPIAuthCheck(request);
    });
    
    // System
    server->on("/api/system/info", HTTP_GET, [this](AsyncWebServerRequest *request) {
        handleAPISystemInfo(request);
    });
    
    server->on("/api/system/reboot", HTTP_POST, [this](AsyncWebServerRequest *request) {
        handleAPIReboot(request);
    });
    
    server->on("/api/system/reset", HTTP_POST, [this](AsyncWebServerRequest *request) {
        handleAPIReset(request);
    });
    
    // Configuration
    server->on("/api/config", HTTP_GET, [this](AsyncWebServerRequest *request) {
        handleAPIConfigGet(request);
    });
    
    server->on("/api/config", HTTP_POST, [this](AsyncWebServerRequest *request) {
        handleAPIConfigSet(request);
    });
    
    // Status
    server->on("/api/status", HTTP_GET, [this](AsyncWebServerRequest *request) {
        handleAPIStatus(request);
    });
    
    // Logs
    server->on("/api/logs", HTTP_GET, [this](AsyncWebServerRequest *request) {
        handleAPILogs(request);
    });
    
    server->on("/api/logs/clear", HTTP_POST, [this](AsyncWebServerRequest *request) {
        // Clear logs endpoint
        DynamicJsonDocument doc(256);
        doc["success"] = true;
        doc["message"] = "Logs cleared";
        
        logManager.clear();
        sendJSONResponse(request, 200, "Logs cleared", doc);
    });
    
    // Metrics
    server->on("/api/metrics", HTTP_GET, [this](AsyncWebServerRequest *request) {
        handleAPIMetrics(request);
    });
    
    // Backup/Restore
    server->on("/api/backup", HTTP_GET, [this](AsyncWebServerRequest *request) {
        // Backup endpoint
        String backup_data = backupRestore.exportToJSON();
        
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", backup_data);
        response->addHeader("Content-Disposition", "attachment; filename=backup.lskwsxql");
        request->send(response);
    });
    
    server->on("/api/restore", HTTP_POST, [this](AsyncWebServerRequest *request) {
        // Restore endpoint
        if (request->hasParam("backup", true)) {
            String backup_data = request->getParam("backup", true)->value();
            
            if (backupRestore.importFromJSON(backup_data)) {
                sendSuccessResponse(request, "Backup restored successfully");
            } else {
                sendErrorResponse(request, 400, "Failed to restore backup");
            }
        } else {
            sendErrorResponse(request, 400, "No backup data provided");
        }
    });
    
    // File upload
    server->on("/api/upload", HTTP_POST, 
        [this](AsyncWebServerRequest *request) {
            // هندلر پس از آپلود
            request->send(200, "application/json", "{\"success\":true,\"message\":\"Upload completed\"}");
        },
        [this](AsyncWebServerRequest *request, const String &filename, size_t index, uint8_t *data, size_t len, bool final) {
            // هندلر آپلود فایل
            handleFileUpload(request, filename, index, data, len, final);
        }
    );
    
    // OTA Update
    server->on("/api/ota", HTTP_POST, 
        [this](AsyncWebServerRequest *request) {
            // هندلر پس از آپلود OTA
            if (!Update.hasError()) {
                request->send(200, "application/json", "{\"success\":true,\"message\":\"Update successful. Rebooting...\"}");
                delay(1000);
                ESP.restart();
            } else {
                sendErrorResponse(request, 500, "OTA update failed: " + Update.errorString());
            }
        },
        [this](AsyncWebServerRequest *request, const String &filename, size_t index, uint8_t *data, size_t len, bool final) {
            // هندلر آپلود OTA
            handleOTAUpdate(request, filename, index, data, len, final);
        }
    );
    
    logManager.info("API routes setup completed", "WebServer");
}

void WebServer::setupStaticRoutes() {
    if (server == nullptr) return;
    
    logManager.info("Setting up static routes...", "WebServer");
    
    // Serve static files from LittleFS
    server->serveStatic("/", LittleFS, "/web/").setDefaultFile("index.html");
    
    // Specific static routes
    server->on("/", HTTP_GET, [this](AsyncWebServerRequest *request) {
        handleFileServe(request);
    });
    
    server->on("/login", HTTP_GET, [this](AsyncWebServerRequest *request) {
        // اگر کاربر وارد شده باشد، به داشبورد هدایت کن
        if (isAuthenticated(request)) {
            request->redirect("/dashboard");
        } else {
            serveStaticFile(request, "/web/login_page.html");
        }
    });
    
    server->on("/dashboard", HTTP_GET, [this](AsyncWebServerRequest *request) {
        // اگر کاربر وارد نشده باشد، به لاگین هدایت کن
        if (!isAuthenticated(request)) {
            request->redirect("/login");
            return;
        }
        serveStaticFile(request, "/web/dashboard.html");
    });
    
    // File listing
    server->on("/api/files", HTTP_GET, [this](AsyncWebServerRequest *request) {
        handleFileList(request);
    });
    
    // File deletion
    server->on("/api/files/delete", HTTP_POST, [this](AsyncWebServerRequest *request) {
        handleFileDelete(request);
    });
    
    // Catch-all for SPA (Single Page Application)
    server->onNotFound([this](AsyncWebServerRequest *request) {
        // اگر فایل درخواستی وجود ندارد، index.html را برگردان
        String path = request->url();
        
        if (path.endsWith(".css") || path.endsWith(".js") || path.endsWith(".png") || 
            path.endsWith(".jpg") || path.endsWith(".ico") || path.endsWith(".svg")) {
            // فایل‌های استاتیک - خطای 404
            handleServerError(request, 404, "File not found: " + path);
        } else {
            // برای SPA، index.html را برگردان
            serveStaticFile(request, "/web/index.html");
        }
    });
    
    logManager.info("Static routes setup completed", "WebServer");
}

void WebServer::setupWebSocketRoutes() {
    if (web_socket == nullptr) return;
    
    logManager.info("Setting up WebSocket routes...", "WebServer");
    
    // تنظیم event handler برای WebSocket
    web_socket->onEvent([this](AsyncWebSocket *server, AsyncWebSocketClient *client, 
                               AwsEventType type, void *arg, uint8_t *data, size_t len) {
        handleWebSocketEvent(server, client, type, arg, data, len);
    });
    
    // افزودن WebSocket به سرور
    server->addHandler(web_socket);
    
    logManager.info("WebSocket routes setup completed", "WebServer");
}

String WebServer::createSession(const String &username, bool admin) {
    String session_id = generateSessionId();
    String client_ip = "0.0.0.0"; // در واقع باید از request بگیریم
    
    Session new_session(session_id, username, client_ip, admin);
    sessions.push_back(new_session);
    
    logManager.info("Session created for user: " + username + 
                   " (Admin: " + String(admin ? "Yes" : "No") + ")", "WebServer");
    logEvent(EVENT_AUTH_SUCCESS, "User: " + username);
    
    return session_id;
}

bool WebServer::validateSession(const String &session_id) {
    Session* session = findSession(session_id);
    if (session == nullptr) {
        return false;
    }
    
    // بررسی انقضای جلسه
    unsigned long current_time = millis();
    if (current_time - session->last_activity > config.session_timeout) {
        // جلسه منقضی شده
        invalidateSession(session_id);
        return false;
    }
    
    // به‌روزرسانی زمان آخرین فعالیت
    session->last_activity = current_time;
    return true;
}

void WebServer::invalidateSession(const String &session_id) {
    auto it = sessions.begin();
    while (it != sessions.end()) {
        if (it->id == session_id) {
            logManager.info("Session invalidated for user: " + it->username, "WebServer");
            sessions.erase(it);
            return;
        }
        ++it;
    }
}

void WebServer::cleanupSessions() {
    unsigned long current_time = millis();
    size_t before_count = sessions.size();
    
    auto it = sessions.begin();
    while (it != sessions.end()) {
        if (current_time - it->last_activity > config.session_timeout) {
            logManager.debug("Cleaning up expired session for user: " + it->username, "WebServer");
            it = sessions.erase(it);
        } else {
            ++it;
        }
    }
    
    size_t after_count = sessions.size();
    if (before_count != after_count) {
        logManager.info("Session cleanup: " + String(before_count - after_count) + 
                       " sessions removed", "WebServer");
    }
}

bool WebServer::serveStaticFile(AsyncWebServerRequest *request, const String &path) {
    if (!fileExists(path)) {
        return false;
    }
    
    // بررسی کش
    String cache_key = "file_" + path;
    String cached_content = getFromCache(cache_key);
    
    if (!cached_content.isEmpty()) {
        // استفاده از کش
        String mime_type = getMimeType(path);
        request->send(200, mime_type.c_str(), cached_content);
        
        stats.total_file_serves++;
        logEvent(EVENT_FILE_SERVED, "From cache: " + path);
        return true;
    }
    
    // خواندن فایل از LittleFS
    File file = LittleFS.open(path, "r");
    if (!file) {
        return false;
    }
    
    // اگر فایل بزرگ است، stream کن
    if (file.size() > 10240) { // بیش از 10KB
        AsyncWebServerResponse *response = request->beginResponse(LittleFS, path, getMimeType(path));
        
        // افزودن هدرهای کش
        if (config.enable_cache) {
            response->addHeader("Cache-Control", "public, max-age=" + String(config.cache_timeout / 1000));
        }
        
        request->send(response);
    } else {
        // خواندن کل فایل
        String content = file.readString();
        file.close();
        
        // فشرده‌سازی اگر فعال باشد
        if (config.enable_compression) {
            content = compressContent(content);
        }
        
        // ذخیره در کش
        addToCache(cache_key, content);
        
        // ارسال پاسخ
        AsyncWebServerResponse *response = request->beginResponse(200, getMimeType(path), content);
        
        // افزودن هدرهای امنیتی
        setSecurityHeaders(response);
        
        request->send(response);
    }
    
    stats.total_file_serves++;
    logEvent(EVENT_FILE_SERVED, path);
    
    return true;
}

bool WebServer::fileExists(const String &path) {
    return LittleFS.exists(path);
}

String WebServer::getMimeType(const String &filename) {
    if (filename.endsWith(".html")) return "text/html";
    if (filename.endsWith(".css")) return "text/css";
    if (filename.endsWith(".js")) return "application/javascript";
    if (filename.endsWith(".json")) return "application/json";
    if (filename.endsWith(".png")) return "image/png";
    if (filename.endsWith(".jpg") || filename.endsWith(".jpeg")) return "image/jpeg";
    if (filename.endsWith(".gif")) return "image/gif";
    if (filename.endsWith(".ico")) return "image/x-icon";
    if (filename.endsWith(".svg")) return "image/svg+xml";
    if (filename.endsWith(".txt")) return "text/plain";
    if (filename.endsWith(".xml")) return "application/xml";
    if (filename.endsWith(".pdf")) return "application/pdf";
    if (filename.endsWith(".zip")) return "application/zip";
    if (filename.endsWith(".gz")) return "application/gzip";
    
    return "application/octet-stream";
}

void WebServer::sendJSONResponse(AsyncWebServerRequest *request, int code, 
                                const String &message, const JsonDocument &data) {
    DynamicJsonDocument doc(1024);
    
    doc["success"] = (code >= 200 && code < 300);
    doc["code"] = code;
    doc["message"] = message;
    doc["timestamp"] = millis();
    
    // اگر داده اضافی داریم، اضافه کن
    if (data.capacity() > 0) {
        doc["data"] = data;
    }
    
    String json_response;
    serializeJson(doc, json_response);
    
    AsyncWebServerResponse *response = request->beginResponse(code, "application/json", json_response);
    
    // افزودن هدرهای CORS
    if (config.enable_cors) {
        setCORSHeaders(response);
    }
    
    // افزودن هدرهای امنیتی
    setSecurityHeaders(response);
    
    request->send(response);
    
    // ثبت لاگ
    if (code >= 400) {
        logManager.warning("API Error: " + message + " (Code: " + String(code) + ")", "WebServer");
    }
}

void WebServer::sendErrorResponse(AsyncWebServerRequest *request, int code, const String &message) {
    sendJSONResponse(request, code, message);
    stats.total_errors++;
}

void WebServer::sendSuccessResponse(AsyncWebServerRequest *request, const String &message, 
                                   const JsonDocument &data) {
    sendJSONResponse(request, 200, message, data);
}

void WebServer::handleFileUpload(AsyncWebServerRequest *request, const String &filename, 
                                size_t index, uint8_t *data, size_t len, bool final) {
    static File upload_file;
    
    if (!index) {
        // شروع آپلود
        logManager.info("File upload started: " + filename, "WebServer");
        logEvent(EVENT_UPLOAD_STARTED, filename);
        
        file_upload_in_progress = true;
        
        // باز کردن فایل برای نوشتن
        String filepath = "/uploads/" + filename;
        upload_file = LittleFS.open(filepath, "w");
        
        if (!upload_file) {
            logManager.error("Failed to open file for writing: " + filepath, "WebServer");
            file_upload_in_progress = false;
            return;
        }
    }
    
    // نوشتن داده
    if (upload_file && len > 0) {
        upload_file.write(data, len);
        stats.total_bytes_received += len;
    }
    
    // پایان آپلود
    if (final) {
        if (upload_file) {
            upload_file.close();
            logManager.info("File upload completed: " + filename + 
                           " (" + String(upload_file.size()) + " bytes)", "WebServer");
            logEvent(EVENT_UPLOAD_COMPLETED, filename);
        }
        file_upload_in_progress = false;
    }
}

void WebServer::handleOTAUpdate(AsyncWebServerRequest *request, const String &filename, 
                               size_t index, uint8_t *data, size_t len, bool final) {
    if (!index) {
        // شروع آپلود OTA
        logManager.info("OTA update started: " + filename, "WebServer");
        logEvent(EVENT_OTA_STARTED, filename);
        
        ota_in_progress = true;
        
        // شروع فرآیند آپدیت
        uint32_t maxSketchSpace = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;
        
        if (!Update.begin(maxSketchSpace)) {
            logManager.error("OTA update failed to begin: " + Update.errorString(), "WebServer");
            ota_in_progress = false;
            return;
        }
        
        Update.setMD5("d41d8cd98f00b204e9800998ecf8427e"); // MD5 خالی (برای تست)
    }
    
    // نوشتن داده‌های آپدیت
    if (len > 0) {
        if (Update.write(data, len) != len) {
            logManager.error("OTA write failed: " + Update.errorString(), "WebServer");
            ota_in_progress = false;
            return;
        }
        stats.total_bytes_received += len;
    }
    
    // پایان آپدیت
    if (final) {
        if (Update.end(true)) {
            logManager.info("OTA update completed successfully", "WebServer");
            logEvent(EVENT_OTA_COMPLETED, filename);
        } else {
            logManager.error("OTA update failed: " + Update.errorString(), "WebServer");
        }
        ota_in_progress = false;
    }
}

void WebServer::handleWebSocketMessage(void *arg, uint8_t *data, size_t len) {
    AwsFrameInfo *info = (AwsFrameInfo*)arg;
    
    if (info->final && info->index == 0 && info->len == len && info->opcode == WS_TEXT) {
        data[len] = 0;
        String message = String((char*)data);
        
        // پردازش پیام WebSocket
        logManager.debug("WebSocket message: " + message, "WebServer");
        
        // پاسخ به کلاینت
        DynamicJsonDocument doc(256);
        doc["type"] = "echo";
        doc["message"] = message;
        doc["timestamp"] = millis();
        
        String json_response;
        serializeJson(doc, json_response);
        
        // ارسال به کلاینت
        if (web_socket != nullptr) {
            web_socket->textAll(json_response);
        }
    }
}

void WebServer::broadcastWebSocketMessage(const String &message, const String &type) {
    if (web_socket == nullptr) return;
    
    DynamicJsonDocument doc(512);
    doc["type"] = type;
    doc["data"] = message;
    doc["timestamp"] = millis();
    
    String json_message;
    serializeJson(doc, json_message);
    
    web_socket->textAll(json_message);
    
    logManager.debug("WebSocket broadcast: " + type + " - " + message, "WebServer");
}

void WebServer::setEventCallback(EventCallback callback) {
    event_callback = callback;
}

void WebServer::setAuthMiddleware(AuthMiddleware middleware) {
    auth_middleware = middleware;
}

void WebServer::setTemplateProcessor(TemplateProcessor processor) {
    template_processor = processor;
}

String WebServer::getStatusString() const {
    switch (status) {
        case SERVER_STOPPED: return "STOPPED";
        case SERVER_STARTING: return "STARTING";
        case SERVER_RUNNING: return "RUNNING";
        case SERVER_ERROR: return "ERROR";
        case SERVER_MAINTENANCE: return "MAINTENANCE";
        default: return "UNKNOWN";
    }
}

String WebServer::getStatsJSON() const {
    DynamicJsonDocument doc(2048);
    
    doc["status"] = getStatusString();
    doc["uptime_ms"] = stats.uptime_ms;
    doc["total_requests"] = stats.total_requests;
    doc["total_api_calls"] = stats.total_api_calls;
    doc["total_file_serves"] = stats.total_file_serves;
    doc["total_errors"] = stats.total_errors;
    doc["total_clients"] = stats.total_clients;
    doc["active_clients"] = stats.active_clients;
    doc["total_bytes_sent"] = stats.total_bytes_sent;
    doc["total_bytes_received"] = stats.total_bytes_received;
    
    // API statistics
    JsonObject api_stats = doc.createNestedObject("api_statistics");
    api_stats["auth"] = stats.api_auth_calls;
    api_stats["config"] = stats.api_config_calls;
    api_stats["tunnel"] = stats.api_tunnel_calls;
    api_stats["system"] = stats.api_system_calls;
    api_stats["logs"] = stats.api_log_calls;
    
    // Session information
    doc["active_sessions"] = sessions.size();
    
    // Cache information
    doc["cache_size"] = cache.size();
    
    // WebSocket information
    doc["websocket_clients"] = ws_clients.size();
    
    // Configuration
    JsonObject config_obj = doc.createNestedObject("config");
    config_obj["port"] = config.port;
    config_obj["hostname"] = config.hostname;
    config_obj["max_clients"] = config.max_clients;
    config_obj["session_timeout_ms"] = config.session_timeout;
    config_obj["enable_cors"] = config.enable_cors;
    config_obj["enable_compression"] = config.enable_compression;
    config_obj["enable_cache"] = config.enable_cache;
    config_obj["cache_timeout_ms"] = config.cache_timeout;
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

std::vector<WebServer::ClientInfo> WebServer::getConnectedClients() {
    std::vector<ClientInfo> clients;
    
    // این تابع باید لیست کلاینت‌های متصل را برگرداند
    // در AsyncWebServer، دسترسی مستقیم به لیست کلاینت‌ها ممکن نیست
    // می‌توانیم از WebSocket clients استفاده کنیم
    
    return clients;
}

void WebServer::setConfig(const ServerConfig &config) {
    this->config = config;
    saveConfigToNVS();
    logManager.info("Web Server configuration updated", "WebServer");
}

bool WebServer::authenticateRequest(AsyncWebServerRequest *request) {
    // استخراج توکن از هدر
    String auth_token = extractAuthToken(request);
    
    if (auth_token.isEmpty()) {
        // بررسی کوکی
        if (request->hasHeader("Cookie")) {
            String cookie = request->getHeader("Cookie")->value();
            int session_start = cookie.indexOf("session_id=");
            if (session_start != -1) {
                int session_end = cookie.indexOf(";", session_start);
                if (session_end == -1) session_end = cookie.length();
                auth_token = cookie.substring(session_start + 10, session_end);
            }
        }
    }
    
    // اعتبارسنجی توکن
    if (!auth_token.isEmpty() && validateSession(auth_token)) {
        return true;
    }
    
    // اگر اعتبارسنجی ناموفق بود
    sendErrorResponse(request, 401, "Authentication required");
    return false;
}

bool WebServer::isAuthenticated(AsyncWebServerRequest *request) {
    String auth_token = extractAuthToken(request);
    return !auth_token.isEmpty() && validateSession(auth_token);
}

String WebServer::getClientIP(AsyncWebServerRequest *request) {
    if (request == nullptr) return "0.0.0.0";
    return request->client()->remoteIP().toString();
}

String WebServer::getUserAgent(AsyncWebServerRequest *request) {
    if (request == nullptr || !request->hasHeader("User-Agent")) {
        return "Unknown";
    }
    return request->getHeader("User-Agent")->value();
}

String WebServer::getRequestPath(AsyncWebServerRequest *request) {
    if (request == nullptr) return "";
    return request->url();
}

void WebServer::clearCache() {
    cache.clear();
    logManager.info("Cache cleared", "WebServer");
}

void WebServer::addToCache(const String &key, const String &content) {
    if (!config.enable_cache) return;
    
    cache[key] = CacheEntry(content, config.cache_timeout);
    logManager.debug("Added to cache: " + key, "WebServer");
}

String WebServer::getFromCache(const String &key) {
    auto it = cache.find(key);
    if (it != cache.end() && !it->second.isExpired()) {
        return it->second.content;
    }
    return "";
}

void WebServer::initServer() {
    if (server == nullptr) return;
    
    logManager.info("Initializing Web Server routes...", "WebServer");
    
    // راه‌اندازی routeها
    setupStaticRoutes();
    setupAPIRoutes();
    setupWebSocketRoutes();
    setupErrorHandlers();
    setupMiddlewares();
    
    logManager.info("Web Server routes initialized", "WebServer");
}

void WebServer::setupDefaultRoutes() {
    // Routeهای پیش‌فرض
    server->on("/", HTTP_GET, [this](AsyncWebServerRequest *request) {
        request->redirect("/login");
    });
    
    server->on("/health", HTTP_GET, [this](AsyncWebServerRequest *request) {
        DynamicJsonDocument doc(256);
        doc["status"] = "healthy";
        doc["uptime"] = millis();
        doc["version"] = "LSkw/eUABU/MSx1";
        sendJSONResponse(request, 200, "System is healthy", doc);
    });
}

void WebServer::setupErrorHandlers() {
    // هندلر خطاهای 404
    server->onNotFound([this](AsyncWebServerRequest *request) {
        handleServerError(request, 404, "Page not found: " + request->url());
    });
}

void WebServer::setupMiddlewares() {
    // Middleware برای لاگینگ درخواست‌ها
    server->onRequestBody([this](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
        if (len > 0) {
            logManager.debug("Request body: " + String(len) + " bytes", "WebServer");
        }
    });
}

void WebServer::handleAPILogin(AsyncWebServerRequest *request) {
    stats.api_auth_calls++;
    
    if (request->hasParam("password", true)) {
        String password = request->getParam("password", true)->value();
        
        // اعتبارسنجی رمز عبور
        if (authManager.verifyPanelPassword(password)) {
            // ایجاد جلسه
            String session_id = createSession("admin", true);
            
            DynamicJsonDocument doc(256);
            doc["success"] = true;
            doc["session_id"] = session_id;
            doc["message"] = "Login successful";
            doc["admin"] = true;
            
            sendJSONResponse(request, 200, "Authentication successful", doc);
            
            // تغییر LED
            ledController.setLoggedInMode();
            
            logEvent(EVENT_AUTH_SUCCESS, "Panel login");
        } else {
            logEvent(EVENT_AUTH_FAILED, "Invalid password");
            sendErrorResponse(request, 401, "Invalid password");
        }
    } else {
        sendErrorResponse(request, 400, "Password parameter is required");
    }
}

void WebServer::handleAPILogout(AsyncWebServerRequest *request) {
    stats.api_auth_calls++;
    
    String session_id = extractAuthToken(request);
    if (!session_id.isEmpty()) {
        invalidateSession(session_id);
    }
    
    DynamicJsonDocument doc(256);
    doc["success"] = true;
    doc["message"] = "Logout successful";
    
    sendJSONResponse(request, 200, "Logout successful", doc);
    
    // تغییر LED
    ledController.setFirmwareReadyMode();
    
    logEvent(EVENT_AUTH_SUCCESS, "User logged out");
}

void WebServer::handleAPIAuthCheck(AsyncWebServerRequest *request) {
    stats.api_auth_calls++;
    
    bool authenticated = isAuthenticated(request);
    
    DynamicJsonDocument doc(256);
    doc["authenticated"] = authenticated;
    doc["timestamp"] = millis();
    
    sendJSONResponse(request, 200, authenticated ? "Authenticated" : "Not authenticated", doc);
}

void WebServer::handleAPISystemInfo(AsyncWebServerRequest *request) {
    stats.api_system_calls++;
    
    DynamicJsonDocument doc(1024);
    
    // اطلاعات سیستم
    doc["system"]["hostname"] = config.hostname;
    doc["system"]["uptime_ms"] = millis();
    doc["system"]["free_heap"] = ESP.getFreeHeap();
    doc["system"]["heap_size"] = ESP.getHeapSize();
    doc["system"]["chip_revision"] = ESP.getChipRevision();
    doc["system"]["cpu_freq_mhz"] = ESP.getCpuFreqMHz();
    doc["system"]["sdk_version"] = ESP.getSdkVersion();
    doc["system"]["flash_size"] = ESP.getFlashChipSize();
    doc["system"]["flash_speed"] = ESP.getFlashChipSpeed();
    
    // اطلاعات شبکه
    doc["network"]["ssid"] = WiFi.SSID();
    doc["network"]["rssi"] = WiFi.RSSI();
    doc["network"]["local_ip"] = WiFi.localIP().toString();
    doc["network"]["gateway"] = WiFi.gatewayIP().toString();
    doc["network"]["subnet"] = WiFi.subnetMask().toString();
    doc["network"]["mac"] = WiFi.macAddress();
    
    // اطلاعات Firmware
    doc["firmware"]["version"] = "S/26x1 (LSkw/eUABU/MSx1)";
    doc["firmware"]["type"] = "taninUI & lavaOS";
    doc["firmware"]["build_date"] = __DATE__;
    doc["firmware"]["build_time"] = __TIME__;
    
    sendJSONResponse(request, 200, "System information", doc);
}

void WebServer::handleAPIReboot(AsyncWebServerRequest *request) {
    stats.api_system_calls++;
    
    if (!isAuthenticated(request)) {
        sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    DynamicJsonDocument doc(256);
    doc["success"] = true;
    doc["message"] = "System will reboot in 2 seconds";
    
    sendJSONResponse(request, 200, "Reboot initiated", doc);
    
    logManager.warning("System reboot requested via API", "WebServer");
    
    delay(2000);
    ESP.restart();
}

void WebServer::handleAPIReset(AsyncWebServerRequest *request) {
    stats.api_system_calls++;
    
    if (!isAuthenticated(request)) {
        sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    // بازنشانی تنظیمات
    nvsManager.clearAll();
    
    DynamicJsonDocument doc(256);
    doc["success"] = true;
    doc["message"] = "System reset to factory defaults. Rebooting...";
    
    sendJSONResponse(request, 200, "Factory reset completed", doc);
    
    logManager.warning("Factory reset requested via API", "WebServer");
    
    delay(2000);
    ESP.restart();
}

void WebServer::handleAPIConfigGet(AsyncWebServerRequest *request) {
    stats.api_config_calls++;
    
    if (!isAuthenticated(request)) {
        sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    DynamicJsonDocument doc(2048);
    
    // خواندن همه تنظیمات از NVS
    // (این فقط یک نمونه است، باید با تنظیمات واقعی پروژه تطبیق داده شود)
    
    doc["config"]["web_server"]["port"] = config.port;
    doc["config"]["web_server"]["hostname"] = config.hostname;
    doc["config"]["web_server"]["max_clients"] = config.max_clients;
    
    sendJSONResponse(request, 200, "Configuration retrieved", doc);
}

void WebServer::handleAPIConfigSet(AsyncWebServerRequest *request) {
    stats.api_config_calls++;
    
    if (!isAuthenticated(request)) {
        sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    if (request->hasParam("config", true)) {
        String config_json = request->getParam("config", true)->value();
        
        DynamicJsonDocument doc(2048);
        DeserializationError error = deserializeJson(doc, config_json);
        
        if (error) {
            sendErrorResponse(request, 400, "Invalid JSON configuration");
            return;
        }
        
        // اعمال تنظیمات جدید
        // (این فقط یک نمونه است، باید با تنظیمات واقعی پروژه تطبیق داده شود)
        
        if (doc.containsKey("web_server")) {
            if (doc["web_server"].containsKey("port")) {
                config.port = doc["web_server"]["port"];
            }
            
            // ذخیره تنظیمات
            saveConfigToNVS();
        }
        
        sendSuccessResponse(request, "Configuration updated successfully");
    } else {
        sendErrorResponse(request, 400, "No configuration data provided");
    }
}

void WebServer::handleAPIStatus(AsyncWebServerRequest *request) {
    stats.api_system_calls++;
    
    DynamicJsonDocument doc(1024);
    
    // وضعیت Web Server
    doc["web_server"]["status"] = getStatusString();
    doc["web_server"]["uptime_ms"] = millis() - server_start_time;
    doc["web_server"]["active_sessions"] = sessions.size();
    doc["web_server"]["total_requests"] = stats.total_requests;
    
    // وضعیت سیستم
    doc["system"]["free_heap"] = ESP.getFreeHeap();
    doc["system"]["uptime_ms"] = millis();
    
    sendJSONResponse(request, 200, "System status", doc);
}

void WebServer::handleAPILogs(AsyncWebServerRequest *request) {
    stats.api_log_calls++;
    
    if (!isAuthenticated(request)) {
        sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    // پارامترهای اختیاری
    size_t limit = 50;
    if (request->hasParam("limit")) {
        limit = request->getParam("limit")->value().toInt();
    }
    
    String level_filter = "all";
    if (request->hasParam("level")) {
        level_filter = request->getParam("level")->value();
    }
    
    // دریافت لاگ‌ها
    String logs_json = logManager.getAllLogsJSON();
    
    DynamicJsonDocument doc(4096);
    DeserializationError error = deserializeJson(doc, logs_json);
    
    if (error) {
        sendErrorResponse(request, 500, "Failed to parse logs");
        return;
    }
    
    sendJSONResponse(request, 200, "Logs retrieved", doc);
}

void WebServer::handleAPIMetrics(AsyncWebServerRequest *request) {
    stats.api_system_calls++;
    
    if (!isAuthenticated(request)) {
        sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    DynamicJsonDocument doc(1024);
    
    // متریک‌های سیستم
    doc["metrics"]["heap_free"] = ESP.getFreeHeap();
    doc["metrics"]["heap_total"] = ESP.getHeapSize();
    doc["metrics"]["heap_used_percent"] = 100.0 * (1.0 - (float)ESP.getFreeHeap() / ESP.getHeapSize());
    
    // متریک‌های شبکه
    doc["metrics"]["wifi_rssi"] = WiFi.RSSI();
    doc["metrics"]["wifi_quality"] = (WiFi.RSSI() <= -100) ? 0 : 
                                     (WiFi.RSSI() >= -50) ? 100 : 
                                     2 * (WiFi.RSSI() + 100);
    
    // متریک‌های Web Server
    doc["metrics"]["active_connections"] = sessions.size();
    doc["metrics"]["requests_per_second"] = (float)stats.total_requests / (millis() / 1000.0);
    doc["metrics"]["bytes_per_second"] = (float)(stats.total_bytes_sent + stats.total_bytes_received) / (millis() / 1000.0);
    
    sendJSONResponse(request, 200, "Metrics retrieved", doc);
}

void WebServer::handleFileServe(AsyncWebServerRequest *request) {
    String path = request->url();
    
    if (path == "/" || path.isEmpty()) {
        path = "/web/index.html";
    } else if (!path.startsWith("/web/")) {
        path = "/web" + path;
    }
    
    if (!serveStaticFile(request, path)) {
        handleServerError(request, 404, "File not found: " + path);
    }
}

void WebServer::handleFileList(AsyncWebServerRequest *request) {
    if (!isAuthenticated(request)) {
        sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    String path = "/";
    if (request->hasParam("path")) {
        path = request->getParam("path")->value();
    }
    
    DynamicJsonDocument doc(2048);
    JsonArray files = doc.createNestedArray("files");
    
    File root = LittleFS.open(path);
    if (!root) {
        sendErrorResponse(request, 404, "Directory not found");
        return;
    }
    
    File file = root.openNextFile();
    while (file) {
        JsonObject file_obj = files.createNestedObject();
        file_obj["name"] = String(file.name());
        file_obj["size"] = file.size();
        file_obj["is_directory"] = file.isDirectory();
        file_obj["last_modified"] = file.getLastWrite();
        
        file = root.openNextFile();
    }
    
    doc["count"] = files.size();
    doc["path"] = path;
    
    sendJSONResponse(request, 200, "File list retrieved", doc);
}

void WebServer::handleFileDelete(AsyncWebServerRequest *request) {
    if (!isAuthenticated(request)) {
        sendErrorResponse(request, 401, "Authentication required");
        return;
    }
    
    if (request->hasParam("path", true)) {
        String path = request->getParam("path", true)->value();
        
        if (!LittleFS.exists(path)) {
            sendErrorResponse(request, 404, "File not found");
            return;
        }
        
        if (LittleFS.remove(path)) {
            sendSuccessResponse(request, "File deleted successfully");
        } else {
            sendErrorResponse(request, 500, "Failed to delete file");
        }
    } else {
        sendErrorResponse(request, 400, "Path parameter is required");
    }
}

void WebServer::handleWebSocketEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, 
                                    AwsEventType type, void *arg, uint8_t *data, size_t len) {
    switch (type) {
        case WS_EVT_CONNECT:
            // اتصال جدید WebSocket
            logManager.info("WebSocket client connected: " + String(client->id()), "WebServer");
            ws_clients.push_back(client->id());
            stats.total_clients++;
            stats.active_clients = ws_clients.size();
            
            // ارسال پیام خوش‌آمدگویی
            DynamicJsonDocument welcome_doc(256);
            welcome_doc["type"] = "welcome";
            welcome_doc["message"] = "Connected to WebSocket server";
            welcome_doc["client_id"] = client->id();
            welcome_doc["timestamp"] = millis();
            
            String welcome_msg;
            serializeJson(welcome_doc, welcome_msg);
            client->text(welcome_msg);
            
            logEvent(EVENT_CLIENT_CONNECTED, "WebSocket ID: " + String(client->id()));
            break;
            
        case WS_EVT_DISCONNECT:
            // قطع اتصال WebSocket
            logManager.info("WebSocket client disconnected: " + String(client->id()), "WebServer");
            
            // حذف از لیست کلاینت‌ها
            auto it = std::find(ws_clients.begin(), ws_clients.end(), client->id());
            if (it != ws_clients.end()) {
                ws_clients.erase(it);
            }
            stats.active_clients = ws_clients.size();
            
            logEvent(EVENT_CLIENT_DISCONNECTED, "WebSocket ID: " + String(client->id()));
            break;
            
        case WS_EVT_DATA:
            // دریافت داده از WebSocket
            handleWebSocketMessage(arg, data, len);
            break;
            
        case WS_EVT_PONG:
        case WS_EVT_ERROR:
            break;
    }
}

WebServer::Session* WebServer::findSession(const String &session_id) {
    for (auto &session : sessions) {
        if (session.id == session_id) {
            return &session;
        }
    }
    return nullptr;
}

WebServer::Session* WebServer::findSessionByRequest(AsyncWebServerRequest *request) {
    String session_id = extractAuthToken(request);
    if (session_id.isEmpty()) return nullptr;
    
    return findSession(session_id);
}

void WebServer::updateSessionActivity(const String &session_id) {
    Session* session = findSession(session_id);
    if (session != nullptr) {
        session->last_activity = millis();
    }
}

String WebServer::generateSessionId() {
    // تولید شناسه جلسه تصادفی
    char session_id[33];
    for (int i = 0; i < 32; i++) {
        session_id[i] = "0123456789abcdef"[random(0, 16)];
    }
    session_id[32] = 0;
    
    return String(session_id);
}

bool WebServer::checkAPIAuth(AsyncWebServerRequest *request) {
    // بررسی توکن API
    if (request->hasHeader("X-API-Key")) {
        String api_key = request->getHeader("X-API-Key")->value();
        // اینجا باید بررسی شود که API Key معتبر است
        // برای سادگی، فعلاً هر کلیدی را می‌پذیریم
        return true;
    }
    
    // بررسی جلسه
    return isAuthenticated(request);
}

String WebServer::extractAuthToken(AsyncWebServerRequest *request) {
    // بررسی هدر Authorization
    if (request->hasHeader("Authorization")) {
        String auth_header = request->getHeader("Authorization")->value();
        if (auth_header.startsWith("Bearer ")) {
            return auth_header.substring(7);
        }
    }
    
    // بررسی پارامتر session_id
    if (request->hasParam("session_id")) {
        return request->getParam("session_id")->value();
    }
    
    return "";
}

void WebServer::logEvent(ServerEvent event, const String &details) {
    String event_str;
    switch (event) {
        case EVENT_CLIENT_CONNECTED: event_str = "CLIENT_CONNECTED"; break;
        case EVENT_CLIENT_DISCONNECTED: event_str = "CLIENT_DISCONNECTED"; break;
        case EVENT_API_CALL: event_str = "API_CALL"; break;
        case EVENT_FILE_SERVED: event_str = "FILE_SERVED"; break;
        case EVENT_UPLOAD_STARTED: event_str = "UPLOAD_STARTED"; break;
        case EVENT_UPLOAD_COMPLETED: event_str = "UPLOAD_COMPLETED"; break;
        case EVENT_OTA_STARTED: event_str = "OTA_STARTED"; break;
        case EVENT_OTA_COMPLETED: event_str = "OTA_COMPLETED"; break;
        case EVENT_AUTH_SUCCESS: event_str = "AUTH_SUCCESS"; break;
        case EVENT_AUTH_FAILED: event_str = "AUTH_FAILED"; break;
        default: event_str = "UNKNOWN_EVENT"; break;
    }
    
    logManager.info("WebServer Event: " + event_str + (details.isEmpty() ? "" : " - " + details), "WebServer");
    
    // فراخوانی Event Callback
    if (event_callback) {
        event_callback(event, details);
    }
}

void WebServer::updateStats() {
    unsigned long current_time = millis();
    
    stats.uptime_ms = current_time - server_start_time;
    stats.active_clients = ws_clients.size();
    
    // به‌روزرسانی آمار شبکه
    // (می‌تواند از WiFi یا Ethernet باشد)
}

void WebServer::incrementStat(ServerStats &target, const String &stat_name, unsigned long value) {
    // این تابع برای افزایش مقدار آمار استفاده می‌شود
    // می‌تواند با reflection پیاده‌سازی شود، اما برای سادگی اینجا خالی گذاشته شده
}

String WebServer::processTemplate(const String &template_str) {
    if (template_processor) {
        return template_processor(template_str);
    }
    return template_str;
}

String WebServer::readFileToString(const String &path) {
    File file = LittleFS.open(path, "r");
    if (!file) {
        return "";
    }
    
    String content = file.readString();
    file.close();
    
    return content;
}

bool WebServer::writeStringToFile(const String &path, const String &content) {
    File file = LittleFS.open(path, "w");
    if (!file) {
        return false;
    }
    
    size_t bytes_written = file.write((const uint8_t*)content.c_str(), content.length());
    file.close();
    
    return (bytes_written == content.length());
}

String WebServer::compressContent(const String &content) {
    // این تابع باید محتوا را فشرده کند
    // برای سادگی، فعلاً محتوا را تغییر نمی‌دهیم
    return content;
}

String WebServer::decompressContent(const String &compressed) {
    // این تابع باید محتوای فشرده را باز کند
    // برای سادگی، فعلاً محتوا را تغییر نمی‌دهیم
    return compressed;
}

void WebServer::setSecurityHeaders(AsyncWebServerResponse *response) {
    if (response == nullptr) return;
    
    // هدرهای امنیتی
    response->addHeader("X-Content-Type-Options", "nosniff");
    response->addHeader("X-Frame-Options", "DENY");
    response->addHeader("X-XSS-Protection", "1; mode=block");
    
    // CSP (Content Security Policy)
    response->addHeader("Content-Security-Policy", 
        "default-src 'self'; "
        "script-src 'self' 'unsafe-inline' 'unsafe-eval'; "
        "style-src 'self' 'unsafe-inline'; "
        "img-src 'self' data:; "
        "font-src 'self'; "
        "connect-src 'self' ws: wss:;"
    );
}

void WebServer::setCORSHeaders(AsyncWebServerResponse *response) {
    if (response == nullptr || !config.enable_cors) return;
    
    response->addHeader("Access-Control-Allow-Origin", config.cors_origin);
    response->addHeader("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
    response->addHeader("Access-Control-Allow-Headers", "Content-Type, Authorization, X-API-Key");
    response->addHeader("Access-Control-Allow-Credentials", "true");
}

void WebServer::cleanupCache() {
    unsigned long current_time = millis();
    size_t before_count = cache.size();
    
    auto it = cache.begin();
    while (it != cache.end()) {
        if (it->second.isExpired()) {
            it = cache.erase(it);
        } else {
            ++it;
        }
    }
    
    size_t after_count = cache.size();
    if (before_count != after_count) {
        logManager.debug("Cache cleanup: " + String(before_count - after_count) + 
                        " entries removed", "WebServer");
    }
}

void WebServer::cleanupWebSocketClients() {
    // پاکسازی کلاینت‌های WebSocket غیرفعال
    // در AsyncWebSocket، این کار به صورت خودکار انجام می‌شود
}

void WebServer::handleServerError(AsyncWebServerRequest *request, int code, const String &message) {
    logManager.warning("Server error: " + message + " (Code: " + String(code) + ")", "WebServer");
    sendErrorResponse(request, code, message);
}

bool WebServer::executeAuthMiddleware(AsyncWebServerRequest *request) {
    if (auth_middleware) {
        return auth_middleware(request);
    }
    return true; // اگر middleware تنظیم نشده، اجازه دسترسی بده
}

void WebServer::loadConfigFromNVS() {
    ServerConfig saved_config;
    
    saved_config.port = nvsManager.readInt("web_port", config.port);
    saved_config.hostname = nvsManager.readString("web_hostname", config.hostname);
    saved_config.ap_ssid = nvsManager.readString("web_ap_ssid", config.ap_ssid);
    saved_config.ap_password = nvsManager.readString("web_ap_password", config.ap_password);
    saved_config.enable_ap = nvsManager.readBool("web_enable_ap", config.enable_ap);
    saved_config.enable_sta = nvsManager.readBool("web_enable_sta", config.enable_sta);
    saved_config.max_clients = nvsManager.readInt("web_max_clients", config.max_clients);
    saved_config.session_timeout = nvsManager.readInt("web_session_timeout", config.session_timeout);
    saved_config.enable_cors = nvsManager.readBool("web_enable_cors", config.enable_cors);
    saved_config.cors_origin = nvsManager.readString("web_cors_origin", config.cors_origin);
    saved_config.enable_compression = nvsManager.readBool("web_enable_compression", config.enable_compression);
    saved_config.enable_cache = nvsManager.readBool("web_enable_cache", config.enable_cache);
    saved_config.cache_timeout = nvsManager.readInt("web_cache_timeout", config.cache_timeout);
    
    config = saved_config;
    
    logManager.info("Web Server configuration loaded from NVS", "WebServer");
}

void WebServer::saveConfigToNVS() {
    nvsManager.saveInt("web_port", config.port);
    nvsManager.saveString("web_hostname", config.hostname);
    nvsManager.saveString("web_ap_ssid", config.ap_ssid);
    nvsManager.saveString("web_ap_password", config.ap_password);
    nvsManager.saveBool("web_enable_ap", config.enable_ap);
    nvsManager.saveBool("web_enable_sta", config.enable_sta);
    nvsManager.saveInt("web_max_clients", config.max_clients);
    nvsManager.saveInt("web_session_timeout", config.session_timeout);
    nvsManager.saveBool("web_enable_cors", config.enable_cors);
    nvsManager.saveString("web_cors_origin", config.cors_origin);
    nvsManager.saveBool("web_enable_compression", config.enable_compression);
    nvsManager.saveBool("web_enable_cache", config.enable_cache);
    nvsManager.saveInt("web_cache_timeout", config.cache_timeout);
    
    logManager.info("Web Server configuration saved to NVS", "WebServer");
}