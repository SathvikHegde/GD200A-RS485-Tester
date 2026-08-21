#include "VFDController.h"
#include <iostream>
#include <cmath>
#include <algorithm>

VFDController::VFDController() {
    m_startTime = std::chrono::high_resolution_clock::now();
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
    m_serial.close();
}

bool VFDController::isConnected() const {
    if (m_simulationMode) return m_running;
    return m_serial.isOpen();
}

void VFDController::setSimulationMode(bool enable) {
    if (m_simulationMode != enable) {
        bool wasRunning = isConnected();
        if (wasRunning) {
            disconnect();
        }
        m_simulationMode = enable;
        if (wasRunning) {
            SerialConfig dummy;
            connect(dummy, m_slaveId);
        }
    }
}

void VFDController::injectSimFault(uint16_t faultCode) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_simState.fault = faultCode;
    m_simState.running = false;
    m_simState.actualFreq = 0.0f;
}

void VFDController::clearSimFault() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_simState.fault = 0;
}

void VFDController::cmdStartForward() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = GD200A::CMD_FORWARD_RUN;
    cmd.name = "Start Forward (0x0001)";
    m_commandQueue.push_back(cmd);

    if (m_simulationMode && m_simState.fault == 0) {
        m_simState.running = true;
        m_simState.reverse = false;
    }
}

void VFDController::cmdStartReverse() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = GD200A::CMD_REVERSE_RUN;
    cmd.name = "Start Reverse (0x0002)";
    m_commandQueue.push_back(cmd);

    if (m_simulationMode && m_simState.fault == 0) {
        m_simState.running = true;
        m_simState.reverse = true;
    }
}

void VFDController::cmdDecelStop() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = GD200A::CMD_DECEL_STOP;
    cmd.name = "Decelerate Stop (0x0005)";
    m_commandQueue.push_back(cmd);

    if (m_simulationMode) {
        m_simState.running = false;
    }
}

void VFDController::cmdCoastStop() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = GD200A::CMD_COAST_STOP;
    cmd.name = "Coast Stop (E-Stop 0x0006)";
    m_commandQueue.push_back(cmd);

    if (m_simulationMode) {
        m_simState.running = false;
        m_simState.actualFreq = 0.0f;
    }
}

void VFDController::cmdFaultReset() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = GD200A::CMD_FAULT_RESET;
    cmd.name = "Fault Reset (0x0007)";
    m_commandQueue.push_back(cmd);

    if (m_simulationMode) {
        m_simState.fault = 0;
    }
}

void VFDController::cmdSetFrequencyHz(float freqHz, float maxFreq) {
    if (freqHz < 0.0f) freqHz = 0.0f;
    if (freqHz > maxFreq) freqHz = maxFreq;

    // INVT GD200A: 0-10000 corresponds to 0.00% - 100.00% of Max Frequency (P00.03)
    // For 50.00 Hz base: (freqHz / 50.00) * 10000
    uint16_t regValue = (uint16_t)std::round((freqHz / maxFreq) * 10000.0f);
    if (regValue > 10000) regValue = 10000;

    std::lock_guard<std::mutex> lock(m_stateMutex);
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_FREQ;
    cmd.value = regValue;
    cmd.name = "Set Freq " + std::to_string(freqHz).substr(0, 5) + " Hz (val=" + std::to_string(regValue) + ")";
    m_commandQueue.push_back(cmd);

    if (m_simulationMode) {
        m_simState.targetFreq = freqHz;
    }
}

void VFDController::cmdSetControlWord(uint16_t controlWord) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = GD200A::ADDR_CMD_CONTROL;
    cmd.value = controlWord;
    cmd.name = "Write Control Word (0x" + ModbusRTU::formatHex((uint8_t*)&controlWord, 2) + ")";
    m_commandQueue.push_back(cmd);
}

void VFDController::readCustomRegister(uint16_t address) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    PendingCommand cmd;
    cmd.type = PendingCmdType::READ_CUSTOM_REGISTER;
    cmd.address = address;
    cmd.name = "Read Custom Reg 0x" + ModbusRTU::formatHex((uint8_t*)&address, 2);
    m_commandQueue.push_back(cmd);
}

