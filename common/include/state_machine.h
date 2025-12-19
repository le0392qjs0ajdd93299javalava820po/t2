#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H

#include <Arduino.h>
#include <vector>
#include <functional>

class StateMachine {
public:
    // حالت‌های اصلی سیستم (مشترک بین Site و Home)
    enum SystemState {
        STATE_BOOT = 0,           // بوت سیستم
        STATE_INIT_NETWORK,       // مقداردهی اولیه شبکه
        STATE_IDLE,               // حالت آماده‌باش
        STATE_TUNNEL_CONNECTING,  // در حال اتصال تونل
        STATE_TUNNEL_ACTIVE,      // تونل فعال و در حال انتقال داده
        STATE_TUNNEL_ERROR,       // خطا در تونل
        STATE_UNIT_SWITCH,        // تغییر واحد (مخصوص Site)
        STATE_RESET,              // ریست سیستم
        STATE_RECONNECTING,       // در حال تلاش مجدد برای اتصال
        STATE_MAINTENANCE,        // حالت تعمیر و نگهداری
        STATE_SHUTDOWN,           // خاموش‌سازی سیستم
        STATE_COUNT               // تعداد کل حالت‌ها (برای آرایه)
    };

    // رویدادهای سیستم
    enum SystemEvent {
        EVENT_BOOT_COMPLETE = 0,      // بوت کامل شد
        EVENT_NETWORK_READY,          // شبکه آماده است
        EVENT_NETWORK_FAILED,         // شبکه با خطا مواجه شد
        EVENT_USER_LOGIN,             // کاربر وارد شد
        EVENT_USER_LOGOUT,            // کاربر خارج شد
        EVENT_TUNNEL_REQUEST,         // درخواست اتصال تونل
        EVENT_TUNNEL_CONNECTED,       // تونل متصل شد
        EVENT_TUNNEL_DISCONNECTED,    // تونل قطع شد
        EVENT_TUNNEL_DATA_SENT,       // داده‌ای ارسال شد
        EVENT_TUNNEL_DATA_RECEIVED,   // داده‌ای دریافت شد
        EVENT_UNIT_CHANGED,           // واحد تغییر کرد (مخصوص Site)
        EVENT_WATCHDOG_TIMEOUT,       // واچ‌داگ تایم‌اوت کرد
        EVENT_KEEPALIVE_MISSED,       // کیپ‌الایو از دست رفت
        EVENT_RECONNECT_ATTEMPT,      // تلاش مجدد برای اتصال
        EVENT_RECONNECT_SUCCESS,      // اتصال مجدد موفقیت‌آمیز بود
        EVENT_RECONNECT_FAILED,       // اتصال مجدد ناموفق بود
        EVENT_SYSTEM_ERROR,           // خطای سیستم
        EVENT_SYSTEM_RESET,           // درخواست ریست سیستم
        EVENT_SYSTEM_SHUTDOWN,        // درخواست خاموش‌سازی
        EVENT_COUNT                   // تعداد کل رویدادها
    };

    // ساختار برای تعریف transition (گذار بین حالت‌ها)
    struct StateTransition {
        SystemState from_state;
        SystemEvent event;
        SystemState to_state;
        std::function<void()> action; // عملیاتی که هنگام انتقال انجام می‌شود
        
        StateTransition(SystemState from, SystemEvent ev, SystemState to, 
                       std::function<void()> act = nullptr)
            : from_state(from), event(ev), to_state(to), action(act) {}
    };

    // ساختار برای ردیابی تلاش‌های اتصال مجدد
    struct ReconnectAttempt {
        uint8_t attempt_number;
        unsigned long attempt_time;
        bool success;
        
        ReconnectAttempt(uint8_t num, unsigned long time, bool succ = false)
            : attempt_number(num), attempt_time(time), success(succ) {}
    };

    // پیکربندی State Machine
    struct StateMachineConfig {
        uint8_t max_reconnect_attempts;
        uint32_t reconnect_delay_ms;
        uint32_t keepalive_interval_ms;
        uint32_t watchdog_timeout_ms;
        bool auto_reconnect;
        bool enable_watchdog;
        
        StateMachineConfig() : 
            max_reconnect_attempts(5),
            reconnect_delay_ms(5000),
            keepalive_interval_ms(30000),
            watchdog_timeout_ms(60000),
            auto_reconnect(true),
            enable_watchdog(true) {}
    };

    // آمار State Machine
    struct StateMachineStats {
        unsigned long total_state_changes;
        unsigned long total_tunnel_connections;
        unsigned long total_tunnel_disconnections;
        unsigned long total_errors;
        unsigned long total_reconnects;
        unsigned long total_data_sent;
        unsigned long total_data_received;
        unsigned long uptime_ms;
        unsigned long tunnel_uptime_ms;
        
