// #include "w5500_driver.h"
// #include "log_manager.h"
// #include <Ethernet.h>
// #include <SPI.h>

// W5500Driver::W5500Driver() : 
//     initialized(false),
//     last_link_check(0),
//     link_status(LINK_UNKNOWN),
//     link_speed(0),
//     link_duplex(DUPLEX_UNKNOWN) {
// }

// W5500Driver::~W5500Driver() {
//     if (initialized) {
//         Ethernet.end();
//     }
// }

// bool W5500Driver::begin(uint8_t cs_pin, const uint8_t* mac_address, 
//                        const IPAddress& ip, const IPAddress& subnet, 
//                        const IPAddress& gateway) {
//     logManager.info("Initializing W5500 Ethernet Controller...", "W5500Driver");
    
//     // ذخیره تنظیمات
//     this->cs_pin = cs_pin;
//     memcpy(this->mac_address, mac_address, 6);
//     this->ip_address = ip;
//     this->subnet_mask = subnet;
//     this->gateway_address = gateway;
    
//     // تنظیم پین CS
//     pinMode(cs_pin, OUTPUT);
//     digitalWrite(cs_pin, HIGH);
    
//     // شروع ارتباط SPI
//     SPI.begin();
    
//     // مقداردهی اولیه Ethernet
//     Ethernet.init(cs_pin);
    
//     logManager.info("Starting Ethernet with static IP...", "W5500Driver");
//     logManager.info("MAC: " + getMacString(), "W5500Driver");
//     logManager.info("IP: " + ip.toString(), "W5500Driver");
//     logManager.info("Subnet: " + subnet.toString(), "W5500Driver");
//     logManager.info("Gateway: " + gateway.toString(), "W5500Driver");
    
//     // شروع Ethernet با IP استاتیک
//     Ethernet.begin(mac_address, ip, gateway, subnet);
    
//     // صبر برای راه‌اندازی
//     delay(1000);
    
//     // بررسی وضعیت سخت‌افزار
//     if (Ethernet.hardwareStatus() == EthernetNoHardware) {
//         logManager.error("Ethernet hardware not found!", "W5500Driver");
//         return false;
//     }
    
//     if (Ethernet.linkStatus() == LinkOFF) {
//         logManager.warning("Ethernet cable is not connected", "W5500Driver");
//     }
    
//     initialized = true;
//     last_link_check = millis();
    
//     // به‌روزرسانی وضعیت لینک
//     updateLinkStatus();
    
//     logManager.info("W5500 initialized successfully", "W5500Driver");
//     return true;
// }

// bool W5500Driver::beginWithDHCP(uint8_t cs_pin, const uint8_t* mac_address) {
//     logManager.info("Initializing W5500 with DHCP...", "W5500Driver");
    
//     this->cs_pin = cs_pin;
//     memcpy(this->mac_address, mac_address, 6);
    
//     // تنظیم پین CS
//     pinMode(cs_pin, OUTPUT);
//     digitalWrite(cs_pin, HIGH);
    
//     // شروع ارتباط SPI
//     SPI.begin();
    
//     // مقداردهی اولیه Ethernet
//     Ethernet.init(cs_pin);
    
//     logManager.info("Starting Ethernet with DHCP...", "W5500Driver");
//     logManager.info("MAC: " + getMacString(), "W5500Driver");
    
//     // شروع Ethernet با DHCP
//     if (Ethernet.begin(mac_address) == 0) {
//         logManager.error("Failed to get IP address from DHCP", "W5500Driver");
        
//         // بررسی وضعیت سخت‌افزار
//         if (Ethernet.hardwareStatus() == EthernetNoHardware) {
//             logManager.error("Ethernet hardware not found!", "W5500Driver");
//         }
        
//         return false;
//     }
    
//     // دریافت تنظیمات از DHCP
//     ip_address = Ethernet.localIP();
//     subnet_mask = Ethernet.subnetMask();
//     gateway_address = Ethernet.gatewayIP();
//     dns_server = Ethernet.dnsServerIP();
    
//     // صبر برای راه‌اندازی
//     delay(1000);
    
//     initialized = true;
//     last_link_check = millis();
    
//     // به‌روزرسانی وضعیت لینک
//     updateLinkStatus();
    
