#include "site_tunnel.h"
#include "log_manager.h"
#include "nvs_manager.h"
#include "led_controller.h"
#include "site_unit_manager.h"

extern SiteUnitManager siteUnitManager;

SiteTunnel::SiteTunnel() : 
    tunnel_initialized(false),
    tunnel_active(false),
    server_mode(true),
    current_session_id(0),
    last_keepalive_sent(0),
    last_data_transfer(0),
    total_bytes_sent(0),
    total_bytes_received(0),
    reconnect_attempts(0) {
}

SiteTunnel::~SiteTunnel() {
    stop();
}

bool SiteTunnel::begin() {
    logManager.info("Initializing Site Tunnel...", "SiteTunnel");
    
    // بارگذاری تنظیمات از NVS
    loadConfigFromNVS();
    
    // ایجاد سرور TCP (Site همیشه سرور است)
    server_mode = true;
    
    logManager.info("Starting TCP server on port " + String(config.local_port), 
                   "SiteTunnel");
    
    // شروع سرور
    if (!tcp_server.begin(config.local_port)) {
        logManager.error("Failed to start TCP server", "SiteTunnel");
        return false;
    }
    
    tcp_server.setNoDelay(true); // غیرفعال کردن Nagle برای تاخیر کم
    
    tunnel_initialized = true;
    tunnel_active = false;
    
    logManager.info("Site Tunnel initialized successfully in server mode", "SiteTunnel");
    logManager.info("Listening for connections on port " + String(config.local_port), 
                   "SiteTunnel");
    
    // تغییر LED به حالت گوش دادن
    ledController.setLoggedInMode();
    
    return true;
}

void SiteTunnel::update() {
    if (!tunnel_initialized) return;
    
    unsigned long current_time = millis();
    
    if (server_mode) {
        updateServer();
    } else {
        updateClient();
    }
    
    // ارسال Keepalive
    if (tunnel_active && (current_time - last_keepalive_sent >= config.keepalive_interval)) {
        sendKeepalive();
        last_keepalive_sent = current_time;
    }
    
    // بررسی تایم‌اوت
    checkTimeouts();
    
    // به‌روزرسانی آمار
    updateStats();
}

void SiteTunnel::updateServer() {
    // بررسی اتصال‌های جدید
    if (tcp_server.hasClient()) {
        handleNewConnection();
    }
    
    // پردازش داده‌های دریافتی
    processReceivedData();
    
    // بررسی وضعیت کلاینت‌ها
    checkClientConnections();
}

void SiteTunnel::handleNewConnection() {
    WiFiClient new_client = tcp_server.available();
    
    if (new_client) {
        // بررسی تعداد اتصال‌های همزمان
        if (active_clients.size() >= config.max_sessions) {
            logManager.warning("Max sessions reached, rejecting new connection", 
                             "SiteTunnel");
            new_client.stop();
            return;
        }
        
        // ایجاد session جدید
        TunnelSession new_session;
        new_session.id = ++current_session_id;
        new_session.client = new_client;
        new_session.ip_address = new_client.remoteIP().toString();
        new_session.port = new_client.remotePort();
        new_session.connected_time = millis();
        new_session.last_activity = millis();
        new_session.bytes_sent = 0;
        new_session.bytes_received = 0;
        new_session.active = true;
        
        // اضافه کردن به لیست
        active_clients[new_session.id] = new_session;
        
        logManager.info("New client connected: " + new_session.ip_address + 
                       ":" + String(new_session.port) + 
                       " (Session: " + String(new_session.id) + ")", 
                       "SiteTunnel");
        
        // اگر اولین اتصال است، تونل را فعال کن
        if (!tunnel_active) {
            tunnel_active = true;
            logManager.info("Tunnel activated with first connection", "SiteTunnel");
            
            // تغییر LED به حالت فعال
            ledController.setTunnelActiveMode();
        }
        
        // ارسال پیام خوش‌آمدگویی
        sendWelcomeMessage(new_session.id);
        
        // اطلاع به WebSocket (اگر فعال باشد)
        broadcastSessionUpdate(new_session.id, true);
    }
}

