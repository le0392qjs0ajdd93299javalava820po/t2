#include "home_tunnel.h"
#include "home_config.h"
#include "log_manager.h"
#include "led_controller.h"
#include "state_machine.h"
#include <ArduinoJson.h>

HomeTunnel::HomeTunnel() : 
    status(TUNNEL_DISCONNECTED),
    previous_status(TUNNEL_DISCONNECTED),
    tunnel_engine(nullptr),
    data_buffer(nullptr),
    buffer_size(0),
    buffer_index(0),
    connection_attempts(0),
    last_connection_attempt(0),
    last_activity_time(0),
    last_keepalive_time(0),
    initialized(false),
    auto_start(true) {
    
    // مقداردهی اولیه آمار
    stats = TunnelStats();
}

HomeTunnel::~HomeTunnel() {
    disconnect();
    
    if (tunnel_engine != nullptr) {
        delete tunnel_engine;
        tunnel_engine = nullptr;
    }
    
    if (data_buffer != nullptr) {
        delete[] data_buffer;
        data_buffer = nullptr;
    }
}

bool HomeTunnel::begin(const HomeConfig::TunnelConfig& config) {
    if (initialized) {
        logManager.warning("HomeTunnel already initialized", "HomeTunnel");
        return true;
    }
    
    this->config = config;
    
    logManager.info("Initializing Home Tunnel...", "HomeTunnel");
    logManager.info("Site Host: " + config.site_host, "HomeTunnel");
    logManager.info("Site Port: " + String(config.site_port), "HomeTunnel");
    logManager.info("Local Port: " + String(config.local_port), "HomeTunnel");
    logManager.info("Max Sessions: " + String(config.max_sessions), "HomeTunnel");
    
    // ایجاد TunnelEngine
    tunnel_engine = new TunnelEngine();
    if (tunnel_engine == nullptr) {
        logManager.error("Failed to create TunnelEngine", "HomeTunnel");
        return false;
    }
    
    // پیکربندی TunnelEngine
    TunnelEngine::TunnelConfig engine_config;
    engine_config.local_port = config.local_port;
    engine_config.remote_port = config.site_port;
    engine_config.remote_host = config.site_host;
    engine_config.max_sessions = config.max_sessions;
    engine_config.keepalive_interval = config.keepalive_interval;
    engine_config.watchdog_timeout = config.watchdog_timeout;
    engine_config.tcp_passthrough = config.tcp_passthrough;
    engine_config.auto_reconnect = config.auto_reconnect;
    engine_config.max_reconnect_attempts = config.max_reconnect_attempts;
    
    if (!tunnel_engine->begin(engine_config)) {
        logManager.error("Failed to initialize TunnelEngine", "HomeTunnel");
        return false;
    }
    
    // تنظیم callback‌ها
    tunnel_engine->setStatusChangeCallback([this](TunnelEngine::TunnelStatus old_status, 
                                                 TunnelEngine::TunnelStatus new_status) {
        onTunnelStatusChanged(old_status, new_status);
    });
    
    tunnel_engine->setDataReceivedCallback([this](uint8_t session_id, const uint8_t* data, size_t len) {
        onDataReceived(session_id, data, len);
    });
    
    tunnel_engine->setLogCallback([this](const String& message) {
        logManager.debug("[TunnelEngine] " + message, "HomeTunnel");
    });
    
    // تخصیص بافر داده
    buffer_size = config.buffer_size;
    data_buffer = new uint8_t[buffer_size];
    if (data_buffer == nullptr) {
        logManager.error("Failed to allocate data buffer", "HomeTunnel");
        return false;
    }
    
    // بارگذاری تنظیمات ذخیره شده
    loadSavedConfig();
    
    initialized = true;
    status = TUNNEL_DISCONNECTED;
    stats.start_time = millis();
    
    logManager.info("Home Tunnel initialized successfully", "HomeTunnel");
    return true;
}

