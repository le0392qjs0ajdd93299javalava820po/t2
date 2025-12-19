#include "led_controller.h"
#include "log_manager.h"
#include "nvs_manager.h"
#include <math.h>

LEDController ledController;

LEDController::LEDController() : 
    current_mode(LED_OFF),
    previous_mode(LED_OFF),
    current_color(LEDColor::Blue()),
    current_brightness(100),
    led_on(false),
    initialized(false),
    last_update_time(0),
    mode_start_time(0),
    mode_duration(0),
    blink_on_time(100),
    blink_off_time(100),
    pulse_period(5000),      // 5 ثانیه پیش‌فرض
    breathing_cycle(3000),
    pulse_phase(0.0),
    breathing_phase(0.0),
    custom_pattern(nullptr),
    custom_pattern_length(0),
    custom_frame_duration(100),
    current_pattern_index(0),
    last_pattern_update(0) {
}

LEDController::~LEDController() {
    if (custom_pattern != nullptr) {
        delete[] custom_pattern;
    }
}

bool LEDController::begin(const LEDConfig &config) {
    this->config = config;
    return begin(config.pin, config.is_rgb, 
                 config.pin_red, config.pin_green, config.pin_blue);
}

bool LEDController::begin(uint8_t pin, bool is_rgb, 
                         uint8_t pin_r, uint8_t pin_g, uint8_t pin_b) {
    config.pin = pin;
    config.is_rgb = is_rgb;
    
    if (is_rgb) {
        config.pin_red = pin_r;
        config.pin_green = pin_g;
        config.pin_blue = pin_b;
    }
    
    initPins();
    
    // تنظیم رزولوشن PWM برای ESP32
    if (is_rgb) {
        ledcSetup(0, 5000, 8); // کانال 0 برای قرمز
        ledcSetup(1, 5000, 8); // کانال 1 برای سبز
        ledcSetup(2, 5000, 8); // کانال 2 برای آبی
        
        ledcAttachPin(config.pin_red, 0);
        ledcAttachPin(config.pin_green, 1);
        ledcAttachPin(config.pin_blue, 2);
    } else {
        ledcSetup(0, 5000, 8);
        ledcAttachPin(config.pin, 0);
    }
    
    // بارگذاری تنظیمات ذخیره شده
    loadSettings();
    
    initialized = true;
    setMode(LED_OFF);
    
    logManager.info("LED controller initialized", "LEDController");
    logManager.info("LED pin: " + String(config.pin) + 
                   ", RGB: " + String(config.is_rgb ? "Yes" : "No"), 
                   "LEDController");
    
    return true;
}

void LEDController::initPins() {
    if (config.is_rgb) {
        pinMode(config.pin_red, OUTPUT);
        pinMode(config.pin_green, OUTPUT);
        pinMode(config.pin_blue, OUTPUT);
        digitalWrite(config.pin_red, LOW);
        digitalWrite(config.pin_green, LOW);
        digitalWrite(config.pin_blue, LOW);
    } else {
        pinMode(config.pin, OUTPUT);
        digitalWrite(config.pin, LOW);
    }
}

void LEDController::setMode(LEDMode mode) {
    setMode(mode, 0); // بدون محدودیت زمانی
}

void LEDController::setMode(LEDMode mode, uint32_t duration_ms) {
    if (!initialized) return;
    
    // اگر حالت جدید با فعلی یکسان باشد
    if (current_mode == mode && mode_duration == duration_ms) {
        return;
    }
    
    previous_mode = current_mode;
    current_mode = mode;
    mode_duration = duration_ms;
    mode_start_time = millis();
    
    // ریست حالت انیمیشن
    resetAnimationState();
    
    logManager.debug("LED mode changed: " + getModeString(), "LEDController");
    
    // اگر مدت زمان مشخص شده، تایمر را تنظیم کن
    if (duration_ms > 0) {
        logManager.debug("Mode duration: " + String(duration_ms) + "ms", "LEDController");
    }
}

void LEDController::setColor(const LEDColor &color) {
    current_color = color;
    
    // اگر در حالت solid هستیم، فوراً رنگ را اعمال کن
    if (current_mode == LED_SOLID) {
        writeRGB(current_color);
    }
}