//     logManager.info("W5500 initialized with DHCP successfully", "W5500Driver");
//     logManager.info("IP: " + ip_address.toString(), "W5500Driver");
//     logManager.info("Subnet: " + subnet_mask.toString(), "W5500Driver");
//     logManager.info("Gateway: " + gateway_address.toString(), "W5500Driver");
//     logManager.info("DNS: " + dns_server.toString(), "W5500Driver");
    
//     return true;
// }

// void W5500Driver::update() {
//     if (!initialized) return;
    
//     unsigned long current_time = millis();
    
//     // بررسی وضعیت لینک هر 5 ثانیه
//     if (current_time - last_link_check >= 5000) {
//         updateLinkStatus();
//         last_link_check = current_time;
//     }
    
//     // حفظ اتصال DHCP
//     Ethernet.maintain();
// }

// bool W5500Driver::isConnected() const {
//     if (!initialized) return false;
    
//     // بررسی وضعیت لینک
//     if (link_status != LINK_UP) {
//         return false;
//     }
    
//     // بررسی IP (برای DHCP)
//     if (ip_address == INADDR_NONE) {
//         return false;
//     }
    
//     return true;
// }

// void W5500Driver::updateLinkStatus() {
//     if (!initialized) return;
    
//     EthernetLinkStatus current_status = Ethernet.linkStatus();
//     bool old_link_up = (link_status == LINK_UP);
//     bool new_link_up = (current_status == LinkON);
    
//     if (current_status == LinkON) {
//         link_status = LINK_UP;
        
//         // دریافت سرعت و دوپلکس
//         // Note: کتابخانه استاندارد Ethernet این اطلاعات را مستقیماً نمی‌دهد
//         // ممکن است نیاز به پیاده‌سازی مستقیم رجیسترهای W5500 باشد
//         link_speed = 100; // فرض: 100 Mbps
//         link_duplex = DUPLEX_FULL;
        
//         if (!old_link_up && new_link_up) {
//             logManager.info("Ethernet link established", "W5500Driver");
//             logManager.info("Link: " + String(link_speed) + " Mbps, " + 
//                            (link_duplex == DUPLEX_FULL ? "Full" : "Half") + " Duplex", 
//                            "W5500Driver");
//         }
//     } else {
//         link_status = LINK_DOWN;
//         link_speed = 0;
//         link_duplex = DUPLEX_UNKNOWN;
        
//         if (old_link_up && !new_link_up) {
//             logManager.warning("Ethernet link lost", "W5500Driver");
//         }
//     }
// }

// String W5500Driver::getMacString() const {
//     char mac_str[18];
//     sprintf(mac_str, "%02X:%02X:%02X:%02X:%02X:%02X",
//             mac_address[0], mac_address[1], mac_address[2],
//             mac_address[3], mac_address[4], mac_address[5]);
//     return String(mac_str);
// }

// String W5500Driver::getStatusJSON() const {
//     String json = "{";
//     json += "\"initialized\":" + String(initialized ? "true" : "false") + ",";
//     json += "\"connected\":" + String(isConnected() ? "true" : "false") + ",";
//     json += "\"mac_address\":\"" + getMacString() + "\",";
//     json += "\"ip_address\":\"" + ip_address.toString() + "\",";
//     json += "\"subnet_mask\":\"" + subnet_mask.toString() + "\",";
//     json += "\"gateway\":\"" + gateway_address.toString() + "\",";
//     json += "\"dns_server\":\"" + dns_server.toString() + "\",";
//     json += "\"link_status\":\"" + (link_status == LINK_UP ? "UP" : 
//                                    link_status == LINK_DOWN ? "DOWN" : "UNKNOWN") + "\",";
//     json += "\"link_speed\":" + String(link_speed) + ",";
//     json += "\"link_duplex\":\"" + (link_duplex == DUPLEX_FULL ? "FULL" : 
//                                    link_duplex == DUPLEX_HALF ? "HALF" : "UNKNOWN") + "\"";
//     json += "}";
//     return json;
// }

// void W5500Driver::reset() {
//     logManager.info("Resetting W5500...", "W5500Driver");
    
//     if (initialized) {
//         Ethernet.end();
//         delay(100);
        
//         // راه‌اندازی مجدد با تنظیمات ذخیره شده
//         if (ip_address != INADDR_NONE) {
//             begin(cs_pin, mac_address, ip_address, subnet_mask, gateway_address);
//         } else {
//             beginWithDHCP(cs_pin, mac_address);
//         }
//     }
// }

