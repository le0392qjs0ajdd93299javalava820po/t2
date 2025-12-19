#ifndef SITE_CONFIG_H
#define SITE_CONFIG_H

#include <Arduino.h>

// ============================================================================
// بخش ۱: اطلاعات پروژه و نسخه‌نگاری
// ============================================================================

#define SITE_FIRMWARE_NAME         "LSkw eUABU MSx1 - Site Firmware"
#define SITE_FIRMWARE_VERSION      "S/26x1"
#define SITE_FIRMWARE_BUILD        __DATE__ " " __TIME__
#define SITE_FIRMWARE_AUTHOR       "LavaShell Innovations™"
#define SITE_FIRMWARE_COPYRIGHT    "© 2019-2026 LavaShell Innovations™"

// نوع Firmware
#define FIRMWARE_TYPE_SITE         1
#define FIRMWARE_TYPE_HOME         0

// ============================================================================
// بخش ۲: تنظیمات سخت‌افزار ESP32
// ============================================================================

// پین‌های LED
#define LED_BUILTIN_PIN            2       // LED داخلی برد ESP32
#define LED_2_PIN                  4       // LED دوم (برای نمایش وضعیت)

// پین‌های W5500 (اتصال Ethernet)
#define W5500_CS_PIN               5       // Chip Select
#define W5500_RST_PIN              15      // Reset
#define W5500_INT_PIN              16      // Interrupt

// پروتکل ارتباطی W5500
#define W5500_SPI_CLOCK            30000000  // 30MHz
#define W5500_SPI_MODE             SPI_MODE0

// پین‌های دکمه‌ها
#define BOOT_BUTTON_PIN            0       // دکمه BOOT روی برد
#define MODE_SWITCH_PIN            35      // برای تغییر حالت واحدها

// پین‌های دیگر
#define I2C_SDA_PIN                21      // I2C SDA (اگر نیاز باشد)
#define I2C_SCL_PIN                22      // I2C SCL (اگر نیاز باشد)

// ============================================================================
// بخش ۳: تنظیمات شبکه و Ethernet
// ============================================================================

// تنظیمات پیش‌فرض شبکه
#define DEFAULT_SITE_SSID          "LSkw eUABU MSx1"
#define DEFAULT_SITE_PASSWORD      "lava0000"
#define DEFAULT_AP_SSID            "LSkw eUABU MSx1"
#define DEFAULT_AP_PASSWORD        "lava0000"

// پورت‌های شبکه
#define TUNNEL_PORT                2244    // پورت اصلی تونل TCP
#define WEB_SERVER_PORT            80      // پورت سرور وب
#define TELNET_PORT                23      // پورت Telnet (اختیاری)
#define SSH_PORT                   22      // پورت SSH (اختیاری)

// محدودیت‌های شبکه
#define MAX_TUNNEL_SESSIONS        5       // حداکثر اتصال همزمان تونل
#define MAX_WEB_CLIENTS            5       // حداکثر کلاینت وب همزمان
#define MAX_AP_CLIENTS             4       // حداکثر کلاینت Access Point

// Timeoutها
#define NETWORK_CONNECT_TIMEOUT    30000   // 30 ثانیه timeout برای اتصال شبکه
#define TUNNEL_CONNECT_TIMEOUT     10000   // 10 ثانیه timeout برای اتصال تونل
#define DHCP_TIMEOUT               15000   // 15 ثانیه timeout برای DHCP

// ============================================================================
// بخش ۴: پیکربندی تجهیزات اریکسون
// ============================================================================

// ساختار پیکربندی هر واحد
struct EricssonUnitConfig {
    const char* name;              // نام واحد (BBU, DUS, DUW)
    const char* ip_address;        // آدرس IP واحد
    const char* subnet_mask;       // Subnet Mask
    const char* gateway;           // Gateway
    const char* description;       // توضیحات
    uint16_t default_port;         // پورت پیش‌فرض
};

// پیکربندی BBU (Baseband Unit)
const EricssonUnitConfig BBU_CONFIG = {
    .name = "BBU",
    .ip_address = "169.254.2.3",
    .subnet_mask = "255.255.0.0",
    .gateway = "169.254.2.2",
    .description = "Baseband Unit (Ericsson)",
    .default_port = TUNNEL_PORT
};

// پیکربندی DUS (Digital Unit - Star)
const EricssonUnitConfig DUS_CONFIG = {
    .name = "DUS",
    .ip_address = "169.254.1.11",
    .subnet_mask = "255.255.255.0",
    .gateway = "169.254.1.10",
    .description = "Digital Unit - Star (Ericsson)",
    .default_port = TUNNEL_PORT
};

