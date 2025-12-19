#include "nvs_manager.h"

NVSManager nvsManager;

NVSManager::NVSManager() : namespace_name("lskw_config") {}

NVSManager::~NVSManager() {
    if (initialized) {
        preferences.end();
    }
}

bool NVSManager::begin(const char* namespace_name) {
    if (namespace_name != nullptr) {
        this->namespace_name = namespace_name;
    }
    
    initialized = preferences.begin(this->namespace_name, false);
    if (!initialized) {
        Serial.println("[NVS] Failed to initialize NVS!");
        return false;
    }
    
    Serial.printf("[NVS] Initialized namespace: %s\n", this->namespace_name);
    return true;
}

bool NVSManager::saveString(const char* key, const String &value) {
    if (!initialized) {
        Serial.printf("[NVS] Not initialized! Cannot save key: %s\n", key);
        return false;
    }
    
    size_t result = preferences.putString(key, value);
    if (result > 0) {
        Serial.printf("[NVS] Saved key: %s = %s\n", key, value.c_str());
        return true;
    }
    
    Serial.printf("[NVS] Failed to save key: %s\n", key);
    return false;
}

String NVSManager::readString(const char* key, const String &default_value) {
    if (!initialized) {
        Serial.printf("[NVS] Not initialized! Cannot read key: %s\n", key);
        return default_value;
    }
    
    String value = preferences.getString(key, default_value);
    Serial.printf("[NVS] Read key: %s = %s\n", key, value.c_str());
    return value;
}

bool NVSManager::saveInt(const char* key, int value) {
    if (!initialized) {
        Serial.printf("[NVS] Not initialized! Cannot save key: %s\n", key);
        return false;
    }
    
    size_t result = preferences.putInt(key, value);
    if (result > 0) {
        Serial.printf("[NVS] Saved key: %s = %d\n", key, value);
        return true;
    }
    
    Serial.printf("[NVS] Failed to save key: %s\n", key);
    return false;
}

int NVSManager::readInt(const char* key, int default_value) {
    if (!initialized) {
        Serial.printf("[NVS] Not initialized! Cannot read key: %s\n", key);
        return default_value;
    }
    
    int value = preferences.getInt(key, default_value);
    Serial.printf("[NVS] Read key: %s = %d\n", key, value);
    return value;
}

bool NVSManager::saveFloat(const char* key, float value) {
    if (!initialized) {
        Serial.printf("[NVS] Not initialized! Cannot save key: %s\n", key);
        return false;
    }
    
    size_t result = preferences.putFloat(key, value);
    if (result > 0) {
        Serial.printf("[NVS] Saved key: %s = %.2f\n", key, value);
        return true;
    }
    
    Serial.printf("[NVS] Failed to save key: %s\n", key);
    return false;
}

float NVSManager::readFloat(const char* key, float default_value) {
    if (!initialized) {
        Serial.printf("[NVS] Not initialized! Cannot read key: %s\n", key);
        return default_value;
    }
    
    float value = preferences.getFloat(key, default_value);
    Serial.printf("[NVS] Read key: %s = %.2f\n", key, value);
    return value;
}

bool NVSManager::saveBool(const char* key, bool value) {
    if (!initialized) {
        Serial.printf("[NVS] Not initialized! Cannot save key: %s\n", key);
        return false;
    }
    
    size_t result = preferences.putBool(key, value);
    if (result > 0) {
        Serial.printf("[NVS] Saved key: %s = %s\n", key, value ? "true" : "false");
        return true;
    }
    
    Serial.printf("[NVS] Failed to save key: %s\n", key);
    return false;
}

bool NVSManager::readBool(const char* key, bool default_value) {
    if (!initialized) {
        Serial.printf("[NVS] Not initialized! Cannot read key: %s\n", key);
        return default_value;
    }
    
    bool value = preferences.getBool(key, default_value);
    Serial.printf("[NVS] Read key: %s = %s\n", key, value ? "true" : "false");
    return value;
}

bool NVSManager::removeKey(const char* key) {
    if (!initialized) {
        Serial.printf("[NVS] Not initialized! Cannot remove key: %s\n", key);
        return false;
    }
    
    bool result = preferences.remove(key);
    if (result) {
        Serial.printf("[NVS] Removed key: %s\n", key);
        return true;
    }
    
    Serial.printf("[NVS] Failed to remove key: %s\n", key);
    return false;
}

bool NVSManager::clearAll() {
    if (!initialized) {
        Serial.println("[NVS] Not initialized! Cannot clear namespace");
        return false;
    }
    
    bool result = preferences.clear();
    if (result) {
        Serial.printf("[NVS] Cleared namespace: %s\n", namespace_name);
        return true;
    }
    
    Serial.printf("[NVS] Failed to clear namespace: %s\n", namespace_name);
    return false;
}

bool NVSManager::keyExists(const char* key) {
    if (!initialized) {
        Serial.printf("[NVS] Not initialized! Cannot check key: %s\n", key);
        return false;
    }
    
    bool exists = preferences.isKey(key);
    Serial.printf("[NVS] Key %s exists: %s\n", key, exists ? "true" : "false");
    return exists;
}