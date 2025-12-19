#include "tunnel_engine.h"
#include "log_manager.h"
#include "nvs_manager.h"
#include <algorithm>

TunnelEngine::TunnelEngine() : 
    status(TUNNEL_DISCONNECTED),
    previous_status(TUNNEL_DISCONNECTED),
    tcp_server(nullptr),
    eth_server(nullptr),
    last_keepalive_time(0),
    last_watchdog_reset(0),
    last_activity_time(0),
    connection_start_time(0),
    last_reconnect_attempt(0),
    reconnect_attempts(0),
    debug_enabled(false),
    initialized(false) {
    
    // تنظیمات پیش‌فرض
    config.local_port = 2244;
    config.remote_port = 2244;
    config.remote_host = "";
    config.max_sessions = 1;
    config.keepalive_interval = 30000;
    config.watchdog_timeout = 60000;
    config.tcp_passthrough = true;
    config.auto_reconnect = true;
    config.max_reconnect_attempts = 5;
}

TunnelEngine::~TunnelEngine() {
    disconnect();
    
    if (tcp_server != nullptr) {
        delete tcp_server;
        tcp_server = nullptr;
    }
    
    if (eth_server != nullptr) {
        delete eth_server;
        eth_server = nullptr;
    }
    
    sessions.clear();
}

bool TunnelEngine::begin(const TunnelConfig &config) {
    this->config = config;
    
    // بارگذاری تنظیمات از NVS
    loadConfigFromNVS();
    
    // ثبت در لاگ
    logMessage("Tunnel Engine initializing...", "TunnelEngine");
    logMessage("Local port: " + String(config.local_port), "TunnelEngine");
    logMessage("Remote host: " + config.remote_host, "TunnelEngine");
    logMessage("Remote port: " + String(config.remote_port), "TunnelEngine");
    logMessage("Max sessions: " + String(config.max_sessions), "TunnelEngine");
    logMessage("Keepalive interval: " + String(config.keepalive_interval) + "ms", "TunnelEngine");
    logMessage("Watchdog timeout: " + String(config.watchdog_timeout) + "ms", "TunnelEngine");
    
    initialized = true;
    
    // اگر remote_host مشخص شده، به عنوان کلاینت شروع کن
    if (!config.remote_host.isEmpty()) {
        return beginClient();
    } else {
        // در غیر این صورت به عنوان سرور
        return beginServer();
    }
}

bool TunnelEngine::beginServer() {
    logMessage("Starting as TCP Server (Site)", "TunnelEngine");
    
    // ایجاد سرور TCP
    tcp_server = new WiFiServer(config.local_port);
    if (tcp_server == nullptr) {
        logMessage("Failed to create TCP server", "TunnelEngine");
        return false;
    }
    
    // شروع گوش دادن
    tcp_server->begin();
    tcp_server->setNoDelay(true); // غیرفعال کردن Nagle's algorithm
    
    // تغییر وضعیت به LISTENING
    setStatus(TUNNEL_LISTENING);
    
    logMessage("TCP Server started on port " + String(config.local_port), "TunnelEngine");
    return true;
}

bool TunnelEngine::beginClient() {
    logMessage("Starting as TCP Client (Home)", "TunnelEngine");
    
    if (config.remote_host.isEmpty()) {
        logMessage("Remote host not specified for client mode", "TunnelEngine");
        return false;
    }
    
    // تغییر وضعیت به CONNECTING
    setStatus(TUNNEL_CONNECTING);
    
    logMessage("TCP Client configured to connect to " + 
               config.remote_host + ":" + String(config.remote_port), "TunnelEngine");
    
    return true;
}