void SiteTunnel::processReceivedData() {
    for (auto& pair : active_clients) {
        TunnelSession& session = pair.second;
        
        if (session.active && session.client.connected()) {
            while (session.client.available()) {
                uint8_t buffer[512];
                int bytes_read = session.client.read(buffer, sizeof(buffer));
                
                if (bytes_read > 0) {
                    // به‌روزرسانی آمار
                    session.bytes_received += bytes_read;
                    session.last_activity = millis();
                    last_data_transfer = millis();
                    total_bytes_received += bytes_read;
                    
                    logManager.debug("Received " + String(bytes_read) + 
                                    " bytes from session " + String(session.id), 
                                    "SiteTunnel");
                    
                    // پردازش داده (در اینجا داده را به واحد Ericsson فوروارد می‌کنیم)
                    processTunnelData(session.id, buffer, bytes_read);
                    
                    // اگر TCP Passthrough فعال است، به سایر کلاینت‌ها هم بفرست
                    if (config.tcp_passthrough) {
                        forwardToOtherClients(session.id, buffer, bytes_read);
                    }
                }
            }
        }
    }
}

void SiteTunnel::checkClientConnections() {
    auto it = active_clients.begin();
    while (it != active_clients.end()) {
        TunnelSession& session = it->second;
        
        if (!session.client.connected()) {
            logManager.info("Client disconnected: Session " + String(session.id) + 
                           " (" + session.ip_address + ")", "SiteTunnel");
            
            // اطلاع به WebSocket
            broadcastSessionUpdate(session.id, false);
            
            // حذف از لیست
            session.client.stop();
            it = active_clients.erase(it);
            
            // اگر هیچ کلاینتی نماند، تونل را غیرفعال کن
            if (active_clients.empty()) {
                tunnel_active = false;
                logManager.info("Tunnel deactivated (no active connections)", 
                               "SiteTunnel");
                
                // تغییر LED به حالت گوش دادن
                ledController.setLoggedInMode();
            }
        } else {
            ++it;
        }
    }
}

void SiteTunnel::processTunnelData(uint8_t session_id, const uint8_t* data, size_t length) {
    // این تابع داده‌های دریافتی از تونل را پردازش می‌کند
    // در پروژه اصلی، این داده‌ها باید به واحد Ericsson فوروارد شوند
    
    logManager.debug("Processing tunnel data from session " + String(session_id) + 
                    " (" + String(length) + " bytes)", "SiteTunnel");
    
    // شبیه‌سازی: داده را به "واحد Ericsson" می‌فرستیم
    // در واقعیت، اینجا باید از Ethernet/W5500 استفاده کنیم
    
    // برای تست، داده را به کلاینت برگردان (echo)
    sendData(session_id, data, length);
    
    // لاگ محتوای داده (برای دیباگ)
    if (logManager.getMinLogLevel() <= LogManager::LOG_DEBUG) {
        String data_hex = "";
        for (size_t i = 0; i < min(length, (size_t)16); i++) {
            char hex[3];
            sprintf(hex, "%02X", data[i]);
            data_hex += hex;
            if (i < min(length, (size_t)16) - 1) data_hex += " ";
        }
        if (length > 16) data_hex += "...";
        
        logManager.debug("Data (hex): " + data_hex, "SiteTunnel");
    }
}

void SiteTunnel::forwardToOtherClients(uint8_t source_session_id, const uint8_t* data, size_t length) {
    for (auto& pair : active_clients) {
        if (pair.first != source_session_id && pair.second.active) {
            sendData(pair.first, data, length);
        }
    }
}

bool SiteTunnel::sendData(uint8_t session_id, const uint8_t* data, size_t length) {
    if (!tunnel_initialized || !tunnel_active) {
        return false;
    }
    
    auto it = active_clients.find(session_id);
    if (it == active_clients.end() || !it->second.active) {
        logManager.error("Session not found or not active: " + String(session_id), 
                        "SiteTunnel");
        return false;
    }
    
    TunnelSession& session = it->second;
    
    if (!session.client.connected()) {
        logManager.warning("Client not connected in session " + String(session_id), 
                          "SiteTunnel");
        return false;
    }
    
    size_t bytes_sent = session.client.write(data, length);
    
    if (bytes_sent == length) {
        // به‌روزرسانی آمار
        session.bytes_sent += bytes_sent;
        session.last_activity = millis();
        last_data_transfer = millis();
        total_bytes_sent += bytes_sent;
        
        // فعال کردن LED (فلش کوتاه)
        ledController.onDataTransmitted();
        
        logManager.debug("Sent " + String(bytes_sent) + 
                        " bytes to session " + String(session_id), 
                        "SiteTunnel");
        return true;
    } else {
        logManager.error("Failed to send data to session " + String(session_id) + 
                        " (sent " + String(bytes_sent) + "/" + String(length) + " bytes)", 
                        "SiteTunnel");
        return false;
    }
}