void LEDController::setColor(uint8_t r, uint8_t g, uint8_t b) {
    setColor(LEDColor(r, g, b));
}

void LEDController::setBrightness(uint8_t brightness) {
    current_brightness = constrain(brightness, 0, 100);
    config.default_brightness = current_brightness;
    
    // اگر LED روشن است، روشنایی را فوراً اعمال کن
    if (led_on) {
        writeLED(scaleBrightness(current_brightness));
    }
}

void LEDController::setBlinkSpeed(uint32_t on_ms, uint32_t off_ms) {
    blink_on_time = on_ms;
    blink_off_time = off_ms;
}

void LEDController::setPulseSpeed(uint32_t period_ms) {
    pulse_period = period_ms;
}

void LEDController::setBreathingSpeed(uint32_t cycle_ms) {
    breathing_cycle = cycle_ms;
}

void LEDController::setBootMode() {
    setMode(LED_PATTERN_BOOT, 3000); // 3 ثانیه
    logManager.info("LED: Boot mode (3 seconds solid)", "LEDController");
}

void LEDController::setBootloaderMode() {
    setMode(LED_BLINK_FAST, 5000); // 5 ثانیه چشمک سریع
    setBlinkSpeed(100, 100); // چشمک بسیار سریع
    logManager.info("LED: Bootloader mode (5 seconds fast blink)", "LEDController");
}

void LEDController::setFirmwareReadyMode() {
    setMode(LED_PULSE_SLOW); // پالس آهسته
    setPulseSpeed(5000); // چرخه 5 ثانیه
    logManager.info("LED: Firmware ready (slow pulse, 5s cycle)", "LEDController");
}

void LEDController::setLoggedInMode() {
    setMode(LED_PULSE_FAST); // پالس سریع
    setPulseSpeed(2000); // چرخه 2 ثانیه
    logManager.info("LED: User logged in (fast pulse, 2s cycle)", "LEDController");
}

void LEDController::setTunnelActiveMode() {
    setMode(LED_PATTERN_ACTIVE); // الگوی فعال
    logManager.info("LED: Tunnel active (traffic pattern)", "LEDController");
}

void LEDController::setErrorMode() {
    setMode(LED_PATTERN_ERROR); // الگوی خطا
    setColor(LEDColor::Red());
    logManager.warning("LED: Error mode (red blinking)", "LEDController");
}

void LEDController::setWarningMode() {
    setMode(LED_PATTERN_ERROR); // از همان الگوی خطا استفاده می‌کنیم
    setColor(LEDColor::Orange());
    logManager.warning("LED: Warning mode (orange blinking)", "LEDController");
}

void LEDController::setSuccessMode() {
    setMode(LED_PATTERN_SUCCESS); // الگوی موفقیت
    setColor(LEDColor::Green());
    logManager.info("LED: Success mode (green pattern)", "LEDController");
}

void LEDController::onDataTransmitted() {
    // اگر در حالت فعال باشیم، یک فلش کوتاه بده
    if (current_mode == LED_PATTERN_ACTIVE) {
        // می‌توانیم روشنایی را موقتاً افزایش دهیم
        uint8_t temp_brightness = current_brightness;
        setBrightness(min(100, current_brightness + 30));
        
        // بعد از 50ms به حالت قبل برگرد
        static unsigned long last_transmit = 0;
        if (millis() - last_transmit > 50) {
            setBrightness(temp_brightness);
            last_transmit = millis();
        }
    }
}

void LEDController::onDataReceived() {
    // مشابه انتقال داده
    onDataTransmitted();
}

void LEDController::setCustomPattern(const uint8_t* pattern, size_t length, 
                                    uint32_t frame_duration_ms) {
    if (custom_pattern != nullptr) {
        delete[] custom_pattern;
    }
    
    custom_pattern_length = length;
    custom_frame_duration = frame_duration_ms;
    custom_pattern = new uint8_t[length];
    
    for (size_t i = 0; i < length; i++) {
        custom_pattern[i] = pattern[i];
    }
    
    setMode(LED_CUSTOM);
}