void TunnelEngine::update() {
    if (!initialized) return;
    
    unsigned long current_time = millis();
    
    // بروزرسانی بر اساس وضعیت
    switch (status) {
        case TUNNEL_LISTENING:
            updateServer();
            break;
            
        case TUNNEL_CONNECTING:
            updateClient();
            break;
            
        case TUNNEL_CONNECTED:
            if (tcp_server != nullptr) {
                updateServer();
            } else {
                updateClient();
            }
            break;
            
        case TUNNEL_RECONNECTING:
            handleReconnect();
            break;
            
        case TUNNEL_ERROR:
            handleErrorState();
            break;
            
        default:
            break;
    }
    
    // بررسی واچ‌داگ
    if (status == TUNNEL_CONNECTED) {
        checkWatchdog();
    }
    
    // ارسال کیپ‌الایو
    if (status == TUNNEL_CONNECTED && 
        current_time - last_keepalive_time >= config.keepalive_interval) {
        sendKeepalive();
        last_keepalive_time = current_time;
    }
    
    // بروزرسانی آمار
    if (status == TUNNEL_CONNECTED) {
        stats.connection_time = current_time - connection_start_time;
    }
}

void TunnelEngine::updateServer() {
    if (tcp_server == nullptr) return;
    
    // بررسی اتصال‌های جدید
    handleNewConnections();
    
    // پردازش داده‌های دریافتی
    processServerData();
    
    // بررسی وضعیت کلاینت‌ها
    checkServerClients();
    
    // بروزرسانی سشن‌ها
    updateSessions();
}

void TunnelEngine::updateClient() {
    if (config.remote_host.isEmpty()) return;
    
    // اگر در حال اتصال هستیم
    if (status == TUNNEL_CONNECTING) {
        maintainClientConnection();
    }
    
    // اگر متصل هستیم
    if (status == TUNNEL_CONNECTED) {
        processClientData();
    }
    
    // بروزرسانی سشن‌ها
    updateSessions();
}

bool TunnelEngine::connect() {
    if (config.remote_host.isEmpty()) {
        logMessage("Cannot connect: Remote host not specified", "TunnelEngine");
        return false;
    }
    
    logMessage("Connecting to " + config.remote_host + ":" + 
               String(config.remote_port), "TunnelEngine");
    
    setStatus(TUNNEL_CONNECTING);
    
    // ایجاد سشن اصلی
    if (sessions.empty()) {
        createSession();
    }
    
    // تلاش برای اتصال
    for (auto &session : sessions) {
        if (!session.active) {
            if (session.client.connect(config.remote_host.c_str(), config.remote_port)) {
                session.active = true;
                session.last_activity = millis();
                session.direction = DIRECTION_HOME_TO_SITE;
                
                logMessage("Connected to server successfully", "TunnelEngine");
                setStatus(TUNNEL_CONNECTED);
                
                connection_start_time = millis();
                last_watchdog_reset = millis();
                last_keepalive_time = millis();
                last_activity_time = millis();
                
                stats.total_sessions++;
                stats.last_connection_time = millis();
                
                // ذخیره در NVS
                saveConfigToNVS();
                
                return true;
            } else {
                logMessage("Connection failed", "TunnelEngine");
                handleError("Connection failed to " + config.remote_host);
            }
        }
    }
    
    return false;
}

bool TunnelEngine::disconnect() {
    logMessage("Disconnecting tunnel", "TunnelEngine");
    
    // بستن همه سشن‌ها
    for (auto &session : sessions) {
        if (session.active) {
            session.client.stop();
            session.active = false;
            
            logMessage("Session " + String(session.id) + " closed", "TunnelEngine");
        }
    }
    
    // اگر سرور هستیم، سرور را متوقف کن
    if (tcp_server != nullptr) {
        tcp_server->stop();
        logMessage("TCP Server stopped", "TunnelEngine");
    }
    
    setStatus(TUNNEL_DISCONNECTED);
    
    // آمار
    stats.active_sessions = 0;
    
    return true;
}

bool TunnelEngine::reconnect() {
    logMessage("Attempting to reconnect...", "TunnelEngine");
    
    disconnect();
    
    // افزایش شمارنده تلاش‌ها
    reconnect_attempts++;
    stats.reconnect_attempts++;
    
    if (reconnect_attempts > config.max_reconnect_attempts) {
        logMessage("Max reconnect attempts reached (" + 
                   String(config.max_reconnect_attempts) + ")", "TunnelEngine");
        handleError("Max reconnect attempts reached");
        return false;
    }
    
    // محاسبه تاخیر نمایی
    uint32_t delay_ms = 1000 * (1 << (reconnect_attempts - 1)); // 1, 2, 4, 8, 16 ثانیه
    delay_ms = min(delay_ms, 30000UL); // حداکثر 30 ثانیه
    
    logMessage("Reconnect attempt " + String(reconnect_attempts) + 
               ", waiting " + String(delay_ms) + "ms", "TunnelEngine");
    
    // تاخیر
    delay(delay_ms);
    
    // تلاش مجدد
    return connect();
}