// bool W5500Driver::ping(const IPAddress& target, uint8_t count) {
//     if (!initialized || !isConnected()) {
//         return false;
//     }
    
//     logManager.info("Pinging " + target.toString() + " (" + String(count) + " attempts)", 
//                    "W5500Driver");
    
//     EthernetClient client;
//     int success_count = 0;
    
//     for (uint8_t i = 0; i < count; i++) {
//         unsigned long start_time = millis();
        
//         // تلاش برای اتصال به پورت 80 (یا هر پورت استاندارد)
//         if (client.connect(target, 80)) {
//             unsigned long response_time = millis() - start_time;
//             client.stop();
            
//             logManager.debug("Ping #" + String(i+1) + ": " + target.toString() + 
//                            " - Success (" + String(response_time) + "ms)", 
//                            "W5500Driver");
//             success_count++;
            
//             delay(500); // وقفه بین ping‌ها
//         } else {
//             logManager.debug("Ping #" + String(i+1) + ": " + target.toString() + 
//                            " - Failed", "W5500Driver");
//         }
//     }
    
//     bool result = (success_count > 0);
    
//     if (result) {
//         logManager.info("Ping test passed: " + String(success_count) + "/" + 
//                        String(count) + " successful", "W5500Driver");
//     } else {
//         logManager.warning("Ping test failed: 0/" + String(count) + " successful", 
//                           "W5500Driver");
//     }
    
//     return result;
// }

// W5500Driver::NetworkStats W5500Driver::getNetworkStats() const {
//     NetworkStats stats;
    
//     if (!initialized) return stats;
    
//     // Note: کتابخانه استاندارد Ethernet آمار پیشرفته نمی‌دهد
//     // این مقادیر باید با مانیتورینگ دستی پر شوند
    
//     stats.tx_bytes = 0;
//     stats.rx_bytes = 0;
//     stats.tx_packets = 0;
//     stats.rx_packets = 0;
//     stats.tx_errors = 0;
//     stats.rx_errors = 0;
//     stats.collisions = 0;
    
//     return stats;
// }

// bool W5500Driver::setStaticIP(const IPAddress& ip, const IPAddress& subnet, 
//                              const IPAddress& gateway, const IPAddress& dns) {
//     logManager.info("Setting static IP configuration...", "W5500Driver");
//     logManager.info("New IP: " + ip.toString(), "W5500Driver");
//     logManager.info("New Subnet: " + subnet.toString(), "W5500Driver");
//     logManager.info("New Gateway: " + gateway.toString(), "W5500Driver");
    
//     if (!initialized) {
//         logManager.error("W5500 not initialized", "W5500Driver");
//         return false;
//     }
    
//     // توقف Ethernet فعلی
//     Ethernet.end();
//     delay(100);
    
//     // شروع مجدد با IP جدید
//     if (!begin(cs_pin, mac_address, ip, subnet, gateway)) {
//         logManager.error("Failed to set static IP", "W5500Driver");
//         return false;
//     }
    
//     ip_address = ip;
//     subnet_mask = subnet;
//     gateway_address = gateway;
//     dns_server = (dns != INADDR_NONE) ? dns : gateway;
    
//     logManager.info("Static IP configuration applied successfully", "W5500Driver");
//     return true;
// }

// bool W5500Driver::renewDHCP() {
//     logManager.info("Renewing DHCP lease...", "W5500Driver");
    
//     if (!initialized) {
//         logManager.error("W5500 not initialized", "W5500Driver");
//         return false;
//     }
    
//     // توقف Ethernet فعلی
//     Ethernet.end();
//     delay(100);
    
//     // شروع مجدد با DHCP
//     if (!beginWithDHCP(cs_pin, mac_address)) {
//         logManager.error("Failed to renew DHCP lease", "W5500Driver");
//         return false;
//     }
    
//     logManager.info("DHCP lease renewed successfully", "W5500Driver");
//     return true;
// }

#include "w5500_driver.h"
#include "../common/include/log_manager.h"
#include "../common/include/nvs_manager.h"
#include <ArduinoJson.h>

W5500Driver w5500Driver;

