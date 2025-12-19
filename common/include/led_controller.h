#ifndef LED_CONTROLLER_H
#define LED_CONTROLLER_H

#include <Arduino.h>

class LEDController {
public:
    // حالت‌های مختلف LED
    enum LEDMode {
        LED_OFF = 0,           // خاموش
        LED_SOLID,             // روشن ثابت
        LED_BLINK_FAST,        // چشمک سریع (بوت‌لودر)
        LED_BLINK_SLOW,        // چشمک آهسته
        LED_PULSE_SLOW,        // پالس آهسته (5 ثانیه) - فریمور بالا آمده
        LED_PULSE_FAST,        // پالس سریع (2 ثانیه) - بعد از لاگین
        LED_BREATHING,         // حالت تنفسی (برای حالت Active)
        LED_PATTERN_BOOT,      // الگوی بوت (3 ثانیه روشن)
        LED_PATTERN_CONNECTING,// الگوی اتصال
        LED_PATTERN_ACTIVE,    // الگوی فعال (داده در حال انتقال)
        LED_PATTERN_ERROR,     // الگوی خطا
        LED_PATTERN_SUCCESS,   // الگوی موفقیت
        LED_CUSTOM             // حالت سفارشی
    };

    // رنگ‌های LED (اگر RGB باشد)
    struct LEDColor {
        uint8_t red;
        uint8_t green;
        uint8_t blue;
        
        LEDColor(uint8_t r = 0, uint8_t g = 0, uint8_t b = 0) 
            : red(r), green(g), blue(b) {}
        
        static LEDColor Blue() { return LEDColor(0, 0, 255); }
        static LEDColor Red() { return LEDColor(255, 0, 0); }
        static LEDColor Green() { return LEDColor(0, 255, 0); }
        static LEDColor Yellow() { return LEDColor(255, 255, 0); }
        static LEDColor Orange() { return LEDColor(255, 165, 0); }
        static LEDColor Purple() { return LEDColor(128, 0, 128); }
        static LEDColor White() { return LEDColor(255, 255, 255); }
    };

    // پیکربندی LED
    struct LEDConfig {
        uint8_t pin;
        bool is_rgb;
        uint8_t pin_red;
        uint8_t pin_green;
        uint8_t pin_blue;
        uint8_t default_brightness;
        LEDColor default_color;
        
        LEDConfig() : 
            pin(2),  // پین پیش‌فرض برای LED روی بردهای ESP32
            is_rgb(false),
            pin_red(0),
            pin_green(0),
            pin_blue(0),
            default_brightness(100),
            default_color(LEDColor::Blue()) {}
    };

    LEDController();
    ~LEDController();

    // مقداردهی اولیه
    bool begin(const LEDConfig &config = LEDConfig());
    bool begin(uint8_t pin, bool is_rgb = false, 
               uint8_t pin_r = 0, uint8_t pin_g = 0, uint8_t pin_b = 0);
    
    // کنترل حالت LED
    void setMode(LEDMode mode);
    void setMode(LEDMode mode, uint32_t duration_ms);
    LEDMode getCurrentMode() const { return current_mode; }
    
    // کنترل رنگ (اگر RGB باشد)
    void setColor(const LEDColor &color);
    void setColor(uint8_t r, uint8_t g, uint8_t b);
    LEDColor getCurrentColor() const { return current_color; }
    
    // کنترل روشنایی
    void setBrightness(uint8_t brightness);
    uint8_t getCurrentBrightness() const { return current_brightness; }
    
    // کنترل سرعت/فرکانس
    void setBlinkSpeed(uint32_t on_ms, uint32_t off_ms);
    void setPulseSpeed(uint32_t period_ms);
    void setBreathingSpeed(uint32_t cycle_ms);
    
    // حالت‌های خاص (براساس نیازهای پروژه)
    void setBootMode();           // 3 ثانیه روشن ثابت
    void setBootloaderMode();     // چشمک سریع 5 ثانیه
    void setFirmwareReadyMode();  // پالس آهسته (5 ثانیه چرخه)
    void setLoggedInMode();       // پالس سریع (2 ثانیه چرخه)
    void setTunnelActiveMode();   // حالت Active (براساس ترافیک)
    void setErrorMode();          // خطا (چشمک قرمز)
    void setWarningMode();        // هشدار (چشمک نارنجی)
    void setSuccessMode();        // موفقیت (چشمک سبز)
    
    // برای همگام‌سازی با ترافیک داده
    void onDataTransmitted();     // هنگام انتقال داده
    void onDataReceived();        // هنگام دریافت داده
    
    // انیمیشن سفارشی
    void setCustomPattern(const uint8_t* pattern, size_t length, 
                         uint32_t frame_duration_ms);
    
    // به‌روزرسانی LED (فراخوانی در loop اصلی)
    void update();
    
    // دریافت وضعیت
    bool isOn() const { return led_on; }
    String getModeString() const;
    String getStatusJSON();
    
    // ذخیره/بازیابی تنظیمات
    void saveSettings();
    void loadSettings();

private:
    LEDConfig config;
    LEDMode current_mode;
    LEDMode previous_mode;
    LEDColor current_color;
    uint8_t current_brightness;
    bool led_on;
    bool initialized;
    
    // تایمرها و زمان‌بندی
    unsigned long last_update_time;
    unsigned long mode_start_time;
    uint32_t mode_duration;
    
    // پارامترهای انیمیشن
    uint32_t blink_on_time;
    uint32_t blink_off_time;
    uint32_t pulse_period;
    uint32_t breathing_cycle;
    
    // برای پالس و تنفسی
    float pulse_phase;
    float breathing_phase;
    
    // برای الگوی سفارشی
    uint8_t* custom_pattern;
    size_t custom_pattern_length;
    uint32_t custom_frame_duration;
    size_t current_pattern_index;
    unsigned long last_pattern_update;
    
    // توابع داخلی
    void initPins();
    void writeLED(bool state);
    void writeLED(uint8_t brightness);
    void writeRGB(const LEDColor &color);
    
    // توابع انیمیشن
    void updateOff();
    void updateSolid();
    void updateBlinkFast();
    void updateBlinkSlow();
    void updatePulseSlow();
    void updatePulseFast();
    void updateBreathing();
    void updatePatternBoot();
    void updatePatternConnecting();
    void updatePatternActive();
    void updatePatternError();
    void updatePatternSuccess();
    void updateCustom();
    
    // محاسبات پالس
    uint8_t calculatePulseBrightness();
    uint8_t calculateBreathingBrightness();
    
    // ابزارهای کمکی
    uint8_t scaleBrightness(uint8_t brightness);
    void resetAnimationState();
    
    // حالت اضطراری
    void emergencySignal();
};

extern LEDController ledController;

#endif // LED_CONTROLLER_H