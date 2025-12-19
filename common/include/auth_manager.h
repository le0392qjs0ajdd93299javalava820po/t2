#ifndef AUTH_MANAGER_H
#define AUTH_MANAGER_H

#include <Arduino.h>
#include <mbedtls/sha256.h>
#include "nvs_manager.h"

class AuthManager {
public:
    struct AuthConfig {
        String panel_password_hash;
        String ap_password_hash;
        String salt;
        bool auth_enabled;
    };

    AuthManager();
    ~AuthManager();

    // Initialize authentication system
    bool begin();

    // Verify login credentials
    bool verifyPanelPassword(const String &password);
    bool verifyAPPassword(const String &password);

    // Change passwords
    bool changePanelPassword(const String &old_password, const String &new_password);
    bool changeAPPassword(const String &password);

    // Generate session token
    String generateSessionToken();
    bool validateSessionToken(const String &token);

    // Get authentication status
    bool isAuthenticated() { return authenticated; }
    void logout() { authenticated = false; session_token = ""; }

    // Save/Load configuration
    bool saveConfig();
    bool loadConfig();

private:
    // Hash password with salt
    String hashPassword(const String &password, const String &salt);

    // Generate random salt
    String generateSalt(int length = 16);

    // Session management
    void createNewSession();

    // Configuration
    AuthConfig config;
    bool initialized = false;
    bool authenticated = false;
    String session_token;
    unsigned long session_expiry = 0;

    // Default passwords (will be changed on first boot)
    const String DEFAULT_PANEL_PASSWORD = "lsadmin";
    const String DEFAULT_AP_PASSWORD = "lava0000";
    const String DEFAULT_SALT = "LSkw_eUABU_SALT_2024";
};

// Global instance
extern AuthManager authManager;

#endif // AUTH_MANAGER_H