W5500Driver::W5500Driver() : 
    eth_server(nullptr),
    cs_pin(5),
    reset_pin(0),
    spi_speed(20000000), // 20 MHz
    use_dhcp(false),
    status(STATUS_DISCONNECTED),
    previous_status(STATUS_DISCONNECTED),
    initialized(false),
    debug_enabled(false),
    connection_start_time(0),
    last_dhcp_renew(0) {
    
    // MAC پیش‌فرض
    mac_address[0] = 0x02;
    mac_address[1] = 0xF0;
    mac_address[2] = 0x0D;
    mac_address[3] = 0x00;
    mac_address[4] = 0x00;
    mac_address[5] = 0x01;
}

W5500Driver::~W5500Driver() {
    if (eth_server != nullptr) {
        delete eth_server;
        eth_server = nullptr;
    }
}

bool W5500Driver::begin(const uint8_t *mac, const IPAddress &ip, 
                       const IPAddress &subnet, const IPAddress &gateway,
                       uint8_t cs_pin, uint8_t reset_pin) {
    this->cs_pin = cs_pin;
    this->reset_pin = reset_pin;
    this->use_dhcp = false;
    
    // کپی MAC آدرس
    if (mac != nullptr) {
        memcpy(mac_address, mac, 6);
    }
    
    // کپی آدرس‌های IP
    static_ip = ip;
    static_subnet = subnet;
    static_gateway = gateway;
    
    logManager.info("W5500 initializing with static IP...", "W5500");
    logManager.info("IP: " + static_ip.toString(), "W5500");
    logManager.info("Subnet: " + static_subnet.toString(), "W5500");
    logManager.info("Gateway: " + static_gateway.toString(), "W5500");
    
    return begin(mac, false, cs_pin, reset_pin);
}

bool W5500Driver::begin(const uint8_t *mac, bool use_dhcp,
                       uint8_t cs_pin, uint8_t reset_pin) {
    this->cs_pin = cs_pin;
    this->reset_pin = reset_pin;
    this->use_dhcp = use_dhcp;
    
    // کپی MAC آدرس
    if (mac != nullptr) {
        memcpy(mac_address, mac, 6);
    }
    
    // بارگذاری تنظیمات از NVS
    loadConfigFromNVS();
    
    logManager.info("W5500 Driver initializing...", "W5500");
    logManager.info("CS Pin: " + String(cs_pin), "W5500");
    logManager.info("Reset Pin: " + String(reset_pin), "W5500");
    logManager.info("SPI Speed: " + String(spi_speed) + " Hz", "W5500");
    logManager.info("DHCP: " + String(use_dhcp ? "Enabled" : "Disabled"), "W5500");
    
    // مقداردهی اولیه پین‌ها
    initPins();
    
    // مقداردهی اولیه SPI
    initSPI();
    
    // ریست سخت‌افزاری
    if (reset_pin > 0) {
        reset();
    }
    
    // شروع Ethernet
    if (use_dhcp) {
        logManager.info("Starting Ethernet with DHCP...", "W5500");
        if (Ethernet.begin(mac_address, 10000, 10000)) { // timeout 10 seconds
            logManager.info("DHCP successful", "W5500");
            logManager.info("IP: " + Ethernet.localIP().toString(), "W5500");
            setStatus(STATUS_CONNECTED);
        } else {
            logManager.error("DHCP failed", "W5500");
            setStatus(STATUS_ERROR);
            return false;
        }
    } else {
        logManager.info("Starting Ethernet with static IP...", "W5500");
        Ethernet.begin(mac_address, static_ip, static_gateway, static_subnet);
        
        // بررسی اتصال
        if (Ethernet.hardwareStatus() == EthernetNoHardware) {
            logManager.error("Ethernet hardware not found", "W5500");
            setStatus(STATUS_ERROR);
            return false;
        }
        
        if (Ethernet.linkStatus() == LinkOFF) {
            logManager.warning("Ethernet cable not connected", "W5500");
            setStatus(STATUS_DISCONNECTED);
        } else {
            logManager.info("Ethernet connected", "W5500");
            logManager.info("IP: " + Ethernet.localIP().toString(), "W5500");
            setStatus(STATUS_CONNECTED);
        }
    }
    
    connection_start_time = millis();
    initialized = true;
    
    // ذخیره تنظیمات
    saveConfigToNVS();
    
    logManager.info("W5500 Driver initialized successfully", "W5500");
    return true;
}

void W5500Driver::update() {
    if (!initialized) return;
    
    // بررسی وضعیت لینک
    checkLinkStatus();
    
    // مدیریت DHCP
    if (use_dhcp) {
        handleDHCP();
    }
    
    // به‌روزرسانی آمار
    updateStats();
}

