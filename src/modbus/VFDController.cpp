#include "VFDController.h"
#include "GD200A_Parameters.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <algorithm>
#include <ctime>

VFDController::VFDController() {
    m_startTime = std::chrono::high_resolution_clock::now();

    // Initialize default simulation parameters from DB
    const auto& allParams = GD200AParameterDB::getAllParameters();
    for (const auto& p : allParams) {
        m_simState.simParams[p.address] = p.toRawValue(p.defaultVal);
    }
    // Set default simulation telemetry registers
    m_simState.simParams[GD200A::ADDR_CMD_CONTROL] = 0;
    m_simState.simParams[GD200A::ADDR_CMD_FREQ] = 2500; // 25.00 Hz
    m_simState.simParams[GD200A::ADDR_RUN_FREQ] = 0;
    m_simState.simParams[GD200A::ADDR_SET_FREQ] = 2500;
    m_simState.simParams[GD200A::ADDR_BUS_VOLTAGE] = 5380; // 538.0 V
    m_simState.simParams[GD200A::ADDR_OUTPUT_VOLTAGE] = 0;
    m_simState.simParams[GD200A::ADDR_OUTPUT_CURRENT] = 0;
    m_simState.simParams[GD200A::ADDR_OPERATION_SPEED] = 0;
    m_simState.simParams[GD200A::ADDR_OUTPUT_POWER] = 0;
    m_simState.simParams[GD200A::ADDR_OUTPUT_TORQUE] = 0;
    m_simState.simParams[GD200A::ADDR_FAULT_CODE_P07_27] = 0;
}

VFDController::~VFDController() {
    disconnect();
}

bool VFDController::connect(const SerialConfig& config, uint8_t slaveId) {
    disconnect();

    m_slaveId = slaveId;

    if (!m_simulationMode) {
        if (!m_serial.open(config)) {
            return false;
        }
    }

    m_running = true;
    m_workerThread = std::thread(&VFDController::workerThreadFunc, this);
    return true;
}

void VFDController::disconnect() {
    m_running = false;
    if (m_workerThread.joinable()) {
        m_workerThread.join();
    }
    if (m_serial.isOpen()) {
        m_serial.close();
    }
    cancelBatchScan();
}

bool VFDController::isConnected() const {
    if (m_simulationMode) return m_running;
    return m_running && m_serial.isOpen();
}

void VFDController::setSimulationMode(bool enable) {
    if (m_simulationMode != enable) {
        bool wasRunning = m_running;
        if (wasRunning) disconnect();
        m_simulationMode = enable;
    }
}

void VFDController::injectSimFault(uint16_t faultCode) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_simState.fault = faultCode;
    m_simState.simParams[GD200A::ADDR_FAULT_CODE_P07_27] = faultCode;
}

void VFDController::clearSimFault() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_simState.fault = 0;
    m_simState.simParams[GD200A::ADDR_FAULT_CODE_P07_27] = 0;
}

void VFDController::cmdStartForward() {
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = GD200A::CMD_FORWARD_RUN;
    cmd.name = "Start Forward (0x0001)";
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_commandQueue.push_back(cmd);
    }
}

void VFDController::cmdStartReverse() {
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = GD200A::CMD_REVERSE_RUN;
    cmd.name = "Start Reverse (0x0002)";
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_commandQueue.push_back(cmd);
    }
}

void VFDController::cmdDecelStop() {
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = GD200A::CMD_DECEL_STOP;
    cmd.name = "Decel Stop (0x0005)";
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_commandQueue.push_back(cmd);
    }
}

void VFDController::cmdCoastStop() {
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = GD200A::CMD_COAST_STOP;
    cmd.name = "Coast Stop (0x0006)";
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_commandQueue.push_back(cmd);
    }
}

void VFDController::cmdFaultReset() {
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = GD200A::CMD_FAULT_RESET;
    cmd.name = "Fault Reset (0x0007)";
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_commandQueue.push_back(cmd);
    }
}

