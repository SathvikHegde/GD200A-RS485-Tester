#include "SerialPort.h"
#include <iostream>
#include <algorithm>
#include <sstream>

SerialPort::SerialPort()
    : m_handle(INVALID_HANDLE_VALUE) {
}

SerialPort::~SerialPort() {
    close();
}

std::vector<std::string> SerialPort::enumeratePorts() {
    std::vector<std::string> ports;

    // Method 1: Scan Registry for active serial devices
    HKEY hKey;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        char valueName[256];
        BYTE data[256];
        DWORD valLen = 256;
        DWORD dataLen = 256;
        DWORD type = 0;
        DWORD index = 0;

        while (RegEnumValueA(hKey, index, valueName, &valLen, NULL, &type, data, &dataLen) == ERROR_SUCCESS) {
            if (type == REG_SZ && dataLen > 0) {
                std::string portName((char*)data);
                if (std::find(ports.begin(), ports.end(), portName) == ports.end()) {
                    ports.push_back(portName);
                }
            }
            valLen = 256;
            dataLen = 256;
            index++;
        }
        RegCloseKey(hKey);
    }

    // Method 2: QueryDosDevice fallback if registry is empty or missing ports
    if (ports.empty()) {
        char targetPath[5000];
        for (int i = 1; i <= 64; ++i) {
            std::string comName = "COM" + std::to_string(i);
            if (QueryDosDeviceA(comName.c_str(), targetPath, sizeof(targetPath)) != 0) {
                ports.push_back(comName);
            }
        }
    }

    // Sort COM ports numerically (COM1, COM2, COM10 rather than alphabetical)
    std::sort(ports.begin(), ports.end(), [](const std::string& a, const std::string& b) {
        int numA = 0, numB = 0;
        if (a.rfind("COM", 0) == 0) sscanf_s(a.c_str() + 3, "%d", &numA);
        if (b.rfind("COM", 0) == 0) sscanf_s(b.c_str() + 3, "%d", &numB);
        return numA < numB;
    });

    return ports;
}

bool SerialPort::open(const SerialConfig& config) {
    std::lock_guard<std::mutex> lock(m_mutex);
    close();

    m_config = config;
    std::string devicePath = config.portName;
    
    // Prefix for Windows COM port compatibility (especially for COM10+)
    if (devicePath.rfind("\\\\.\\", 0) != 0) {
        devicePath = "\\\\.\\" + devicePath;
    }

    m_handle = CreateFileA(
        devicePath.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,              // Exclusive access
        NULL,           // Default security
        OPEN_EXISTING,
        0,              // Non-overlapped synchronous I/O
        NULL
    );

    if (m_handle == INVALID_HANDLE_VALUE) {
        DWORD err = GetLastError();
        m_lastError = "Failed to open " + config.portName + " (Win32 Error: " + std::to_string(err) + ")";
        return false;
    }

    // Setup input/output buffer sizes
    SetupComm(m_handle, 4096, 4096);

    // Configure DCB
    DCB dcb = { 0 };
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(m_handle, &dcb)) {
        m_lastError = "Failed to get COMM state";
        close();
        return false;
    }

    dcb.BaudRate = config.baudRate;
    dcb.ByteSize = (BYTE)config.dataBits;
    
    switch (config.parity) {
        case 1: dcb.Parity = ODDPARITY; break;
        case 2: dcb.Parity = EVENPARITY; break;
        default: dcb.Parity = NOPARITY; break;
    }

    switch (config.stopBits) {
        case 2: dcb.StopBits = TWOSTOPBITS; break;
        default: dcb.StopBits = ONESTOPBIT; break;
    }

    dcb.fBinary = TRUE;
    dcb.fParity = (config.parity != 0) ? TRUE : FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fTXContinueOnXoff = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fErrorChar = FALSE;
    dcb.fNull = FALSE;
    
    if (config.rtsToggle) {
        dcb.fRtsControl = RTS_CONTROL_TOGGLE; // Automatic hardware RTS assertion during TX
    } else {
        dcb.fRtsControl = RTS_CONTROL_ENABLE;
    }
    
    dcb.fAbortOnError = FALSE;

    if (!SetCommState(m_handle, &dcb)) {
        m_lastError = "Failed to set COMM state (Baud/Parity error)";
        close();
        return false;
    }

    // Configure Timeouts
    COMMTIMEOUTS timeouts = { 0 };
    timeouts.ReadIntervalTimeout = 20;               // Max ms between bytes
    timeouts.ReadTotalTimeoutMultiplier = 2;        // Multiplied by bytes requested
    timeouts.ReadTotalTimeoutConstant = config.timeoutMs; // Base timeout
    timeouts.WriteTotalTimeoutMultiplier = 2;
    timeouts.WriteTotalTimeoutConstant = 100;

    if (!SetCommTimeouts(m_handle, &timeouts)) {
        m_lastError = "Failed to set COMM timeouts";
        close();
        return false;
    }

    // Clear hardware buffers
    PurgeComm(m_handle, PURGE_RXCLEAR | PURGE_TXCLEAR | PURGE_RXABORT | PURGE_TXABORT);
    m_lastError = "";
    return true;
}

