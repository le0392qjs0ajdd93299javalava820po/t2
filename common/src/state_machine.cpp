#include "state_machine.h"
#include "log_manager.h"
#include <ArduinoJson.h>

StateMachine::StateMachine() : 
    current_state(STATE_BOOT),
    previous_state(STATE_BOOT),
    initialized(false),
    state_entry_time(0),
    last_keepalive_time(0),
    last_watchdog_reset(0),
    last_update_time(0),
    system_start_time(0),
    reconnect_attempts(0),
    next_reconnect_time(0),
    state_change_callback(nullptr),
    event_callback(nullptr),
    log_callback(nullptr) {
    
    // تنظیمات پیش‌فرض
    config.max_reconnect_attempts = 5;
    config.reconnect_delay_ms = 5000;
    config.keepalive_interval_ms = 30000;
    config.watchdog_timeout_ms = 60000;
    config.auto_reconnect = true;
    config.enable_watchdog = true;
}

StateMachine::~StateMachine() {
    // پاکسازی منابع
    transitions.clear();
    reconnect_history.clear();
}

bool StateMachine::begin(const StateMachineConfig &config) {
    if (initialized) {
        logMessage("StateMachine already initialized", "StateMachine");
        return true;
    }
    
    this->config = config;
    system_start_time = millis();
    state_entry_time = system_start_time;
    last_keepalive_time = system_start_time;
    last_watchdog_reset = system_start_time;
    last_update_time = system_start_time;
    
    // تنظیم Transition‌ها (توسط کلاس مشتق شده)
    setupTransitions();
    
    // مقداردهی اولیه آمار
    stats = StateMachineStats();
    stats.last_state_change = system_start_time;
    
    initialized = true;
    
    logMessage("State Machine initialized successfully", "StateMachine");
    logMessage("Max reconnect attempts: " + String(config.max_reconnect_attempts), "StateMachine");
    logMessage("Reconnect delay: " + String(config.reconnect_delay_ms) + "ms", "StateMachine");
    logMessage("Keepalive interval: " + String(config.keepalive_interval_ms) + "ms", "StateMachine");
    logMessage("Watchdog timeout: " + String(config.watchdog_timeout_ms) + "ms", "StateMachine");
    
    return true;
}

void StateMachine::update() {
    if (!initialized) return;
    
    unsigned long current_time = millis();
    
    // به‌روزرسانی زمان‌ها
    updateTimers();
    
    // بررسی واچ‌داگ
    if (config.enable_watchdog) {
        watchdogCheck();
    }
    
    // بررسی کیپ‌الایو
    if (current_state == STATE_TUNNEL_ACTIVE) {
        if (current_time - last_keepalive_time >= config.keepalive_interval_ms) {
            sendEvent(EVENT_KEEPALIVE_MISSED);
            last_keepalive_time = current_time;
        }
    }
    
    // بررسی منطق اتصال مجدد
    if (config.auto_reconnect && current_state == STATE_TUNNEL_ERROR) {
        handleReconnectLogic();
    }
    
    // به‌روزرسانی وضعیت فعلی
    onStateUpdate(current_state);
    
    // به‌روزرسانی آمار
    updateStats();
    
    last_update_time = current_time;
}

bool StateMachine::sendEvent(SystemEvent event) {
    return sendEvent(event, "");
}

bool StateMachine::sendEvent(SystemEvent event, const String &data) {
    if (!initialized) {
        logMessage("Cannot send event: StateMachine not initialized", "StateMachine");
        return false;
    }
    
    logMessage("Event received: " + getEventString(event) + 
               (data.length() > 0 ? " (" + data + ")" : ""), "StateMachine");
    
    // فراخوانی Event Callback
    if (event_callback) {
        event_callback(event, data);
    }
    
    // جستجوی Transition مناسب
    StateTransition transition;
    if (findTransition(current_state, event, transition)) {
        executeTransition(transition);
        return true;
    }
    
    // اگر Transition پیدا نشد
    logMessage("No transition found for event " + getEventString(event) + 
               " from state " + getStateString(current_state), "StateMachine");
    
    return false;
}

void StateMachine::addTransition(SystemState from, SystemEvent event, 
                                SystemState to, std::function<void()> action) {
    transitions.push_back(StateTransition(from, event, to, action));
    logMessage("Added transition: " + getStateString(from) + " -> " + 
               getEventString(event) + " -> " + getStateString(to), "StateMachine");
}