void VFDController::cmdSetFrequencyHz(float freqHz, float maxFreq, int scalingMode, float offsetHz) {
    if (maxFreq <= 0.0f) maxFreq = 50.0f;
    float effectiveFreq = freqHz + offsetHz;
    if (effectiveFreq < 0.0f) effectiveFreq = 0.0f;
    if (effectiveFreq > maxFreq) effectiveFreq = maxFreq;

    uint16_t rawVal = 0;
    if (scalingMode == 0) {
        // Mode A: Standard GD200A Modbus formula (0-10000 = 0.00%-100.00% of P00.03)
        float ratio = effectiveFreq / maxFreq;
        rawVal = (uint16_t)(std::clamp(ratio, 0.0f, 1.0f) * 10000.0f + 0.5f);
    } else {
        // Mode B: Direct frequency resolution (1 unit = 0.01 Hz, e.g. 2500 = 25.00 Hz)
        rawVal = (uint16_t)(std::clamp(effectiveFreq, 0.0f, maxFreq) * 100.0f + 0.5f);
    }

    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_FREQ;
    cmd.value = rawVal;
    char buf[64];
    snprintf(buf, sizeof(buf), "Set Frequency %.2f Hz (Raw: %u, Mode: %d)", freqHz, rawVal, scalingMode);
    cmd.name = buf;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_commandQueue.push_back(cmd);
    }
}

void VFDController::cmdSetControlWord(uint16_t controlWord) {
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = controlWord;
    cmd.name = "Set Control Word";
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_commandQueue.push_back(cmd);
    }
}

void VFDController::readCustomRegister(uint16_t address) {
    readParameter(address);
}

void VFDController::writeCustomRegister(uint16_t address, uint16_t value, bool eepromSave) {
    writeParameter(address, value, eepromSave);
}

void VFDController::readParameter(uint16_t address) {
    PendingCommand cmd;
    cmd.type = PendingCmdType::READ_CUSTOM_REGISTER;
    cmd.address = address;
    cmd.value = 0;
    char buf[64];
    snprintf(buf, sizeof(buf), "Read Register 0x%04X (%u)", address, address);
    cmd.name = buf;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_commandQueue.push_back(cmd);
    }
}

void VFDController::writeParameter(uint16_t address, uint16_t value, bool eepromSave) {
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = eepromSave ? address : (uint16_t)(address | 0x7000);
    cmd.value = value;
    cmd.eeprom = eepromSave;
    char buf[64];
    snprintf(buf, sizeof(buf), "Write Register 0x%04X = 0x%04X (%u) [%s]", 
        address, value, value, eepromSave ? "EEPROM+RAM" : "RAM-Only");
    cmd.name = buf;
    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_commandQueue.push_back(cmd);
    }
}

bool VFDController::getCustomRegisterResult(CustomRegisterResult& outResult) {
    std::lock_guard<std::mutex> lock(m_customResultMutex);
    if (m_customResult.hasResult) {
        outResult = m_customResult;
        m_customResult.hasResult = false;
        return true;
    }
    return false;
}

// -------------------------------------------------------------
// Parameter Batch Scanner & Cache
// -------------------------------------------------------------

void VFDController::startBatchScan(const std::vector<uint16_t>& addresses) {
    std::lock_guard<std::mutex> lock(m_paramMutex);
    m_scanQueue.clear();
    for (uint16_t addr : addresses) {
        m_scanQueue.push_back(addr);
    }
    m_scanTotalCount = addresses.size();
    m_scanProcessedCount = 0;
    m_isScanning = (m_scanTotalCount > 0);
    m_scanStatusText = "Scanning initiated...";
}

void VFDController::cancelBatchScan() {
    std::lock_guard<std::mutex> lock(m_paramMutex);
    m_scanQueue.clear();
    m_isScanning = false;
    m_scanStatusText = "Scan cancelled.";
}

