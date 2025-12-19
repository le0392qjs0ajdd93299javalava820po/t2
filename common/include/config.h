#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include <IPAddress.h>

// تنظیمات کلی پروژه
namespace Config {

// =============================================
// تنظیمات سیستم
// =============================================
struct SystemConfig {
    // اطلاعات دستگاه
    String device_name;
    String device_id;
    String firmware_version;
    String firmware_type; // "site" یا "home"
    
    // تنظیمات سخت‌افزاری
    uint8_t led_pin;
    uint8_t button_pin;
    uint8_t w5500_cs_pin;
    uint8_t w5500_rst_pin;
    uint8_t w5500_int_pin;
    
    // تنظیمات سیستم
    bool enable_debug;
    bool enable_serial;
    uint32_t serial_baud;
    bool enable_watchdog;
    uint32_t watchdog_timeout;
    
    SystemConfig() :
        device_name("LSkw eUABU MSx1"),
        device_id(""),
        firmware_version("S/26x1 (LSkw/eUABU/MSx1)"),
        firmware_type("unknown"),
        led_pin(2),
        button_pin(0),
        w5500_cs_pin(5),
        w5500_rst_pin(4),
        w5500_int_pin(16),
        enable_debug(true),
        enable_serial(true),
        serial_baud(115200),
        enable_watchdog(true),
        watchdog_timeout(60000) {}
};

// =============================================
// تنظیمات شبکه
// =============================================
struct NetworkConfig {
    // تنظیمات WiFi
    String wifi_ap_ssid;
    String wifi_ap_password;
    String wifi_sta_ssid;
    String wifi_sta_password;
    
    // تنظیمات Ethernet (W5500)
    uint8_t mac[6];
    bool dhcp_enabled;
    IPAddress static_ip;
    IPAddress static_gateway;
    IPAddress static_subnet;
    IPAddress static_dns;
    
    // تنظیمات شبکه محلی
    IPAddress local_ip;
    IPAddress ap_ip;
    IPAddress subnet;
    
    NetworkConfig() :
        wifi_ap_ssid("LSkw eUABU MSx1"),
        wifi_ap_password("lava0000"),
        wifi_sta_ssid(""),
        wifi_sta_password(""),
        dhcp_enabled(true),
        static_ip(192, 168, 1, 100),
        static_gateway(192, 168, 1, 1),
        static_subnet(255, 255, 255, 0),
        static_dns(8, 8, 8, 8),
        local_ip(192, 168, 4, 1),
        ap_ip(192, 168, 4, 1),
        subnet(255, 255, 255, 0) {
        
        // MAC پیش‌فرض (مشخصات ESP32)
        mac[0] = 0x00;
        mac[1] = 0x11;
        mac[2] = 0x22;
        mac[3] = 0x33;
        mac[4] = 0x44;
        mac[5] = 0x55;
    }
};

// =============================================
// تنظیمات تجهیزات اریکسون (فقط برای Site)
// =============================================
struct EricssonUnitConfig {
    String name;
    IPAddress ip;
    IPAddress subnet;
    IPAddress gateway;
    uint16_t port;
    
    EricssonUnitConfig() :
        name(""),
        ip(0, 0, 0, 0),
        subnet(0, 0, 0, 0),
        gateway(0, 0, 0, 0),
        port(0) {}
    
    EricssonUnitConfig(const String& n, const IPAddress& i, const IPAddress& s, 
                      const IPAddress& g, uint16_t p = 0) :
        name(n), ip(i), subnet(s), gateway(g), port(p) {}
};

struct EricssonConfig {
    EricssonUnitConfig bbu;
    EricssonUnitConfig dus;
    EricssonUnitConfig duw;
    String selected_unit;
    
