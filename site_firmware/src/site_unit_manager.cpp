#include "site_unit_manager.h"
#include "log_manager.h"
#include "nvs_manager.h"
#include "led_controller.h"
#include <ArduinoJson.h>

SiteUnitManager::SiteUnitManager() : 
    current_unit_index(0),
    initialized(false),
    boot_button_pressed(false),
    last_boot_button_check(0) {
}

SiteUnitManager::~SiteUnitManager() {
    // پاکسازی منابع
}

bool SiteUnitManager::begin() {
    logManager.info("Initializing Unit Manager...", "SiteUnitManager");
    
    // بارگذاری واحدها از NVS
    loadUnitsFromNVS();
    
    // اگر واحدی بارگذاری نشد، واحدهای پیش‌فرض را اضافه کن
    if (units.empty()) {
        logManager.info("No units found in NVS, creating default units...", "SiteUnitManager");
        createDefaultUnits();
    }
    
    // بارگذاری واحد انتخابی از NVS
    String saved_unit = nvsManager.readString("selected_unit", "BBU");
    
    // پیدا کردن واحد
    int8_t unit_index = findUnitIndex(saved_unit);
    if (unit_index >= 0) {
        current_unit_index = unit_index;
        logManager.info("Restored unit from NVS: " + units[current_unit_index].name, 
                       "SiteUnitManager");
    } else {
        // اگر واحد پیدا نشد، از اولین واحد استفاده کن
        current_unit_index = 0;
        if (!units.empty()) {
            logManager.info("Using default unit: " + units[0].name, "SiteUnitManager");
        }
    }
    
    initialized = true;
    
    logManager.info("Unit Manager initialized with " + String(units.size()) + " units", 
                   "SiteUnitManager");
    
    // لاگ واحدهای موجود
    logAvailableUnits();
    
    return true;
}

void SiteUnitManager::update() {
    if (!initialized) return;
    
    unsigned long current_time = millis();
    
    // بررسی دکمه BOOT برای تغییر واحد (هر 100ms)
    if (current_time - last_boot_button_check >= 100) {
        checkBootButton();
        last_boot_button_check = current_time;
    }
    
    // به‌روزرسانی وضعیت واحدها (بررسی در دسترس بودن)
    updateUnitAvailability();
}

void SiteUnitManager::createDefaultUnits() {
    logManager.info("Creating default Ericsson units...", "SiteUnitManager");
    
    // واحد BBU
    UnitInfo bbu;
    bbu.name = "BBU";
    bbu.description = "Base Band Unit";
    bbu.ip_address = IPAddress(169, 254, 2, 3);
    bbu.subnet_mask = IPAddress(255, 255, 0, 0);
    bbu.gateway = IPAddress(169, 254, 2, 2);
    bbu.default_port = 2244;
    bbu.unit_type = UNIT_TYPE_BBU;
    bbu.available = true;
    bbu.custom = false;
    
    units.push_back(bbu);
    
    // واحد DUS
    UnitInfo dus;
    dus.name = "DUS";
    dus.description = "Digital Unit Single";
    dus.ip_address = IPAddress(169, 254, 1, 11);
    dus.subnet_mask = IPAddress(255, 255, 255, 0);
    dus.gateway = IPAddress(169, 254, 1, 10);
    dus.default_port = 2244;
    dus.unit_type = UNIT_TYPE_DUS;
    dus.available = true;
    dus.custom = false;
    
    units.push_back(dus);
    
    // واحد DUW
    UnitInfo duw;
    duw.name = "DUW";
    duw.description = "Digital Unit Wide";
    duw.ip_address = IPAddress(169, 254, 1, 2);
    duw.subnet_mask = IPAddress(255, 255, 0, 0);
    duw.gateway = IPAddress(169, 254, 1, 1);
    duw.default_port = 2244;
    duw.unit_type = UNIT_TYPE_DUW;
    duw.available = true;
    duw.custom = false;
    
    units.push_back(duw);
    
    // ذخیره در NVS
    saveUnitsToNVS();
    
    logManager.info("Default units created: BBU, DUS, DUW", "SiteUnitManager");
}