void HomeTunnel::update() {
    if (!initialized || tunnel_engine == nullptr) return;
    
    unsigned long current_time = millis();
    
    // به‌روزرسانی TunnelEngine
    tunnel_engine->update();
    
    // مدیریت وضعیت تونل
    switch (status) {
        case TUNNEL_DISCONNECTED:
            handleDisconnected(current_time);
            break;
            
        case TUNNEL_CONNECTING:
            handleConnecting(current_time);
            break;
            
        case TUNNEL_CONNECTED:
            handleConnected(current_time);
            break;
            
        case TUNNEL_ERROR:
            handleError(current_time);
            break;
            
        case TUNNEL_RECONNECTING:
            handleReconnecting(current_time);
            break;
            
        default:
            break;
    }
    
    // پردازش بافر داده
    processDataBuffer();
    
    // به‌روزرسانی آمار
    updateStats(current_time);
    
    // بررسی تایم‌اوت‌ها
    checkTimeouts(current_time);
}

void HomeTunnel::connect() {
    if (!initialized || tunnel_engine == nullptr) {
        logManager.error("Tunnel not initialized", "HomeTunnel");
        return;
    }
    
    if (config.site_host.isEmpty()) {
        logManager.error("Site host not configured", "HomeTunnel");
        setStatus(TUNNEL_ERROR);
        return;
    }
    
    if (status == TUNNEL_CONNECTED) {
        logManager.debug("Already connected to tunnel", "HomeTunnel");
        return;
    }
    
    logManager.info("Connecting to site tunnel...", "HomeTunnel");
    logManager.info("Target: " + config.site_host + ":" + 
                   String(config.site_port), "HomeTunnel");
    
    connection_attempts++;
    last_connection_attempt = millis();
    
    // تغییر LED به حالت اتصال
    ledController.setPatternConnecting();
    
    // تلاش برای اتصال
    bool success = tunnel_engine->connect();
    
    if (success) {
        handleConnectionSuccess();
    } else {
        handleConnectionFailure();
    }
}

void HomeTunnel::disconnect() {
    if (!initialized || tunnel_engine == nullptr) {
        return;
    }
    
    logManager.info("Disconnecting tunnel...", "HomeTunnel");
    
    tunnel_engine->disconnect();
    
    connection_attempts = 0;
    setStatus(TUNNEL_DISCONNECTED);
    
    logManager.info("Tunnel disconnected", "HomeTunnel");
    ledController.setLoggedInMode();
}

void HomeTunnel::reconnect() {
    logManager.info("Reconnecting tunnel...", "HomeTunnel");
    disconnect();
    delay(2000);
    connect();
}

void HomeTunnel::handleDisconnected(unsigned long current_time) {
    // اگر auto_start فعال است و زمان مناسب رسیده
    if (auto_start && (current_time - last_connection_attempt > config.reconnect_delay)) {
        if (connection_attempts < config.max_reconnect_attempts) {
            connect();
        } else {
            logManager.warning("Max reconnection attempts reached", "HomeTunnel");
            setStatus(TUNNEL_ERROR);
        }
    }
}

void HomeTunnel::handleConnecting(unsigned long current_time) {
    // بررسی تایم‌اوت اتصال
    if (current_time - last_connection_attempt > CONNECTION_TIMEOUT) {
        logManager.warning("Tunnel connection timeout", "HomeTunnel");
        setStatus(TUNNEL_DISCONNECTED);
    }
}

void HomeTunnel::handleConnected(unsigned long current_time) {
    // بررسی فعالیت
    if (current_time - last_activity_time > INACTIVITY_TIMEOUT) {
        // اگر هیچ فعالیتی نبود، keepalive بفرست
        sendKeepalive();
    }
    
    // بررسی keepalive
    if (current_time - last_keepalive_time > config.keepalive_interval) {
        sendKeepalive();
        last_keepalive_time = current_time;
    }
    
    // بررسی وضعیت TunnelEngine
    if (!tunnel_engine->isConnected()) {
        logManager.warning("TunnelEngine reports disconnected", "HomeTunnel");
        setStatus(TUNNEL_DISCONNECTED);
    }
}

void HomeTunnel::handleError(unsigned long current_time) {
    // بعد از مدتی از حالت خطا خارج شو
    if (current_time - last_connection_attempt > ERROR_RETRY_DELAY) {
        logManager.info("Retrying after error...", "HomeTunnel");
        connection_attempts = 0;
        setStatus(TUNNEL_DISCONNECTED);
    }
}

void HomeTunnel::handleReconnecting(unsigned long current_time) {
    // مدیریت منطق اتصال مجدد
    if (current_time - last_connection_attempt > config.reconnect_delay) {
        connect();
    }
}

