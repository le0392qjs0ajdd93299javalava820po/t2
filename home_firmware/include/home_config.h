#ifndef HOME_CONFIG_H
#define HOME_CONFIG_H

#include <Arduino.h>
#include <IPAddress.h>

// تنظیمات مخصوص Home Firmware
namespace HomeConfig {

    // تنظیمات شبکه WiFi برای Home
    struct WiFiConfig {
        String ssid;                // SSID شبکه WiFi خانگی
        String password;            // رمز عبور WiFi
        String hostname;            // نام دستگاه در شبکه
        int32_t rssi_threshold;     // حداقل قدرت سیگنال (-dBm)
        uint16_t connect_timeout;   // تایم‌اوت اتصال (ثانیه)
        uint8_t max_retries;        // حداکثر تلاش برای اتصال
        bool dhcp_enabled;          // فعال بودن DHCP
        IPAddress static_ip;        // IP استاتیک
        IPAddress static_gateway;   // Gateway استاتیک
        IPAddress static_subnet;    // Subnet استاتیک
        IPAddress dns1;             // DNS اول
        IPAddress dns2;             // DNS دوم
        
        WiFiConfig() : 
            ssid(""),
            password(""),
            hostname("LSkw-Home"),
            rssi_threshold(-70),
            connect_timeout(30),
            max_retries(5),
            dhcp_enabled(true),
            static_ip(0, 0, 0, 0),
            static_gateway(0, 0, 0, 0),
            static_subnet(0, 0, 0, 0),
            dns1(8, 8, 8, 8),
            dns2(8, 8, 4, 4) {}
    };

    // تنظیمات تونل برای Home (کلاینت)
    struct TunnelConfig {
        String site_host;           // آدرس IP یا Hostname سایت
        uint16_t site_port;         // پورت سایت (پیش‌فرض 2244)
        uint16_t local_port;        // پورت محلی برای شنیدن
        uint8_t max_sessions;       // حداکثر سشن‌های همزمان (1-5)
        uint32_t keepalive_interval; // فاصله ارسال keepalive (میلی‌ثانیه)
        uint32_t watchdog_timeout;  // تایم‌اوت واچ‌داگ (میلی‌ثانیه)
        uint32_t reconnect_delay;   // تاخیر بین تلاش‌های اتصال مجدد
        uint8_t max_reconnect_attempts; // حداکثر تلاش برای اتصال مجدد
        bool auto_reconnect;        // اتصال مجدد خودکار
        bool tcp_passthrough;       // فعال‌سازی TCP Passthrough
        uint32_t buffer_size;       // اندازه بافر داده
        
        TunnelConfig() : 
            site_host(""),
            site_port(2244),
            local_port(2244),
            max_sessions(1),
            keepalive_interval(30000),  // 30 ثانیه
            watchdog_timeout(60000),    // 60 ثانیه
            reconnect_delay(5000),      // 5 ثانیه
            max_reconnect_attempts(5),
            auto_reconnect(true),
            tcp_passthrough(true),
            buffer_size(4096) {}
    };

    // تنظیمات سیستم Home
    struct SystemConfig {
        String device_name;         // نام دستگاه
        String firmware_version;    // نسخه فریمور
        uint32_t watchdog_timeout;  // تایم‌اوت واچ‌داگ سیستم (میلی‌ثانیه)
        bool enable_led;            // فعال‌سازی LED
        bool enable_serial_debug;   // فعال‌سازی دیباگ سریال
        bool auto_start_tunnel;     // شروع خودکار تونل
        uint8_t led_pin;            // پین LED
        uint32_t boot_delay;        // تاخیر بوت (میلی‌ثانیه)
        
        SystemConfig() : 
            device_name("LSkw Home Unit"),
            firmware_version("S/26x1 (LSkw/eUABU/MSx1)"),
            watchdog_timeout(120000),   // 2 دقیقه
            enable_led(true),
            enable_serial_debug(true),
            auto_start_tunnel(true),
            led_pin(2),
            boot_delay(2000) {}
    };

    // تنظیمات احراز هویت
    struct AuthConfig {
        String panel_password;      // رمز عبور پنل
        String ap_password;         // رمز عبور Access Point
        uint32_t session_timeout;   // تایم‌اوت جلسه (میلی‌ثانیه)
        bool enable_ap;             // فعال‌سازی Access Point
        String ap_ssid;             // SSID Access Point
        uint8_t ap_channel;         // کانال Access Point
        bool ap_hidden;             // مخفی بودن Access Point
        uint8_t ap_max_connections; // حداکثر اتصال‌های همزمان
        