void SiteUnitManager::loadUnitsFromNVS() {
    logManager.info("Loading units from NVS...", "SiteUnitManager");
    
    String units_json = nvsManager.readString("units_config", "");
    
    if (units_json.isEmpty()) {
        logManager.info("No units configuration found in NVS", "SiteUnitManager");
        return;
    }
    
    DynamicJsonDocument doc(4096);
    DeserializationError error = deserializeJson(doc, units_json);
    
    if (error) {
        logManager.error("Failed to parse units JSON: " + String(error.c_str()), 
                        "SiteUnitManager");
        return;
    }
    
    JsonArray units_array = doc["units"];
    
    for (JsonObject unit_obj : units_array) {
        UnitInfo unit;
        
        unit.name = unit_obj["name"].as<String>();
        unit.description = unit_obj["description"].as<String>();
        unit.ip_address.fromString(unit_obj["ip"].as<String>());
        unit.subnet_mask.fromString(unit_obj["subnet"].as<String>());
        unit.gateway.fromString(unit_obj["gateway"].as<String>());
        unit.default_port = unit_obj["port"].as<uint16_t>();
        unit.unit_type = unit_obj["type"].as<uint8_t>();
        unit.available = unit_obj["available"].as<bool>();
        unit.custom = unit_obj["custom"].as<bool>();
        
        units.push_back(unit);
        
        logManager.debug("Loaded unit: " + unit.name, "SiteUnitManager");
    }
    
    logManager.info("Loaded " + String(units.size()) + " units from NVS", 
                   "SiteUnitManager");
}

void SiteUnitManager::saveUnitsToNVS() {
    logManager.info("Saving units to NVS...", "SiteUnitManager");
    
    DynamicJsonDocument doc(4096);
    JsonArray units_array = doc.createNestedArray("units");
    
    for (const auto& unit : units) {
        JsonObject unit_obj = units_array.createNestedObject();
        
        unit_obj["name"] = unit.name;
        unit_obj["description"] = unit.description;
        unit_obj["ip"] = unit.ip_address.toString();
        unit_obj["subnet"] = unit.subnet_mask.toString();
        unit_obj["gateway"] = unit.gateway.toString();
        unit_obj["port"] = unit.default_port;
        unit_obj["type"] = unit.unit_type;
        unit_obj["available"] = unit.available;
        unit_obj["custom"] = unit.custom;
    }
    
    String units_json;
    serializeJson(doc, units_json);
    
    nvsManager.saveString("units_config", units_json);
    
    logManager.info("Units saved to NVS", "SiteUnitManager");
}

bool SiteUnitManager::selectUnit(const String& unit_name) {
    if (!initialized) {
        logManager.error("Unit Manager not initialized", "SiteUnitManager");
        return false;
    }
    
    int8_t unit_index = findUnitIndex(unit_name);
    if (unit_index < 0) {
        logManager.error("Unit not found: " + unit_name, "SiteUnitManager");
        return false;
    }
    
    // بررسی در دسترس بودن واحد
    if (!units[unit_index].available) {
        logManager.warning("Unit is not available: " + unit_name, "SiteUnitManager");
        // اما باز هم انتخابش کن (شاید کاربر بخواهد تنظیماتش را ببیند)
    }
    
    current_unit_index = unit_index;
    
    // ذخیره در NVS
    nvsManager.saveString("selected_unit", unit_name);
    
    logManager.info("Unit selected: " + unit_name, "SiteUnitManager");
    
    // تغییر LED (چشمک کوتاه آبی)
    ledController.setColor(LEDController::LEDColor::Blue());
    ledController.setMode(LEDController::LED_BLINK_FAST);
    delay(300);
    ledController.setLoggedInMode(); // بازگشت به حالت لاگین
    
    return true;
}