bool StateMachine::findTransition(SystemState from, SystemEvent event, 
                                 StateTransition &transition) {
    for (const auto &trans : transitions) {
        if (trans.from_state == from && trans.event == event) {
            transition = trans;
            return true;
        }
    }
    return false;
}

void StateMachine::executeTransition(const StateTransition &transition) {
    logMessage("Executing transition: " + getStateString(transition.from_state) + 
               " -> " + getEventString(transition.event) + " -> " + 
               getStateString(transition.to_state), "StateMachine");
    
    // خروج از حالت قبلی
    onStateExit(transition.from_state);
    
    // ذخیره حالت قبلی
    previous_state = current_state;
    
    // تغییر حالت
    current_state = transition.to_state;
    state_entry_time = millis();
    
    // اجرای عملیات مرتبط با Transition
    if (transition.action) {
        transition.action();
    }
    
    // ورود به حالت جدید
    onStateEnter(current_state);
    
    // فراخوانی State Change Callback
    if (state_change_callback) {
        state_change_callback(previous_state, current_state);
    }
    
    // به‌روزرسانی آمار
    stats.total_state_changes++;
    stats.last_state_change = state_entry_time;
    
    logMessage("State changed: " + getStateString(previous_state) + " -> " + 
               getStateString(current_state), "StateMachine");
}

void StateMachine::onStateEnter(SystemState new_state) {
    // این تابع توسط کلاس‌های مشتق شده override می‌شود
    logMessage("Entering state: " + getStateString(new_state), "StateMachine");
}

void StateMachine::onStateExit(SystemState old_state) {
    // این تابع توسط کلاس‌های مشتق شده override می‌شود
    logMessage("Exiting state: " + getStateString(old_state), "StateMachine");
}

void StateMachine::onStateUpdate(SystemState state) {
    // این تابع توسط کلاس‌های مشتق شده override می‌شود
    // به‌روزرسانی منطق خاص هر حالت
}

void StateMachine::reset() {
    logMessage("Resetting State Machine", "StateMachine");
    
    // بازنشانی متغیرها
    current_state = STATE_BOOT;
    previous_state = STATE_BOOT;
    state_entry_time = millis();
    reconnect_attempts = 0;
    next_reconnect_time = 0;
    
    // پاکسازی تاریخچه اتصال مجدد
    reconnect_history.clear();
    
    // بازنشانی تایمرها
    last_keepalive_time = millis();
    last_watchdog_reset = millis();
    
    logMessage("State Machine reset complete", "StateMachine");
}

void StateMachine::shutdown() {
    logMessage("Shutting down State Machine", "StateMachine");
    sendEvent(EVENT_SYSTEM_SHUTDOWN);
}

void StateMachine::forceState(SystemState new_state) {
    if (!initialized) return;
    
    logMessage("Forcing state change to: " + getStateString(new_state), "StateMachine");
    
    onStateExit(current_state);
    previous_state = current_state;
    current_state = new_state;
    state_entry_time = millis();
    
    onStateEnter(current_state);
    
    if (state_change_callback) {
        state_change_callback(previous_state, current_state);
    }
    
    stats.total_state_changes++;
    stats.last_state_change = state_entry_time;
}

void StateMachine::startTunnel() {
    logMessage("Starting tunnel connection", "StateMachine");
    sendEvent(EVENT_TUNNEL_REQUEST);
}

void StateMachine::stopTunnel() {
    logMessage("Stopping tunnel connection", "StateMachine");
    sendEvent(EVENT_TUNNEL_DISCONNECTED);
}

bool StateMachine::isTunnelActive() const {
    return current_state == STATE_TUNNEL_ACTIVE;
}

void StateMachine::resetReconnectAttempts() {
    logMessage("Resetting reconnect attempts counter", "StateMachine");
    reconnect_attempts = 0;
    next_reconnect_time = 0;
}

void StateMachine::resetWatchdog() {
    last_watchdog_reset = millis();
}

void StateMachine::resetKeepalive() {
    last_keepalive_time = millis();
}

bool StateMachine::isWatchdogExpired() const {
    if (!config.enable_watchdog) return false;
    
    unsigned long current_time = millis();
    return (current_time - last_watchdog_reset) >= config.watchdog_timeout_ms;
}

bool StateMachine::isKeepaliveExpired() const {
    unsigned long current_time = millis();
    return (current_time - last_keepalive_time) >= config.keepalive_interval_ms;
}

StateMachine::StateMachineStats StateMachine::getStats() const {
    return stats;
}