bool SiteTunnel::sendDataToAll(const uint8_t* data, size_t length) {
    if (!tunnel_initialized || !tunnel_active || active_clients.empty()) {
        return false;
    }
    
    bool all_sent = true;
    
    for (auto& pair : active_clients) {
        if (pair.second.active) {
            if (!sendData(pair.first, data, length)) {
                all_sent = false;
            }
        }
    }
    
    return all_sent;
}

void SiteTunnel::sendKeepalive() {
    if (!tunnel_initialized || !tunnel_active || active_clients.empty()) {
        return;
    }
    
    logManager.debug("Sending keepalive to all clients", "SiteTunnel");
    
    // پکت ساده keepalive
    uint8_t keepalive_packet[] = {0x00, 0x00, 0x00, 0x00};
    sendDataToAll(keepalive_packet, sizeof(keepalive_packet));
}

void SiteTunnel::sendWelcomeMessage(uint8_t session_id) {
    String welcome_message = "Welcome to LSkw eUABU Tunnel\r\n";
    welcome_message += "Session ID: " + String(session_id) + "\r\n";
    welcome_message += "Connected to: " + siteUnitManager.getCurrentUnit().name + "\r\n";
    welcome_message += "Ready for MoShell connection\r\n";
    
    sendData(session_id, (const uint8_t*)welcome_message.c_str(), welcome_message.length());
}

void SiteTunnel::checkTimeouts() {
    if (!tunnel_initialized || !tunnel_active) return;
    
    unsigned long current_time = millis();
    
    // بررسی تایم‌اوت کلاینت‌ها
    auto it = active_clients.begin();
    while (it != active_clients.end()) {
        TunnelSession& session = it->second;
        
        // اگر بیش از 60 ثانیه بدون فعالیت
        if (current_time - session.last_activity > 60000) {
            logManager.warning("Session timeout: " + String(session.id), "SiteTunnel");
            
            // قطع اتصال
            session.client.stop();
            
            // اطلاع به WebSocket
            broadcastSessionUpdate(session.id, false);
            
            // حذف از لیست
            it = active_clients.erase(it);
        } else {
            ++it;
        }
    }
    
    // اگر هیچ کلاینتی نماند
    if (active_clients.empty() && tunnel_active) {
        tunnel_active = false;
        logManager.info("All clients timed out, tunnel deactivated", "SiteTunnel");
        
        // تغییر LED
        ledController.setLoggedInMode();
    }
    
    // بررسی watchdog
    if (tunnel_active && (current_time - last_data_transfer > config.watchdog_timeout)) {
        logManager.warning("Watchdog timeout detected, resetting tunnel", "SiteTunnel");
        
        // قطع همه اتصال‌ها
        disconnectAll();
        
        // تلاش مجدد
        if (config.auto_reconnect) {
            attemptReconnect();
        }
    }
}

void SiteTunnel::disconnectAll() {
    logManager.info("Disconnecting all clients...", "SiteTunnel");
    
    for (auto& pair : active_clients) {
        pair.second.client.stop();
        broadcastSessionUpdate(pair.first, false);
    }
    
    active_clients.clear();
    tunnel_active = false;
    
    logManager.info("All clients disconnected", "SiteTunnel");
    
    // تغییر LED
    ledController.setLoggedInMode();
}