bool SiteUnitManager::selectNextUnit() {
    if (!initialized || units.empty()) return false;
    
    int8_t next_index = current_unit_index;
    
    // پیدا کردن واحد بعدی
    do {
        next_index = (next_index + 1) % units.size();
        
        // اگر به اول لیست رسیدیم و واحدی پیدا نکردیم، break
        if (next_index == current_unit_index) break;
        
    } while (!units[next_index].available);
    
    // انتخاب واحد
    if (selectUnit(units[next_index].name)) {
        logManager.info("Cycled to next unit: " + units[next_index].name, 
                       "SiteUnitManager");
        return true;
    }
    
    return false;
}

bool SiteUnitManager::selectPreviousUnit() {
    if (!initialized || units.empty()) return false;
    
    int8_t prev_index = current_unit_index;
    
    // پیدا کردن واحد قبلی
    do {
        prev_index = (prev_index - 1 + units.size()) % units.size();
        
        // اگر به اول لیست رسیدیم و واحدی پیدا نکردیم، break
        if (prev_index == current_unit_index) break;
        
    } while (!units[prev_index].available);
    
    // انتخاب واحد
    if (selectUnit(units[prev_index].name)) {
        logManager.info("Cycled to previous unit: " + units[prev_index].name, 
                       "SiteUnitManager");
        return true;
    }
    
    return false;
}

SiteUnitManager::UnitInfo SiteUnitManager::getCurrentUnit() const {
    if (!initialized || units.empty()) {
        return UnitInfo();
    }
    
    return units[current_unit_index];
}

std::vector<SiteUnitManager::UnitInfo> SiteUnitManager::getAvailableUnits() const {
    std::vector<UnitInfo> available_units;
    
    for (const auto& unit : units) {
        if (unit.available) {
            available_units.push_back(unit);
        }
    }
    
    return available_units;
}

std::vector<SiteUnitManager::UnitInfo> SiteUnitManager::getAllUnits() const {
    return units;
}

bool SiteUnitManager::addCustomUnit(const UnitInfo& unit) {
    if (!initialized) return false;
    
    // بررسی تکراری نبودن نام
    for (const auto& existing_unit : units) {
        if (existing_unit.name == unit.name) {
            logManager.error("Unit with name '" + unit.name + "' already exists", 
                            "SiteUnitManager");
            return false;
        }
    }
    
    // اضافه کردن واحد
    units.push_back(unit);
    
    // ذخیره در NVS
    saveUnitsToNVS();
    
    logManager.info("Custom unit added: " + unit.name, "SiteUnitManager");
    return true;
}

bool SiteUnitManager::updateUnit(const String& unit_name, const UnitInfo& updated_unit) {
    if (!initialized) return false;
    
    int8_t unit_index = findUnitIndex(unit_name);
    if (unit_index < 0) {
        logManager.error("Unit not found: " + unit_name, "SiteUnitManager");
        return false;
    }
    
    // به‌روزرسانی واحد
    units[unit_index] = updated_unit;
    
    // اگر واحد فعلی بود، current_unit_index را به‌روزرسانی کن
    if (units[unit_index].name != unit_name) {
        // اگر نام تغییر کرده، current_unit_index را پیدا کن
        current_unit_index = findUnitIndex(units[unit_index].name);
    }
    
    // ذخیره در NVS
    saveUnitsToNVS();
    
    logManager.info("Unit updated: " + unit_name, "SiteUnitManager");
    return true;
}