        SystemState most_common_state;
        unsigned long state_durations[STATE_COUNT];
        unsigned long last_state_change;
        
        StateMachineStats() : 
            total_state_changes(0),
            total_tunnel_connections(0),
            total_tunnel_disconnections(0),
            total_errors(0),
            total_reconnects(0),
            total_data_sent(0),
            total_data_received(0),
            uptime_ms(0),
            tunnel_uptime_ms(0),
            most_common_state(STATE_BOOT),
            last_state_change(0) {
            memset(state_durations, 0, sizeof(state_durations));
        }
    };

    StateMachine();
    ~StateMachine();

    // مقداردهی اولیه
    bool begin(const StateMachineConfig &config = StateMachineConfig());
    
    // به‌روزرسانی State Machine (در loop اصلی فراخوانی شود)
    void update();
    
    // ارسال رویداد به State Machine
    bool sendEvent(SystemEvent event);
    bool sendEvent(SystemEvent event, const String &data);
    
    // دریافت وضعیت فعلی
    SystemState getCurrentState() const { return current_state; }
    SystemState getPreviousState() const { return previous_state; }
    String getStateString(SystemState state) const;
    String getEventString(SystemEvent event) const;
    
    // مدیریت State Machine
    void reset();
    void shutdown();
    void forceState(SystemState new_state);
    
    // مدیریت تونل
    void startTunnel();
    void stopTunnel();
    bool isTunnelActive() const;
    
    // مدیریت تلاش‌های اتصال مجدد
    void resetReconnectAttempts();
    uint8_t getReconnectAttempts() const { return reconnect_attempts; }
    uint8_t getMaxReconnectAttempts() const { return config.max_reconnect_attempts; }
    
    // تایمرها
    void resetWatchdog();
    void resetKeepalive();
    bool isWatchdogExpired() const;
    bool isKeepaliveExpired() const;
    
    // آمار و اطلاعات
    StateMachineStats getStats() const;
    String getStatsJSON() const;
    unsigned long getStateDuration() const;
    unsigned long getUptime() const;
    
    // ثبت‌کننده‌ها (Callbacks)
    typedef std::function<void(SystemState, SystemState)> StateChangeCallback;
    typedef std::function<void(SystemEvent, const String&)> EventCallback;
    typedef std::function<void(const String&)> LogCallback;
    
    void setStateChangeCallback(StateChangeCallback callback);
    void setEventCallback(EventCallback callback);
    void setLogCallback(LogCallback callback);
    
    // مدیریت Transition‌ها (برای کلاس‌های مشتق شده)
    virtual void setupTransitions() = 0; // خالص - باید توسط کلاس مشتق شده پیاده‌سازی شود
    
protected:
    // متغیرهای محافظت شده برای کلاس‌های مشتق شده
    SystemState current_state;
    SystemState previous_state;
    StateMachineConfig config;
    
    // Transition‌ها
    std::vector<StateTransition> transitions;
    
    // ثبت Transition
    void addTransition(SystemState from, SystemEvent event, SystemState to, 
                      std::function<void()> action = nullptr);
    
    // اجرای عملیات هنگام تغییر حالت
    virtual void onStateEnter(SystemState new_state);
    virtual void onStateExit(SystemState old_state);
    virtual void onStateUpdate(SystemState state);
    
    // توابع کمکی برای کلاس‌های مشتق شده
    void logMessage(const String &message, const String &source = "");
    void updateStats();
    
private:
    // متغیرهای خصوصی
    bool initialized;
    unsigned long state_entry_time;
    unsigned long last_keepalive_time;
    unsigned long last_watchdog_reset;
    unsigned long last_update_time;
    unsigned long system_start_time;
    
    // مدیریت تلاش‌های اتصال مجدد
    uint8_t reconnect_attempts;
    unsigned long next_reconnect_time;
    std::vector<ReconnectAttempt> reconnect_history;
    
    // آمار
    StateMachineStats stats;
    
    // Callback‌ها
    StateChangeCallback state_change_callback;
    EventCallback event_callback;
    LogCallback log_callback;
    
    // توابع داخلی
    bool findTransition(SystemState from, SystemEvent event, StateTransition &transition);
    void executeTransition(const StateTransition &transition);
    void handleReconnectLogic();
    void updateTimers();
    
    // واچ‌داگ
    void watchdogCheck();
    
    // مدیریت زمان‌بندی
    void calculateStateDurations();
    void updateMostCommonState();
};

#endif // STATE_MACHINE_H