#ifndef NVS_MANAGER_H
#define NVS_MANAGER_H

#include <Arduino.h>
#include <Preferences.h>

class NVSManager {
public:
    NVSManager();
    ~NVSManager();
    
    // Initialize NVS storage
    bool begin(const char* namespace_name = "lskw_config");
    
    // String operations
    bool saveString(const char* key, const String &value);
    String readString(const char* key, const String &default_value = "");
    
    // Integer operations
    bool saveInt(const char* key, int value);
    int readInt(const char* key, int default_value = 0);
    
    // Float operations
    bool saveFloat(const char* key, float value);
    float readFloat(const char* key, float default_value = 0.0);
    
    // Boolean operations
    bool saveBool(const char* key, bool value);
    bool readBool(const char* key, bool default_value = false);
    
    // Remove key
    bool removeKey(const char* key);
    
    // Clear all keys in namespace
    bool clearAll();
    
    // Get namespace
    const char* getNamespace() { return namespace_name; }
    
    // Check if key exists
    bool keyExists(const char* key);
    
private:
    Preferences preferences;
    const char* namespace_name;
    bool initialized = false;
};

// Global instance
extern NVSManager nvsManager;

#endif // NVS_MANAGER_H