    EricssonConfig() :
        bbu("BBU", IPAddress(169, 254, 2, 3), 
            IPAddress(255, 255, 0, 0), 
            IPAddress(169, 254, 2, 2)),
        dus("DUS", IPAddress(169, 254, 1, 11), 
            IPAddress(255, 255, 255, 0), 
            IPAddress(169, 254, 1, 10)),
        duw("DUW", IPAddress(169, 254, 1, 2), 
            IPAddress(255, 255, 0, 0), 
            IPAddress(169, 254, 1, 1)),
        selected_unit("BBU") {}
    
    // دریافت تنظیمات واحد انتخاب شده
    EricssonUnitConfig getSelectedUnit() const {
        if (selected_unit == "BBU") return bbu;
        if (selected_unit == "DUS") return dus;
        if (selected_unit == "DUW") return duw;
        return bbu; // پیش‌فرض
    }
    
    // تغییر واحد انتخاب شده
    bool selectUnit(const String& unit_name) {
        if (unit_name == "BBU" || unit_name == "DUS" || unit_name == "DUW") {
            selected_unit = unit_name;
            return true;
        }
        return false;
    }
};

// =============================================
// تنظیمات تونل
// =============================================
struct TunnelConfig {
    // تنظیمات پایه
    uint16_t local_port;
    uint16_t remote_port;
    String remote_host;
    
    // تنظیمات اتصال
    uint8_t max_sessions;
    uint32_t keepalive_interval;
    uint32_t watchdog_timeout;
    bool tcp_passthrough;
    bool auto_reconnect;
    uint8_t max_reconnect_attempts;
    
    // تنظیمات کارایی
    uint16_t buffer_size;
    uint16_t max_packet_size;
    bool enable_compression;
    bool enable_encryption;
    
    TunnelConfig() :
        local_port(2244),
        remote_port(2244),
        remote_host(""),
        max_sessions(1),
        keepalive_interval(30000),    // 30 ثانیه
        watchdog_timeout(60000),      // 60 ثانیه
        tcp_passthrough(true),
        auto_reconnect(true),
        max_reconnect_attempts(5),
        buffer_size(4096),
        max_packet_size(1024),
        enable_compression(false),
        enable_encryption(false) {}
};

// =============================================
// تنظیمات رابط کاربری
// =============================================
struct UIConfig {
    // تنظیمات وب سرور
    uint16_t web_port;
    String web_hostname;
    uint8_t max_web_clients;
    
    // تنظیمات احراز هویت
    String panel_password;
    String ap_password;
    uint32_t session_timeout;
    
    // تنظیمات نمایش
    String ui_mode; // "dark" یا "light"
    bool auto_refresh;
    uint32_t refresh_interval;
    
    // تنظیمات لاگ
    uint16_t max_log_entries;
    bool auto_save_logs;
    uint32_t log_save_interval;
    
    UIConfig() :
        web_port(80),
        web_hostname("lskw-euabu"),
        max_web_clients(5),
        panel_password("lsadmin"),
        ap_password("lava0000"),
        session_timeout(86400000),    // 24 ساعت
        ui_mode("dark"),
        auto_refresh(true),
        refresh_interval(5000),       // 5 ثانیه
        max_log_entries(50),
        auto_save_logs(true),
        log_save_interval(60000) {}   // 60 ثانیه
};

// =============================================
// تنظیمات فایل سیستم
// =============================================
struct FilesystemConfig {
    String web_root;
    String log_directory;
    String backup_directory;
    String upload_directory;
    
    uint32_t max_file_size;
    uint32_t max_total_size;
    
    FilesystemConfig() :
        web_root("/web"),
        log_directory("/logs"),
        backup_directory("/backups"),
        upload_directory("/uploads"),
        max_file_size(1048576),   // 1MB
        max_total_size(10485760) {} // 10MB
};

// =============================================
// تنظیمات امنیتی
// =============================================
struct SecurityConfig {
    // تنظیمات احراز هویت
    bool require_auth;
    bool enable_https;
    String https_cert;
    String https_key;
    
    // تنظیمات فایروال
    bool enable_firewall;
    String allowed_ips;
    String blocked_ips;
    