void SerialPort::close() {
    if (m_handle != INVALID_HANDLE_VALUE) {
        PurgeComm(m_handle, PURGE_RXCLEAR | PURGE_TXCLEAR);
        CloseHandle(m_handle);
        m_handle = INVALID_HANDLE_VALUE;
    }
}

bool SerialPort::isOpen() const {
    return m_handle != INVALID_HANDLE_VALUE;
}

bool SerialPort::write(const uint8_t* data, size_t length) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!isOpen() || !data || length == 0) return false;

    DWORD bytesWritten = 0;
    BOOL success = WriteFile(m_handle, data, (DWORD)length, &bytesWritten, NULL);
    if (!success || bytesWritten != length) {
        m_lastError = "WriteFile error: written " + std::to_string(bytesWritten) + " of " + std::to_string(length);
        return false;
    }

    // Ensure all characters are completely transmitted over wire
    FlushFileBuffers(m_handle);
    return true;
}

bool SerialPort::read(uint8_t* buffer, size_t bufferSize, size_t& bytesRead, int timeoutMs) {
    std::lock_guard<std::mutex> lock(m_mutex);
    bytesRead = 0;
    if (!isOpen() || !buffer || bufferSize == 0) return false;

    if (timeoutMs >= 0 && timeoutMs != m_config.timeoutMs) {
        COMMTIMEOUTS timeouts = { 0 };
        timeouts.ReadIntervalTimeout = 20;
        timeouts.ReadTotalTimeoutMultiplier = 2;
        timeouts.ReadTotalTimeoutConstant = timeoutMs;
        timeouts.WriteTotalTimeoutMultiplier = 2;
        timeouts.WriteTotalTimeoutConstant = 100;
        SetCommTimeouts(m_handle, &timeouts);
    }

    DWORD dwRead = 0;
    BOOL success = ReadFile(m_handle, buffer, (DWORD)bufferSize, &dwRead, NULL);
    if (!success) {
        m_lastError = "ReadFile failed with code " + std::to_string(GetLastError());
        return false;
    }

    bytesRead = (size_t)dwRead;
    return true;
}

void SerialPort::flush() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (isOpen()) {
        PurgeComm(m_handle, PURGE_RXCLEAR | PURGE_TXCLEAR | PURGE_RXABORT | PURGE_TXABORT);
    }
}

void SerialPort::setRTS(bool level) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (isOpen()) {
        EscapeCommFunction(m_handle, level ? SETRTS : CLRRTS);
    }
}

void SerialPort::setDTR(bool level) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (isOpen()) {
        EscapeCommFunction(m_handle, level ? SETDTR : CLRDTR);
    }
}
