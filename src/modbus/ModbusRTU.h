#pragma once

#include <cstdint>
#include <vector>
#include <string>

enum class ModbusStatus {
    SUCCESS = 0,
    TIMEOUT,
    CRC_ERROR,
    INVALID_LENGTH,
    SLAVE_ID_MISMATCH,
    EXCEPTION_RESPONSE,
    PORT_NOT_OPEN,
    UNKNOWN_ERROR
};

struct ModbusError {
    ModbusStatus status = ModbusStatus::SUCCESS;
    uint8_t exceptionCode = 0;
    std::string message;
};

class ModbusRTU {
public:
    // CRC-16 (Modbus polynomial 0xA001)
    static uint16_t calculateCRC(const uint8_t* data, size_t length);
    static bool verifyCRC(const uint8_t* data, size_t length);
    static void appendCRC(std::vector<uint8_t>& frame);

    // Frame Builders
    // FC 0x03: Read Holding Registers
    static std::vector<uint8_t> buildReadHoldingRegisters(uint8_t slaveId, uint16_t startAddress, uint16_t regCount);
    
    // FC 0x06: Write Single Register
    static std::vector<uint8_t> buildWriteSingleRegister(uint8_t slaveId, uint16_t address, uint16_t value);

    // FC 0x10: Write Multiple Registers
    static std::vector<uint8_t> buildWriteMultipleRegisters(uint8_t slaveId, uint16_t startAddress, const std::vector<uint16_t>& values);

    // Response Parsers
    static bool parseReadHoldingRegisters(
        const uint8_t* buffer, 
        size_t length, 
        uint8_t expectedSlaveId, 
        uint16_t expectedCount, 
        std::vector<uint16_t>& outValues, 
        ModbusError& outError
    );

    static bool parseWriteSingleRegister(
        const uint8_t* buffer, 
        size_t length, 
        uint8_t expectedSlaveId, 
        uint16_t expectedAddress, 
        uint16_t expectedValue, 
        ModbusError& outError
    );

    static bool parseWriteMultipleRegisters(
        const uint8_t* buffer,
        size_t length,
        uint8_t expectedSlaveId,
        uint16_t expectedAddress,
        uint16_t expectedCount,
        ModbusError& outError
    );

    // Utilities
    static std::string formatHex(const uint8_t* data, size_t length);
    static std::string getExceptionName(uint8_t code);
};
