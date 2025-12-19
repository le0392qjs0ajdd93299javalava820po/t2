#include "log_manager.h"
#include "nvs_manager.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

LogManager logManager;

LogManager::LogManager() : 
    maxEntries(50), 
    minLogLevel(LOG_INFO),
    autoClear(true),
    autoSaveEnabled(false),
    autoSaveInterval(60000),
    lastAutoSaveTime(0) {
}

LogManager::~LogManager() {
    if (autoSaveEnabled) {
        saveToFile();
    }
}

bool LogManager::begin(size_t maxEntries) {
    this->maxEntries = maxEntries;
    
    // بارگذاری تنظیمات از NVS
    minLogLevel = (LogLevel)nvsManager.readInt("log_min_level", LOG_INFO);
    autoClear = nvsManager.readBool("log_auto_clear", true);
    autoSaveEnabled = nvsManager.readBool("log_auto_save", false);
    autoSaveInterval = nvsManager.readInt("log_auto_save_interval", 60000);
    
    // بارگذاری لاگ‌های ذخیره شده
    loadFromFile();
    
    info("Log system initialized", "LogManager");
    info("Max entries: " + String(maxEntries), "LogManager");
    info("Min log level: " + levelToString(minLogLevel), "LogManager");
    
    return true;
}

void LogManager::debug(const String& message, const String& source) {
    log(LOG_DEBUG, message, source);
}

void LogManager::info(const String& message, const String& source) {
    log(LOG_INFO, message, source);
}

void LogManager::warning(const String& message, const String& source) {
    log(LOG_WARNING, message, source);
}

void LogManager::error(const String& message, const String& source) {
    log(LOG_ERROR, message, source);
}

void LogManager::critical(const String& message, const String& source) {
    log(LOG_CRITICAL, message, source);
}

void LogManager::log(LogLevel level, const String& message, const String& source) {
    if (level < minLogLevel) {
        return;
    }
    
    unsigned long now = millis();
    LogEntry entry(now, level, source, message);
    
    // ذخیره در بافر
    entries.push_back(entry);
    
    // چاپ در سریال (با رنگ‌بندی ترمینال)
    Serial.printf("[%10lu] ", now);
    switch (level) {
        case LOG_DEBUG:
            Serial.print("[DEBUG] ");
            break;
        case LOG_INFO:
            Serial.print("\033[32m[INFO] \033[0m");
            break;
        case LOG_WARNING:
            Serial.print("\033[33m[WARN] \033[0m");
            break;
        case LOG_ERROR:
            Serial.print("\033[31m[ERROR] \033[0m");
            break;
        case LOG_CRITICAL:
            Serial.print("\033[31;1m[CRITICAL] \033[0m");
            break;
    }
    
    if (!source.isEmpty()) {
        Serial.printf("[%s] ", source.c_str());
    }
    
    Serial.println(message.c_str());
    
    // مدیریت اندازه بافر
    checkBufferSize();
    
    // ذخیره خودکار
    if (autoSaveEnabled && (now - lastAutoSaveTime >= autoSaveInterval)) {
        saveToFile();
        lastAutoSaveTime = now;
    }
}

void LogManager::clear() {
    entries.clear();
    info("Log buffer cleared", "LogManager");
}

void LogManager::clearOldest(size_t count) {
    if (count >= entries.size()) {
        entries.clear();
    } else {
        entries.erase(entries.begin(), entries.begin() + count);
    }
    debug("Cleared " + String(count) + " oldest logs", "LogManager");
}

String LogManager::getAllLogsHTML(bool includeTimestamp) {
    String html = "<div class='log-container'>";
    
    for (const auto& entry : entries) {
        String color = levelToColor(entry.level);
        String levelStr = levelToString(entry.level);
        
        html += "<div class='log-entry' style='color:" + String(color) + "'>";
        
        if (includeTimestamp) {
            html += "[" + formatTimestamp(entry.timestamp) + "] ";
        }
        
        html += "<span class='log-level'>[" + levelStr + "]</span> ";
        
        if (!entry.source.isEmpty()) {
            html += "<span class='log-source'>[" + entry.source + "]</span> ";
        }
        
        html += "<span class='log-message'>" + entry.message + "</span>";
        html += "</div>";
    }
    
    html += "</div>";
    return html;
}

String LogManager::getAllLogsJSON() {
    DynamicJsonDocument doc(4096);
    JsonArray logArray = doc.createNestedArray("logs");
    
    for (const auto& entry : entries) {
        JsonObject logObj = logArray.createNestedObject();
        logObj["timestamp"] = entry.timestamp;
        logObj["level"] = levelToString(entry.level);
        logObj["source"] = entry.source;
        logObj["message"] = entry.message;
        logObj["color"] = levelToColor(entry.level);
        logObj["formatted_time"] = formatTimestamp(entry.timestamp);
    }
    
    doc["count"] = entries.size();
    doc["max_entries"] = maxEntries;
    
    String jsonString;
    serializeJson(doc, jsonString);
    return jsonString;
}

