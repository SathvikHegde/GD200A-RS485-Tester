#pragma once

#include "SerialPort.h"
#include "ModbusRTU.h"
#include "GD200A_Defs.h"

#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <vector>
#include <deque>
#include <chrono>
#include <functional>

struct VFDTelemetry {
    float runFreq = 0.0f;       // Hz
    float setFreq = 0.0f;       // Hz
    float busVoltage = 0.0f;    // V
    float outputVoltage = 0.0f; // V
    float outputCurrent = 0.0f; // A
    int motorRPM = 0;           // RPM
    float outputPower = 0.0f;   // % or kW
    float outputTorque = 0.0f;  // %
    
    uint16_t faultCode = 0;
    std::string faultMnemonic = "NONE";
    std::string faultTitle = "Normal / Healthy";
    std::string faultCauses;
    std::string faultRemedies;

    bool isRunning = false;
    bool isReverse = false;
    bool isFaulted = false;

    uint64_t lastUpdateTimestampMs = 0;
};

struct PacketLogEntry {
    double timestamp;           // App runtime seconds
    bool isTx;                  // true: TX, false: RX
    std::string hexData;
    std::string description;
    bool isError;
};

struct RollingHistory {
    static constexpr size_t MAX_POINTS = 1000;
    std::vector<float> time;
    std::vector<float> runFreq;
    std::vector<float> setFreq;
    std::vector<float> current;
    std::vector<float> busVoltage;
    std::vector<float> outVoltage;

    void addPoint(float t, float rf, float sf, float cur, float busV, float outV) {
        if (time.size() >= MAX_POINTS) {
            time.erase(time.begin());
            runFreq.erase(runFreq.begin());
            setFreq.erase(setFreq.begin());
            current.erase(current.begin());
            busVoltage.erase(busVoltage.begin());
            outVoltage.erase(outVoltage.begin());
        }
        time.push_back(t);
        runFreq.push_back(rf);
        setFreq.push_back(sf);
        current.push_back(cur);
        busVoltage.push_back(busV);
        outVoltage.push_back(outV);
    }

    void clear() {
        time.clear();
        runFreq.clear();
        setFreq.clear();
        current.clear();
        busVoltage.clear();
        outVoltage.clear();
    }
};

struct CommStats {
    uint32_t txCount = 0;
    uint32_t rxCount = 0;
    uint32_t crcErrorCount = 0;
    uint32_t timeoutCount = 0;
    uint32_t exceptionCount = 0;
    float lastResponseTimeMs = 0.0f;
    float packetsPerSec = 0.0f;
};

struct CustomRegisterResult {
    bool hasResult = false;
    bool isWrite = false;
    bool success = false;
    uint16_t address = 0;
    uint16_t value = 0;
    std::string message;
};

class VFDController {
public:
    VFDController();
    ~VFDController();

    // Connection
    bool connect(const SerialConfig& config, uint8_t slaveId);
    void disconnect();
    bool isConnected() const;

    // Simulation Mode
    void setSimulationMode(bool enable);
    bool isSimulationMode() const { return m_simulationMode; }
    void injectSimFault(uint16_t faultCode);
    void clearSimFault();

    // High Level Drive Controls
    void cmdStartForward();
    void cmdStartReverse();
    void cmdDecelStop();
    void cmdCoastStop();
    void cmdFaultReset();
    void cmdSetFrequencyHz(float freqHz, float maxFreq = 50.0f);
    void cmdSetControlWord(uint16_t controlWord);

    // Arbitrary Register Tools
    void readCustomRegister(uint16_t address);
    void writeCustomRegister(uint16_t address, uint16_t value);
    bool getCustomRegisterResult(CustomRegisterResult& outResult);

    // Data Accessors (Thread-safe)
    VFDTelemetry getTelemetry();
    CommStats getCommStats();
    void getHistory(RollingHistory& outHistory);
    std::vector<PacketLogEntry> getPacketLogs(size_t maxEntries = 200);
    void clearPacketLogs();

    // Settings
    void setPollIntervalMs(int intervalMs) { m_pollIntervalMs = intervalMs; }
    int getPollIntervalMs() const { return m_pollIntervalMs; }
    void setSlaveId(uint8_t id) { m_slaveId = id; }
    uint8_t getSlaveId() const { return m_slaveId; }

    void setAdapterMode(AdapterMode mode) { m_adapterMode = mode; }
    AdapterMode getAdapterMode() const { return m_adapterMode; }
    void setCD4069Timings(int preTxMs, int postTxMs) {
        m_preTxDelayMs = preTxMs;
        m_postTxDelayMs = postTxMs;
    }
    int getPreTxDelayMs() const { return m_preTxDelayMs; }
    int getPostTxDelayMs() const { return m_postTxDelayMs; }

private:
    void workerThreadFunc();
    void logPacket(bool isTx, const uint8_t* data, size_t length, const std::string& desc, bool isError = false);
    void updateSimulation(float dtSeconds);

    enum class PendingCmdType {
        NONE,
        WRITE_REGISTER,
        READ_CUSTOM_REGISTER
    };

    struct PendingCommand {
        PendingCmdType type = PendingCmdType::NONE;
        uint16_t address = 0;
        uint16_t value = 0;
        std::string name;
    };

    SerialPort m_serial;
    uint8_t m_slaveId = 1;
    std::atomic<AdapterMode> m_adapterMode{ AdapterMode::STANDARD_RS485 };
    std::atomic<int> m_preTxDelayMs{ 2 };
    std::atomic<int> m_postTxDelayMs{ 12 };
    std::atomic<int> m_pollIntervalMs{ 100 };
    std::atomic<bool> m_simulationMode{ false };
    std::atomic<bool> m_running{ false };
    std::thread m_workerThread;

    std::mutex m_stateMutex;
    VFDTelemetry m_telemetry;
    CommStats m_stats;
    RollingHistory m_history;
    std::deque<PacketLogEntry> m_packetLogs;
    std::deque<PendingCommand> m_commandQueue;

    std::mutex m_customResultMutex;
    CustomRegisterResult m_customResult;

    // Simulation internal state
    struct SimState {
        float targetFreq = 0.0f;
        float actualFreq = 0.0f;
        float accelRate = 10.0f; // Hz per second
        float decelRate = 10.0f; // Hz per second
        bool running = false;
        bool reverse = false;
        uint16_t fault = 0;
    } m_simState;

    std::chrono::high_resolution_clock::time_point m_startTime;
};