// پیکربندی DUW (Digital Unit - Wind)
const EricssonUnitConfig DUW_CONFIG = {
    .name = "DUW",
    .ip_address = "169.254.1.2",
    .subnet_mask = "255.255.0.0",
    .gateway = "169.254.1.1",
    .description = "Digital Unit - Wind (Ericsson)",
    .default_port = TUNNEL_PORT
};

// آرایه‌ای از همه واحدهای پشتیبانی شده
#define SUPPORTED_UNITS_COUNT      3
const EricssonUnitConfig* SUPPORTED_UNITS[SUPPORTED_UNITS_COUNT] = {
    &BBU_CONFIG,
    &DUS_CONFIG,
    &DUW_CONFIG
};

// ============================================================================
// بخش ۵: تنظیمات تونل TCP
// ============================================================================

// پارامترهای تونل
#define TUNNEL_KEEPALIVE_INTERVAL  30000   // 30 ثانیه (ارسال Keepalive)
#define TUNNEL_WATCHDOG_TIMEOUT    60000   // 60 ثانیه (Watchdog Timeout)
#define TUNNEL_RECONNECT_DELAY     5000    // 5 ثانیه تاخیر بین تلاش‌های مجدد
#define TUNNEL_MAX_RECONNECT_ATTEMPTS 5    // حداکثر 5 بار تلاش برای اتصال مجدد
#define TUNNEL_BUFFER_SIZE         2048    // اندازه بافر داده‌های تونل
#define TUNNEL_MAX_PACKET_SIZE     1460    // حداکثر سایز پکت TCP (MTU - Headers)

// فعال‌سازی ویژگی‌ها
#define ENABLE_TCP_PASSTHROUGH     1       // فعال‌سازی TCP Passthrough
#define ENABLE_TUNNEL_COMPRESSION  0       // فشرده‌سازی داده‌های تونل (اختیاری)
#define ENABLE_TUNNEL_ENCRYPTION   0       // رمزنگاری داده‌های تونل (اختیاری)

// ============================================================================
// بخش ۶: تنظیمات سیستم و مدیریت حافظه
// ============================================================================

// مدیریت حافظه
#define HEAP_WARNING_THRESHOLD     10240   // هشدار زمانی که heap کمتر از 10KB باشد
#define HEAP_CRITICAL_THRESHOLD    5120    // وضعیت بحرانی زمانی که heap کمتر از 5KB باشد
#define STACK_MONITOR_INTERVAL     60000   // هر 60 ثانیه stack را چک کن

// NVS (Non-Volatile Storage) تنظیمات
#define NVS_NAMESPACE              "lskw_site"
#define NVS_CONFIG_VERSION         1       // نسخه پیکربندی ذخیره شده

// تنظیمات LittleFS
#define LITTLEFS_BLOCK_SIZE        4096    // سایز بلوک فایل سیستم
#define MAX_FILE_COUNT             20      // حداکثر تعداد فایل‌ها
#define MAX_FILE_SIZE              (1024 * 1024)  // 1MB حداکثر سایز هر فایل

// ============================================================================
// بخش ۷: تنظیمات Web Server و رابط کاربری
// ============================================================================

// زمان‌بندی‌های Web Server
#define WEB_SESSION_TIMEOUT        86400000  // 24 ساعت (Timeout جلسات)
#define WEB_CACHE_TIMEOUT          3600000   // 1 ساعت (Timeout کش)
#define WEB_UPLOAD_TIMEOUT         300000    // 5 دقیقه (Timeout آپلود)

// محدودیت‌های Web Server
#define MAX_UPLOAD_FILE_SIZE       (512 * 1024)  // 512KB حداکثر سایز فایل آپلود
#define MAX_JSON_REQUEST_SIZE      4096     // 4KB حداکثر سایز درخواست JSON
#define MAX_FORM_DATA_SIZE         8192     // 8KB حداکثر سایز Form Data

// API Rate Limiting
#define API_RATE_LIMIT_WINDOW      60000    // 60 ثانیه (پنجره زمانی)
#define API_RATE_LIMIT_MAX_REQUESTS 60      // حداکثر 60 درخواست در دقیقه

// ============================================================================
// بخش ۸: تنظیمات لاگینگ و دیباگ
// ============================================================================

// سطوح لاگ
#define LOG_LEVEL_DEBUG            0
#define LOG_LEVEL_INFO             1
#define LOG_LEVEL_WARNING          2
#define LOG_LEVEL_ERROR            3
#define LOG_LEVEL_CRITICAL         4