void HomeTunnel::handleConnectionSuccess() {
    connection_attempts = 0;
    
    logManager.info("Tunnel connected successfully!", "HomeTunnel");
    logManager.info("Session ID: " + String(getSessionId()), "HomeTunnel");
    
    setStatus(TUNNEL_CONNECTED);
    last_activity_time = millis();
    last_keepalive_time = millis();
    
    // تغییر LED به حالت متصل
    ledController.setTunnelActiveMode();
    
    // ذخیره اطلاعات اتصال
    saveConnectionInfo();
    
    // رویداد اتصال موفق
    onConnected();
}

void HomeTunnel::handleConnectionFailure() {
    logManager.warning("Tunnel connection failed (Attempt " + 
                      String(connection_attempts) + ")", "HomeTunnel");
    
    if (connection_attempts >= config.max_reconnect_attempts) {
        logManager.error("Max connection attempts reached", "HomeTunnel");
        setStatus(TUNNEL_ERROR);
        ledController.setErrorMode();
        
        // رویداد خطای اتصال
        onConnectionFailed();
    } else {
        setStatus(TUNNEL_RECONNECTING);
    }
}

int HomeTunnel::sendData(const uint8_t* data, size_t length) {
    if (!isConnected() || tunnel_engine == nullptr) {
        return -1;
    }
    
    int bytes_sent = tunnel_engine->sendData(data, length);
    
    if (bytes_sent > 0) {
        last_activity_time = millis();
        stats.bytes_sent += bytes_sent;
        stats.packets_sent++;
        
        // فعال‌سازی LED
        ledController.onDataTransmitted();
        
        logManager.debug("Sent " + String(bytes_sent) + " bytes", "HomeTunnel");
    }
    
    return bytes_sent;
}

int HomeTunnel::receiveData(uint8_t* buffer, size_t max_length) {
    if (!isConnected() || tunnel_engine == nullptr) {
        return -1;
    }
    
    int bytes_received = tunnel_engine->receiveData(buffer, max_length);
    
    if (bytes_received > 0) {
        last_activity_time = millis();
        stats.bytes_received += bytes_received;
        stats.packets_received++;
        
        // فعال‌سازی LED
        ledController.onDataReceived();
        
        logManager.debug("Received " + String(bytes_received) + " bytes", "HomeTunnel");
    }
    
    return bytes_received;
}

int HomeTunnel::sendString(const String& data) {
    return sendData((const uint8_t*)data.c_str(), data.length());
}

String HomeTunnel::receiveString(size_t max_length) {
    uint8_t buffer[max_length];
    int received = receiveData(buffer, max_length - 1);
    
    if (received > 0) {
        buffer[received] = 0;
        return String((char*)buffer);
    }
    
    return "";
}

void HomeTunnel::queueData(const uint8_t* data, size_t length) {
    // صف‌بندی داده برای ارسال
    if (buffer_index + length <= buffer_size) {
        memcpy(data_buffer + buffer_index, data, length);
        buffer_index += length;
        stats.bytes_queued += length;
    } else {
        logManager.warning("Data buffer overflow", "HomeTunnel");
        stats.buffer_overflows++;
    }
}

void HomeTunnel::processDataBuffer() {
    // پردازش و ارسال داده‌های صف‌بندی شده
    if (buffer_index > 0 && isConnected()) {
        int sent = sendData(data_buffer, buffer_index);
        if (sent > 0) {
            // جابجایی داده‌های باقی‌مانده
            if (sent < buffer_index) {
                memmove(data_buffer, data_buffer + sent, buffer_index - sent);
            }
            buffer_index -= sent;
            stats.bytes_processed += sent;
        }
    }
}

void HomeTunnel::sendKeepalive() {
    if (!isConnected() || tunnel_engine == nullptr) {
        return;
    }
    
    tunnel_engine->sendKeepalive();
    stats.keepalives_sent++;
    last_keepalive_time = millis();
    
    logManager.debug("Keepalive sent", "HomeTunnel");
}

void HomeTunnel::checkTimeouts(unsigned long current_time) {
    // بررسی watchdog
    if (isConnected() && tunnel_engine->isWatchdogExpired()) {
        logManager.warning("Tunnel watchdog timeout", "HomeTunnel");
        stats.watchdog_timeouts++;
        
        if (config.auto_reconnect) {
            reconnect();
        } else {
            disconnect();
        }
    }
}