bool W5500Driver::connect() {
    if (!initialized) {
        return false;
    }
    
    logManager.info("Connecting Ethernet...", "W5500");
    
    setStatus(STATUS_CONNECTING);
    
    // اگر از DHCP استفاده می‌کنیم، سعی کن IP بگیریم
    if (use_dhcp) {
        if (Ethernet.begin(mac_address, 5000, 5000)) { // timeout 5 seconds
            setStatus(STATUS_CONNECTED);
            connection_start_time = millis();
            return true;
        } else {
            setStatus(STATUS_ERROR);
            return false;
        }
    }
    
    // برای static IP، فقط بررسی کن لینک وصل است
    if (Ethernet.linkStatus() == LinkON) {
        setStatus(STATUS_CONNECTED);
        connection_start_time = millis();
        return true;
    }
    
    setStatus(STATUS_DISCONNECTED);
    return false;
}

bool W5500Driver::disconnect() {
    logManager.info("Disconnecting Ethernet...", "W5500");
    
    // قطع ارتباط Ethernet
    // در کتابخانه Ethernet استاندارد، تابع disconnect وجود ندارد
    // بنابراین فقط وضعیت را تغییر می‌دهیم
    
    setStatus(STATUS_DISCONNECTED);
    return true;
}

bool W5500Driver::renewDHCP() {
    if (!use_dhcp) {
        logManager.warning("Cannot renew DHCP: Static IP mode", "W5500");
        return false;
    }
    
    logManager.info("Renewing DHCP lease...", "W5500");
    
    if (Ethernet.maintain() == 2) { // RENEW_SUCCESS
        logManager.info("DHCP lease renewed successfully", "W5500");
        logManager.info("New IP: " + Ethernet.localIP().toString(), "W5500");
        return true;
    }
    
    logManager.error("DHCP renewal failed", "W5500");
    return false;
}

bool W5500Driver::setStaticIP(const IPAddress &ip, const IPAddress &subnet, const IPAddress &gateway) {
    if (use_dhcp) {
        logManager.warning("Cannot set static IP: DHCP is enabled", "W5500");
        return false;
    }
    
    logManager.info("Setting static IP...", "W5500");
    logManager.info("IP: " + ip.toString(), "W5500");
    logManager.info("Subnet: " + subnet.toString(), "W5500");
    logManager.info("Gateway: " + gateway.toString(), "W5500");
    
    static_ip = ip;
    static_subnet = subnet;
    static_gateway = gateway;
    
    // اعمال تنظیمات جدید
    Ethernet.setLocalIP(ip);
    Ethernet.setSubnetMask(subnet);
    Ethernet.setGatewayIP(gateway);
    
    // ذخیره تنظیمات
    saveConfigToNVS();
    
    return true;
}

bool W5500Driver::enableDHCP(bool enable) {
    if (enable == use_dhcp) {
        return true; // قبلاً در این حالت است
    }
    
    use_dhcp = enable;
    
    if (enable) {
        logManager.info("Enabling DHCP...", "W5500");
        
        disconnect();
        delay(1000);
        
        if (Ethernet.begin(mac_address, 10000, 10000)) {
            logManager.info("DHCP enabled successfully", "W5500");
            logManager.info("IP: " + Ethernet.localIP().toString(), "W5500");
            setStatus(STATUS_CONNECTED);
        } else {
            logManager.error("Failed to enable DHCP", "W5500");
            setStatus(STATUS_ERROR);
            return false;
        }
    } else {
        logManager.info("Disabling DHCP...", "W5500");
        
        // DHCP غیرفعال می‌شود، اما باید یک IP استاتیک تنظیم کنیم
        // این کار باید با setStaticIP انجام شود
    }
    
    saveConfigToNVS();
    return true;
}

String W5500Driver::getStatusString() const {
    switch (status) {
        case STATUS_DISCONNECTED: return "DISCONNECTED";
        case STATUS_CONNECTING: return "CONNECTING";
        case STATUS_CONNECTED: return "CONNECTED";
        case STATUS_ERROR: return "ERROR";
        case STATUS_RESET: return "RESET";
        default: return "UNKNOWN";
    }
}

String W5500Driver::getLocalIP() const {
    return Ethernet.localIP().toString();
}

String W5500Driver::getSubnetMask() const {
    return Ethernet.subnetMask().toString();
}