    // تنظیمات رمزنگاری
    String encryption_key;
    String encryption_iv;
    
    SecurityConfig() :
        require_auth(true),
        enable_https(false),
        https_cert(""),
        https_key(""),
        enable_firewall(true),
        allowed_ips(""),
        blocked_ips(""),
        encryption_key(""),
        encryption_iv("") {}
};

// =============================================
// تنظیمات OTA و بروزرسانی
// =============================================
struct OTAConfig {
    bool enable_ota;
    String ota_url;
    String ota_username;
    String ota_password;
    uint32_t ota_check_interval;
    
    OTAConfig() :
        enable_ota(true),
        ota_url(""),
        ota_username(""),
        ota_password(""),
        ota_check_interval(3600000) {} // 1 ساعت
};

// =============================================
// تنظیمات NTP
// =============================================
struct NTPConfig {
    bool enable_ntp;
    String ntp_server;
    int8_t timezone;
    bool enable_dst;
    
    NTPConfig() :
        enable_ntp(true),
        ntp_server("pool.ntp.org"),
        timezone(3),    // Tehran timezone
        enable_dst(false) {}
};

// =============================================
// کلاس مدیریت تنظیمات
// =============================================
class ConfigManager {
public:
    // ساختار اصلی تنظیمات
    struct MainConfig {
        SystemConfig system;
        NetworkConfig network;
        EricssonConfig ericsson;
        TunnelConfig tunnel;
        UIConfig ui;
        FilesystemConfig filesystem;
        SecurityConfig security;
        OTAConfig ota;
        NTPConfig ntp;
        
        // افزودن تنظیمات سفارشی
        std::map<String, String> custom_settings;
    };
    
    ConfigManager();
    ~ConfigManager();
    
    // مقداردهی اولیه
    bool begin();
    bool begin(const String& firmware_type);
    
    // بارگذاری تنظیمات
    bool load();
    bool loadFromFile(const String& filename);
    bool loadFromJSON(const String& json);
    
    // ذخیره تنظیمات
    bool save();
    bool saveToFile(const String& filename);
    String saveToJSON();
    
    // دریافت تنظیمات
    MainConfig& get() { return config; }
    const MainConfig& get() const { return config; }
    
    // مدیریت تنظیمات سفارشی
    void setCustomSetting(const String& key, const String& value);
    String getCustomSetting(const String& key, const String& default_value = "");
    bool removeCustomSetting(const String& key);
    
    // مدیریت واحدهای اریکسون (مخصوص Site)
    bool selectEricssonUnit(const String& unit_name);
    EricssonUnitConfig getSelectedEricssonUnit() const;
    
    // اعتبارسنجی تنظیمات
    bool validate() const;
    String getValidationErrors() const;
    
    // بازنشانی به تنظیمات پیش‌فرض
    void resetToDefaults();
    
    // ایجاد پیکربندی برای Site
    void setupForSite();
    
    // ایجاد پیکربندی برای Home
    void setupForHome();
    
    // اطلاعات سیستم
    String getSystemInfo() const;
    String getNetworkInfo() const;
    String getConfigSummary() const;

private:
    MainConfig config;
    bool initialized;
    
    // توابع داخلی
    void setupDefaults();
    void generateDeviceID();
    void loadFromNVS();
    void saveToNVS();
    
    // اعتبارسنجی بخش‌های مختلف
    bool validateSystem() const;
    bool validateNetwork() const;
    bool validateEricsson() const;
    bool validateTunnel() const;
    bool validateUI() const;
    bool validateSecurity() const;
    
    // تبدیل‌ها
    String ipToString(const IPAddress& ip) const;
    IPAddress stringToIP(const String& ip_str) const;
    
    // لاگینگ
    void log(const String& message, const String& source = "ConfigManager");
};

// نمونه سراسری
extern ConfigManager configManager;

} // namespace Config

#endif // CONFIG_H