void VFDController::writeCustomRegister(uint16_t address, uint16_t value) {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    PendingCommand cmd;
    cmd.type = PendingCmdType::WRITE_REGISTER;
    cmd.address = address;
    cmd.value = value;
    cmd.name = "Write Custom Reg 0x" + ModbusRTU::formatHex((uint8_t*)&address, 2) + " = 0x" + ModbusRTU::formatHex((uint8_t*)&value, 2);
    m_commandQueue.push_back(cmd);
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
    result.assign(m_packetLogs.end() - count, m_packetLogs.end());
    return result;
}

void VFDController::clearPacketLogs() {
    std::lock_guard<std::mutex> lock(m_stateMutex);
    m_packetLogs.clear();
}

void VFDController::logPacket(bool isTx, const uint8_t* data, size_t length, const std::string& desc, bool isError) {
    auto now = std::chrono::high_resolution_clock::now();
    double secs = std::chrono::duration<double>(now - m_startTime).count();

    PacketLogEntry entry;
    entry.timestamp = secs;
    entry.isTx = isTx;
    entry.hexData = ModbusRTU::formatHex(data, length);
    entry.description = desc;
    entry.isError = isError;

    if (m_packetLogs.size() > 500) {
        m_packetLogs.pop_front();
    }
    m_packetLogs.push_back(entry);
}

void VFDController::updateSimulation(float dtSeconds) {
    // Ramp actual frequency towards target frequency
    if (m_simState.running && m_simState.fault == 0) {
        if (m_simState.actualFreq < m_simState.targetFreq) {
            m_simState.actualFreq += m_simState.accelRate * dtSeconds;
            if (m_simState.actualFreq > m_simState.targetFreq) {
                m_simState.actualFreq = m_simState.targetFreq;
            }
        } else if (m_simState.actualFreq > m_simState.targetFreq) {
            m_simState.actualFreq -= m_simState.decelRate * dtSeconds;
            if (m_simState.actualFreq < m_simState.targetFreq) {
                m_simState.actualFreq = m_simState.targetFreq;
            }
        }
    } else {
        // Decelerating to stop
        if (m_simState.actualFreq > 0.0f) {
            m_simState.actualFreq -= m_simState.decelRate * dtSeconds;
            if (m_simState.actualFreq < 0.0f) m_simState.actualFreq = 0.0f;
        }
    }

    float freqRatio = (m_simState.actualFreq / 50.0f);
    if (freqRatio > 1.0f) freqRatio = 1.0f;

    // Simulated DC bus voltage: ~540V DC nominal with minor fluctuations
    float busVolt = 538.0f + 4.0f * std::sin(freqRatio * 6.28f);

    // Simulated Output Voltage (V/f curve up to 380V RMS)
    float outVolt = freqRatio * 380.0f;

    // Simulated Current (magnetizing + load current)
    float outCurr = 0.0f;
    if (m_simState.actualFreq > 0.1f) {
        outCurr = 1.2f + 3.8f * freqRatio;
    }

    // Simulated RPM: 1500 synchronous RPM @ 50Hz (2 pole pair) - 3% slip
    int rpm = (int)(m_simState.actualFreq * 30.0f * (1.0f - 0.03f * freqRatio));

    // Simulated Power
    float outPower = (outVolt * outCurr * 1.732f * 0.85f) / 1000.0f; // kW
    float outTorque = (m_simState.actualFreq > 0.1f) ? (35.0f + 25.0f * freqRatio) : 0.0f;

    {
        std::lock_guard<std::mutex> lock(m_stateMutex);
        m_telemetry.runFreq = m_simState.actualFreq;
        m_telemetry.setFreq = m_simState.targetFreq;
        m_telemetry.busVoltage = busVolt;
        m_telemetry.outputVoltage = outVolt;
        m_telemetry.outputCurrent = outCurr;
        m_telemetry.motorRPM = rpm;
        m_telemetry.outputPower = outPower;
        m_telemetry.outputTorque = outTorque;

        m_telemetry.isRunning = (m_simState.actualFreq > 0.01f || m_simState.running);
        m_telemetry.isReverse = m_simState.reverse;
        m_telemetry.isFaulted = (m_simState.fault != 0);

        m_telemetry.faultCode = m_simState.fault;
        auto faultInfo = GD200A::lookupFault(m_simState.fault);
        m_telemetry.faultMnemonic = faultInfo.mnemonic;
        m_telemetry.faultTitle = faultInfo.title;
        m_telemetry.faultCauses = faultInfo.causes;
        m_telemetry.faultRemedies = faultInfo.remedies;

        auto now = std::chrono::high_resolution_clock::now();
        double secs = std::chrono::duration<double>(now - m_startTime).count();
        m_history.addPoint((float)secs, m_telemetry.runFreq, m_telemetry.setFreq, m_telemetry.outputCurrent, m_telemetry.busVoltage, m_telemetry.outputVoltage);

        m_stats.txCount++;
        m_stats.rxCount++;
        m_stats.lastResponseTimeMs = 5.0f;
    }
}