String W5500Driver::getGateway() const {
    return Ethernet.gatewayIP().toString();
}

String W5500Driver::getMAC() const {
    char mac_str[18];
    sprintf(mac_str, "%02X:%02X:%02X:%02X:%02X:%02X",
            mac_address[0], mac_address[1], mac_address[2],
            mac_address[3], mac_address[4], mac_address[5]);
    return String(mac_str);
}

uint8_t W5500Driver::getLinkSpeed() const {
    // کتابخانه Ethernet استاندارد این قابلیت را ندارد
    // باید از کتابخانه خاص W5500 استفاده کرد
    return 100; // فرض می‌کنیم 100 مگابیت
}

bool W5500Driver::getLinkStatus() const {
    return (Ethernet.linkStatus() == LinkON);
}

int W5500Driver::sendData(const uint8_t *data, size_t length, uint16_t dest_port, const char *dest_ip) {
    if (status != STATUS_CONNECTED) {
        logMessage("Cannot send data: Ethernet not connected", "W5500");
        return -1;
    }
    
    if (length == 0 || data == nullptr) {
        return 0;
    }
    
    // استفاده از UDP برای ارسال
    eth_udp.beginPacket(dest_ip, dest_port);
    size_t bytes_sent = eth_udp.write(data, length);
    eth_udp.endPacket();
    
    if (bytes_sent > 0) {
        stats.total_bytes_sent += bytes_sent;
        stats.total_packets_sent++;
        
        if (debug_enabled) {
            logMessage("Sent " + String(bytes_sent) + " bytes to " + 
                       String(dest_ip) + ":" + String(dest_port), "W5500");
        }
    }
    
    return bytes_sent;
}

int W5500Driver::receiveData(uint8_t *buffer, size_t max_length, uint16_t &src_port, String &src_ip) {
    if (status != STATUS_CONNECTED) {
        return -1;
    }
    
    int packet_size = eth_udp.parsePacket();
    if (packet_size <= 0) {
        return 0;
    }
    
    if (packet_size > max_length) {
        packet_size = max_length;
    }
    
    int bytes_read = eth_udp.read(buffer, packet_size);
    src_port = eth_udp.remotePort();
    src_ip = eth_udp.remoteIP().toString();
    
    if (bytes_read > 0) {
        stats.total_bytes_received += bytes_read;
        stats.total_packets_received++;
        
        if (debug_enabled) {
            logMessage("Received " + String(bytes_read) + " bytes from " + 
                       src_ip + ":" + String(src_port), "W5500");
        }
        
        // فراخوانی callback
        if (data_received_callback) {
            data_received_callback(buffer, bytes_read);
        }
    }
    
    return bytes_read;
}

bool W5500Driver::reset() {
    if (reset_pin == 0) {
        logMessage("Cannot reset: Reset pin not defined", "W5500");
        return false;
    }
    
    logMessage("Resetting W5500...", "W5500");
    
    setStatus(STATUS_RESET);
    
    // اعمال ریست سخت‌افزاری
    digitalWrite(reset_pin, LOW);
    delay(100);
    digitalWrite(reset_pin, HIGH);
    delay(100);
    
    logMessage("W5500 reset complete", "W5500");
    
    return true;
}

bool W5500Driver::powerDown() {
    logMessage("Powering down W5500...", "W5500");
    
    // این تابع باید W5500 را در حالت power-down قرار دهد
    // کتابخانه استاندارد این قابلیت را ندارد
    
    setStatus(STATUS_DISCONNECTED);
    return true;
}

bool W5500Driver::powerUp() {
    logMessage("Powering up W5500...", "W5500");
    
    // این تابع باید W5500 را از حالت power-down خارج کند
    
    return connect();
}

void W5500Driver::setSPISpeed(uint32_t speed) {
    spi_speed = speed;
    
    // اعمال سرعت SPI جدید
    SPI.setFrequency(speed);
    
    logMessage("SPI speed set to: " + String(speed) + " Hz", "W5500");
}

uint32_t W5500Driver::getSPISpeed() const {
    return spi_speed;
}

void W5500Driver::setStatusChangeCallback(StatusChangeCallback callback) {
    status_change_callback = callback;
}

void W5500Driver::setLogCallback(LogCallback callback) {
    log_callback = callback;
}

void W5500Driver::setDataReceivedCallback(DataReceivedCallback callback) {
    data_received_callback = callback;
}