void HomeTunnel::setStatus(TunnelStatus new_status) {
    if (status == new_status) return;
    
    previous_status = status;
    status = new_status;
    
    logManager.info("Tunnel status changed: " + getStatusString(previous_status) + 
                   " -> " + getStatusString(status), "HomeTunnel");
    
    // ثبت تغییر وضعیت
    stats.status_changes++;
    
    // به‌روزرسانی زمان‌ها
    unsigned long now = millis();
    if (previous_status < TUNNEL_STATUS_COUNT) {
        stats.status_durations[previous_status] += (now - last_status_change);
    }
    last_status_change = now;
    
    // رویداد تغییر وضعیت
    onStatusChanged(previous_status, status);
    
    // ارسال event به State Machine
    sendStateMachineEvent();
}

void HomeTunnel::sendStateMachineEvent() {
    // ارسال event مربوطه به State Machine
    switch (status) {
        case TUNNEL_CONNECTED:
            // ارسال EVENT_TUNNEL_CONNECTED
            break;
        case TUNNEL_DISCONNECTED:
            // ارسال EVENT_TUNNEL_DISCONNECTED
            break;
        case TUNNEL_ERROR:
            // ارسال EVENT_TUNNEL_ERROR
            break;
        default:
            break;
    }
}

void HomeTunnel::onTunnelStatusChanged(TunnelEngine::TunnelStatus old_status, 
                                       TunnelEngine::TunnelStatus new_status) {
    // نگاشت وضعیت TunnelEngine به وضعیت داخلی
    switch (new_status) {
        case TunnelEngine::TUNNEL_DISCONNECTED:
            setStatus(TUNNEL_DISCONNECTED);
            break;
        case TunnelEngine::TUNNEL_CONNECTING:
            setStatus(TUNNEL_CONNECTING);
            break;
        case TunnelEngine::TUNNEL_CONNECTED:
            setStatus(TUNNEL_CONNECTED);
            break;
        case TunnelEngine::TUNNEL_ERROR:
            setStatus(TUNNEL_ERROR);
            break;
        case TunnelEngine::TUNNEL_RECONNECTING:
            setStatus(TUNNEL_RECONNECTING);
            break;
        default:
            break;
    }
}

void HomeTunnel::onDataReceived(uint8_t session_id, const uint8_t* data, size_t len) {
    // پردازش داده دریافتی
    logManager.debug("Data received: " + String(len) + 
                    " bytes (Session: " + String(session_id) + ")", "HomeTunnel");
    
    // افزایش آمار
    stats.packets_received++;
    stats.bytes_received += len;
    
    // فعال‌سازی LED
    ledController.onDataReceived();
    
    // رویداد دریافت داده
    onDataReceivedEvent(data, len);
    
    // اگر callback تنظیم شده، فراخوانی کن
    if (data_callback) {
        data_callback(session_id, data, len);
    }
}

void HomeTunnel::updateStats(unsigned long current_time) {
    if (isConnected()) {
        stats.connected_time += (current_time - last_update_time);
    } else {
        stats.disconnected_time += (current_time - last_update_time);
    }
    
    stats.uptime = current_time - stats.start_time;
    
    // به‌روزرسانی آمار از TunnelEngine
    if (tunnel_engine != nullptr) {
        TunnelEngine::TunnelStats engine_stats = tunnel_engine->getStats();
        stats.active_sessions = engine_stats.active_sessions;
        stats.total_sessions = engine_stats.total_sessions;
    }
    
    last_update_time = current_time;
}

void HomeTunnel::saveConnectionInfo() {
    // ذخیره اطلاعات اتصال در NVS
    nvsManager.saveString("tunnel_site_host", config.site_host);
    nvsManager.saveInt("tunnel_site_port", config.site_port);
    nvsManager.saveInt("tunnel_last_connected", millis());
    nvsManager.saveInt("tunnel_connection_attempts", connection_attempts);
    
    logManager.debug("Tunnel connection info saved", "HomeTunnel");
}

void HomeTunnel::loadSavedConfig() {
    // بارگذاری تنظیمات ذخیره شده از NVS
    String saved_host = nvsManager.readString("tunnel_site_host", "");
    if (!saved_host.isEmpty()) {
        config.site_host = saved_host;
        logManager.info("Loaded saved tunnel host: " + saved_host, "HomeTunnel");
    }
    
    int saved_port = nvsManager.readInt("tunnel_site_port", 0);
    if (saved_port > 0) {
        config.site_port = saved_port;
        logManager.info("Loaded saved tunnel port: " + String(saved_port), "HomeTunnel");
    }
}