int TunnelEngine::sendData(const uint8_t *data, size_t length, uint8_t session_id) {
    if (status != TUNNEL_CONNECTED) {
        logMessage("Cannot send data: Tunnel not connected", "TunnelEngine");
        return -1;
    }
    
    if (length == 0 || data == nullptr) {
        return 0;
    }
    
    int total_sent = 0;
    
    // اگر session_id مشخص شده باشد
    if (session_id > 0) {
        TunnelSession* session = getSession(session_id);
        if (session != nullptr && session->active) {
            int sent = sendToSession(*session, data, length);
            if (sent > 0) {
                session->bytes_sent += sent;
                stats.total_bytes_sent += sent;
                session->last_activity = millis();
                last_activity_time = millis();
                resetWatchdog();
            }
            total_sent = sent;
        }
    } else {
        // ارسال به همه سشن‌های فعال
        for (auto &session : sessions) {
            if (session.active) {
                int sent = sendToSession(session, data, length);
                if (sent > 0) {
                    session.bytes_sent += sent;
                    stats.total_bytes_sent += sent;
                    session.last_activity = millis();
                    total_sent += sent;
                }
            }
        }
        if (total_sent > 0) {
            last_activity_time = millis();
            resetWatchdog();
        }
    }
    
    if (debug_enabled && total_sent > 0) {
        logMessage("Sent " + String(total_sent) + " bytes", "TunnelEngine");
    }
    
    return total_sent;
}

int TunnelEngine::receiveData(uint8_t *buffer, size_t max_length, uint8_t session_id) {
    if (status != TUNNEL_CONNECTED && status != TUNNEL_LISTENING) {
        return -1;
    }
    
    int total_received = 0;
    
    // اگر session_id مشخص شده باشد
    if (session_id > 0) {
        TunnelSession* session = getSession(session_id);
        if (session != nullptr && session->active) {
            int received = receiveFromSession(*session, buffer, max_length);
            if (received > 0) {
                session->bytes_received += received;
                stats.total_bytes_received += received;
                session->last_activity = millis();
                last_activity_time = millis();
                resetWatchdog();
                
                // فراخوانی callback
                if (data_received_callback && received > 0) {
                    data_received_callback(session_id, buffer, received);
                }
            }
            total_received = received;
        }
    } else {
        // دریافت از اولین سشن فعال
        for (auto &session : sessions) {
            if (session.active) {
                int received = receiveFromSession(session, buffer, max_length);
                if (received > 0) {
                    session.bytes_received += received;
                    stats.total_bytes_received += received;
                    session.last_activity = millis();
                    last_activity_time = millis();
                    resetWatchdog();
                    
                    // فراخوانی callback
                    if (data_received_callback && received > 0) {
                        data_received_callback(session.id, buffer, received);
                    }
                    
                    total_received = received;
                    break;
                }
            }
        }
    }
    
    if (debug_enabled && total_received > 0) {
        logMessage("Received " + String(total_received) + " bytes", "TunnelEngine");
    }
    
    return total_received;
}

int TunnelEngine::sendString(const String &data, uint8_t session_id) {
    return sendData((const uint8_t*)data.c_str(), data.length(), session_id);
}

String TunnelEngine::receiveString(uint8_t session_id, size_t max_length) {
    uint8_t buffer[max_length];
    int received = receiveData(buffer, max_length - 1, session_id);
    
    if (received > 0) {
        buffer[received] = 0; // Null-terminate
        return String((char*)buffer);
    }
    
    return "";
}

