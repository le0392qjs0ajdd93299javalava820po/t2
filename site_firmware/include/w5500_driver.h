#ifndef W5500_DRIVER_H
#define W5500_DRIVER_H

#include <Arduino.h>
#include <Ethernet.h>
#include <SPI.h>
#include "../common/include/config.h"

class W5500Driver {
public:
    // وضعیت‌های درایور
    enum DriverStatus {
        STATUS_DISCONNECTED = 0,
        STATUS_CONNECTING,
        STATUS_CONNECTED,
        STATUS_ERROR,
        STATUS_RESET
    };

    W5500Driver();
    ~W5500Driver();

    // مقداردهی اولیه
    bool begin(const uint8_t *mac, const IPAddress &ip, 
               const IPAddress &subnet, const IPAddress &gateway,
               uint8_t cs_pin = 5, uint8_t reset_pin = 0);
    bool begin(const uint8_t *mac, bool use_dhcp = false,
               uint8_t cs_pin = 5, uint8_t reset_pin = 0);
    
    // به‌روزرسانی (در loop اصلی فراخوانی شود)
    void update();
    
    // مدیریت اتصال
    bool connect();
    bool disconnect();
    bool renewDHCP();
    
    // تغییر تنظیمات شبکه
    bool setStaticIP(const IPAddress &ip, const IPAddress &subnet, const IPAddress &gateway);
    bool enableDHCP(bool enable);
    
    // وضعیت
    DriverStatus getStatus() const { return status; }
    String getStatusString() const;
    bool isConnected() const { return status == STATUS_CONNECTED; }
    
    // اطلاعات شبکه
    String getLocalIP() const;
    String getSubnetMask() const;
    String getGateway() const;
    String getMAC() const;
    uint8_t getLinkSpeed() const; // 10 یا 100 مگابیت
    bool getLinkStatus() const; // لینک فعال است؟
    
    // ارسال و دریافت داده
    int sendData(const uint8_t *data, size_t length, uint16_t dest_port, const char *dest_ip);
    int receiveData(uint8_t *buffer, size_t max_length, uint16_t &src_port, String &src_ip);
    
    // مدیریت سخت‌افزار
    bool reset();
    bool powerDown();
    bool powerUp();
    
    // تنظیمات SPI
    void setSPISpeed(uint32_t speed); // Hz
    uint32_t getSPISpeed() const;
    
    // Callback‌ها
    typedef std::function<void(DriverStatus, DriverStatus)> StatusChangeCallback;
    typedef std::function<void(const String&)> LogCallback;
    typedef std::function<void(const uint8_t*, size_t)> DataReceivedCallback;
    
    void setStatusChangeCallback(StatusChangeCallback callback);
    void setLogCallback(LogCallback callback);
    void setDataReceivedCallback(DataReceivedCallback callback);
    
    // آمار
    struct DriverStats {
        unsigned long total_bytes_sent;
        unsigned long total_bytes_received;
        unsigned long total_packets_sent;
        unsigned long total_packets_received;
        unsigned long connection_time;
        unsigned long total_errors;
        uint8_t retry_count;
        
        DriverStats() : 
            total_bytes_sent(0),
            total_bytes_received(0),
            total_packets_sent(0),
            total_packets_received(0),
            connection_time(0),
            total_errors(0),
            retry_count(0) {}
    };
    
    DriverStats getStats() const { return stats; }
    String getStatsJSON() const;
    
    // دیباگ
    void enableDebug(bool enable) { debug_enabled = enable; }
    void dumpRegisters();
    
    // مدیریت پورت‌ها
    bool openPort(uint16_t port);
    bool closePort(uint16_t port);
    bool isPortOpen(uint16_t port) const;

private:
    // اشیاء Ethernet
    EthernetClient eth_client;
    EthernetServer *eth_server;
    EthernetUDP eth_udp;
    
    // تنظیمات
    uint8_t cs_pin;
    uint8_t reset_pin;
    uint32_t spi_speed;
    bool use_dhcp;
    IPAddress static_ip;
    IPAddress static_subnet;
    IPAddress static_gateway;
    uint8_t mac_address[6];
    
    // وضعیت
    DriverStatus status;
    DriverStatus previous_status;
    DriverStats stats;
    
    // پورت‌های باز
    std::vector<uint16_t> open_ports;
    
    // Callback‌ها
    StatusChangeCallback status_change_callback;
    LogCallback log_callback;
    DataReceivedCallback data_received_callback;
    
    // پرچم‌ها
    bool initialized;
    bool debug_enabled;
    unsigned long connection_start_time;
    unsigned long last_dhcp_renew;
    
    // توابع داخلی
    void initSPI();
    void initPins();
    bool initChip();
    void setStatus(DriverStatus new_status);
    
    // مدیریت لینک
    void checkLinkStatus();
    void handleLinkUp();
    void handleLinkDown();
    
    // DHCP
    void handleDHCP();
    
    // لاگینگ
    void logMessage(const String &message, const String &source = "");
    
    // آمار
    void updateStats();
    
    // تبدیل‌ها
    String ipToString(const IPAddress &ip) const;
    IPAddress stringToIP(const String &ip_str) const;
};

extern W5500Driver w5500Driver;

#endif // W5500_DRIVER_H