bool SiteUnitManager::removeUnit(const String& unit_name) {
    if (!initialized) return false;
    
    // پیدا کردن واحد
    int8_t unit_index = findUnitIndex(unit_name);
    if (unit_index < 0) {
        logManager.error("Unit not found: " + unit_name, "SiteUnitManager");
        return false;
    }
    
    // بررسی واحدهای پیش‌فرض (نباید حذف شوند)
    if (!units[unit_index].custom) {
        logManager.error("Cannot remove default unit: " + unit_name, "SiteUnitManager");
        return false;
    }
    
    // اگر واحد فعلی است، واحد بعدی را انتخاب کن
    if (unit_index == current_unit_index) {
        // واحد بعدی را پیدا کن
        int8_t next_index = -1;
        for (size_t i = 0; i < units.size(); i++) {
            if (i != unit_index && units[i].available && units[i].custom) {
                next_index = i;
                break;
            }
        }
        
        // اگر واحد custom دیگری نبود، به واحد پیش‌فرض برو
        if (next_index < 0) {
            next_index = 0; // BBU
        }
        
        current_unit_index = next_index;
        nvsManager.saveString("selected_unit", units[next_index].name);
    }
    
    // حذف واحد
    units.erase(units.begin() + unit_index);
    
    // به‌روزرسانی current_unit_index اگر لازم باشد
    if (unit_index < current_unit_index) {
        current_unit_index--;
    }
    
    // ذخیره در NVS
    saveUnitsToNVS();
    
    logManager.info("Unit removed: " + unit_name, "SiteUnitManager");
    return true;
}

int8_t SiteUnitManager::findUnitIndex(const String& unit_name) const {
    for (size_t i = 0; i < units.size(); i++) {
        if (units[i].name == unit_name) {
            return i;
        }
    }
    
    return -1;
}

void SiteUnitManager::checkBootButton() {
    // شبیه‌سازی فشار دکمه BOOT (در واقعیت باید از GPIO بخوانیم)
    // برای تست، از یک تابع شبیه‌سازی استفاده می‌کنیم
    static bool last_button_state = false;
    bool current_button_state = digitalRead(0) == LOW; // پین 0 = BOOT button در ESP32
    
    // تشخیص لبه بالارونده
    if (current_button_state && !last_button_state) {
        boot_button_pressed = true;
        boot_button_press_time = millis();
        
        logManager.debug("BOOT button pressed", "SiteUnitManager");
    }
    
    // تشخیص لبه پایین‌رونده
    if (!current_button_state && last_button_state) {
        unsigned long press_duration = millis() - boot_button_press_time;
        
        if (press_duration > 50) { // Debounce
            handleBootButtonRelease(press_duration);
        }
        
        boot_button_pressed = false;
    }
    
    last_button_state = current_button_state;
    
    // اگر دکمه هنوز فشار داده شده
    if (boot_button_pressed) {
        unsigned long current_press_duration = millis() - boot_button_press_time;
        
        // اگر بیش از 3 ثانیه فشار داده شده
        if (current_press_duration > 3000) {
            handleLongPress(current_press_duration);
        }
    }
}

void SiteUnitManager::handleBootButtonRelease(unsigned long press_duration) {
    logManager.debug("BOOT button released after " + String(press_duration) + "ms", 
                    "SiteUnitManager");
    
    // فشار کوتاه: تغییر واحد
    if (press_duration < 1000) {
        selectNextUnit();
    }
    // فشار متوسط (1-3 ثانیه): بازگشت به واحد پیش‌فرض
    else if (press_duration < 3000) {
        selectUnit("BBU");
        logManager.info("Returned to default unit (BBU) via BOOT button", 
                       "SiteUnitManager");
    }
}

void SiteUnitManager::handleLongPress(unsigned long press_duration) {
    // فشار طولانی (بیش از 3 ثانیه)
    static bool long_press_handled = false;
    
    if (!long_press_handled && press_duration > 3000) {
        logManager.info("BOOT button long press detected (" + String(press_duration) + "ms)", 
                       "SiteUnitManager");
        
        // ریست کردن به تنظیمات کارخانه (برای واحدهای custom)
        resetCustomUnits();
        
        long_press_handled = true;
    }
}

