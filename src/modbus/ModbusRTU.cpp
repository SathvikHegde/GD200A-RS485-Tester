#include "ModbusRTU.h"
#include <iomanip>
#include <sstream>

uint16_t ModbusRTU::calculateCRC(const uint8_t* data, size_t length) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)data[i];
        for (int j = 0; j < 8; ++j) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc = crc >> 1;
            }
        }
    }
    return crc;
}

bool ModbusRTU::verifyCRC(const uint8_t* data, size_t length) {
    if (length < 3) return false;
    uint16_t calculated = calculateCRC(data, length - 2);
    uint16_t received = (uint16_t)data[length - 2] | ((uint16_t)data[length - 1] << 8);
    return calculated == received;
}

void ModbusRTU::appendCRC(std::vector<uint8_t>& frame) {
    uint16_t crc = calculateCRC(frame.data(), frame.size());
    frame.push_back((uint8_t)(crc & 0xFF));        // Low byte first
    frame.push_back((uint8_t)((crc >> 8) & 0xFF)); // High byte second
}

std::vector<uint8_t> ModbusRTU::buildReadHoldingRegisters(uint8_t slaveId, uint16_t startAddress, uint16_t regCount) {
    std::vector<uint8_t> frame;
    frame.reserve(8);
    frame.push_back(slaveId);
    frame.push_back(0x03); // Function Code 03
    frame.push_back((uint8_t)((startAddress >> 8) & 0xFF));
    frame.push_back((uint8_t)(startAddress & 0xFF));
    frame.push_back((uint8_t)((regCount >> 8) & 0xFF));
    frame.push_back((uint8_t)(regCount & 0xFF));
    appendCRC(frame);
    return frame;
}

std::vector<uint8_t> ModbusRTU::buildWriteSingleRegister(uint8_t slaveId, uint16_t address, uint16_t value) {
    std::vector<uint8_t> frame;
    frame.reserve(8);
    frame.push_back(slaveId);
    frame.push_back(0x06); // Function Code 06
    frame.push_back((uint8_t)((address >> 8) & 0xFF));
    frame.push_back((uint8_t)(address & 0xFF));
    frame.push_back((uint8_t)((value >> 8) & 0xFF));
    frame.push_back((uint8_t)(value & 0xFF));
    appendCRC(frame);
    return frame;
}

std::vector<uint8_t> ModbusRTU::buildWriteMultipleRegisters(uint8_t slaveId, uint16_t startAddress, const std::vector<uint16_t>& values) {
    std::vector<uint8_t> frame;
    uint8_t regCount = (uint8_t)values.size();
    uint8_t byteCount = regCount * 2;
    frame.reserve(9 + byteCount);

    frame.push_back(slaveId);
    frame.push_back(0x10); // Function Code 16 (0x10)
    frame.push_back((uint8_t)((startAddress >> 8) & 0xFF));
    frame.push_back((uint8_t)(startAddress & 0xFF));
    frame.push_back(0x00);
    frame.push_back(regCount);
    frame.push_back(byteCount);

    for (uint16_t val : values) {
        frame.push_back((uint8_t)((val >> 8) & 0xFF));
        frame.push_back((uint8_t)(val & 0xFF));
    }

    appendCRC(frame);
    return frame;
}

bool ModbusRTU::parseReadHoldingRegisters(
    const uint8_t* buffer, 
    size_t length, 
    uint8_t expectedSlaveId, 
    uint16_t expectedCount, 
    std::vector<uint16_t>& outValues, 
    ModbusError& outError
) {
    outValues.clear();
    if (length < 5) {
        outError.status = ModbusStatus::INVALID_LENGTH;
        outError.message = "Response frame too short (" + std::to_string(length) + " bytes)";
        return false;
    }

    if (!verifyCRC(buffer, length)) {
        outError.status = ModbusStatus::CRC_ERROR;
        outError.message = "CRC-16 checksum verification failed";
        return false;
    }

    if (buffer[0] != expectedSlaveId) {
        outError.status = ModbusStatus::SLAVE_ID_MISMATCH;
        outError.message = "Slave ID mismatch (expected " + std::to_string(expectedSlaveId) + ", got " + std::to_string(buffer[0]) + ")";
        return false;
    }

    // Check for Modbus Exception (Function Code | 0x80)
    if (buffer[1] == (0x03 | 0x80)) {
        outError.status = ModbusStatus::EXCEPTION_RESPONSE;
        outError.exceptionCode = buffer[2];
        outError.message = "Modbus Exception: " + getExceptionName(buffer[2]);
        return false;
    }

    if (buffer[1] != 0x03) {
        outError.status = ModbusStatus::UNKNOWN_ERROR;
        outError.message = "Unexpected Function Code: 0x" + formatHex(&buffer[1], 1);
        return false;
    }

    uint8_t byteCount = buffer[2];
    size_t expectedTotalLen = 3 + byteCount + 2; // Slave + FC + ByteCount + Data + 2 CRC
    if (length < expectedTotalLen || byteCount != expectedCount * 2) {
        outError.status = ModbusStatus::INVALID_LENGTH;
        outError.message = "Unexpected byte count (got " + std::to_string(byteCount) + ", expected " + std::to_string(expectedCount * 2) + ")";
        return false;
    }

    for (size_t i = 0; i < expectedCount; ++i) {
        uint16_t val = ((uint16_t)buffer[3 + i * 2] << 8) | (uint16_t)buffer[3 + i * 2 + 1];
        outValues.push_back(val);
    }

    outError.status = ModbusStatus::SUCCESS;
    outError.message = "";
    return true;
}