bool TunnelEngine::createSession() {
    if (sessions.size() >= config.max_sessions) {
        logMessage("Cannot create session: Max sessions reached (" + 
                   String(config.max_sessions) + ")", "TunnelEngine");
        return false;
    }
    
    TunnelSession new_session;
    new_session.id = findFreeSessionId();
    new_session.active = false;
    new_session.last_activity = millis();
    new_session.bytes_sent = 0;
    new_session.bytes_received = 0;
    new_session.direction = DIRECTION_UNKNOWN;
    new_session.is_ethernet = false;
    
    sessions.push_back(new_session);
    
    logMessage("Session " + String(new_session.id) + " created", "TunnelEngine");
    
    // فراخوانی callback
    if (session_change_callback) {
        session_change_callback(new_session.id, true);
    }
    
    stats.total_sessions++;
    stats.active_sessions = getActiveSessionCount();
    
    return true;
}

bool TunnelEngine::closeSession(uint8_t session_id) {
    for (auto it = sessions.begin(); it != sessions.end(); ++it) {
        if (it->id == session_id) {
            if (it->active) {
                it->client.stop();
                logMessage("Session " + String(session_id) + " closed", "TunnelEngine");
            }
            
            // فراخوانی callback
            if (session_change_callback) {
                session_change_callback(session_id, false);
            }
            
            sessions.erase(it);
            
            stats.active_sessions = getActiveSessionCount();
            return true;
        }
    }
    
    logMessage("Session " + String(session_id) + " not found", "TunnelEngine");
    return false;
}

bool TunnelEngine::isSessionActive(uint8_t session_id) {
    TunnelSession* session = getSession(session_id);
    return (session != nullptr && session->active);
}

uint8_t TunnelEngine::getActiveSessionCount() {
    uint8_t count = 0;
    for (const auto &session : sessions) {
        if (session.active) {
            count++;
        }
    }
    return count;
}

void TunnelEngine::setConfig(const TunnelConfig &config) {
    this->config = config;
    saveConfigToNVS();
    logMessage("Configuration updated", "TunnelEngine");
}

String TunnelEngine::getStatusString() const {
    return statusToString(status);
}