std::vector<LogManager::LogEntry> LogManager::getLogs(size_t maxCount) {
    if (maxCount == 0 || maxCount >= entries.size()) {
        return entries;
    }
    
    std::vector<LogEntry> result;
    size_t startIndex = entries.size() - maxCount;
    
    for (size_t i = startIndex; i < entries.size(); i++) {
        result.push_back(entries[i]);
    }
    
    return result;
}

std::vector<LogManager::LogEntry> LogManager::getLogsByLevel(LogLevel minLevel, size_t maxCount) {
    std::vector<LogEntry> filtered;
    size_t count = 0;
    
    // از انتها شروع کن (جدیدترین لاگ‌ها)
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        if (it->level >= minLevel) {
            filtered.push_back(*it);
            count++;
            
            if (maxCount > 0 && count >= maxCount) {
                break;
            }
        }
    }
    
    // مرتب کردن از قدیمی به جدید
    std::reverse(filtered.begin(), filtered.end());
    return filtered;
}

bool LogManager::saveToFile(const String& filename) {
    if (!LittleFS.begin(true)) {
        error("Failed to mount LittleFS for saving logs", "LogManager");
        return false;
    }
    
    // ایجاد پوشه logs اگر وجود ندارد
    if (!LittleFS.exists("/logs")) {
        LittleFS.mkdir("/logs");
    }
    
    File file = LittleFS.open(filename, "w");
    if (!file) {
        error("Failed to open log file for writing: " + filename, "LogManager");
        LittleFS.end();
        return false;
    }
    
    // ذخیره به فرمت JSON
    String jsonLogs = getAllLogsJSON();
    size_t bytesWritten = file.write((const uint8_t*)jsonLogs.c_str(), jsonLogs.length());
    file.close();
    LittleFS.end();
    
    if (bytesWritten != jsonLogs.length()) {
        error("Failed to write all log data to file", "LogManager");
        return false;
    }
    
    info("Logs saved to file: " + filename + " (" + String(bytesWritten) + " bytes)", "LogManager");
    return true;
}

bool LogManager::loadFromFile(const String& filename) {
    if (!LittleFS.begin(true)) {
        error("Failed to mount LittleFS for loading logs", "LogManager");
        return false;
    }
    
    if (!LittleFS.exists(filename)) {
        LittleFS.end();
        info("Log file does not exist: " + filename, "LogManager");
        return true; // فایل وجود ندارد، ولی خطا نیست
    }
    
    File file = LittleFS.open(filename, "r");
    if (!file) {
        error("Failed to open log file for reading: " + filename, "LogManager");
        LittleFS.end();
        return false;
    }
    
    String jsonContent = file.readString();
    file.close();
    LittleFS.end();
    
    DynamicJsonDocument doc(4096);
    DeserializationError error = deserializeJson(doc, jsonContent);
    
    if (error) {
        this->error("Failed to parse log file JSON: " + String(error.c_str()), "LogManager");
        return false;
    }
    
    // پاک کردن لاگ‌های فعلی
    entries.clear();
    
    // بارگذاری لاگ‌ها
    JsonArray logArray = doc["logs"];
    for (JsonObject logObj : logArray) {
        unsigned long timestamp = logObj["timestamp"];
        String levelStr = logObj["level"].as<String>();
        String source = logObj["source"].as<String>();
        String message = logObj["message"].as<String>();
        
        LogLevel level = stringToLevel(levelStr);
        entries.push_back(LogEntry(timestamp, level, source, message));
    }
    
    info("Loaded " + String(entries.size()) + " logs from file: " + filename, "LogManager");
    return true;
}

bool LogManager::enableAutoSave(bool enable, unsigned long interval) {
    autoSaveEnabled = enable;
    autoSaveInterval = interval;
    
    // ذخیره تنظیمات
    nvsManager.saveBool("log_auto_save", autoSaveEnabled);
    nvsManager.saveInt("log_auto_save_interval", autoSaveInterval);
    
    if (enable) {
        info("Auto-save enabled, interval: " + String(interval) + "ms", "LogManager");
    } else {
        info("Auto-save disabled", "LogManager");
    }
    
    return true;
}

bool LogManager::exportToFile(const String& filename) {
    String fullFilename = filename;
    if (!fullFilename.endsWith(".lskwlog")) {
        fullFilename += ".lskwlog";
    }
    
    return saveToFile("/exports/" + fullFilename);
}

