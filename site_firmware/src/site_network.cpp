#include "site_network.h"
#include "log_manager.h"
#include "nvs_manager.h"
#include "w5500_driver.h"
#include <ArduinoJson.h>

SiteNetwork::SiteNetwork() : 
    current_unit_type(UNIT_UNKNOWN),
    network_initialized(false),
    dhcp_enabled(false),
    auto_reconnect(true),
    reconnect_attempts(0),
    max_reconnect_attempts(5) {
    
    // تنظیمات پیش‌فرض
    memset(mac_address, 0, 6);
}

SiteNetwork::~SiteNetwork() {
    // پاکسازی منابع
}

bool SiteNetwork::begin() {
    logManager.info("Initializing Site Network Manager...", "SiteNetwork");
    
    // بارگذاری تنظیمات از NVS
    loadConfigFromNVS();
    
    // تنظیم MAC Address
    // اگر MAC ذخیره شده نداریم، از MAC سخت‌افزاری استفاده می‌کنیم
    if (mac_address[0] == 0 && mac_address[5] == 0) {
        // استفاده از MAC WiFi (یا تولید MAC تصادفی)
        uint8_t default_mac[] = {0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED};
        memcpy(mac_address, default_mac, 6);
        
        logManager.warning("Using default MAC address", "SiteNetwork");
    }
    
    logManager.info("MAC Address: " + getMacString(), "SiteNetwork");
    
    // مقداردهی اولیه W5500
    uint8_t cs_pin = 5; // پین پیش‌فرض CS برای W5500 روی بردهای ESP32
    
    if (dhcp_enabled) {
        logManager.info("Using DHCP for network configuration", "SiteNetwork");
        
        if (!w5500.beginWithDHCP(cs_pin, mac_address)) {
            logManager.error("Failed to initialize W5500 with DHCP", "SiteNetwork");
            return false;
        }
    } else {
        logManager.info("Using static IP configuration", "SiteNetwork");
        
        if (!w5500.begin(cs_pin, mac_address, ip_address, subnet_mask, gateway_address)) {
            logManager.error("Failed to initialize W5500 with static IP", "SiteNetwork");
            return false;
        }
    }
    
    network_initialized = true;
    
    // بارگذاری واحد انتخابی از NVS
    String saved_unit = nvsManager.readString("selected_unit", "BBU");
    selectUnit(saved_unit);
    
    logManager.info("Site Network Manager initialized successfully", "SiteNetwork");
    logNetworkInfo();
    
    return true;
}

void SiteNetwork::update() {
    if (!network_initialized) return;
    
    // به‌روزرسانی وضعیت W5500
    w5500.update();
    
    // بررسی اتصال شبکه
    checkConnection();
    
    // به‌روزرسانی آمار
    updateStats();
}

bool SiteNetwork::selectUnit(UnitType unit_type) {
    if (!network_initialized) {
        logManager.error("Network not initialized", "SiteNetwork");
        return false;
    }
    
    logManager.info("Selecting unit: " + getUnitTypeString(unit_type), "SiteNetwork");
    
    // دریافت تنظیمات شبکه برای واحد انتخابی
    NetworkConfig config = getUnitNetworkConfig(unit_type);
    
    // اعمال تنظیمات شبکه
    if (!applyNetworkConfig(config)) {
        logManager.error("Failed to apply network configuration for unit: " + 
                        getUnitTypeString(unit_type), "SiteNetwork");
        return false;
    }
    
    current_unit_type = unit_type;
    
    // ذخیره در NVS
    nvsManager.saveString("selected_unit", getUnitTypeString(unit_type));
    
    logManager.info("Unit selected successfully: " + getUnitTypeString(unit_type), 
                   "SiteNetwork");
    return true;
}

bool SiteNetwork::selectUnit(const String& unit_name) {
    UnitType unit_type = stringToUnitType(unit_name);
    if (unit_type == UNIT_UNKNOWN) {
        logManager.error("Unknown unit type: " + unit_name, "SiteNetwork");
        return false;
    }
    
    return selectUnit(unit_type);
}