void VFDController::workerThreadFunc() {
    uint8_t rxBuffer[512];
    int faultCheckCounter = 0;

    auto lastTime = std::chrono::high_resolution_clock::now();

    while (m_running) {
        auto currentTime = std::chrono::high_resolution_clock::now();
        float dt = std::chrono::duration<float>(currentTime - lastTime).count();
        lastTime = currentTime;

        // 1. Process pending write commands first
        std::vector<PendingCommand> commandsToRun;
        {
            std::lock_guard<std::mutex> lock(m_stateMutex);
            while (!m_commandQueue.empty()) {
                commandsToRun.push_back(m_commandQueue.front());
                m_commandQueue.pop_front();
            }
        }

        for (const auto& cmd : commandsToRun) {
            if (m_simulationMode) {
                if (cmd.type == PendingCmdType::READ_CUSTOM_REGISTER) {
                    CustomRegisterResult res;
                    res.hasResult = true;
                    res.isWrite = false;
                    res.success = true;
                    res.address = cmd.address;
                    res.value = 0x1234;
                    res.message = "Simulation: Read 0x" + ModbusRTU::formatHex((uint8_t*)&cmd.address, 2) + " = 0x1234";
                    
                    std::lock_guard<std::mutex> lock(m_customResultMutex);
                    m_customResult = res;
                } else if (cmd.type == PendingCmdType::WRITE_REGISTER) {
                    CustomRegisterResult res;
                    res.hasResult = true;
                    res.isWrite = true;
                    res.success = true;
                    res.address = cmd.address;
                    res.value = cmd.value;
                    res.message = "Simulation: Written OK";

                    std::lock_guard<std::mutex> lock(m_customResultMutex);
                    m_customResult = res;
                }
                continue;
            }

            // Hardware execution for command
            if (cmd.type == PendingCmdType::WRITE_REGISTER) {
                auto txFrame = ModbusRTU::buildWriteSingleRegister(m_slaveId, cmd.address, cmd.value);
                logPacket(true, txFrame.data(), txFrame.size(), "TX: " + cmd.name);

                m_serial.flush();
                if (m_adapterMode == AdapterMode::CD4069_AUTO_TTL && m_preTxDelayMs > 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(m_preTxDelayMs.load()));
                }

                m_serial.write(txFrame.data(), txFrame.size());
                {
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_stats.txCount++;
                }

                if (m_adapterMode == AdapterMode::CD4069_AUTO_TTL && m_postTxDelayMs > 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(m_postTxDelayMs.load()));
                }

                size_t bytesRead = 0;
                bool readOk = m_serial.read(rxBuffer, sizeof(rxBuffer), bytesRead, 300);
                if (readOk && bytesRead > 0) {
                    ModbusError err;
                    bool parsed = false;

                    // Sliding search for valid echo frame (in case of CD4069 leading noise byte)
                    for (size_t offset = 0; offset + 8 <= bytesRead; ++offset) {
                        if (rxBuffer[offset] == m_slaveId && (rxBuffer[offset+1] == 0x06 || (rxBuffer[offset+1] & 0x80))) {
                            if (ModbusRTU::parseWriteSingleRegister(rxBuffer + offset, bytesRead - offset, m_slaveId, cmd.address, cmd.value, err)) {
                                parsed = true;
                                break;
                            }
                        }
                    }

                    logPacket(false, rxBuffer, bytesRead, parsed ? "RX: Write ACK (" + cmd.name + ")" : "RX ERROR: " + err.message, !parsed);

                    CustomRegisterResult res;
                    res.hasResult = true;
                    res.isWrite = true;
                    res.success = parsed;
                    res.address = cmd.address;
                    res.value = cmd.value;
                    res.message = parsed ? "Write Verified OK" : err.message;
                    {
                        std::lock_guard<std::mutex> lock(m_customResultMutex);
                        m_customResult = res;
                    }
                } else {
                    logPacket(false, nullptr, 0, "RX TIMEOUT: Write Single Register", true);
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_stats.timeoutCount++;
                }
            } else if (cmd.type == PendingCmdType::READ_CUSTOM_REGISTER) {
                auto txFrame = ModbusRTU::buildReadHoldingRegisters(m_slaveId, cmd.address, 1);
                logPacket(true, txFrame.data(), txFrame.size(), "TX: Read Reg 0x" + ModbusRTU::formatHex((uint8_t*)&cmd.address, 2));

                m_serial.flush();
                if (m_adapterMode == AdapterMode::CD4069_AUTO_TTL && m_preTxDelayMs > 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(m_preTxDelayMs.load()));
                }

                m_serial.write(txFrame.data(), txFrame.size());
                {
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_stats.txCount++;
                }

                if (m_adapterMode == AdapterMode::CD4069_AUTO_TTL && m_postTxDelayMs > 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(m_postTxDelayMs.load()));
                }

                size_t bytesRead = 0;
                bool readOk = m_serial.read(rxBuffer, sizeof(rxBuffer), bytesRead, 300);
                if (readOk && bytesRead > 0) {
                    std::vector<uint16_t> vals;
                    ModbusError err;
                    bool parsed = false;

                    // Sliding search for valid frame
                    for (size_t offset = 0; offset + 5 <= bytesRead; ++offset) {
                        if (rxBuffer[offset] == m_slaveId && (rxBuffer[offset+1] == 0x03 || (rxBuffer[offset+1] & 0x80))) {
                            if (ModbusRTU::parseReadHoldingRegisters(rxBuffer + offset, bytesRead - offset, m_slaveId, 1, vals, err)) {
                                parsed = true;
                                break;
                            }
                        }
                    }

                    logPacket(false, rxBuffer, bytesRead, parsed ? "RX: Custom Reg OK" : "RX ERROR: " + err.message, !parsed);

                    CustomRegisterResult res;
                    res.hasResult = true;
                    res.isWrite = false;
                    res.success = parsed && !vals.empty();
                    res.address = cmd.address;
                    res.value = (!vals.empty()) ? vals[0] : 0;
                    res.message = parsed ? ("Value: " + std::to_string(res.value) + " (0x" + ModbusRTU::formatHex((uint8_t*)&res.value, 2) + ")") : err.message;
                    {
                        std::lock_guard<std::mutex> lock(m_customResultMutex);
                        m_customResult = res;
                    }
                } else {
                    logPacket(false, nullptr, 0, "RX TIMEOUT: Read Custom Register", true);
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_stats.timeoutCount++;
                }
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }

        // 2. Telemetry Polling Loop
        if (m_simulationMode) {
            updateSimulation(dt);
            std::this_thread::sleep_for(std::chrono::milliseconds(m_pollIntervalMs.load()));
            continue;
        }

        if (!m_serial.isOpen()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            continue;
        }

        // Read 10 monitoring registers (0x3000 to 0x3009)
        auto pollTx = ModbusRTU::buildReadHoldingRegisters(m_slaveId, GD200A::ADDR_MONITOR_BASE, GD200A::MONITOR_REG_COUNT);
        
        auto sendTime = std::chrono::high_resolution_clock::now();
        m_serial.flush();
        if (m_adapterMode == AdapterMode::CD4069_AUTO_TTL && m_preTxDelayMs > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(m_preTxDelayMs.load()));
        }

        bool sendOk = m_serial.write(pollTx.data(), pollTx.size());

        if (sendOk) {
            {
                std::lock_guard<std::mutex> lock(m_stateMutex);
                m_stats.txCount++;
            }
            logPacket(true, pollTx.data(), pollTx.size(), "TX: Poll Telemetry (0x3000..0x3009)");

            if (m_adapterMode == AdapterMode::CD4069_AUTO_TTL && m_postTxDelayMs > 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(m_postTxDelayMs.load()));
            }

            size_t bytesRead = 0;
            bool readOk = m_serial.read(rxBuffer, sizeof(rxBuffer), bytesRead, 300);
            auto recvTime = std::chrono::high_resolution_clock::now();
            float rtt = std::chrono::duration<float, std::milli>(recvTime - sendTime).count();

            if (readOk && bytesRead > 0) {
                std::vector<uint16_t> vals;
                ModbusError err;
                bool parsed = false;

                // Sliding search for valid response in case of line transition noise
                for (size_t offset = 0; offset + 5 <= bytesRead; ++offset) {
                    if (rxBuffer[offset] == m_slaveId && (rxBuffer[offset+1] == 0x03 || (rxBuffer[offset+1] & 0x80))) {
                        if (ModbusRTU::parseReadHoldingRegisters(rxBuffer + offset, bytesRead - offset, m_slaveId, GD200A::MONITOR_REG_COUNT, vals, err)) {
                            parsed = true;
                            break;
                        }
                    }
                }

                if (parsed && vals.size() >= 8) {
                    logPacket(false, rxBuffer, bytesRead, "RX: Telemetry Data (10 regs)");
                    
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    m_stats.rxCount++;
                    m_stats.lastResponseTimeMs = rtt;

                    // Telemetry parsing
                    // 0x3000: Run Freq (0.01 Hz)
                    m_telemetry.runFreq = (float)vals[0] / 100.0f;
                    // 0x3001: Set Freq (0.01 Hz)
                    m_telemetry.setFreq = (float)vals[1] / 100.0f;
                    // 0x3002: DC Bus Voltage (0.1 V or 1 V depending on firmware)
                    m_telemetry.busVoltage = (vals[2] > 1500) ? ((float)vals[2] / 10.0f) : (float)vals[2];
                    // 0x3003: Output Voltage (1 V)
                    m_telemetry.outputVoltage = (float)vals[3];
                    // 0x3004: Output Current (0.1 A or 0.01 A)
                    m_telemetry.outputCurrent = (float)vals[4] / 10.0f;
                    // 0x3005: Motor Speed (RPM)
                    m_telemetry.motorRPM = (int)vals[5];
                    // 0x3006: Output Power (0.1%)
                    m_telemetry.outputPower = (float)vals[6] / 10.0f;
                    // 0x3007: Output Torque (0.1%)
                    m_telemetry.outputTorque = (float)vals[7] / 10.0f;

                    m_telemetry.isRunning = (m_telemetry.runFreq > 0.05f);

                    double secs = std::chrono::duration<double>(recvTime - m_startTime).count();
                    m_history.addPoint((float)secs, m_telemetry.runFreq, m_telemetry.setFreq, m_telemetry.outputCurrent, m_telemetry.busVoltage, m_telemetry.outputVoltage);
                } else {
                    logPacket(false, rxBuffer, bytesRead, "RX Parse Error: " + err.message, true);
                    std::lock_guard<std::mutex> lock(m_stateMutex);
                    if (err.status == ModbusStatus::CRC_ERROR) m_stats.crcErrorCount++;
                    else if (err.status == ModbusStatus::EXCEPTION_RESPONSE) m_stats.exceptionCount++;
                }
            } else {
                logPacket(false, nullptr, 0, "RX TIMEOUT: No response from VFD", true);
                std::lock_guard<std::mutex> lock(m_stateMutex);
                m_stats.timeoutCount++;
            }
        }

        // Fault code poll (every ~10 cycles)
        faultCheckCounter++;
        if (faultCheckCounter >= 10) {
            faultCheckCounter = 0;
            auto faultTx = ModbusRTU::buildReadHoldingRegisters(m_slaveId, GD200A::ADDR_FAULT_CODE_P07_27, 1);
            m_serial.flush();
            if (m_serial.write(faultTx.data(), faultTx.size())) {
                size_t faultBytes = 0;
                if (m_serial.read(rxBuffer, sizeof(rxBuffer), faultBytes, 150) && faultBytes > 0) {
                    std::vector<uint16_t> fvals;
                    ModbusError ferr;
                    if (ModbusRTU::parseReadHoldingRegisters(rxBuffer, faultBytes, m_slaveId, 1, fvals, ferr) && !fvals.empty()) {
                        uint16_t fcode = fvals[0];
                        std::lock_guard<std::mutex> lock(m_stateMutex);
                        m_telemetry.faultCode = fcode;
                        m_telemetry.isFaulted = (fcode != 0);
                        auto finfo = GD200A::lookupFault(fcode);
                        m_telemetry.faultMnemonic = finfo.mnemonic;
                        m_telemetry.faultTitle = finfo.title;
                        m_telemetry.faultCauses = finfo.causes;
                        m_telemetry.faultRemedies = finfo.remedies;
                    }
                }
            }
        }

        int sleepMs = m_pollIntervalMs.load();
        if (sleepMs < 20) sleepMs = 20;
        std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
    }
}