void LogManager::setMaxEntries(size_t max) {
    maxEntries = max;
    nvsManager.saveInt("log_max_entries", max);
    checkBufferSize();
    info("Max log entries set to: " + String(max), "LogManager");
}

void LogManager::setMinLogLevel(LogLevel level) {
    minLogLevel = level;
    nvsManager.saveInt("log_min_level", level);
    info("Minimum log level set to: " + levelToString(level), "LogManager");
}

LogManager::LogStats LogManager::getStats() const {
    LogStats stats;
    stats.totalLogs = entries.size();
    stats.debugCount = 0;
    stats.infoCount = 0;
    stats.warningCount = 0;
    stats.errorCount = 0;
    stats.criticalCount = 0;
    
    if (!entries.empty()) {
        stats.firstLogTime = entries.front().timestamp;
        stats.lastLogTime = entries.back().timestamp;
        
        for (const auto& entry : entries) {
            switch (entry.level) {
                case LOG_DEBUG: stats.debugCount++; break;
                case LOG_INFO: stats.infoCount++; break;
                case LOG_WARNING: stats.warningCount++; break;
                case LOG_ERROR: stats.errorCount++; break;
                case LOG_CRITICAL: stats.criticalCount++; break;
            }
        }
    } else {
        stats.firstLogTime = 0;
        stats.lastLogTime = 0;
    }
    
    return stats;
}

String LogManager::levelToString(LogLevel level) {
    switch (level) {
        case LOG_DEBUG: return "DEBUG";
        case LOG_INFO: return "INFO";
        case LOG_WARNING: return "WARNING";
        case LOG_ERROR: return "ERROR";
        case LOG_CRITICAL: return "CRITICAL";
        default: return "UNKNOWN";
    }
}

LogManager::LogLevel LogManager::stringToLevel(const String& levelStr) {
    if (levelStr == "DEBUG") return LOG_DEBUG;
    if (levelStr == "INFO") return LOG_INFO;
    if (levelStr == "WARNING") return LOG_WARNING;
    if (levelStr == "ERROR") return LOG_ERROR;
    if (levelStr == "CRITICAL") return LOG_CRITICAL;
    return LOG_INFO; // پیش‌فرض
}

const char* LogManager::levelToColor(LogLevel level) {
    switch (level) {
        case LOG_DEBUG: return colors.debug;
        case LOG_INFO: return colors.info;
        case LOG_WARNING: return colors.warning;
        case LOG_ERROR: return colors.error;
        case LOG_CRITICAL: return colors.critical;
        default: return "#000000";
    }
}

String LogManager::formatTimestamp(unsigned long timestamp) {
    unsigned long seconds = timestamp / 1000;
    unsigned long milliseconds = timestamp % 1000;
    unsigned long minutes = seconds / 60;
    seconds %= 60;
    unsigned long hours = minutes / 60;
    minutes %= 60;
    
    char buffer[20];
    sprintf(buffer, "%02lu:%02lu:%02lu.%03lu", hours, minutes, seconds, milliseconds);
    return String(buffer);
}

void LogManager::internalLog(LogLevel level, const String& message, const String& source) {
    // این تابع برای جلوگیری از حلقه در لاگ‌گیری استفاده می‌شود
    unsigned long now = millis();
    entries.push_back(LogEntry(now, level, source, message));
    checkBufferSize();
}

void LogManager::checkBufferSize() {
    if (autoClear && entries.size() > maxEntries) {
        size_t toRemove = entries.size() - maxEntries;
        entries.erase(entries.begin(), entries.begin() + toRemove);
    }
}

bool LogManager::saveToStorage() {
    // ذخیره در NVS (تعداد محدود)
    String jsonLogs = getAllLogsJSON();
    nvsManager.saveString("log_buffer", jsonLogs);
    return true;
}

bool LogManager::loadFromStorage() {
    String jsonLogs = nvsManager.readString("log_buffer", "");
    if (jsonLogs.isEmpty()) {
        return false;
    }
    
    DynamicJsonDocument doc(2048);
    DeserializationError error = deserializeJson(doc, jsonLogs);
    
    if (error) {
        return false;
    }
    
    entries.clear();
    JsonArray logArray = doc["logs"];
    for (JsonObject logObj : logArray) {
        unsigned long timestamp = logObj["timestamp"];
        String levelStr = logObj["level"].as<String>();
        String source = logObj["source"].as<String>();
        String message = logObj["message"].as<String>();
        
        LogLevel level = stringToLevel(levelStr);
        entries.push_back(LogEntry(timestamp, level, source, message));
    }
    
    return true;
}