void LEDController::update() {
    if (!initialized) return;
    
    unsigned long current_time = millis();
    
    // بررسی اینکه آیا مدت زمان حالت به پایان رسیده
    if (mode_duration > 0 && (current_time - mode_start_time >= mode_duration)) {
        setMode(previous_mode); // بازگشت به حالت قبلی
        return;
    }
    
    // به‌روزرسانی براساس حالت فعلی
    switch (current_mode) {
        case LED_OFF:
            updateOff();
            break;
        case LED_SOLID:
            updateSolid();
            break;
        case LED_BLINK_FAST:
            updateBlinkFast();
            break;
        case LED_BLINK_SLOW:
            updateBlinkSlow();
            break;
        case LED_PULSE_SLOW:
            updatePulseSlow();
            break;
        case LED_PULSE_FAST:
            updatePulseFast();
            break;
        case LED_BREATHING:
            updateBreathing();
            break;
        case LED_PATTERN_BOOT:
            updatePatternBoot();
            break;
        case LED_PATTERN_CONNECTING:
            updatePatternConnecting();
            break;
        case LED_PATTERN_ACTIVE:
            updatePatternActive();
            break;
        case LED_PATTERN_ERROR:
            updatePatternError();
            break;
        case LED_PATTERN_SUCCESS:
            updatePatternSuccess();
            break;
        case LED_CUSTOM:
            updateCustom();
            break;
    }
    
    last_update_time = current_time;
}

void LEDController::updateOff() {
    writeLED(false);
    led_on = false;
}

void LEDController::updateSolid() {
    if (config.is_rgb) {
        writeRGB(current_color);
    } else {
        writeLED(scaleBrightness(current_brightness));
    }
    led_on = true;
}

void LEDController::updateBlinkFast() {
    unsigned long current_time = millis();
    uint32_t cycle_time = blink_on_time + blink_off_time;
    uint32_t cycle_position = current_time % cycle_time;
    
    if (cycle_position < blink_on_time) {
        if (config.is_rgb) {
            writeRGB(current_color);
        } else {
            writeLED(scaleBrightness(current_brightness));
        }
        led_on = true;
    } else {
        writeLED(false);
        led_on = false;
    }
}

void LEDController::updateBlinkSlow() {
    // مانند blinkFast اما با زمان‌های بیشتر
    unsigned long current_time = millis();
    uint32_t cycle_time = 1000; // 1 ثانیه روشن، 1 ثانیه خاموش
    uint32_t cycle_position = current_time % cycle_time;
    
    if (cycle_position < 500) {
        if (config.is_rgb) {
            writeRGB(current_color);
        } else {
            writeLED(scaleBrightness(current_brightness));
        }
        led_on = true;
    } else {
        writeLED(false);
        led_on = false;
    }
}

void LEDController::updatePulseSlow() {
    pulse_period = 5000; // 5 ثانیه
    uint8_t brightness = calculatePulseBrightness();
    writeLED(brightness);
    led_on = brightness > 0;
}

void LEDController::updatePulseFast() {
    pulse_period = 2000; // 2 ثانیه
    uint8_t brightness = calculatePulseBrightness();
    writeLED(brightness);
    led_on = brightness > 0;
}

void LEDController::updateBreathing() {
    uint8_t brightness = calculateBreathingBrightness();
    writeLED(brightness);
    led_on = brightness > 0;
}

void LEDController::updatePatternBoot() {
    // 3 ثانیه روشن ثابت
    if (millis() - mode_start_time < 3000) {
        updateSolid();
    } else {
        // بعد از 3 ثانیه به حالت چشمک سریع برای بوت‌لودر
        setMode(LED_BLINK_FAST);
    }
}

void LEDController::updatePatternConnecting() {
    // الگوی اتصال: سه چشمک سریع، یک وقفه
    unsigned long pattern_time = (millis() - mode_start_time) % 2000;
    
    if (pattern_time < 300) {
        updateSolid();
    } else if (pattern_time < 600) {
        updateOff();
    } else if (pattern_time < 900) {
        updateSolid();
    } else if (pattern_time < 1200) {
        updateOff();
    } else if (pattern_time < 1500) {
        updateSolid();
    } else {
        updateOff();
    }
}