float VFDController::getScanProgress() const {
    if (m_scanTotalCount == 0) return 1.0f;
    return (float)m_scanProcessedCount / (float)m_scanTotalCount;
}

std::string VFDController::getScanStatusText() const {
    std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(m_paramMutex));
    return m_scanStatusText;
}

uint16_t VFDController::getCachedParamValue(uint16_t address, bool* outFound) {
    std::lock_guard<std::mutex> lock(m_paramMutex);
    auto it = m_paramCache.find(address);
    if (it != m_paramCache.end()) {
        if (outFound) *outFound = true;
        return it->second;
    }
    if (outFound) *outFound = false;
    return 0;
}

std::map<uint16_t, uint16_t> VFDController::getAllCachedParams() {
    std::lock_guard<std::mutex> lock(m_paramMutex);
    return m_paramCache;
}

void VFDController::clearParamCache() {
    std::lock_guard<std::mutex> lock(m_paramMutex);
    m_paramCache.clear();
}

// -------------------------------------------------------------
// Backup & Restore
// -------------------------------------------------------------

bool VFDController::saveBackupToFile(const std::string& filepath, std::string& errorMsg) {
    std::map<uint16_t, uint16_t> snapshot = getAllCachedParams();
    if (snapshot.empty()) {
        errorMsg = "No parameters have been scanned/read yet. Perform a scan before backing up.";
        return false;
    }

    std::ofstream ofs(filepath);
    if (!ofs.is_open()) {
        errorMsg = "Unable to open file for writing: " + filepath;
        return false;
    }

    std::time_t t = std::time(nullptr);
    struct tm tmInfo;
    localtime_s(&tmInfo, &t);
    char timeStr[64];
    std::strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", &tmInfo);

    ofs << "{\n";
    ofs << "  \"device\": \"INVT Goodrive200A (GD200A)\",\n";
    ofs << "  \"backup_timestamp\": \"" << timeStr << "\",\n";
    ofs << "  \"slave_id\": " << (int)m_slaveId << ",\n";
    ofs << "  \"parameter_count\": " << snapshot.size() << ",\n";
    ofs << "  \"parameters\": [\n";

    size_t idx = 0;
    for (const auto& kv : snapshot) {
        const ParameterDef* pDef = GD200AParameterDB::findByAddress(kv.first);
        std::string code = pDef ? pDef->code : "0x" + ModbusRTU::formatHex((const uint8_t*)&kv.first, 2);
        std::string name = pDef ? pDef->name : "Custom Holding Register";
        std::string formatted = pDef ? pDef->formatValue(kv.second) : std::to_string(kv.second);

        ofs << "    {\n";
        ofs << "      \"code\": \"" << code << "\",\n";
        ofs << "      \"address\": " << kv.first << ",\n";
        ofs << "      \"name\": \"" << name << "\",\n";
        ofs << "      \"raw_value\": " << kv.second << ",\n";
        ofs << "      \"display\": \"" << formatted << "\"\n";
        ofs << "    }" << (idx + 1 < snapshot.size() ? "," : "") << "\n";
        idx++;
    }

    ofs << "  ]\n";
    ofs << "}\n";
    ofs.close();
    return true;
}