// سطح لاگ پیش‌فرض
#ifndef DEFAULT_LOG_LEVEL
#define DEFAULT_LOG_LEVEL          LOG_LEVEL_INFO
#endif

// تنظیمات Log Manager
#define LOG_BUFFER_SIZE            50       // تعداد خطوط لاگ در حافظه
#define LOG_AUTO_SAVE_INTERVAL     60000    // هر 60 ثانیه لاگ‌ها را ذخیره کن
#define LOG_FILE_MAX_SIZE          (100 * 1024)  // 100KB حداکثر سایز فایل لاگ

// فعال‌سازی دیباگ
#ifdef DEBUG_ENABLED
    #define DEBUG_SERIAL           1        // چاپ در Serial
    #define DEBUG_WEB              1        // نمایش در وب
    #define DEBUG_LED              1        // نمایش با LED
#else
    #define DEBUG_SERIAL           0
    #define DEBUG_WEB              0
    #define DEBUG_LED              0
#endif

// ============================================================================
// بخش ۹: تنظیمات امنیتی
// ============================================================================

// اعتبارنامه‌های پیش‌فرض
#define DEFAULT_PANEL_PASSWORD     "lsadmin"        // رمز عبور پنل
#define DEFAULT_AP_PASSWORD        "lava0000"       // رمز عبور Access Point
#define DEFAULT_MIN_PANEL_PASSWORD_LENGTH 10        // حداقل طول رمز پنل
#define DEFAULT_MIN_AP_PASSWORD_LENGTH 8            // حداقل طول رمز AP

// تنظیمات احراز هویت
#define AUTH_MAX_ATTEMPTS          3        // حداکثر تلاش برای ورود
#define AUTH_LOCKOUT_TIME          300000   // 5 دقیقه قفل شدن پس از تلاش‌های ناموفق
#define AUTH_TOKEN_EXPIRY          86400000 // 24 ساعت اعتبار توکن

// تنظیمات Hash
#define HASH_SALT                  "LSkw_eUABU_SALT_2024"
#define HASH_ITERATIONS            10000    // تعداد دفعات تکرار الگوریتم hash

// ============================================================================
// بخش ۱۰: تنظیمات Backup و Restore
// ============================================================================

// فرمت فایل‌های Backup
#define BACKUP_FILE_EXTENSION      ".lskwsxql"
#define BACKUP_FILE_VERSION        "1.0"
#define MAX_BACKUP_FILES           5        // حداکثر تعداد فایل‌های بکاپ
#define BACKUP_AUTO_INTERVAL       86400000 // هر 24 ساعت بکاپ خودکار

// ============================================================================
// بخش ۱۱: رفتار LED و نشانگرها
// ============================================================================

// مدت زمان‌های LED
#define LED_BOOT_DURATION          3000     // 3 ثانیه روشن در بوت
#define LED_BOOTLOADER_BLINK_FAST  5000     // 5 ثانیه چشمک سریع (بوت‌لودر)
#define LED_PULSE_SLOW_CYCLE       5000     // 5 ثانیه چرخه پالس آهسته
#define LED_PULSE_FAST_CYCLE       2000     // 2 ثانیه چرخه پالس سریع

// رنگ‌های LED (اگر RGB باشد)
#define LED_COLOR_BOOT             0x0000FF // آبی (بوت)
#define LED_COLOR_NORMAL           0x00FF00 // سبز (عادی)
#define LED_COLOR_WARNING          0xFFA500 // نارنجی (هشدار)
#define LED_COLOR_ERROR            0xFF0000 // قرمز (خطا)
#define LED_COLOR_SUCCESS          0x00FF00 // سبز (موفقیت)

// ============================================================================
// بخش ۱۲: زمان‌بندی و تایمرها
// ============================================================================

// اینتروال‌های اصلی
#define MAIN_LOOP_DELAY            10       // تاخیر 10ms در loop اصلی
#define UPDATE_INTERVAL_FAST       100      // هر 100ms به‌روزرسانی سریع
#define UPDATE_INTERVAL_SLOW       1000     // هر 1 ثانیه به‌روزرسانی آهسته
#define UPDATE_INTERVAL_STATS      5000     // هر 5 ثانیه به‌روزرسانی آمار

// Watchdog تایمرها
#define WATCHDOG_TIMEOUT_SOFT      60000    // 60 ثانیه (نرم)
#define WATCHDOG_TIMEOUT_HARD      120000   // 120 ثانیه (سخت)