String TunnelEngine::getStatsJSON() const {
    DynamicJsonDocument doc(2048);
    
    doc["status"] = getStatusString();
    doc["status_code"] = (int)status;
    doc["active_sessions"] = stats.active_sessions;
    doc["total_sessions"] = stats.total_sessions;
    doc["bytes_sent"] = stats.total_bytes_sent;
    doc["bytes_received"] = stats.total_bytes_received;
    doc["connection_time_ms"] = stats.connection_time;
    doc["reconnect_attempts"] = stats.reconnect_attempts;
    doc["total_errors"] = stats.total_errors;
    
    // اطلاعات سشن‌ها
    JsonArray sessions_array = doc.createNestedArray("sessions");
    for (const auto &session : sessions) {
        JsonObject session_obj = sessions_array.createNestedObject();
        session_obj["id"] = session.id;
        session_obj["active"] = session.active;
        session_obj["bytes_sent"] = session.bytes_sent;
        session_obj["bytes_received"] = session.bytes_received;
        session_obj["last_activity"] = session.last_activity;
        session_obj["direction"] = session.direction;
        session_obj["is_ethernet"] = session.is_ethernet;
    }
    
    // تنظیمات
    JsonObject config_obj = doc.createNestedObject("config");
    config_obj["local_port"] = config.local_port;
    config_obj["remote_port"] = config.remote_port;
    config_obj["remote_host"] = config.remote_host;
    config_obj["max_sessions"] = config.max_sessions;
    config_obj["keepalive_interval_ms"] = config.keepalive_interval;
    config_obj["watchdog_timeout_ms"] = config.watchdog_timeout;
    config_obj["tcp_passthrough"] = config.tcp_passthrough;
    config_obj["auto_reconnect"] = config.auto_reconnect;
    config_obj["max_reconnect_attempts"] = config.max_reconnect_attempts;
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

TunnelEngine::TunnelSession TunnelEngine::getSessionInfo(uint8_t session_id) {
    TunnelSession* session = getSession(session_id);
    if (session != nullptr) {
        return *session;
    }
    
    // بازگشت سشن خالی اگر پیدا نشد
    return TunnelSession();
}

void TunnelEngine::sendKeepalive() {
    if (status != TUNNEL_CONNECTED) return;
    
    const uint8_t keepalive_packet[] = {0x00, 0x00, 0x00, 0x00}; // پکت ساده کیپ‌الایو
    sendData(keepalive_packet, sizeof(keepalive_packet));
    
    if (debug_enabled) {
        logMessage("Keepalive sent", "TunnelEngine");
    }
}

void TunnelEngine::resetWatchdog() {
    last_watchdog_reset = millis();
}

bool TunnelEngine::isWatchdogExpired() const {
    if (status != TUNNEL_CONNECTED) return false;
    
    unsigned long current_time = millis();
    return (current_time - last_watchdog_reset) >= config.watchdog_timeout;
}

void TunnelEngine::handleError(const String &error_message) {
    logMessage("Error: " + error_message, "TunnelEngine");
    
    stats.total_errors++;
    
    if (config.auto_reconnect && status == TUNNEL_CONNECTED) {
        setStatus(TUNNEL_RECONNECTING);
        logMessage("Auto-reconnect enabled, attempting to reconnect...", "TunnelEngine");
    } else {
        setStatus(TUNNEL_ERROR);
    }
}

void TunnelEngine::clearErrors() {
    stats.total_errors = 0;
    logMessage("Error counter cleared", "TunnelEngine");
}

void TunnelEngine::setStatusChangeCallback(StatusChangeCallback callback) {
    status_change_callback = callback;
}

void TunnelEngine::setDataReceivedCallback(DataReceivedCallback callback) {
    data_received_callback = callback;
}

void TunnelEngine::setLogCallback(LogCallback callback) {
    log_callback = callback;
}

void TunnelEngine::setSessionChangeCallback(SessionChangeCallback callback) {
    session_change_callback = callback;
}

void TunnelEngine::runSelfTest() {
    logMessage("Running self-test...", "TunnelEngine");
    
    // تست اتصال محلی
    if (tcp_server != nullptr) {
        logMessage("TCP Server test: PASS", "TunnelEngine");
    } else {
        logMessage("TCP Server test: FAIL - Not initialized", "TunnelEngine");
    }
    
    // تست سشن‌ها
    logMessage("Session test: " + String(sessions.size()) + " sessions", "TunnelEngine");
    
    // تست وضعیت
    logMessage("Status test: " + getStatusString(), "TunnelEngine");
    
    logMessage("Self-test completed", "TunnelEngine");
}

void TunnelEngine::handleNewConnections() {
    if (tcp_server == nullptr) return;
    
    if (tcp_server->hasClient()) {
        WiFiClient new_client = tcp_server->available();
        
        if (new_client) {
            // پیدا کردن سشن غیرفعال یا ایجاد جدید
            TunnelSession* free_session = nullptr;
            for (auto &session : sessions) {
                if (!session.active) {
                    free_session = &session;
                    break;
                }
            }
            
            if (free_session == nullptr && sessions.size() < config.max_sessions) {
                createSession();
                if (!sessions.empty()) {
                    free_session = &sessions.back();
                }
            }
            
            if (free_session != nullptr) {
                free_session->client = new_client;
                free_session->active = true;
                free_session->last_activity = millis();
                free_session->direction = DIRECTION_SITE_TO_HOME;
                free_session->is_ethernet = false;
                
                new_client.setNoDelay(true);
                
                logMessage("New client connected, assigned to session " + 
                           String(free_session->id), "TunnelEngine");
                
                // اگر اولین اتصال است، وضعیت را تغییر بده
                if (status == TUNNEL_LISTENING) {
                    setStatus(TUNNEL_CONNECTED);
                    connection_start_time = millis();
                }
                
                stats.active_sessions = getActiveSessionCount();
                
                // فراخوانی callback
                if (session_change_callback) {
                    session_change_callback(free_session->id, true);
                }
            } else {
                logMessage("Max sessions reached, rejecting new connection", "TunnelEngine");
                new_client.stop();
            }
        }
    }
}

void TunnelEngine::processServerData() {
    for (auto &session : sessions) {
        if (session.active && session.client.connected()) {
            while (session.client.available()) {
                uint8_t buffer[256];
                int bytes_read = session.client.read(buffer, sizeof(buffer));
                
                if (bytes_read > 0) {
                    session.bytes_received += bytes_read;
                    stats.total_bytes_received += bytes_read;
                    session.last_activity = millis();
                    last_activity_time = millis();
                    resetWatchdog();
                    
                    // اگر TCP Passthrough فعال است، داده را به سایر سشن‌ها فوروارد کن
                    if (config.tcp_passthrough) {
                        for (auto &other_session : sessions) {
                            if (other_session.active && other_session.id != session.id) {
                                sendToSession(other_session, buffer, bytes_read);
                            }
                        }
                    }
                    
                    // فراخوانی callback
                    if (data_received_callback) {
                        data_received_callback(session.id, buffer, bytes_read);
                    }
                    
                    if (debug_enabled) {
                        logMessage("Server received " + String(bytes_read) + 
                                   " bytes from session " + String(session.id), "TunnelEngine");
                    }
                }
            }
        }
    }
}

void TunnelEngine::checkServerClients() {
    for (auto &session : sessions) {
        if (session.active && !session.client.connected()) {
            logMessage("Session " + String(session.id) + " disconnected", "TunnelEngine");
            session.active = false;
            session.client.stop();
            
            stats.active_sessions = getActiveSessionCount();
            
            // فراخوانی callback
            if (session_change_callback) {
                session_change_callback(session.id, false);
            }
            
            // اگر هیچ سشن فعالی نمانده، به حالت LISTENING برگرد
            if (getActiveSessionCount() == 0 && status == TUNNEL_CONNECTED) {
                setStatus(TUNNEL_LISTENING);
                logMessage("All clients disconnected, returning to listening mode", "TunnelEngine");
            }
        }
    }
}

void TunnelEngine::maintainClientConnection() {
    if (config.remote_host.isEmpty()) return;
    
    // اگر سشن فعالی نداریم، ایجاد کن
    if (sessions.empty()) {
        createSession();
    }
    
    // تلاش برای اتصال
    for (auto &session : sessions) {
        if (!session.active) {
            logMessage("Attempting to connect to server...", "TunnelEngine");
            
            if (session.client.connect(config.remote_host.c_str(), config.remote_port)) {
                session.active = true;
                session.last_activity = millis();
                session.direction = DIRECTION_HOME_TO_SITE;
                session.client.setNoDelay(true);
                
                setStatus(TUNNEL_CONNECTED);
                connection_start_time = millis();
                last_watchdog_reset = millis();
                last_keepalive_time = millis();
                last_activity_time = millis();
                
                stats.active_sessions = getActiveSessionCount();
                stats.last_connection_time = millis();
                
                logMessage("Connected to server successfully", "TunnelEngine");
                
                // فراخوانی callback
                if (session_change_callback) {
                    session_change_callback(session.id, true);
                }
                
                // بازنشانی شمارنده تلاش‌ها
                reconnect_attempts = 0;
                
                return;
            } else {
                logMessage("Connection failed, will retry...", "TunnelEngine");
                handleError("Connection to server failed");
            }
        }
    }
}

void TunnelEngine::processClientData() {
    for (auto &session : sessions) {
        if (session.active && session.client.connected()) {
            while (session.client.available()) {
                uint8_t buffer[256];
                int bytes_read = session.client.read(buffer, sizeof(buffer));
                
                if (bytes_read > 0) {
                    session.bytes_received += bytes_read;
                    stats.total_bytes_received += bytes_read;
                    session.last_activity = millis();
                    last_activity_time = millis();
                    resetWatchdog();
                    
                    // فراخوانی callback
                    if (data_received_callback) {
                        data_received_callback(session.id, buffer, bytes_read);
                    }
                    
                    if (debug_enabled) {
                        logMessage("Client received " + String(bytes_read) + 
                                   " bytes from server", "TunnelEngine");
                    }
                }
            }
        }
    }
}

void TunnelEngine::updateSessions() {
    for (auto &session : sessions) {
        // بررسی تایم‌اوت سشن‌های غیرفعال
        if (!session.active && session.last_activity > 0) {
            unsigned long inactive_time = millis() - session.last_activity;
            if (inactive_time > 300000) { // 5 دقیقه
                logMessage("Session " + String(session.id) + " inactive for too long, removing", "TunnelEngine");
                closeSession(session.id);
            }
        }
    }
}

void TunnelEngine::cleanupInactiveSessions() {
    auto it = sessions.begin();
    while (it != sessions.end()) {
        if (!it->active && (millis() - it->last_activity > 300000)) {
            logMessage("Cleaning up inactive session " + String(it->id), "TunnelEngine");
            it = sessions.erase(it);
        } else {
            ++it;
        }
    }
}

void TunnelEngine::sendKeepaliveToSessions() {
    for (auto &session : sessions) {
        if (session.active) {
            sendKeepalive();
        }
    }
}

void TunnelEngine::checkWatchdog() {
    if (isWatchdogExpired()) {
        logMessage("Watchdog timeout! No activity for " + 
                   String(config.watchdog_timeout) + "ms", "TunnelEngine");
        handleError("Watchdog timeout");
    }
}

TunnelEngine::TunnelSession* TunnelEngine::getSession(uint8_t session_id) {
    for (auto &session : sessions) {
        if (session.id == session_id) {
            return &session;
        }
    }
    return nullptr;
}

uint8_t TunnelEngine::findFreeSessionId() {
    for (uint8_t id = 1; id <= 255; id++) {
        bool id_used = false;
        for (const auto &session : sessions) {
            if (session.id == id) {
                id_used = true;
                break;
            }
        }
        if (!id_used) {
            return id;
        }
    }
    return 0; // هیچ ID آزادی پیدا نشد
}

void TunnelEngine::updateSessionActivity(uint8_t session_id) {
    TunnelSession* session = getSession(session_id);
    if (session != nullptr) {
        session->last_activity = millis();
    }
}

void TunnelEngine::logMessage(const String &message, const String &source) {
    String full_message = "[" + source + "] " + message;
    
    // استفاده از LogManager
    logManager.info(message, source);
    
    // فراخوانی Log Callback
    if (log_callback) {
        log_callback(full_message);
    }
    
    // چاپ در سریال اگر دیباگ فعال باشد
    if (debug_enabled) {
        Serial.println(full_message);
    }
}

bool TunnelEngine::setupServer() {
    // قبلاً در beginServer انجام شده
    return true;
}

bool TunnelEngine::setupClient() {
    // قبلاً در beginClient انجام شده
    return true;
}

int TunnelEngine::sendToSession(TunnelSession &session, const uint8_t *data, size_t length) {
    if (!session.active) return -1;
    
    size_t bytes_sent = 0;
    
    if (session.is_ethernet) {
        // ارسال از طریق Ethernet
        // (اگر از EthernetClient استفاده می‌کنیم)
    } else {
        // ارسال از طریق WiFi
        bytes_sent = session.client.write(data, length);
    }
    
    return bytes_sent;
}

int TunnelEngine::receiveFromSession(TunnelSession &session, uint8_t *buffer, size_t max_length) {
    if (!session.active) return -1;
    
    int bytes_received = 0;
    
    if (session.is_ethernet) {
        // دریافت از طریق Ethernet
        // (اگر از EthernetClient استفاده می‌کنیم)
    } else {
        // دریافت از طریق WiFi
        if (session.client.available()) {
            bytes_received = session.client.read(buffer, max_length);
        }
    }
    
    return bytes_received;
}

void TunnelEngine::handleReconnect() {
    if (!config.auto_reconnect) {
        setStatus(TUNNEL_ERROR);
        return;
    }
    
    unsigned long current_time = millis();
    
    // بررسی زمان مناسب برای تلاش مجدد
    if (current_time - last_reconnect_attempt >= 5000) { // هر 5 ثانیه
        last_reconnect_attempt = current_time;
        
        logMessage("Reconnect attempt " + String(reconnect_attempts + 1) + 
                   " of " + String(config.max_reconnect_attempts), "TunnelEngine");
        
        if (connect()) {
            logMessage("Reconnect successful", "TunnelEngine");
            reconnect_attempts = 0;
        } else {
            reconnect_attempts++;
            
            if (reconnect_attempts >= config.max_reconnect_attempts) {
                logMessage("Max reconnect attempts reached", "TunnelEngine");
                setStatus(TUNNEL_ERROR);
            }
        }
    }
}

void TunnelEngine::handleErrorState() {
    // در حالت خطا می‌توانیم لاگ بگیریم یا اقدامات خاصی انجام دهیم
    unsigned long error_duration = millis() - last_activity_time;
    
    if (error_duration > 30000 && config.auto_reconnect) { // بعد از 30 ثانیه
        logMessage("Attempting recovery from error state", "TunnelEngine");
        setStatus(TUNNEL_RECONNECTING);
    }
}

void TunnelEngine::setStatus(TunnelStatus new_status) {
    if (status == new_status) return;
    
    previous_status = status;
    status = new_status;
    
    logMessage("Status changed: " + statusToString(previous_status) + 
               " -> " + statusToString(status), "TunnelEngine");
    
    // فراخوانی callback
    if (status_change_callback) {
        status_change_callback(previous_status, status);
    }
    
    // به‌روزرسانی آمار
    stats.current_status = status;
}

String TunnelEngine::statusToString(TunnelStatus status) const {
    switch (status) {
        case TUNNEL_DISCONNECTED: return "DISCONNECTED";
        case TUNNEL_CONNECTING: return "CONNECTING";
        case TUNNEL_CONNECTED: return "CONNECTED";
        case TUNNEL_ERROR: return "ERROR";
        case TUNNEL_RECONNECTING: return "RECONNECTING";
        case TUNNEL_LISTENING: return "LISTENING";
        default: return "UNKNOWN";
    }
}

void TunnelEngine::loadConfigFromNVS() {
    TunnelConfig saved_config;
    
    saved_config.local_port = nvsManager.readInt("tunnel_local_port", config.local_port);
    saved_config.remote_port = nvsManager.readInt("tunnel_remote_port", config.remote_port);
    saved_config.remote_host = nvsManager.readString("tunnel_remote_host", config.remote_host);
    saved_config.max_sessions = nvsManager.readInt("tunnel_max_sessions", config.max_sessions);
    saved_config.keepalive_interval = nvsManager.readInt("tunnel_keepalive", config.keepalive_interval);
    saved_config.watchdog_timeout = nvsManager.readInt("tunnel_watchdog", config.watchdog_timeout);
    saved_config.tcp_passthrough = nvsManager.readBool("tunnel_passthrough", config.tcp_passthrough);
    saved_config.auto_reconnect = nvsManager.readBool("tunnel_auto_reconnect", config.auto_reconnect);
    saved_config.max_reconnect_attempts = nvsManager.readInt("tunnel_max_reconnects", config.max_reconnect_attempts);
    
    config = saved_config;
    
    logMessage("Configuration loaded from NVS", "TunnelEngine");
}

void TunnelEngine::saveConfigToNVS() {
    nvsManager.saveInt("tunnel_local_port", config.local_port);
    nvsManager.saveInt("tunnel_remote_port", config.remote_port);
    nvsManager.saveString("tunnel_remote_host", config.remote_host);
    nvsManager.saveInt("tunnel_max_sessions", config.max_sessions);
    nvsManager.saveInt("tunnel_keepalive", config.keepalive_interval);
    nvsManager.saveInt("tunnel_watchdog", config.watchdog_timeout);
    nvsManager.saveBool("tunnel_passthrough", config.tcp_passthrough);
    nvsManager.saveBool("tunnel_auto_reconnect", config.auto_reconnect);
    nvsManager.saveInt("tunnel_max_reconnects", config.max_reconnect_attempts);
    
    logMessage("Configuration saved to NVS", "TunnelEngine");
}