void LEDController::updatePatternActive() {
    // الگوی فعال: پالس نرم با تغییرات کوچک
    unsigned long current_time = millis();
    
    // پالس اصلی با فرکانس متوسط
    float main_pulse = (sin(2 * PI * current_time / 3000.0) + 1.0) / 2.0;
    
    // نوسانات کوچک سریع‌تر
    float fast_mod = (sin(2 * PI * current_time / 500.0) + 1.0) / 2.0 * 0.3;
    
    float combined = main_pulse * 0.7 + fast_mod * 0.3;
    uint8_t brightness = scaleBrightness(combined * current_brightness);
    
    writeLED(brightness);
    led_on = brightness > 0;
}

void LEDController::updatePatternError() {
    // الگوی خطا: 3 چشمک کوتاه، وقفه بلند
    unsigned long pattern_time = (millis() - mode_start_time) % 3000;
    
    if (pattern_time < 100) {
        updateSolid();
    } else if (pattern_time < 200) {
        updateOff();
    } else if (pattern_time < 300) {
        updateSolid();
    } else if (pattern_time < 400) {
        updateOff();
    } else if (pattern_time < 500) {
        updateSolid();
    } else {
        updateOff();
    }
}

void LEDController::updatePatternSuccess() {
    // الگوی موفقیت: 2 پالس بلند
    unsigned long pattern_time = (millis() - mode_start_time) % 2000;
    
    if (pattern_time < 500) {
        // پالس اول
        float pulse = sin(PI * pattern_time / 500.0);
        uint8_t brightness = scaleBrightness(pulse * current_brightness);
        writeLED(brightness);
        led_on = brightness > 0;
    } else if (pattern_time < 1000) {
        // وقفه کوتاه
        updateOff();
    } else if (pattern_time < 1500) {
        // پالس دوم
        float pulse = sin(PI * (pattern_time - 1000) / 500.0);
        uint8_t brightness = scaleBrightness(pulse * current_brightness);
        writeLED(brightness);
        led_on = brightness > 0;
    } else {
        updateOff();
    }
}

void LEDController::updateCustom() {
    if (custom_pattern == nullptr || custom_pattern_length == 0) {
        setMode(LED_SOLID);
        return;
    }
    
    unsigned long current_time = millis();
    
    if (current_time - last_pattern_update >= custom_frame_duration) {
        current_pattern_index = (current_pattern_index + 1) % custom_pattern_length;
        last_pattern_update = current_time;
    }
    
    uint8_t brightness = custom_pattern[current_pattern_index];
    writeLED(scaleBrightness(brightness));
    led_on = brightness > 0;
}

uint8_t LEDController::calculatePulseBrightness() {
    unsigned long current_time = millis();
    float phase = 2 * PI * (current_time % pulse_period) / pulse_period;
    
    // استفاده از سینوس برای پالس نرم
    float pulse = (sin(phase - PI/2) + 1.0) / 2.0;
    
    // اعمال منحنی easing برای نرم‌تر شدن
    pulse = pulse * pulse * (3 - 2 * pulse);
    
    return scaleBrightness(pulse * current_brightness);
}

uint8_t LEDController::calculateBreathingBrightness() {
    unsigned long current_time = millis();
    float phase = 2 * PI * (current_time % breathing_cycle) / breathing_cycle;
    
    // الگوی تنفسی: آهسته روشن، سریع خاموش
    float breath;
    if (phase < PI) {
        // نیمه اول: روشن شدن
        breath = sin(phase);
    } else {
        // نیمه دوم: خاموش شدن سریع‌تر
        breath = pow(sin(phase), 2);
    }
    
    return scaleBrightness(breath * current_brightness);
}

void LEDController::writeLED(bool state) {
    if (!initialized) return;
    
    if (config.is_rgb) {
        if (state) {
            writeRGB(current_color);
        } else {
            writeRGB(LEDColor(0, 0, 0));
        }
    } else {
        digitalWrite(config.pin, state ? HIGH : LOW);
    }
}