String StateMachine::getStatsJSON() const {
    DynamicJsonDocument doc(1024);
    
    doc["current_state"] = getStateString(current_state);
    doc["previous_state"] = getStateString(previous_state);
    doc["state_duration_ms"] = getStateDuration();
    doc["uptime_ms"] = getUptime();
    
    doc["stats"]["total_state_changes"] = stats.total_state_changes;
    doc["stats"]["total_tunnel_connections"] = stats.total_tunnel_connections;
    doc["stats"]["total_tunnel_disconnections"] = stats.total_tunnel_disconnections;
    doc["stats"]["total_errors"] = stats.total_errors;
    doc["stats"]["total_reconnects"] = stats.total_reconnects;
    doc["stats"]["total_data_sent"] = stats.total_data_sent;
    doc["stats"]["total_data_received"] = stats.total_data_received;
    doc["stats"]["tunnel_uptime_ms"] = stats.tunnel_uptime_ms;
    doc["stats"]["most_common_state"] = getStateString(stats.most_common_state);
    
    // زمان سپری شده در هر حالت
    JsonObject state_times = doc["stats"].createNestedObject("state_durations");
    for (int i = 0; i < STATE_COUNT; i++) {
        state_times[getStateString((SystemState)i)] = stats.state_durations[i];
    }
    
    // تاریخچه اتصال مجدد
    JsonArray reconnect_array = doc["stats"].createNestedArray("reconnect_history");
    for (const auto &attempt : reconnect_history) {
        JsonObject attempt_obj = reconnect_array.createNestedObject();
        attempt_obj["attempt"] = attempt.attempt_number;
        attempt_obj["time"] = attempt.attempt_time;
        attempt_obj["success"] = attempt.success;
    }
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

unsigned long StateMachine::getStateDuration() const {
    return millis() - state_entry_time;
}

unsigned long StateMachine::getUptime() const {
    return millis() - system_start_time;
}

void StateMachine::setStateChangeCallback(StateChangeCallback callback) {
    state_change_callback = callback;
}

void StateMachine::setEventCallback(EventCallback callback) {
    event_callback = callback;
}

void StateMachine::setLogCallback(LogCallback callback) {
    log_callback = callback;
}

void StateMachine::logMessage(const String &message, const String &source) {
    // استفاده از LogManager اگر موجود باشد
    logManager.info(message, source);
    
    // فراخوانی Log Callback
    if (log_callback) {
        log_callback("[" + source + "] " + message);
    }
}

void StateMachine::updateStats() {
    unsigned long current_time = millis();
    
    // به‌روزرسانی زمان‌های حالت
    calculateStateDurations();
    
    // به‌روزرسانی آپ‌تایم تونل
    if (current_state == STATE_TUNNEL_ACTIVE) {
        stats.tunnel_uptime_ms += (current_time - last_update_time);
    }
    
    // به‌روزرسانی آپ‌تایم کلی
    stats.uptime_ms = current_time - system_start_time;
    
    // به‌روزرسانی رایج‌ترین حالت
    updateMostCommonState();
}

void StateMachine::handleReconnectLogic() {
    if (!config.auto_reconnect) return;
    
    unsigned long current_time = millis();
    
    // اگر زمان اتصال مجدد رسیده
    if (current_time >= next_reconnect_time) {
        // اگر تعداد تلاش‌ها کمتر از حداکثر باشد
        if (reconnect_attempts < config.max_reconnect_attempts) {
            reconnect_attempts++;
            
            logMessage("Reconnect attempt " + String(reconnect_attempts) + 
                       " of " + String(config.max_reconnect_attempts), "StateMachine");
            
            // محاسبه تاخیر نمایی
            uint32_t delay = config.reconnect_delay_ms * (1 << (reconnect_attempts - 1));
            delay = min(delay, 60000UL); // حداکثر 60 ثانیه
            
            next_reconnect_time = current_time + delay;
            
            // ثبت در تاریخچه
            reconnect_history.push_back(ReconnectAttempt(reconnect_attempts, current_time));
            
            // ارسال رویداد تلاش مجدد
            sendEvent(EVENT_RECONNECT_ATTEMPT);
        } else {
            logMessage("Max reconnect attempts reached (" + 
                       String(config.max_reconnect_attempts) + ")", "StateMachine");
            
            // بازگشت به حالت IDLE
            sendEvent(EVENT_RECONNECT_FAILED);
            
            // بازنشانی شمارنده تلاش‌ها
            reconnect_attempts = 0;
            next_reconnect_time = 0;
        }
    }
}

void StateMachine::updateTimers() {
    unsigned long current_time = millis();
    
    // به‌روزرسانی تایمر واچ‌داگ
    if (config.enable_watchdog && current_state == STATE_TUNNEL_ACTIVE) {
        if (current_time - last_watchdog_reset >= config.watchdog_timeout_ms) {
            logMessage("Watchdog timeout detected", "StateMachine");
            sendEvent(EVENT_WATCHDOG_TIMEOUT);
        }
    }
}

void StateMachine::watchdogCheck() {
    // این تابع برای بررسی سلامت سیستم استفاده می‌شود
    // در حالت‌های بحرانی، واچ‌داگ باید ریست شود
    if (current_state == STATE_TUNNEL_ACTIVE) {
        // اگر داده‌ای ارسال یا دریافت شده، واچ‌داگ را ریست کن
        // این منطق توسط کلاس مشتق شده پیاده‌سازی می‌شود
    }
}

void StateMachine::calculateStateDurations() {
    unsigned long current_time = millis();
    unsigned long duration = current_time - last_update_time;
    
    // اضافه کردن مدت زمان به حالت فعلی
    if (current_state < STATE_COUNT) {
        stats.state_durations[current_state] += duration;
    }
}

void StateMachine::updateMostCommonState() {
    unsigned long max_duration = 0;
    SystemState most_common = STATE_BOOT;
    
    for (int i = 0; i < STATE_COUNT; i++) {
        if (stats.state_durations[i] > max_duration) {
            max_duration = stats.state_durations[i];
            most_common = (SystemState)i;
        }
    }
    
    stats.most_common_state = most_common;
}

String StateMachine::getStateString(SystemState state) const {
    switch (state) {
        case STATE_BOOT: return "BOOT";
        case STATE_INIT_NETWORK: return "INIT_NETWORK";
        case STATE_IDLE: return "IDLE";
        case STATE_TUNNEL_CONNECTING: return "TUNNEL_CONNECTING";
        case STATE_TUNNEL_ACTIVE: return "TUNNEL_ACTIVE";
        case STATE_TUNNEL_ERROR: return "TUNNEL_ERROR";
        case STATE_UNIT_SWITCH: return "UNIT_SWITCH";
        case STATE_RESET: return "RESET";
        case STATE_RECONNECTING: return "RECONNECTING";
        case STATE_MAINTENANCE: return "MAINTENANCE";
        case STATE_SHUTDOWN: return "SHUTDOWN";
        default: return "UNKNOWN";
    }
}

String StateMachine::getEventString(SystemEvent event) const {
    switch (event) {
        case EVENT_BOOT_COMPLETE: return "BOOT_COMPLETE";
        case EVENT_NETWORK_READY: return "NETWORK_READY";
        case EVENT_NETWORK_FAILED: return "NETWORK_FAILED";
        case EVENT_USER_LOGIN: return "USER_LOGIN";
        case EVENT_USER_LOGOUT: return "USER_LOGOUT";
        case EVENT_TUNNEL_REQUEST: return "TUNNEL_REQUEST";
        case EVENT_TUNNEL_CONNECTED: return "TUNNEL_CONNECTED";
        case EVENT_TUNNEL_DISCONNECTED: return "TUNNEL_DISCONNECTED";
        case EVENT_TUNNEL_DATA_SENT: return "TUNNEL_DATA_SENT";
        case EVENT_TUNNEL_DATA_RECEIVED: return "TUNNEL_DATA_RECEIVED";
        case EVENT_UNIT_CHANGED: return "UNIT_CHANGED";
        case EVENT_WATCHDOG_TIMEOUT: return "WATCHDOG_TIMEOUT";
        case EVENT_KEEPALIVE_MISSED: return "KEEPALIVE_MISSED";
        case EVENT_RECONNECT_ATTEMPT: return "RECONNECT_ATTEMPT";
        case EVENT_RECONNECT_SUCCESS: return "RECONNECT_SUCCESS";
        case EVENT_RECONNECT_FAILED: return "RECONNECT_FAILED";
        case EVENT_SYSTEM_ERROR: return "SYSTEM_ERROR";
        case EVENT_SYSTEM_RESET: return "SYSTEM_RESET";
        case EVENT_SYSTEM_SHUTDOWN: return "SYSTEM_SHUTDOWN";
        default: return "UNKNOWN_EVENT";
    }
}