void SiteUnitManager::resetCustomUnits() {
    logManager.warning("Resetting custom units to factory defaults...", "SiteUnitManager");
    
    // حذف واحدهای custom
    auto it = units.begin();
    while (it != units.end()) {
        if (it->custom) {
            logManager.info("Removing custom unit: " + it->name, "SiteUnitManager");
            it = units.erase(it);
        } else {
            ++it;
        }
    }
    
    // بازگشت به واحد پیش‌فرض
    selectUnit("BBU");
    
    // ذخیره در NVS
    saveUnitsToNVS();
    
    logManager.info("Custom units reset completed", "SiteUnitManager");
}

void SiteUnitManager::updateUnitAvailability() {
    // در یک پیاده‌سازی واقعی، این تابع باید واحدهای شبکه را اسکن کند
    // و وضعیت available را به‌روزرسانی کند
    
    // برای نمونه، همه واحدها را available فرض می‌کنیم
    // در واقعیت باید ping بزنیم یا پروتکل خاص Ericsson را بررسی کنیم
    
    static unsigned long last_check = 0;
    unsigned long current_time = millis();
    
    // هر 30 ثانیه بررسی کن
    if (current_time - last_check < 30000) return;
    
    last_check = current_time;
    
    logManager.debug("Checking unit availability...", "SiteUnitManager");
    
    // اینجا کد واقعی برای بررسی در دسترس بودن واحدها قرار می‌گیرد
    // به عنوان مثال: ping هر واحد
    
    for (auto& unit : units) {
        // وضعیت قبلی را ذخیره کن
        bool was_available = unit.available;
        
        // شبیه‌سازی بررسی (در واقعیت باید ping یا پروتکل خاص)
        unit.available = true; // فرض: همیشه در دسترس
        
        // اگر وضعیت تغییر کرد، لاگ کن
        if (was_available != unit.available) {
            logManager.info("Unit " + unit.name + " is now " + 
                           (unit.available ? "available" : "unavailable"), 
                           "SiteUnitManager");
        }
    }
}

void SiteUnitManager::logAvailableUnits() {
    logManager.info("=== Available Units ===", "SiteUnitManager");
    
    for (const auto& unit : units) {
        String status = unit.available ? "[AVAILABLE]" : "[UNAVAILABLE]";
        String type = unit.custom ? "Custom" : "Default";
        
        logManager.info(status + " " + unit.name + " (" + unit.description + 
                       ") - " + type, "SiteUnitManager");
        logManager.info("  IP: " + unit.ip_address.toString() + 
                       ", Port: " + String(unit.default_port), "SiteUnitManager");
    }
    
    logManager.info("Current Unit: " + getCurrentUnit().name, "SiteUnitManager");
    logManager.info("=========================", "SiteUnitManager");
}

String SiteUnitManager::getUnitsJSON() const {
    DynamicJsonDocument doc(4096);
    
    JsonArray units_array = doc.createNestedArray("units");
    
    for (const auto& unit : units) {
        JsonObject unit_obj = units_array.createNestedObject();
        
        unit_obj["name"] = unit.name;
        unit_obj["description"] = unit.description;
        unit_obj["ip"] = unit.ip_address.toString();
        unit_obj["subnet"] = unit.subnet_mask.toString();
        unit_obj["gateway"] = unit.gateway.toString();
        unit_obj["port"] = unit.default_port;
        unit_obj["type"] = unit.unit_type;
        unit_obj["available"] = unit.available;
        unit_obj["custom"] = unit.custom;
    }
    
    doc["current_unit"] = getCurrentUnit().name;
    doc["total_units"] = units.size();
    
    // شمارش
    size_t available_count = 0;
    size_t custom_count = 0;
    
    for (const auto& unit : units) {
        if (unit.available) available_count++;
        if (unit.custom) custom_count++;
    }
    
    doc["available_units"] = available_count;
    doc["custom_units"] = custom_count;
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}