bool VFDController::loadBackupFromFile(const std::string& filepath, std::vector<std::pair<uint16_t, uint16_t>>& outLoaded, std::string& outNotes, std::string& errorMsg) {
    outLoaded.clear();
    std::ifstream ifs(filepath);
    if (!ifs.is_open()) {
        errorMsg = "Unable to open backup file: " + filepath;
        return false;
    }

    std::string line;
    uint16_t currentAddr = 0;
    uint16_t currentVal = 0;
    bool hasAddr = false, hasVal = false;

    while (std::getline(ifs, line)) {
        size_t addrPos = line.find("\"address\":");
        if (addrPos != std::string::npos) {
            int addr = 0;
            if (sscanf_s(line.c_str() + addrPos + 10, "%d", &addr) == 1) {
                currentAddr = (uint16_t)addr;
                hasAddr = true;
            }
        }

        size_t rawPos = line.find("\"raw_value\":");
        if (rawPos != std::string::npos) {
            int val = 0;
            if (sscanf_s(line.c_str() + rawPos + 12, "%d", &val) == 1) {
                currentVal = (uint16_t)val;
                hasVal = true;
            }
        }

        if (hasAddr && hasVal) {
            outLoaded.push_back({ currentAddr, currentVal });
            hasAddr = false;
            hasVal = false;
        }
    }

    ifs.close();

    if (outLoaded.empty()) {
        errorMsg = "No valid parameter records found in JSON backup file.";
        return false;
    }

    outNotes = "Loaded " + std::to_string(outLoaded.size()) + " parameters from profile.";
    return true;
}

void VFDController::applyBatchRestore(const std::vector<std::pair<uint16_t, uint16_t>>& paramsToRestore, bool eepromSave) {
    for (const auto& item : paramsToRestore) {
        if (item.first >= 0x071B && item.first <= 0x0720) continue;
        writeParameter(item.first, item.second, eepromSave);
    }
}

// -------------------------------------------------------------
// Data Accessors
// -------------------------------------------------------------

VFDTelemetry VFDController::getTelemetry() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_telemetry;
}

CommStats VFDController::getCommStats() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    return m_stats;
}

void VFDController::getHistory(RollingHistory& outHistory) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    outHistory = m_history;
}

std::vector<PacketLogEntry> VFDController::getPacketLogs(size_t maxEntries) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    std::vector<PacketLogEntry> result;
    size_t count = (std::min)(maxEntries, m_packetLogs.size());
    result.insert(result.end(), m_packetLogs.end() - count, m_packetLogs.end());
    return result;
}

void VFDController::clearPacketLogs() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_packetLogs.clear();
}

void VFDController::logPacket(bool isTx, const uint8_t* data, size_t length, const std::string& desc, bool isError) {
    auto now = std::chrono::high_resolution_clock::now();
    double t = std::chrono::duration<double>(now - m_startTime).count();

    PacketLogEntry entry;
    entry.timestamp = t;
    entry.isTx = isTx;
    entry.hexData = ModbusRTU::formatHex(data, length);
    entry.description = desc;
    entry.isError = isError;

    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_packetLogs.push_back(entry);
    if (m_packetLogs.size() > 500) {
        m_packetLogs.pop_front();
    }
}

// -------------------------------------------------------------
// Simulation Engine
// -------------------------------------------------------------

void VFDController::updateSimulation(float dtSeconds) {
    if (!m_simState.running) {
        m_simState.targetFreq = 0.0f;
    }

    if (m_simState.actualFreq < m_simState.targetFreq) {
        m_simState.actualFreq += m_simState.accelRate * dtSeconds;
        if (m_simState.actualFreq > m_simState.targetFreq) m_simState.actualFreq = m_simState.targetFreq;
    } else if (m_simState.actualFreq > m_simState.targetFreq) {
        m_simState.actualFreq -= m_simState.decelRate * dtSeconds;
        if (m_simState.actualFreq < m_simState.targetFreq) m_simState.actualFreq = m_simState.targetFreq;
    }

    float freqRatio = m_simState.actualFreq / 50.0f;
    float outVolts = freqRatio * 380.0f;
    float outCurr = (m_simState.actualFreq > 0.1f) ? (3.5f + freqRatio * 11.2f) : 0.0f;
    int motorRPM = (int)(m_simState.actualFreq * 30.0f * 0.96f); // 4-pole motor
    float outPowerPercent = freqRatio * 75.0f;
    int16_t simPowerRaw = (int16_t)(outPowerPercent * 10.0f);
    float outTorquePercent = freqRatio * 65.0f;
    int16_t simTorqueRaw = (int16_t)(outTorquePercent * 10.0f);

    m_simState.simParams[GD200A::ADDR_RUN_FREQ] = (uint16_t)(m_simState.actualFreq * 100.0f);
    m_simState.simParams[GD200A::ADDR_OUTPUT_VOLTAGE] = (uint16_t)outVolts;
    m_simState.simParams[GD200A::ADDR_OUTPUT_CURRENT] = (uint16_t)(outCurr * 10.0f);
    m_simState.simParams[GD200A::ADDR_OPERATION_SPEED] = (uint16_t)motorRPM;
    m_simState.simParams[GD200A::ADDR_OUTPUT_POWER] = (uint16_t)simPowerRaw;
    m_simState.simParams[GD200A::ADDR_OUTPUT_TORQUE] = (uint16_t)simTorqueRaw;
}