void HomeTunnel::onStatusChanged(TunnelStatus old_status, TunnelStatus new_status) {
    // callback تغییر وضعیت
}

void HomeTunnel::onConnected() {
    // callback اتصال موفق
}

void HomeTunnel::onConnectionFailed() {
    // callback خطای اتصال
}

void HomeTunnel::onDataReceivedEvent(const uint8_t* data, size_t len) {
    // callback دریافت داده
}

String HomeTunnel::getStatusString(TunnelStatus status) {
    switch (status) {
        case TUNNEL_DISCONNECTED: return "DISCONNECTED";
        case TUNNEL_CONNECTING: return "CONNECTING";
        case TUNNEL_CONNECTED: return "CONNECTED";
        case TUNNEL_ERROR: return "ERROR";
        case TUNNEL_RECONNECTING: return "RECONNECTING";
        default: return "UNKNOWN";
    }
}

HomeTunnel::TunnelStats HomeTunnel::getStats() const {
    return stats;
}

String HomeTunnel::getStatsJSON() const {
    DynamicJsonDocument doc(2048);
    
    doc["status"] = getStatusString(status);
    doc["status_code"] = (int)status;
    doc["connected"] = isConnected();
    
    doc["stats"]["uptime_ms"] = stats.uptime;
    doc["stats"]["connected_time_ms"] = stats.connected_time;
    doc["stats"]["disconnected_time_ms"] = stats.disconnected_time;
    doc["stats"]["status_changes"] = stats.status_changes;
    doc["stats"]["connection_attempts"] = connection_attempts;
    doc["stats"]["total_sessions"] = stats.total_sessions;
    doc["stats"]["active_sessions"] = stats.active_sessions;
    doc["stats"]["packets_sent"] = stats.packets_sent;
    doc["stats"]["packets_received"] = stats.packets_received;
    doc["stats"]["bytes_sent"] = stats.bytes_sent;
    doc["stats"]["bytes_received"] = stats.bytes_received;
    doc["stats"]["bytes_queued"] = stats.bytes_queued;
    doc["stats"]["bytes_processed"] = stats.bytes_processed;
    doc["stats"]["keepalives_sent"] = stats.keepalives_sent;
    doc["stats"]["watchdog_timeouts"] = stats.watchdog_timeouts;
    doc["stats"]["buffer_overflows"] = stats.buffer_overflows;
    
    // اطلاعات جلسه
    doc["session"]["id"] = getSessionId();
    doc["session"]["last_activity"] = last_activity_time;
    
    // تنظیمات
    doc["config"]["site_host"] = config.site_host;
    doc["config"]["site_port"] = config.site_port;
    doc["config"]["local_port"] = config.local_port;
    doc["config"]["max_sessions"] = config.max_sessions;
    doc["config"]["keepalive_interval_ms"] = config.keepalive_interval;
    doc["config"]["watchdog_timeout_ms"] = config.watchdog_timeout;
    doc["config"]["reconnect_delay_ms"] = config.reconnect_delay;
    doc["config"]["max_reconnect_attempts"] = config.max_reconnect_attempts;
    doc["config"]["auto_reconnect"] = config.auto_reconnect;
    doc["config"]["tcp_passthrough"] = config.tcp_passthrough;
    doc["config"]["buffer_size"] = config.buffer_size;
    
    String json_str;
    serializeJson(doc, json_str);
    return json_str;
}

bool HomeTunnel::isConnected() const {
    return (status == TUNNEL_CONNECTED);
}

bool HomeTunnel::hasError() const {
    return (status == TUNNEL_ERROR);
}

uint8_t HomeTunnel::getSessionId() const {
    if (tunnel_engine == nullptr) return 0;
    
    // دریافت شناسه سشن فعال
    // این یک پیاده‌سازی ساده است
    return 1;
}

void HomeTunnel::setDataCallback(DataCallback callback) {
    data_callback = callback;
}

void HomeTunnel::setAutoStart(bool enable) {
    auto_start = enable;
}

String HomeTunnel::getConnectionInfo() const {
    if (!isConnected()) return "Not connected";
    
    return String("Connected to ") + config.site_host + ":" + 
           String(config.site_port) + " (Session: " + 
           String(stats.active_sessions) + ")";
}