String W5500Driver::getStatsJSON() const {
    DynamicJsonDocument doc(1024);
    
    doc["status"] = getStatusString();
    doc["local_ip"] = getLocalIP();
    doc["subnet_mask"] = getSubnetMask();
    doc["gateway"] = getGateway();
    doc["mac_address"] = getMAC();
    doc["link_status"] = getLinkStatus();
    doc["link_speed"] = getLinkSpeed();
    doc["dhcp"] = use_dhcp;
    
    doc["stats"]["total_bytes_sent"] = stats.total_bytes_sent;
    doc["stats"]["total_bytes_received"] = stats.total_bytes_received;
    doc["stats"]["total_packets_sent"] = stats.total_packets_sent;
    doc["stats"]["total_packets_received"] = stats.total_packets_received;
    doc["stats"]["total_errors"] = stats.total_errors;
    doc["stats"]["retry_count"] = stats.retry_count;
    doc["stats"]["connection_time_ms"] = millis() - connection_start_time;
    
    doc["hardware"]["cs_pin"] = cs_pin;
    doc["hardware"]["reset_pin"] = reset_pin;
    doc["hardware"]["spi_speed"] = spi_speed;
    
    String json_string;
    serializeJson(doc, json_string);
    return json_string;
}

void W5500Driver::dumpRegisters() {
    logMessage("Register dump not implemented in standard Ethernet library", "W5500");
}

bool W5500Driver::openPort(uint16_t port) {
    // بررسی وجود پورت در لیست
    for (uint16_t p : open_ports) {
        if (p == port) {
            return true; // قبلاً باز است
        }
    }
    
    // باز کردن پورت
    if (port == TUNNEL_PORT) {
        // برای پورت تونل، یک سرور ایجاد کن
        if (eth_server != nullptr) {
            delete eth_server;
        }
        
        eth_server = new EthernetServer(port);
        if (eth_server != nullptr) {
            eth_server->begin();
            open_ports.push_back(port);
            
            logMessage("Port " + String(port) + " opened (server)", "W5500");
            return true;
        }
    } else {
        // برای سایر پورت‌ها، از UDP استفاده کن
        if (eth_udp.begin(port)) {
            open_ports.push_back(port);
            
            logMessage("Port " + String(port) + " opened (UDP)", "W5500");
            return true;
        }
    }
    
    logMessage("Failed to open port " + String(port), "W5500");
    return false;
}

bool W5500Driver::closePort(uint16_t port) {
    // پیدا کردن پورت در لیست
    auto it = std::find(open_ports.begin(), open_ports.end(), port);
    if (it == open_ports.end()) {
        return true; // قبلاً بسته است
    }
    
    // بستن پورت
    if (port == TUNNEL_PORT) {
        if (eth_server != nullptr) {
            eth_server->stop();
        }
    } else {
        eth_udp.stop();
    }
    
    open_ports.erase(it);
    
    logMessage("Port " + String(port) + " closed", "W5500");
    return true;
}

bool W5500Driver::isPortOpen(uint16_t port) const {
    for (uint16_t p : open_ports) {
        if (p == port) {
            return true;
        }
    }
    return false;
}

void W5500Driver::initSPI() {
    logMessage("Initializing SPI...", "W5500");
    
    SPI.begin();
    SPI.setFrequency(spi_speed);
    SPI.setBitOrder(MSBFIRST);
    SPI.setDataMode(SPI_MODE0);
    
    logMessage("SPI initialized", "W5500");
}

void W5500Driver::initPins() {
    logMessage("Initializing pins...", "W5500");
    
    // تنظیم پین CS
    pinMode(cs_pin, OUTPUT);
    digitalWrite(cs_pin, HIGH);
    
    // تنظیم پین ریست (اگر تعریف شده)
    if (reset_pin > 0) {
        pinMode(reset_pin, OUTPUT);
        digitalWrite(reset_pin, HIGH);
    }
    
    logMessage("Pins initialized", "W5500");
}

bool W5500Driver::initChip() {
    // این تابع توسط Ethernet.begin فراخوانی می‌شود
    return true;
}

void W5500Driver::setStatus(DriverStatus new_status) {
    if (status == new_status) return;
    
    previous_status = status;
    status = new_status;
    
    logMessage("Status changed: " + getStatusString(), "W5500");
    
    // فراخوانی callback
    if (status_change_callback) {
        status_change_callback(previous_status, status);
    }
    
    // به‌روزرسانی زمان اتصال
    if (status == STATUS_CONNECTED) {
        connection_start_time = millis();
    }
}

