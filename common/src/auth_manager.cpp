#include "auth_manager.h"
#include <ArduinoJson.h>

AuthManager authManager;

AuthManager::AuthManager() {
    config.salt = DEFAULT_SALT;
    config.auth_enabled = true;
}

AuthManager::~AuthManager() {
    // Cleanup if needed
}

bool AuthManager::begin() {
    if (!loadConfig()) {
        Serial.println("[AUTH] Failed to load config, using defaults");
        
        // Generate hashes for default passwords
        config.panel_password_hash = hashPassword(DEFAULT_PANEL_PASSWORD, config.salt);
        config.ap_password_hash = hashPassword(DEFAULT_AP_PASSWORD, config.salt);
        
        if (!saveConfig()) {
            Serial.println("[AUTH] Failed to save default config!");
            return false;
        }
    }
    
    initialized = true;
    Serial.println("[AUTH] Authentication system initialized");
    return true;
}

String AuthManager::hashPassword(const String &password, const String &salt) {
    String salted_password = password + salt;
    unsigned char hash[32];
    char hex_hash[65];
    
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    mbedtls_sha256_starts(&ctx, 0);
    mbedtls_sha256_update(&ctx, 
        (const unsigned char*)salted_password.c_str(), 
        salted_password.length());
    mbedtls_sha256_finish(&ctx, hash);
    mbedtls_sha256_free(&ctx);
    
    // Convert to hex string
    for (int i = 0; i < 32; i++) {
        sprintf(hex_hash + (i * 2), "%02x", hash[i]);
    }
    hex_hash[64] = 0;
    
    return String(hex_hash);
}

bool AuthManager::verifyPanelPassword(const String &password) {
    if (!initialized) return false;
    
    String hashed_input = hashPassword(password, config.salt);
    return (hashed_input == config.panel_password_hash);
}

bool AuthManager::verifyAPPassword(const String &password) {
    if (!initialized) return false;
    
    String hashed_input = hashPassword(password, config.salt);
    return (hashed_input == config.ap_password_hash);
}

bool AuthManager::changePanelPassword(const String &old_password, const String &new_password) {
    if (!verifyPanelPassword(old_password)) {
        return false;
    }
    
    if (new_password.length() < 10) {
        return false;
    }
    
    config.panel_password_hash = hashPassword(new_password, config.salt);
    return saveConfig();
}

bool AuthManager::changeAPPassword(const String &password) {
    if (password.length() < 8) {
        return false;
    }
    
    config.ap_password_hash = hashPassword(password, config.salt);
    return saveConfig();
}

String AuthManager::generateSessionToken() {
    String token = "";
    char buffer[33];
    
    // Generate random token (simplified)
    for (int i = 0; i < 32; i++) {
        sprintf(buffer + i, "%x", random(0, 16));
    }
    buffer[32] = 0;
    
    token = String(buffer);
    session_token = token;
    session_expiry = millis() + (24 * 60 * 60 * 1000); // 24 hours
    
    authenticated = true;
    return token;
}

bool AuthManager::validateSessionToken(const String &token) {
    if (!initialized || token.isEmpty()) return false;
    
    if (token == session_token && millis() < session_expiry) {
        authenticated = true;
        return true;
    }
    
    authenticated = false;
    return false;
}

String AuthManager::generateSalt(int length) {
    String salt = "";
    const char charset[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    
    for (int i = 0; i < length; i++) {
        salt += charset[random(0, sizeof(charset) - 1)];
    }
    
    return salt;
}

bool AuthManager::saveConfig() {
    StaticJsonDocument<512> doc;
    
    doc["panel_password_hash"] = config.panel_password_hash;
    doc["ap_password_hash"] = config.ap_password_hash;
    doc["salt"] = config.salt;
    doc["auth_enabled"] = config.auth_enabled;
    
    String json_str;
    serializeJson(doc, json_str);
    
    return nvsManager.saveString("auth_config", json_str);
}

bool AuthManager::loadConfig() {
    String json_str = nvsManager.readString("auth_config", "");
    
    if (json_str.isEmpty()) {
        return false;
    }
    
    StaticJsonDocument<512> doc;
    DeserializationError error = deserializeJson(doc, json_str);
    
    if (error) {
        Serial.printf("[AUTH] JSON deserialize error: %s\n", error.c_str());
        return false;
    }
    
    config.panel_password_hash = doc["panel_password_hash"].as<String>();
    config.ap_password_hash = doc["ap_password_hash"].as<String>();
    config.salt = doc["salt"].as<String>();
    config.auth_enabled = doc["auth_enabled"] | true;
    
    return true;
}