void SiteTunnel::attemptReconnect() {
    if (reconnect_attempts >= config.max_reconnect_attempts) {
        logManager.error("Max reconnect attempts reached", "SiteTunnel");
        return;
    }
    
    reconnect_attempts++;
    
    logManager.info("Reconnect attempt " + String(reconnect_attempts) + 
                   "/" + String(config.max_reconnect_attempts), "SiteTunnel");
    
    // تغییر LED به حالت تلاش مجدد
    ledController.setWarningMode();
    
    // تاخیر نمایی
    uint32_t delay_ms = 1000 * (1 << (reconnect_attempts - 1));
    delay_ms = min(delay_ms, 30000UL); // حداکثر 30 ثانیه
    
    delay(delay_ms);
    
    // راه‌اندازی مجدد (سرور منتظر اتصال جدید می‌ماند)
    logManager.info("Ready for new connections", "SiteTunnel");
    
    // تغییر LED به حالت گوش دادن
    ledController.setLoggedInMode();
}

void SiteTunnel::updateStats() {
    stats.active_sessions = active_clients.size();
    stats.total_sessions = current_session_id;
    stats.total_bytes_sent = total_bytes_sent;
    stats.total_bytes_received = total_bytes_received;
    
    if (tunnel_active) {
        stats.tunnel_uptime = millis() - tunnel_start_time;
    } else {
        stats.tunnel_uptime = 0;
    }
}

void SiteTunnel::broadcastSessionUpdate(uint8_t session_id, bool connected) {
    // این تابع به WebSocket اطلاع می‌دهد
    // در صورت نیاز می‌توانید آن را پیاده‌سازی کنید
    
    /*
    DynamicJsonDocument doc(256);
    doc["type"] = "session_update";
    doc["session_id"] = session_id;
    doc["connected"] = connected;
    doc["timestamp"] = millis();
    
    String json_message;
    serializeJson(doc, json_message);
    
    // ارسال به WebSocket
    // webServer.broadcastWebSocketMessage(json_message, "tunnel_update");
    */
    
    logManager.debug("Session " + String(session_id) + " " + 
                    (connected ? "connected" : "disconnected"), "SiteTunnel");
}

bool SiteTunnel::stop() {
    if (!tunnel_initialized) return false;
    
    logManager.info("Stopping Site Tunnel...", "SiteTunnel");
    
    disconnectAll();
    tcp_server.stop();
    
    tunnel_initialized = false;
    tunnel_active = false;
    
    // ذخیره آمار
    saveStatsToNVS();
    
    logManager.info("Site Tunnel stopped", "SiteTunnel");
    return true;
}