void LEDController::writeLED(uint8_t brightness) {
    if (!initialized) return;
    
    if (config.is_rgb) {
        // برای RGB، رنگ را با روشنایی مقیاس کن
        LEDColor scaled_color = current_color;
        float scale = brightness / 255.0;
        scaled_color.red = constrain(scaled_color.red * scale, 0, 255);
        scaled_color.green = constrain(scaled_color.green * scale, 0, 255);
        scaled_color.blue = constrain(scaled_color.blue * scale, 0, 255);
        writeRGB(scaled_color);
    } else {
        ledcWrite(0, brightness);
    }
}

void LEDController::writeRGB(const LEDColor &color) {
    if (!initialized || !config.is_rgb) return;
    
    ledcWrite(0, color.red);
    ledcWrite(1, color.green);
    ledcWrite(2, color.blue);
}

uint8_t LEDController::scaleBrightness(uint8_t brightness) {
    // تبدیل از 0-100 به 0-255 برای PWM
    return map(brightness, 0, 100, 0, 255);
}

uint8_t LEDController::scaleBrightness(float brightness) {
    // تبدیل از 0.0-1.0 به 0-255
    return scaleBrightness(constrain(brightness * 100, 0, 100));
}

void LEDController::resetAnimationState() {
    pulse_phase = 0.0;
    breathing_phase = 0.0;
    current_pattern_index = 0;
    last_pattern_update = millis();
}

void LEDController::emergencySignal() {
    // سیگنال اضطراری: چشمک‌های بسیار سریع قرمز
    setColor(LEDColor::Red());
    setBlinkSpeed(50, 50);
    setMode(LED_BLINK_FAST, 10000); // 10 ثانیه
}

String LEDController::getModeString() const {
    switch (current_mode) {
        case LED_OFF: return "OFF";
        case LED_SOLID: return "SOLID";
        case LED_BLINK_FAST: return "BLINK_FAST";
        case LED_BLINK_SLOW: return "BLINK_SLOW";
        case LED_PULSE_SLOW: return "PULSE_SLOW";
        case LED_PULSE_FAST: return "PULSE_FAST";
        case LED_BREATHING: return "BREATHING";
        case LED_PATTERN_BOOT: return "PATTERN_BOOT";
        case LED_PATTERN_CONNECTING: return "PATTERN_CONNECTING";
        case LED_PATTERN_ACTIVE: return "PATTERN_ACTIVE";
        case LED_PATTERN_ERROR: return "PATTERN_ERROR";
        case LED_PATTERN_SUCCESS: return "PATTERN_SUCCESS";
        case LED_CUSTOM: return "CUSTOM";
        default: return "UNKNOWN";
    }
}

String LEDController::getStatusJSON() {
    String json = "{";
    json += "\"mode\":\"" + getModeString() + "\",";
    json += "\"brightness\":" + String(current_brightness) + ",";
    json += "\"color\":{\"r\":" + String(current_color.red) + 
            ",\"g\":" + String(current_color.green) + 
            ",\"b\":" + String(current_color.blue) + "},";
    json += "\"is_on\":" + String(led_on ? "true" : "false") + ",";
    json += "\"initialized\":" + String(initialized ? "true" : "false");
    json += "}";
    return json;
}

void LEDController::saveSettings() {
    nvsManager.saveInt("led_mode", current_mode);
    nvsManager.saveInt("led_brightness", current_brightness);
    nvsManager.saveInt("led_color_r", current_color.red);
    nvsManager.saveInt("led_color_g", current_color.green);
    nvsManager.saveInt("led_color_b", current_color.blue);
    logManager.debug("LED settings saved", "LEDController");
}

void LEDController::loadSettings() {
    current_brightness = nvsManager.readInt("led_brightness", config.default_brightness);
    current_color.red = nvsManager.readInt("led_color_r", config.default_color.red);
    current_color.green = nvsManager.readInt("led_color_g", config.default_color.green);
    current_color.blue = nvsManager.readInt("led_color_b", config.default_color.blue);
    
    logManager.debug("LED settings loaded", "LEDController");
}