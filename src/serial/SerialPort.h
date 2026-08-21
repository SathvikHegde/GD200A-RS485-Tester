#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>
#include <mutex>

struct SerialConfig {
    std::string portName = "COM1";
    int baudRate = 9600;
    int dataBits = 8;
    int stopBits = 1;     // 1 or 2
    int parity = 0;       // 0: None, 1: Odd, 2: Even
    int timeoutMs = 200;  // Read timeout in ms
    bool rtsToggle = false; // Toggle RTS during transmission (for manual MAX485 DE/RE pins)
};

class SerialPort {
public:
    SerialPort();
    ~SerialPort();

    // Port discovery
    static std::vector<std::string> enumeratePorts();

    // Connection lifecycle
    bool open(const SerialConfig& config);
    void close();
    bool isOpen() const;

    // Data transfer
    bool write(const uint8_t* data, size_t length);
    bool read(uint8_t* buffer, size_t bufferSize, size_t& bytesRead, int timeoutMs = -1);
    void flush();

    // Line control (useful for manual MAX485 DE/RE lines)
    void setRTS(bool level);
    void setDTR(bool level);

    const SerialConfig& getConfig() const { return m_config; }
    std::string getLastError() const { return m_lastError; }

private:
    HANDLE m_handle;
    SerialConfig m_config;
    std::string m_lastError;
    std::mutex m_mutex;
};