bool ModbusRTU::parseWriteSingleRegister(
    const uint8_t* buffer, 
    size_t length, 
    uint8_t expectedSlaveId, 
    uint16_t expectedAddress, 
    uint16_t expectedValue, 
    ModbusError& outError
) {
    if (length < 8) {
        outError.status = ModbusStatus::INVALID_LENGTH;
        outError.message = "Response frame too short (" + std::to_string(length) + " bytes)";
        return false;
    }

    if (!verifyCRC(buffer, length)) {
        outError.status = ModbusStatus::CRC_ERROR;
        outError.message = "CRC-16 checksum verification failed";
        return false;
    }

    if (buffer[0] != expectedSlaveId) {
        outError.status = ModbusStatus::SLAVE_ID_MISMATCH;
        outError.message = "Slave ID mismatch";
        return false;
    }

    // Check for Exception
    if (buffer[1] == (0x06 | 0x80)) {
        outError.status = ModbusStatus::EXCEPTION_RESPONSE;
        outError.exceptionCode = buffer[2];
        outError.message = "Modbus Exception: " + getExceptionName(buffer[2]);
        return false;
    }

    if (buffer[1] != 0x06) {
        outError.status = ModbusStatus::UNKNOWN_ERROR;
        outError.message = "Unexpected Function Code";
        return false;
    }

    uint16_t respAddr = ((uint16_t)buffer[2] << 8) | buffer[3];
    uint16_t respVal  = ((uint16_t)buffer[4] << 8) | buffer[5];

    if (respAddr != expectedAddress || respVal != expectedValue) {
        outError.status = ModbusStatus::UNKNOWN_ERROR;
        outError.message = "Echoed address or value mismatch";
        return false;
    }

    outError.status = ModbusStatus::SUCCESS;
    outError.message = "";
    return true;
}

bool ModbusRTU::parseWriteMultipleRegisters(
    const uint8_t* buffer,
    size_t length,
    uint8_t expectedSlaveId,
    uint16_t expectedAddress,
    uint16_t expectedCount,
    ModbusError& outError
) {
    if (length < 8) {
        outError.status = ModbusStatus::INVALID_LENGTH;
        outError.message = "Response frame too short";
        return false;
    }

    if (!verifyCRC(buffer, length)) {
        outError.status = ModbusStatus::CRC_ERROR;
        outError.message = "CRC-16 checksum error";
        return false;
    }

    if (buffer[0] != expectedSlaveId) {
        outError.status = ModbusStatus::SLAVE_ID_MISMATCH;
        outError.message = "Slave ID mismatch";
        return false;
    }

    if (buffer[1] == (0x10 | 0x80)) {
        outError.status = ModbusStatus::EXCEPTION_RESPONSE;
        outError.exceptionCode = buffer[2];
        outError.message = "Modbus Exception: " + getExceptionName(buffer[2]);
        return false;
    }

    if (buffer[1] != 0x10) {
        outError.status = ModbusStatus::UNKNOWN_ERROR;
        outError.message = "Unexpected Function Code";
        return false;
    }

    uint16_t respAddr  = ((uint16_t)buffer[2] << 8) | buffer[3];
    uint16_t respCount = ((uint16_t)buffer[4] << 8) | buffer[5];

    if (respAddr != expectedAddress || respCount != expectedCount) {
        outError.status = ModbusStatus::UNKNOWN_ERROR;
        outError.message = "Echoed address or register count mismatch";
        return false;
    }

    outError.status = ModbusStatus::SUCCESS;
    outError.message = "";
    return true;
}

std::string ModbusRTU::formatHex(const uint8_t* data, size_t length) {
    if (!data || length == 0) return "";
    std::ostringstream oss;
    for (size_t i = 0; i < length; ++i) {
        if (i > 0) oss << " ";
        oss << std::uppercase << std::hex << std::setw(2) << std::setfill('0') << (int)data[i];
    }
    return oss.str();
}

std::string ModbusRTU::getExceptionName(uint8_t code) {
    switch (code) {
        case 0x01: return "01: Illegal Function (Unsupported command)";
        case 0x02: return "02: Illegal Data Address (Invalid register address)";
        case 0x03: return "03: Illegal Data Value (Value out of range)";
        case 0x04: return "04: Slave Device Failure (VFD execution error)";
        case 0x05: return "05: Acknowledge (Processing in background)";
        case 0x06: return "06: Slave Device Busy";
        case 0x08: return "08: Memory Parity Error";
        case 0x0A: return "0A: Gateway Path Unavailable";
        case 0x0B: return "0B: Gateway Target Device Failed to Respond";
        default:   return "Code 0x" + formatHex(&code, 1) + ": Unknown Exception";
    }
}