// ============================================================================
// بخش ۱۳: تنظیمات بهینه‌سازی و Performance
// ============================================================================

// بهینه‌سازی TCP
#define TCP_WINDOW_SIZE            8192     // اندازه پنجره TCP
#define TCP_MAX_SEGMENT_SIZE       1460     // حداکثر سایز سگمنت TCP
#define TCP_KEEPALIVE_IDLE         7200     // 2 ساعت (Keepalive Idle)
#define TCP_KEEPALIVE_INTERVAL     75       // 75 ثانیه (Keepalive Interval)
#define TCP_KEEPALIVE_COUNT        9        // تعداد Keepalive قبل از قطع

// بهینه‌سازی WiFi
#define WIFI_POWER_SAVE            WIFI_PS_NONE  // حالت صرفه‌جویی انرژی
#define WIFI_RECONNECT_INTERVAL    10000    // هر 10 ثانیه تلاش مجدد برای WiFi

// ============================================================================
// بخش ۱۴: Feature Flags و فعال‌سازی ماژول‌ها
// ============================================================================

// ماژول‌های اصلی
#define FEATURE_WEB_SERVER         1        // فعال‌سازی Web Server
#define FEATURE_WEB_SOCKET         1        // فعال‌سازی WebSocket
#define FEATURE_TUNNEL_ENGINE      1        // فعال‌سازی Tunnel Engine
#define FEATURE_AUTH_SYSTEM        1        // فعال‌سازی سیستم احراز هویت
#define FEATURE_BACKUP_RESTORE     1        // فعال‌سازی Backup/Restore
#define FEATURE_OTA_UPDATE         1        // فعال‌سازی OTA Update
#define FEATURE_FILE_UPLOAD        1        // فعال‌سازی آپلود فایل

// ماژول‌های اختیاری
#define FEATURE_TELNET_SERVER      0        // سرور Telnet (اختیاری)
#define FEATURE_MQTT_CLIENT        0        // کلاینت MQTT (اختیاری)
#define FEATURE_NTP_CLIENT         1        // کلاینت NTP (برای زمان)
#define FEATURE_SNTP_SERVER        0        // سرور SNTP (اختیاری)

// ============================================================================
// بخش ۱۵: تنظیمات تست و توسعه
// ============================================================================

// حالت تست
#ifdef TEST_MODE
    #define TEST_SKIP_NETWORK      0        // رد کردن تست شبکه
    #define TEST_SKIP_TUNNEL       0        // رد کردن تست تونل
    #define TEST_SKIP_WEB          0        // رد کردن تست وب
    #define TEST_FAST_BOOT         1        // بوت سریع برای تست
    #define TEST_DISABLE_AUTH      0        // غیرفعال کردن احراز هویت در تست
#endif

// حالت توسعه
#ifdef DEVELOPMENT_MODE
    #define DEV_ENABLE_SERIAL_DEBUG 1       // فعال‌سازی دیباگ سریال
    #define DEV_ENABLE_WEB_DEBUG    1       // فعال‌سازی دیباگ وب
    #define DEV_ENABLE_MEMORY_MONITOR 1     // مانیتورینگ حافظه
    #define DEV_ENABLE_PERFORMANCE_LOG 1    // لاگ عملکرد
#endif

// ============================================================================
// توابع کمکی
// ============================================================================

// بررسی نسخه Firmware
inline String getFirmwareVersion() {
    return String(SITE_FIRMWARE_NAME) + " v" + String(SITE_FIRMWARE_VERSION);
}

// دریافت نام واحد بر اساس index
inline const char* getUnitName(uint8_t index) {
    if (index < SUPPORTED_UNITS_COUNT) {
        return SUPPORTED_UNITS[index]->name;
    }
    return "UNKNOWN";
}

// دریافت پیکربندی واحد بر اساس نام
inline const EricssonUnitConfig* getUnitConfig(const String& unit_name) {
    for (uint8_t i = 0; i < SUPPORTED_UNITS_COUNT; i++) {
        if (strcmp(SUPPORTED_UNITS[i]->name, unit_name.c_str()) == 0) {
            return SUPPORTED_UNITS[i];
        }
    }
    return nullptr;
}

// بررسی فعال بودن Feature
inline bool isFeatureEnabled(uint8_t feature_flag) {
    return (feature_flag == 1);
}

// تولید شناسه منحصربه‌فرد دستگاه
inline String generateDeviceID() {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    
    char device_id[13];
    sprintf(device_id, "%02X%02X%02X%02X%02X%02X", 
            mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    
    return String(device_id);
}

#endif // SITE_CONFIG_H