SiteNetwork::NetworkConfig SiteNetwork::getUnitNetworkConfig(UnitType unit_type) {
    NetworkConfig config;
    
    switch (unit_type) {
        case UNIT_BBU:
            config.unit_name = "BBU";
            config.ip_address = IPAddress(169, 254, 2, 3);
            config.subnet_mask = IPAddress(255, 255, 0, 0);
            config.gateway = IPAddress(169, 254, 2, 2);
            config.description = "Base Band Unit";
            break;
            
        case UNIT_DUS:
            config.unit_name = "DUS";
            config.ip_address = IPAddress(169, 254, 1, 11);
            config.subnet_mask = IPAddress(255, 255, 255, 0);
            config.gateway = IPAddress(169, 254, 1, 10);
            config.description = "Digital Unit Single";
            break;
            
        case UNIT_DUW:
            config.unit_name = "DUW";
            config.ip_address = IPAddress(169, 254, 1, 2);
            config.subnet_mask = IPAddress(255, 255, 0, 0);
            config.gateway = IPAddress(169, 254, 1, 1);
            config.description = "Digital Unit Wide";
            break;
            
        default:
            config.unit_name = "UNKNOWN";
            config.ip_address = INADDR_NONE;
            config.subnet_mask = INADDR_NONE;
            config.gateway = INADDR_NONE;
            config.description = "Unknown Unit";
            break;
    }
    
    return config;
}

bool SiteNetwork::applyNetworkConfig(const NetworkConfig& config) {
    logManager.info("Applying network configuration for " + config.unit_name, 
                   "SiteNetwork");
    logManager.info("IP: " + config.ip_address.toString(), "SiteNetwork");
    logManager.info("Subnet: " + config.subnet_mask.toString(), "SiteNetwork");
    logManager.info("Gateway: " + config.gateway.toString(), "SiteNetwork");
    
    // اگر DHCP فعال است، غیرفعال کن و از IP استاتیک استفاده کن
    if (dhcp_enabled) {
        logManager.info("Disabling DHCP for unit-specific configuration", "SiteNetwork");
        dhcp_enabled = false;
        
        // ذخیره در NVS
        saveConfigToNVS();
    }
    
    // اعمال تنظیمات شبکه
    if (!w5500.setStaticIP(config.ip_address, config.subnet_mask, config.gateway)) {
        logManager.error("Failed to apply network configuration", "SiteNetwork");
        return false;
    }
    
    ip_address = config.ip_address;
    subnet_mask = config.subnet_mask;
    gateway_address = config.gateway;
    
    logManager.info("Network configuration applied successfully", "SiteNetwork");
    return true;
}

void SiteNetwork::checkConnection() {
    if (!network_initialized) return;
    
    static unsigned long last_check = 0;
    unsigned long current_time = millis();
    
    // بررسی اتصال هر 10 ثانیه
    if (current_time - last_check < 10000) return;
    
    last_check = current_time;
    
    bool connected = w5500.isConnected();
    
    if (!connected) {
        logManager.warning("Network connection lost", "SiteNetwork");
        
        if (auto_reconnect && reconnect_attempts < max_reconnect_attempts) {
            reconnect_attempts++;
            logManager.info("Attempting to reconnect (" + String(reconnect_attempts) + 
                           "/" + String(max_reconnect_attempts) + ")", "SiteNetwork");
            
            attemptReconnect();
        } else if (reconnect_attempts >= max_reconnect_attempts) {
            logManager.error("Max reconnect attempts reached", "SiteNetwork");
        }
    } else {
        // اگر متصل شدیم، شمارنده تلاش‌ها را ریست کن
        if (reconnect_attempts > 0) {
            logManager.info("Network connection restored", "SiteNetwork");
            reconnect_attempts = 0;
        }
    }
}

void SiteNetwork::attemptReconnect() {
    logManager.info("Attempting network reconnect...", "SiteNetwork");
    
    // ریست کردن W5500
    w5500.reset();
    
    // صبر برای راه‌اندازی مجدد
    delay(2000);
    
    // بررسی وضعیت اتصال
    if (w5500.isConnected()) {
        logManager.info("Reconnect successful", "SiteNetwork");
        reconnect_attempts = 0;
    } else {
        logManager.warning("Reconnect attempt failed", "SiteNetwork");
    }
}