// -------------------------------------------------------------
// Background Worker Polling Loop
// -------------------------------------------------------------

void VFDController::workerThreadFunc() {
    auto lastLoopTime = std::chrono::high_resolution_clock::now();

    while (m_running) {
        auto loopStart = std::chrono::high_resolution_clock::now();
        float dt = std::chrono::duration<float>(loopStart - lastLoopTime).count();
        lastLoopTime = loopStart;

        // 1. Process Priority Command Queue (Writes or Single Custom Reads)
        PendingCommand cmd;
        bool hasCmd = false;
        {
            std::lock_guard<std::mutex> lock(m_stateMutex);
            if (!m_commandQueue.empty()) {
                cmd = m_commandQueue.front();
                m_commandQueue.pop_front();
                hasCmd = true;
            }
        }

        if (hasCmd) {
            if (m_simulationMode) {
                if (cmd.type == PendingCmdType::WRITE_REGISTER) {
                    uint16_t baseAddr = cmd.address & 0x0FFF;
                    m_simState.simParams[baseAddr] = cmd.value;

                    if (baseAddr == GD200A::ADDR_CMD_CONTROL) {
                        if (cmd.value == GD200A::CMD_FORWARD_RUN) {
                            m_simState.running = true;
                            m_simState.reverse = false;
                            m_simState.targetFreq = (float)m_simState.simParams[GD200A::ADDR_CMD_FREQ] / 10000.0f * 50.0f;
                        } else if (cmd.value == GD200A::CMD_REVERSE_RUN) {
                            m_simState.running = true;
                            m_simState.reverse = true;
                            m_simState.targetFreq = (float)m_simState.simParams[GD200A::ADDR_CMD_FREQ] / 10000.0f * 50.0f;
                        } else if (cmd.value == GD200A::CMD_DECEL_STOP || cmd.value == GD200A::CMD_COAST_STOP) {
                            m_simState.running = false;
                            m_simState.targetFreq = 0.0f;
                        } else if (cmd.value == GD200A::CMD_FAULT_RESET) {
                            m_simState.fault = 0;
                            m_simState.simParams[GD200A::ADDR_FAULT_CODE_P07_27] = 0;
                        }
                    } else if (baseAddr == GD200A::ADDR_CMD_FREQ) {
                        if (m_simState.running) {
                            m_simState.targetFreq = (float)cmd.value / 10000.0f * 50.0f;
                        }
                    }

                    // Update cache
                    {
                        std::lock_guard<std::mutex> pLock(m_paramMutex);
                        m_paramCache[baseAddr] = cmd.value;
                    }

                    CustomRegisterResult res;
                    res.hasResult = true;
                    res.isWrite = true;
                    res.success = true;
                    res.address = baseAddr;
                    res.value = cmd.value;
                    res.message = "Simulation write successful: " + cmd.name;
                    {
                        std::lock_guard<std::mutex> rLock(m_customResultMutex);
                        m_customResult = res;
                    }
                } else if (cmd.type == PendingCmdType::READ_CUSTOM_REGISTER) {
                    uint16_t val = m_simState.simParams[cmd.address];
                    {
                        std::lock_guard<std::mutex> pLock(m_paramMutex);
                        m_paramCache[cmd.address] = val;
                    }
                    CustomRegisterResult res;
                    res.hasResult = true;
                    res.isWrite = false;
                    res.success = true;
                    res.address = cmd.address;
                    res.value = val;
                    res.message = "Simulation read successful: 0x" + ModbusRTU::formatHex((const uint8_t*)&cmd.address, 2) + " = " + std::to_string(val);
                    {
                        std::lock_guard<std::mutex> rLock(m_customResultMutex);
                        m_customResult = res;
                    }
                }
            } else {
                // Real Hardware Modbus Execution
                if (cmd.type == PendingCmdType::WRITE_REGISTER) {
                    auto frame = ModbusRTU::buildWriteSingleRegister(m_slaveId, cmd.address, cmd.value);
                    logPacket(true, frame.data(), frame.size(), "TX: " + cmd.name);
                    m_serial.write(frame.data(), frame.size());

                    uint8_t rxBuf[256];
                    size_t rxLen = 0;
                    if (m_serial.read(rxBuf, sizeof(rxBuf), rxLen, 250) && rxLen > 0) {
                        logPacket(false, rxBuf, rxLen, "RX: Response for " + cmd.name);
                        ModbusError mbErr;
                        bool ok = ModbusRTU::parseWriteSingleRegister(rxBuf, rxLen, m_slaveId, cmd.address, cmd.value, mbErr);
                        
                        uint16_t baseAddr = cmd.address & 0x0FFF;
                        {
                            std::lock_guard<std::mutex> pLock(m_paramMutex);
                            if (ok) m_paramCache[baseAddr] = cmd.value;
                        }

                        CustomRegisterResult res;
                        res.hasResult = true;
                        res.isWrite = true;
                        res.success = ok;
                        res.address = baseAddr;
                        res.value = cmd.value;
                        res.message = ok ? ("Write SUCCESS: " + cmd.name) : ("Error: " + mbErr.message);
                        {
                            std::lock_guard<std::mutex> rLock(m_customResultMutex);
                            m_customResult = res;
                        }
                    } else {
                        logPacket(false, nullptr, 0, "ERR: Timeout waiting for write response (" + cmd.name + ")", true);
                    }
                } else if (cmd.type == PendingCmdType::READ_CUSTOM_REGISTER) {
                    auto frame = ModbusRTU::buildReadHoldingRegisters(m_slaveId, cmd.address, 1);
                    logPacket(true, frame.data(), frame.size(), "TX: " + cmd.name);
                    m_serial.write(frame.data(), frame.size());

                    uint8_t rxBuf[256];
                    size_t rxLen = 0;
                    if (m_serial.read(rxBuf, sizeof(rxBuf), rxLen, 250) && rxLen > 0) {
                        logPacket(false, rxBuf, rxLen, "RX: Response for " + cmd.name);
                        std::vector<uint16_t> registers;
                        ModbusError mbErr;
                        if (ModbusRTU::parseReadHoldingRegisters(rxBuf, rxLen, m_slaveId, 1, registers, mbErr) && !registers.empty()) {
                            uint16_t val = registers[0];
                            {
                                std::lock_guard<std::mutex> pLock(m_paramMutex);
                                m_paramCache[cmd.address] = val;
                            }
                            CustomRegisterResult res;
                            res.hasResult = true;
                            res.isWrite = false;
                            res.success = true;
                            res.address = cmd.address;
                            res.value = val;
                            res.message = "Read SUCCESS: 0x" + ModbusRTU::formatHex((const uint8_t*)&cmd.address, 2) + " = " + std::to_string(val);
                            {
                                std::lock_guard<std::mutex> rLock(m_customResultMutex);
                                m_customResult = res;
                            }
                        }
                    } else {
                        logPacket(false, nullptr, 0, "ERR: Timeout waiting for read response (" + cmd.name + ")", true);
                    }
                }
            }
        }

        // 2. Process Batch Parameter Scanner Queue if active
        uint16_t scanAddr = 0;
        bool hasScan = false;
        {
            std::lock_guard<std::mutex> lock(m_paramMutex);
            if (!m_scanQueue.empty()) {
                scanAddr = m_scanQueue.front();
                m_scanQueue.pop_front();
                hasScan = true;
            }
        }

        if (hasScan) {
            const ParameterDef* pDef = GD200AParameterDB::findByAddress(scanAddr);
            std::string codeStr = pDef ? pDef->code : "0x" + ModbusRTU::formatHex((const uint8_t*)&scanAddr, 2);

            if (m_simulationMode) {
                uint16_t val = m_simState.simParams[scanAddr];
                {
                    std::lock_guard<std::mutex> pLock(m_paramMutex);
                    m_paramCache[scanAddr] = val;
                    m_scanProcessedCount++;
                    m_scanStatusText = "Scanned " + codeStr + " [" + std::to_string(m_scanProcessedCount) + "/" + std::to_string(m_scanTotalCount) + "]";
                    if (m_scanQueue.empty()) {
                        m_isScanning = false;
                        m_scanStatusText = "Batch scan completed successfully (" + std::to_string(m_scanTotalCount) + " parameters).";
                    }
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(15));
            } else {
                auto frame = ModbusRTU::buildReadHoldingRegisters(m_slaveId, scanAddr, 1);
                m_serial.write(frame.data(), frame.size());

                uint8_t rxBuf[128];
                size_t rxLen = 0;
                if (m_serial.read(rxBuf, sizeof(rxBuf), rxLen, 200) && rxLen > 0) {
                    std::vector<uint16_t> registers;
                    ModbusError mbErr;
                    if (ModbusRTU::parseReadHoldingRegisters(rxBuf, rxLen, m_slaveId, 1, registers, mbErr) && !registers.empty()) {
                        std::lock_guard<std::mutex> pLock(m_paramMutex);
                        m_paramCache[scanAddr] = registers[0];
                    }
                }

                {
                    std::lock_guard<std::mutex> pLock(m_paramMutex);
                    m_scanProcessedCount++;
                    m_scanStatusText = "Scanned " + codeStr + " [" + std::to_string(m_scanProcessedCount) + "/" + std::to_string(m_scanTotalCount) + "]";
                    if (m_scanQueue.empty()) {
                        m_isScanning = false;
                        m_scanStatusText = "Batch scan completed successfully (" + std::to_string(m_scanTotalCount) + " parameters).";
                    }
                }
            }
        }

        // 3. Regular Telemetry Polling (0x3000 8 Registers + 0x071B Fault)
        if (m_simulationMode) {
            updateSimulation(dt);

            VFDTelemetry t;
            t.runFreq = (float)m_simState.simParams[GD200A::ADDR_RUN_FREQ] / 100.0f;
            t.setFreq = (float)m_simState.simParams[GD200A::ADDR_CMD_FREQ] / 10000.0f * 50.0f;
            t.busVoltage = (float)m_simState.simParams[GD200A::ADDR_BUS_VOLTAGE] / 10.0f;
            t.outputVoltage = (float)m_simState.simParams[GD200A::ADDR_OUTPUT_VOLTAGE];
            t.outputCurrent = (float)m_simState.simParams[GD200A::ADDR_OUTPUT_CURRENT] / 10.0f;
            t.motorRPM = m_simState.simParams[GD200A::ADDR_OPERATION_SPEED];
            int16_t simPowerSigned = static_cast<int16_t>(m_simState.simParams[GD200A::ADDR_OUTPUT_POWER]);
            t.outputPower = (float)simPowerSigned * 0.1f;
            int16_t simTorqueSigned = static_cast<int16_t>(m_simState.simParams[GD200A::ADDR_OUTPUT_TORQUE]);
            t.outputTorque = (float)simTorqueSigned * 0.1f;

            t.faultCode = m_simState.fault;
            t.isFaulted = (t.faultCode > 0);
            t.isRunning = m_simState.running && (t.runFreq > 0.05f);
            t.isReverse = m_simState.reverse;

            auto faultDef = GD200A::lookupFault(t.faultCode);
            t.faultMnemonic = faultDef.mnemonic;
            t.faultTitle = faultDef.title;
            t.faultCauses = faultDef.causes;
            t.faultRemedies = faultDef.remedies;

            auto now = std::chrono::high_resolution_clock::now();
            double curSec = std::chrono::duration<double>(now - m_startTime).count();

            {
                std::lock_guard<std::mutex> lock(m_stateMutex);
                m_telemetry = t;
                m_stats.txCount++;
                m_stats.rxCount++;
                m_stats.lastResponseTimeMs = 5.0f;
                m_history.addPoint((float)curSec, t.runFreq, t.setFreq, t.outputCurrent, t.busVoltage, t.outputVoltage);
            }
        } else {
            // Real Hardware: Read 0x3000 (8 registers)
            auto req = ModbusRTU::buildReadHoldingRegisters(m_slaveId, GD200A::ADDR_RUN_FREQ, 8);
            logPacket(true, req.data(), req.size(), "TX: Poll Telemetry (0x3000..0x3007)");
            m_serial.write(req.data(), req.size());

            uint8_t rxBuf[256];
            size_t rxLen = 0;
            if (m_serial.read(rxBuf, sizeof(rxBuf), rxLen, 200) && rxLen > 0) {
                logPacket(false, rxBuf, rxLen, "RX: Telemetry Response");
                std::vector<uint16_t> registers;
                ModbusError mbErr;
                if (ModbusRTU::parseReadHoldingRegisters(rxBuf, rxLen, m_slaveId, 8, registers, mbErr) && registers.size() >= 8) {
                    VFDTelemetry t;
                    t.runFreq = (float)registers[0] / 100.0f;
                    t.setFreq = (float)registers[1] / 100.0f;
                    t.busVoltage = (float)registers[2] / 10.0f;
                    t.outputVoltage = (float)registers[3];
                    t.outputCurrent = (float)registers[4] / 10.0f;
                    t.motorRPM = registers[5];

                    // Signed 16-bit integers for Power and Torque (-300.0% to +300.0%)
                    int16_t rawPowerSigned = static_cast<int16_t>(registers[6]);
                    t.outputPower = (float)rawPowerSigned * 0.1f;

                    int16_t rawTorqueSigned = static_cast<int16_t>(registers[7]);
                    t.outputTorque = (float)rawTorqueSigned * 0.1f;

                    t.isRunning = (t.runFreq > 0.05f);

                    auto now = std::chrono::high_resolution_clock::now();
                    double curSec = std::chrono::duration<double>(now - m_startTime).count();

                    {
                        std::lock_guard<std::mutex> lock(m_stateMutex);
                        m_telemetry = t;
                        m_stats.txCount++;
                        m_stats.rxCount++;
                        m_history.addPoint((float)curSec, t.runFreq, t.setFreq, t.outputCurrent, t.busVoltage, t.outputVoltage);
                    }
                }
            } else {
                logPacket(false, nullptr, 0, "ERR: Telemetry Poll Timeout", true);
                std::lock_guard<std::mutex> lock(m_stateMutex);
                m_stats.timeoutCount++;
            }
        }

        // Sleep to maintain target polling interval
        int sleepMs = m_pollIntervalMs.load();
        if (sleepMs < 10) sleepMs = 10;
        std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
    }
}
