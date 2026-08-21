#pragma once

#include "imgui.h"
#include "VFDController.h"
#include <string>
#include <vector>

class AppUI {
public:
    AppUI();
    ~AppUI();

    void init();
    void render();
    void refreshPorts();

private:
    void renderHeaderBar();
    void renderDashboardTab();
    void renderWaveformTab();
    void renderDiagnosticsTab();
    void renderPacketSnifferTab();
    void renderCustomRegisterTab();

    void renderStatusBadge(const VFDTelemetry& telemetry);
    void renderMetricCard(const char* label, const char* value, const char* unit, const ImVec4& accentColor, const char* sublabel = nullptr);

    VFDController m_controller;

    // Connection configuration
    std::vector<std::string> m_availablePorts;
    int m_selectedPortIdx = 0;
    int m_selectedBaudIdx = 3;      // Index in BaudRates array (default 9600)
    int m_selectedParityIdx = 0;    // 0: None, 1: Odd, 2: Even
    int m_selectedStopBitsIdx = 0;  // 0: 1 bit, 1: 2 bits
    int m_selectedAdapterModeIdx = 0; // 0: Direct USB-RS485 Dongle, 1: 4-Pin CD4069 / TTL Module
    int m_cd4069PreTxMs = 2;        // Line pre-charge stabilization
    int m_cd4069PostTxMs = 12;      // Turnaround RC decay delay
    int m_slaveId = 1;
    bool m_rtsToggle = false;
    bool m_simulationMode = false;
    std::string m_connectionStatusMsg;

    // Control parameters
    float m_targetFreqHz = 25.0f;
    float m_maxFreqHz = 50.0f;
    bool m_autoApplyFreq = false;
    float m_lastSentFreq = -1.0f;

    // Plot parameters
    bool m_showFreqTrace = true;
    bool m_showCurrentTrace = true;
    bool m_showBusVoltTrace = true;
    bool m_showOutVoltTrace = true;
    bool m_plotPaused = false;
    float m_plotHistoryWindow = 30.0f; // seconds

    // Diagnostics & Raw Registers
    char m_customAddrStr[32] = "3000";
    char m_customValStr[32] = "0001";
    bool m_isAddrHex = true;
    bool m_isValHex = true;
    std::string m_customResultStatus;

    // Packet Sniffer
    bool m_filterErrorsOnly = false;
    bool m_autoScrollLogs = true;
    char m_packetSearch[64] = "";
};