void W5500Driver::checkLinkStatus() {
    static bool last_link_status = false;
    bool current_link_status = getLinkStatus();
    
    if (current_link_status != last_link_status) {
        if (current_link_status) {
            handleLinkUp();
        } else {
            handleLinkDown();
        }
        last_link_status = current_link_status;
    }
}

void W5500Driver::handleLinkUp() {
    logMessage("Ethernet link established", "W5500");
    
    if (status == STATUS_DISCONNECTED || status == STATUS_ERROR) {
        setStatus(STATUS_CONNECTED);
    }
}

void W5500Driver::handleLinkDown() {
    logMessage("Ethernet link lost", "W5500");
    
    if (status == STATUS_CONNECTED) {
        setStatus(STATUS_DISCONNECTED);
        stats.retry_count++;
    }
}

void W5500Driver::handleDHCP() {
    if (!use_dhcp) return;
    
    unsigned long current_time = millis();
    
    // تمدید DHCP هر 30 دقیقه
    if (current_time - last_dhcp_renew > 1800000) {
        renewDHCP();
        last_dhcp_renew = current_time;
    }
}

void W5500Driver::logMessage(const String &message, const String &source) {
    String full_message = "[" + source + "] " + message;
    
    // استفاده از LogManager
    logManager.info(message, source);
    
    // فراخوانی Log Callback
    if (log_callback) {
        log_callback(full_message);
    }
    
    // چاپ در سریال اگر دیباگ فعال باشد
    if (debug_enabled) {
        Serial.println(full_message);
    }
}

void W5500Driver::updateStats() {
    if (status == STATUS_CONNECTED) {
        stats.connection_time = millis() - connection_start_time;
    }
}

String W5500Driver::ipToString(const IPAddress &ip) const {
    return ip.toString();
}

IPAddress W5500Driver::stringToIP(const String &ip_str) const {
    IPAddress ip;
    ip.fromString(ip_str.c_str());
    return ip;
}

void W5500Driver::loadConfigFromNVS() {
    String json_string = nvsManager.readString("w5500_config", "");
    
    if (json_string.isEmpty()) {
        logMessage("No W5500 configuration found in NVS", "W5500");
        return;
    }
    
    DynamicJsonDocument doc(1024);
    DeserializationError error = deserializeJson(doc, json_string);
    
    if (error) {
        logMessage("Failed to parse W5500 configuration: " + String(error.c_str()), "W5500");
        return;
    }
    
    use_dhcp = doc["dhcp"].as<bool>();
    spi_speed = doc["spi_speed"].as<uint32_t>();
    
    if (!use_dhcp) {
        static_ip.fromString(doc["static_ip"].as<String>());
        static_subnet.fromString(doc["static_subnet"].as<String>());
        static_gateway.fromString(doc["static_gateway"].as<String>());
    }
    
    // بارگذاری MAC
    if (doc.containsKey("mac")) {
        String mac_str = doc["mac"].as<String>();
        // تبدیل MAC string به array
        sscanf(mac_str.c_str(), "%hhx:%hhx:%hhx:%hhx:%hhx:%hhx",
               &mac_address[0], &mac_address[1], &mac_address[2],
               &mac_address[3], &mac_address[4], &mac_address[5]);
    }
    
    logMessage("W5500 configuration loaded from NVS", "W5500");
}

void W5500Driver::saveConfigToNVS() {
    DynamicJsonDocument doc(1024);
    
    doc["dhcp"] = use_dhcp;
    doc["spi_speed"] = spi_speed;
    
    if (!use_dhcp) {
        doc["static_ip"] = static_ip.toString();
        doc["static_subnet"] = static_subnet.toString();
        doc["static_gateway"] = static_gateway.toString();
    }
    
    char mac_str[18];
    sprintf(mac_str, "%02X:%02X:%02X:%02X:%02X:%02X",
            mac_address[0], mac_address[1], mac_address[2],
            mac_address[3], mac_address[4], mac_address[5]);
    doc["mac"] = mac_str;
    
    String json_string;
    serializeJson(doc, json_string);
    
    nvsManager.saveString("w5500_config", json_string);
    
    logMessage("W5500 configuration saved to NVS", "W5500");
}