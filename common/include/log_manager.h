#ifndef LOG_MANAGER_H
#define LOG_MANAGER_H

#include <Arduino.h>
#include <vector>

class LogManager {
public:
    // سطوح لاگ
    enum LogLevel {
        LOG_DEBUG = 0,
        LOG_INFO = 1,
        LOG_WARNING = 2,
        LOG_ERROR = 3,
        LOG_CRITICAL = 4
    };

    // ساختار یک لاگ
    struct LogEntry {
        unsigned long timestamp;
        LogLevel level;
        String source;
        String message;
        bool saved;
        
        LogEntry(unsigned long ts, LogLevel lvl, const String& src, const String& msg)
            : timestamp(ts), level(lvl), source(src), message(msg), saved(false) {}
    };

    // رنگ‌های برای نمایش (برای وب)
    struct LogColor {
        const char* debug = "#888888";
        const char* info = "#4CAF50";
        const char* warning = "#FF9800";
        const char* error = "#F44336";
        const char* critical = "#D32F2F";
    };

    LogManager();
    ~LogManager();

    // مقداردهی اولیه
    bool begin(size_t maxEntries = 50);
    
    // ثبت لاگ
    void debug(const String& message, const String& source = "");
    void info(const String& message, const String& source = "");
    void warning(const String& message, const String& source = "");
    void error(const String& message, const String& source = "");
    void critical(const String& message, const String& source = "");

    // لاگ با سطح دلخواه
    void log(LogLevel level, const String& message, const String& source = "");

    // مدیریت لاگ‌ها
    void clear();
    void clearOldest(size_t count);
    String getAllLogsHTML(bool includeTimestamp = true);
    String getAllLogsJSON();
    std::vector<LogEntry> getLogs(size_t maxCount = 0);
    std::vector<LogEntry> getLogsByLevel(LogLevel minLevel, size_t maxCount = 0);

    // ذخیره/بازیابی
    bool saveToFile(const String& filename = "/logs/latest.log");
    bool loadFromFile(const String& filename = "/logs/latest.log");
    bool enableAutoSave(bool enable = true, unsigned long interval = 60000); // هر 60 ثانیه
    bool exportToFile(const String& filename); // فرمت .lskwlog

    // تنظیمات
    void setMaxEntries(size_t max);
    size_t getMaxEntries() const { return maxEntries; }
    size_t getEntryCount() const { return entries.size(); }
    
    void setMinLogLevel(LogLevel level);
    LogLevel getMinLogLevel() const { return minLogLevel; }
    
    void setAutoClear(bool enable) { autoClear = enable; }
    bool getAutoClear() const { return autoClear; }

    // اطلاعات آماری
    struct LogStats {
        size_t totalLogs;
        size_t debugCount;
        size_t infoCount;
        size_t warningCount;
        size_t errorCount;
        size_t criticalCount;
        unsigned long firstLogTime;
        unsigned long lastLogTime;
    };
    
    LogStats getStats() const;

    // ابزارهای کمکی
    static String levelToString(LogLevel level);
    static LogLevel stringToLevel(const String& levelStr);
    static const char* levelToColor(LogLevel level);
    static String formatTimestamp(unsigned long timestamp);

private:
    std::vector<LogEntry> entries;
    size_t maxEntries;
    LogLevel minLogLevel;
    bool autoClear;
    bool autoSaveEnabled;
    unsigned long autoSaveInterval;
    unsigned long lastAutoSaveTime;
    LogColor colors;
    
    // لاگ داخلی (بدون ایجاد حلقه)
    void internalLog(LogLevel level, const String& message, const String& source);
    
    // مدیریت اندازه بافر
    void checkBufferSize();
    
    // ذخیره در حافظه فلش
    bool saveToStorage();
    bool loadFromStorage();
};

extern LogManager logManager;

#endif // LOG_MANAGER_H