void SiteNetwork::updateStats() {
    static unsigned long last_update = 0;
    unsigned long current_time = millis();
    
    // به‌روزرسانی آمار هر 30 ثانیه
    if (current_time - last_update < 30000) return;
    
    last_update = current_time;
    
    // دریافت آمار از W5500
    W5500Driver::NetworkStats w5500_stats = w5500.getNetworkStats();
    
    // به‌روزرسانی آمار کلی
    stats.total_tx_bytes += w5500_stats.tx_bytes;
    stats.total_rx_bytes += w5500_stats.rx_bytes;
    stats.total_tx_packets += w5500_stats.tx_packets;
    stats.total_rx_packets += w5500_stats.rx_packets;
    stats.uptime_ms = current_time - stats.start_time;
    
    // محاسبه سرعت
    stats.current_tx_speed = w5500_stats.tx_bytes / 30.0; // bytes per second
    stats.current_rx_speed = w5500_stats.rx_bytes / 30.0; // bytes per second
}

String SiteNetwork::getStatusJSON() const {
    DynamicJsonDocument doc(1024);
    
    doc["initialized"] = network_initialized;
    doc["connected"] = w5500.isConnected();
    doc["unit_type"] = getUnitTypeString(current_unit_type);
    
    // اطلاعات شبکه
    JsonObject network = doc.createNestedObject("network");
    network["mac_address"] = getMacString();
    network["ip_address"] = ip_address.toString();
    network["subnet_mask"] = subnet_mask.toString();
    network["gateway"] = gateway_address.toString();
    network["dns_server"] = dns_server.toString();
    network["dhcp_enabled"] = dhcp_enabled;
    
    // وضعیت لینک
    JsonObject link_status = doc.createNestedObject("link_status");
    String w5500_json = w5500.getStatusJSON();
    DynamicJsonDocument w5500_doc(512);
    deserializeJson(w5500_doc, w5500_json);
    link_status["status"] = w5500_doc["link_status"];
    link_status["speed"] = w5500_doc["link_speed"];
    link_status["duplex"] = w5500_doc["link_duplex"];
    
    // آمار
    JsonObject statistics = doc.createNestedObject("statistics");
    statistics["uptime_ms"] = stats.uptime_ms;
    statistics["total_tx_bytes"] = stats.total_tx_bytes;
    statistics["total_rx_bytes"] = stats.total_rx_bytes;
    statistics["total_tx_packets"] = stats.total_tx_packets;
    statistics["total_rx_packets"] = stats.total_rx_packets;
    statistics["current_tx_speed_bps"] = stats.current_tx_speed;
    statistics["current_rx_speed_bps"] = stats.current_rx_speed;
    statistics["reconnect_attempts"] = reconnect_attempts;
    statistics["max_reconnect_attempts"] = max_reconnect_attempts;
    
    // واحدهای پشتیبانی شده
    JsonArray supported_units = doc.createNestedArray("supported_units");
    supported_units.add("BBU");
    supported_units.add("DUS");
    supported_units.add("DUW");
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

void SiteNetwork::logNetworkInfo() {
    logManager.info("=== Network Information ===", "SiteNetwork");
    logManager.info("Unit: " + getUnitTypeString(current_unit_type), "SiteNetwork");
    logManager.info("MAC: " + getMacString(), "SiteNetwork");
    logManager.info("IP: " + ip_address.toString(), "SiteNetwork");
    logManager.info("Subnet: " + subnet_mask.toString(), "SiteNetwork");
    logManager.info("Gateway: " + gateway_address.toString(), "SiteNetwork");
    logManager.info("DNS: " + dns_server.toString(), "SiteNetwork");
    logManager.info("DHCP: " + String(dhcp_enabled ? "Enabled" : "Disabled"), "SiteNetwork");
    logManager.info("Connected: " + String(w5500.isConnected() ? "Yes" : "No"), "SiteNetwork");
    logManager.info("===========================", "SiteNetwork");
}

String SiteNetwork::getMacString() const {
    char mac_str[18];
    sprintf(mac_str, "%02X:%02X:%02X:%02X:%02X:%02X",
            mac_address[0], mac_address[1], mac_address[2],
            mac_address[3], mac_address[4], mac_address[5]);
    return String(mac_str);
}

String SiteNetwork::getUnitTypeString(UnitType unit_type) const {
    switch (unit_type) {
        case UNIT_BBU: return "BBU";
        case UNIT_DUS: return "DUS";
        case UNIT_DUW: return "DUW";
        default: return "UNKNOWN";
    }
}

SiteNetwork::UnitType SiteNetwork::stringToUnitType(const String& unit_name) {
    if (unit_name == "BBU") return UNIT_BBU;
    if (unit_name == "DUS") return UNIT_DUS;
    if (unit_name == "DUW") return UNIT_DUW;
    return UNIT_UNKNOWN;
}

bool SiteNetwork::pingUnit(UnitType unit_type) {
    if (!network_initialized) return false;
    
    NetworkConfig config = getUnitNetworkConfig(unit_type);
    
    logManager.info("Pinging " + config.unit_name + " (" + config.ip_address.toString() + ")", 
                   "SiteNetwork");
    
    return w5500.ping(config.ip_address, 3);
}

bool SiteNetwork::pingCurrentUnit() {
    return pingUnit(current_unit_type);
}

void SiteNetwork::enableDHCP(bool enable) {
    if (dhcp_enabled == enable) return;
    
    dhcp_enabled = enable;
    
    logManager.info("DHCP " + String(enable ? "enabled" : "disabled"), "SiteNetwork");
    
    if (enable) {
        // تغییر به DHCP
        if (!w5500.renewDHCP()) {
            logManager.error("Failed to enable DHCP", "SiteNetwork");
            dhcp_enabled = false;
        } else {
            // دریافت تنظیمات جدید
            ip_address = w5500.getIPAddress();
            subnet_mask = w5500.getSubnetMask();
            gateway_address = w5500.getGateway();
            dns_server = w5500.getDNSServer();
        }
    }
    
    // ذخیره در NVS
    saveConfigToNVS();
}

void SiteNetwork::setStaticIP(const IPAddress& ip, const IPAddress& subnet, 
                             const IPAddress& gateway, const IPAddress& dns) {
    logManager.info("Setting manual static IP configuration", "SiteNetwork");
    
    dhcp_enabled = false;
    
    if (!w5500.setStaticIP(ip, subnet, gateway)) {
        logManager.error("Failed to set static IP", "SiteNetwork");
        return;
    }
    
    ip_address = ip;
    subnet_mask = subnet;
    gateway_address = gateway;
    dns_server = (dns != INADDR_NONE) ? dns : gateway;
    
    // ذخیره در NVS
    saveConfigToNVS();
    
    logManager.info("Static IP configuration saved", "SiteNetwork");
}

void SiteNetwork::loadConfigFromNVS() {
    logManager.info("Loading network configuration from NVS...", "SiteNetwork");
    
    // بارگذاری MAC Address
    String mac_str = nvsManager.readString("network_mac", "");
    if (!mac_str.isEmpty()) {
        // تبدیل MAC string به bytes
        sscanf(mac_str.c_str(), "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
               &mac_address[0], &mac_address[1], &mac_address[2],
               &mac_address[3], &mac_address[4], &mac_address[5]);
    }
    
    // بارگذاری DHCP setting
    dhcp_enabled = nvsManager.readBool("network_dhcp", true);
    
    // بارگذاری IP configuration
    String ip_str = nvsManager.readString("network_ip", "0.0.0.0");
    ip_address.fromString(ip_str);
    
    String subnet_str = nvsManager.readString("network_subnet", "255.255.255.0");
    subnet_mask.fromString(subnet_str);
    
    String gateway_str = nvsManager.readString("network_gateway", "192.168.1.1");
    gateway_address.fromString(gateway_str);
    
    String dns_str = nvsManager.readString("network_dns", "8.8.8.8");
    dns_server.fromString(dns_str);
    
    // بارگذاری سایر تنظیمات
    auto_reconnect = nvsManager.readBool("network_auto_reconnect", true);
    max_reconnect_attempts = nvsManager.readInt("network_max_reconnects", 5);
    
    logManager.info("Network configuration loaded from NVS", "SiteNetwork");
}

void SiteNetwork::saveConfigToNVS() {
    logManager.info("Saving network configuration to NVS...", "SiteNetwork");
    
    // ذخیره MAC Address
    nvsManager.saveString("network_mac", getMacString());
    
    // ذخیره DHCP setting
    nvsManager.saveBool("network_dhcp", dhcp_enabled);
    
    // ذخیره IP configuration
    nvsManager.saveString("network_ip", ip_address.toString());
    nvsManager.saveString("network_subnet", subnet_mask.toString());
    nvsManager.saveString("network_gateway", gateway_address.toString());
    nvsManager.saveString("network_dns", dns_server.toString());
    
    // ذخیره سایر تنظیمات
    nvsManager.saveBool("network_auto_reconnect", auto_reconnect);
    nvsManager.saveInt("network_max_reconnects", max_reconnect_attempts);
    
    logManager.info("Network configuration saved to NVS", "SiteNetwork");
}