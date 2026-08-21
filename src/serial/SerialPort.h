#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>
#include <mutex>

enum class AdapterMode {
    STANDARD_RS485 = 0,     // Direct USB-to-RS485 converters (CH340/FTDI/CP2102 dongles with auto-transceiver)
    CD4069_AUTO_TTL = 1     // 4-Pin TTL-to-RS485 modules with CD4069/transistor auto-direction circuit
};

struct SerialConfig {
    std::string portName = "COM1";
    int baudRate = 9600;
    int dataBits = 8;
    int stopBits = 1;         // 1 or 2
    int parity = 0;           // 0: None, 1: Odd, 2: Even
    int timeoutMs = 250;      // Read timeout in ms
    bool rtsToggle = false;   // Toggle RTS during transmission
    AdapterMode adapterMode = AdapterMode::STANDARD_RS485;
    int preTxDelayMs = 2;     // Line stabilization before TX (for CD4069)
    int postTxDelayMs = 12;   // RC turnaround delay after TX for CD4069 to switch DE->RE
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