        AuthConfig() : 
            panel_password("lsadmin"),
            ap_password("lava0000"),
            session_timeout(86400000), // 24 ساعت
            enable_ap(false),
            ap_ssid("LSkw-Home-AP"),
            ap_channel(1),
            ap_hidden(false),
            ap_max_connections(4) {}
    };

    // تنظیمات UI وب
    struct UIConfig {
        String title;               // عنوان صفحه وب
        String theme;               // تم (dark/light/auto)
        bool auto_refresh;          // بروزرسانی خودکار صفحه
        uint16_t refresh_interval;  // فاصله بروزرسانی (ثانیه)
        bool enable_charts;         // فعال‌سازی نمودارها
        bool enable_logs;           // فعال‌سازی نمایش لاگ‌ها
        bool enable_metrics;        // فعال‌سازی متریک‌ها
        String language;            // زبان (en/fa)
        
        UIConfig() : 
            title("LSkw Home - Remote LMT Tunnel"),
            theme("dark"),
            auto_refresh(true),
            refresh_interval(5),
            enable_charts(true),
            enable_logs(true),
            enable_metrics(true),
            language("en") {}
    };

    // تنظیمات پشتیبان‌گیری
    struct BackupConfig {
        bool auto_backup;           // پشتیبان‌گیری خودکار
        uint32_t backup_interval;   // فاصله پشتیبان‌گیری (میلی‌ثانیه)
        uint8_t max_backups;        // حداکثر تعداد بکاپ‌ها
        bool compress_backups;      // فشرده‌سازی بکاپ‌ها
        String backup_path;         // مسیر ذخیره بکاپ‌ها
        
        BackupConfig() : 
            auto_backup(false),
            backup_interval(86400000), // هر 24 ساعت
            max_backups(10),
            compress_backups(true),
            backup_path("/backups") {}
    };

    // ساختار کلی تنظیمات Home
    struct HomeConfig {
        WiFiConfig wifi;
        TunnelConfig tunnel;
        SystemConfig system;
        AuthConfig auth;
        UIConfig ui;
        BackupConfig backup;
        
        // پرچم‌های وضعیت
        bool configured;            // آیا تنظیمات بارگذاری شده؟
        bool validated;             // آیا تنظیمات معتبر هستند؟
        unsigned long last_modified; // زمان آخرین تغییر
        
        HomeConfig() : 
            configured(false),
            validated(false),
            last_modified(0) {}
    };

    // توابع مدیریت تنظیمات
    class ConfigManager {
    public:
        // بارگذاری تنظیمات از NVS
        static bool load(HomeConfig& config);
        
        // ذخیره تنظیمات در NVS
        static bool save(const HomeConfig& config);
        
        // بازنشانی به تنظیمات کارخانه
        static void resetToFactory(HomeConfig& config);
        
        // اعتبارسنجی تنظیمات
        static bool validate(HomeConfig& config);
        
        // دریافت تنظیمات پیش‌فرض
        static HomeConfig getDefaults();
        
        // تبدیل به JSON
        static String toJSON(const HomeConfig& config);
        
        // بارگذاری از JSON
        static bool fromJSON(HomeConfig& config, const String& json);
        
        // مقایسه دو تنظیمات
        static bool equals(const HomeConfig& config1, const HomeConfig& config2);
        
        // کپی تنظیمات
        static void copy(HomeConfig& dest, const HomeConfig& src);
        
        // نمایش تنظیمات (دیباگ)
        static void print(const HomeConfig& config);
        
        // بررسی تغییرات
        static bool isChanged(const HomeConfig& old_config, const HomeConfig& new_config);
        
        // اعمال تنظیمات شبکه
        static void applyNetworkConfig(const WiFiConfig& wifi_config);
        
        // اعمال تنظیمات سیستم
        static void applySystemConfig(const SystemConfig& system_config);
    };

    // ثابت‌ها
    const String CONFIG_NAMESPACE = "home_config";
    const String CONFIG_VERSION = "1.0";
    const uint32_t CONFIG_TIMEOUT = 5000; // 5 ثانیه

} // namespace HomeConfig

#endif // HOME_CONFIG_H