String SiteTunnel::getStatusJSON() const {
    DynamicJsonDocument doc(1024);
    
    doc["initialized"] = tunnel_initialized;
    doc["active"] = tunnel_active;
    doc["mode"] = server_mode ? "server" : "client";
    doc["port"] = config.local_port;
    
    // آمار
    JsonObject statistics = doc.createNestedObject("statistics");
    statistics["active_sessions"] = stats.active_sessions;
    statistics["total_sessions"] = stats.total_sessions;
    statistics["bytes_sent"] = stats.total_bytes_sent;
    statistics["bytes_received"] = stats.total_bytes_received;
    statistics["tunnel_uptime_ms"] = stats.tunnel_uptime;
    statistics["reconnect_attempts"] = reconnect_attempts;
    
    // تنظیمات
    JsonObject configuration = doc.createNestedObject("configuration");
    configuration["local_port"] = config.local_port;
    configuration["max_sessions"] = config.max_sessions;
    configuration["keepalive_interval_ms"] = config.keepalive_interval;
    configuration["watchdog_timeout_ms"] = config.watchdog_timeout;
    configuration["tcp_passthrough"] = config.tcp_passthrough;
    configuration["auto_reconnect"] = config.auto_reconnect;
    configuration["max_reconnect_attempts"] = config.max_reconnect_attempts;
    
    // sessions
    JsonArray sessions_array = doc.createNestedArray("sessions");
    for (const auto& pair : active_clients) {
        const TunnelSession& session = pair.second;
        
        JsonObject session_obj = sessions_array.createNestedObject();
        session_obj["id"] = session.id;
        session_obj["ip_address"] = session.ip_address;
        session_obj["port"] = session.port;
        session_obj["connected_time_ms"] = session.connected_time;
        session_obj["last_activity_ms"] = session.last_activity;
        session_obj["bytes_sent"] = session.bytes_sent;
        session_obj["bytes_received"] = session.bytes_received;
        session_obj["active"] = session.active;
    }
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

void SiteTunnel::loadConfigFromNVS() {
    logManager.info("Loading tunnel configuration from NVS...", "SiteTunnel");
    
    config.local_port = nvsManager.readInt("tunnel_local_port", 2244);
    config.max_sessions = nvsManager.readInt("tunnel_max_sessions", 5);
    config.keepalive_interval = nvsManager.readInt("tunnel_keepalive_interval", 30000);
    config.watchdog_timeout = nvsManager.readInt("tunnel_watchdog_timeout", 60000);
    config.tcp_passthrough = nvsManager.readBool("tunnel_tcp_passthrough", true);
    config.auto_reconnect = nvsManager.readBool("tunnel_auto_reconnect", true);
    config.max_reconnect_attempts = nvsManager.readInt("tunnel_max_reconnect_attempts", 5);
    
    // بارگذاری آمار
    stats.total_sessions = nvsManager.readInt("tunnel_total_sessions", 0);
    stats.total_bytes_sent = nvsManager.readInt("tunnel_total_bytes_sent", 0);
    stats.total_bytes_received = nvsManager.readInt("tunnel_total_bytes_received", 0);
    
    logManager.info("Tunnel configuration loaded from NVS", "SiteTunnel");
}

void SiteTunnel::saveConfigToNVS() {
    logManager.info("Saving tunnel configuration to NVS...", "SiteTunnel");
    
    nvsManager.saveInt("tunnel_local_port", config.local_port);
    nvsManager.saveInt("tunnel_max_sessions", config.max_sessions);
    nvsManager.saveInt("tunnel_keepalive_interval", config.keepalive_interval);
    nvsManager.saveInt("tunnel_watchdog_timeout", config.watchdog_timeout);
    nvsManager.saveBool("tunnel_tcp_passthrough", config.tcp_passthrough);
    nvsManager.saveBool("tunnel_auto_reconnect", config.auto_reconnect);
    nvsManager.saveInt("tunnel_max_reconnect_attempts", config.max_reconnect_attempts);
    
    logManager.info("Tunnel configuration saved to NVS", "SiteTunnel");
}

void SiteTunnel::saveStatsToNVS() {
    nvsManager.saveInt("tunnel_total_sessions", stats.total_sessions);
    nvsManager.saveInt("tunnel_total_bytes_sent", stats.total_bytes_sent);
    nvsManager.saveInt("tunnel_total_bytes_received", stats.total_bytes_received);
    
    logManager.debug("Tunnel statistics saved to NVS", "SiteTunnel");
}

std::vector<SiteTunnel::TunnelSession> SiteTunnel::getActiveSessions() const {
    std::vector<TunnelSession> sessions_list;
    
    for (const auto& pair : active_clients) {
        sessions_list.push_back(pair.second);
    }
    
    return sessions_list;
}

bool SiteTunnel::disconnectSession(uint8_t session_id) {
    auto it = active_clients.find(session_id);
    if (it == active_clients.end()) {
        logManager.error("Session not found: " + String(session_id), "SiteTunnel");
        return false;
    }
    
    logManager.info("Disconnecting session: " + String(session_id), "SiteTunnel");
    
    it->second.client.stop();
    broadcastSessionUpdate(session_id, false);
    
    active_clients.erase(it);
    
    // اگر هیچ کلاینتی نماند
    if (active_clients.empty() && tunnel_active) {
        tunnel_active = false;
        logManager.info("Tunnel deactivated (no active sessions)", "SiteTunnel");
        
        // تغییر LED
        ledController.setLoggedInMode();
    }
    
    return true;
}

void SiteTunnel::updateConfig(const TunnelConfig& new_config) {
    logManager.info("Updating tunnel configuration...", "SiteTunnel");
    
    bool restart_required = false;
    
    // بررسی تغییرات نیازمند ریستارت
    if (new_config.local_port != config.local_port) {
        logManager.info("Port changed from " + String(config.local_port) + 
                       " to " + String(new_config.local_port), "SiteTunnel");
        restart_required = true;
    }
    
    config = new_config;
    
    // ذخیره در NVS
    saveConfigToNVS();
    
    // اگر نیاز به ریستارت بود
    if (restart_required && tunnel_initialized) {
        logManager.info("Restarting tunnel with new configuration...", "SiteTunnel");
        
        stop();
        delay(1000);
        begin();
    }
    
    logManager.info("Tunnel configuration updated", "SiteTunnel");
}