#include "AppUI.h"
#include "Theme.h"
#include "imgui.h"
#include "implot.h"

#include <cstdio>
#include <sstream>
#include <iomanip>
#include <algorithm>

static const int BAUD_RATES[] = { 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200 };
static const char* BAUD_NAMES[] = { "1200", "2400", "4800", "9600", "19200", "38400", "57600", "115200" };
static const char* PARITY_NAMES[] = { "None (8-N-1)", "Odd (8-O-1)", "Even (8-E-1)" };
static const char* STOP_BIT_NAMES[] = { "1 Stop Bit", "2 Stop Bits" };

AppUI::AppUI() {
}

AppUI::~AppUI() {
    m_controller.disconnect();
}

void AppUI::init() {
    Theme::applyIndustrialDarkTheme();
    refreshPorts();
}

void AppUI::refreshPorts() {
    m_availablePorts = SerialPort::enumeratePorts();
    if (m_availablePorts.empty()) {
        m_availablePorts.push_back("COM1");
        m_availablePorts.push_back("COM2");
        m_availablePorts.push_back("COM3");
    }
    if (m_selectedPortIdx >= (int)m_availablePorts.size()) {
        m_selectedPortIdx = 0;
    }
}

void AppUI::render() {
    // Fullscreen canvas setup
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoTitleBar |
                                   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
                                   ImGuiWindowFlags_NoNavFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 14.0f));

    ImGui::Begin("GD200A Main Workspace", nullptr, windowFlags);
    ImGui::PopStyleVar(3);

    // 1. Connection and Top Bar
    renderHeaderBar();

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // 2. Navigation Tabs
    if (ImGui::BeginTabBar("MainTabBar", ImGuiTabBarFlags_None)) {
        if (ImGui::BeginTabItem("  Dashboard & Controls  ")) {
            renderDashboardTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("  Waveform Scope  ")) {
            renderWaveformTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("  Fault Diagnostics  ")) {
            renderDiagnosticsTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("  Packet Sniffer  ")) {
            renderPacketSnifferTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("  Raw Register R/W  ")) {
            renderCustomRegisterTab();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}

void AppUI::renderHeaderBar() {
    bool connected = m_controller.isConnected();

    ImGui::Columns(2, "HeaderColumns", false);
    ImGui::SetColumnWidth(0, 380.0f);

    // Brand / Title
    ImGui::PushStyleColor(ImGuiCol_Text, Theme::COLOR_CYAN_ACCENT);
    ImGui::TextUnformatted("INVT Goodrive200A (GD200A)");
    ImGui::PopStyleColor();
    ImGui::SameLine();
    ImGui::TextDisabled("| RS485 Modbus RTU Tester");

    // Port & Baud settings row
    ImGui::NextColumn();

    ImGui::PushItemWidth(100.0f);

    // Port Dropdown
    const char* currentPort = m_availablePorts.empty() ? "None" : m_availablePorts[m_selectedPortIdx].c_str();
    if (ImGui::BeginCombo("##PortCombo", currentPort)) {
        for (int i = 0; i < (int)m_availablePorts.size(); ++i) {
            bool isSelected = (m_selectedPortIdx == i);
            if (ImGui::Selectable(m_availablePorts[i].c_str(), isSelected)) {
                m_selectedPortIdx = i;
            }
            if (isSelected) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Select Serial COM Port");

    ImGui::SameLine();
    if (ImGui::Button("Rescan")) {
        refreshPorts();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Scan for connected USB-RS485 adapters");

    ImGui::SameLine();
    // Baud Dropdown
    ImGui::PushItemWidth(85.0f);
    if (ImGui::Combo("##BaudCombo", &m_selectedBaudIdx, BAUD_NAMES, IM_ARRAYSIZE(BAUD_NAMES))) {
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Baud Rate (GD200A Default: 9600 or 19200)");

    ImGui::SameLine();
    // Parity Dropdown
    ImGui::PushItemWidth(105.0f);
    ImGui::Combo("##ParityCombo", &m_selectedParityIdx, PARITY_NAMES, IM_ARRAYSIZE(PARITY_NAMES));
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Parity Setting (P14.02 on drive)");

    ImGui::SameLine();
    // Slave ID
    ImGui::PushItemWidth(45.0f);
    ImGui::InputInt("##SlaveId", &m_slaveId, 0, 0);
    if (m_slaveId < 1) m_slaveId = 1;
    if (m_slaveId > 247) m_slaveId = 247;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Modbus Slave Address (P14.00, Default: 1)");

    ImGui::SameLine();
    // Connect / Disconnect button
    if (!connected) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.55f, 0.35f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.00f, 0.75f, 0.45f, 1.0f));
        if (ImGui::Button(" Connect ", ImVec2(95.0f, 0.0f))) {
            SerialConfig cfg;
            cfg.portName = m_availablePorts.empty() ? "COM1" : m_availablePorts[m_selectedPortIdx];
            cfg.baudRate = BAUD_RATES[m_selectedBaudIdx];
            cfg.parity = m_selectedParityIdx;
            cfg.stopBits = (m_selectedStopBitsIdx == 1) ? 2 : 1;
            cfg.rtsToggle = m_rtsToggle;
            cfg.timeoutMs = 300;
            cfg.adapterMode = (m_selectedAdapterModeIdx == 1) ? AdapterMode::CD4069_AUTO_TTL : AdapterMode::STANDARD_RS485;
            cfg.preTxDelayMs = m_cd4069PreTxMs;
            cfg.postTxDelayMs = m_cd4069PostTxMs;

            m_controller.setAdapterMode(cfg.adapterMode);
            m_controller.setCD4069Timings(m_cd4069PreTxMs, m_cd4069PostTxMs);
            m_controller.setSimulationMode(m_simulationMode);

            if (!m_controller.connect(cfg, (uint8_t)m_slaveId)) {
                m_connectionStatusMsg = "Connection failed!";
            } else {
                m_connectionStatusMsg = "Connected";
            }
        }
        ImGui::PopStyleColor(2);
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f, 0.15f, 0.15f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
        if (ImGui::Button(" Disconnect ", ImVec2(95.0f, 0.0f))) {
            m_controller.disconnect();
            m_connectionStatusMsg = "Disconnected";
        }
        ImGui::PopStyleColor(2);
    }

    ImGui::SameLine();
    if (ImGui::Checkbox("Sim Mode", &m_simulationMode)) {
        m_controller.setSimulationMode(m_simulationMode);
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Test without physical hardware (simulates motor curve & telemetry)");

    ImGui::PopItemWidth();
    ImGui::Columns(1);

    // Second Sub-Header Bar: Adapter Hardware Mode Selection
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.13f, 0.17f, 0.85f));
    ImGui::BeginChild("AdapterModeBar", ImVec2(0, 36.0f), true, ImGuiWindowFlags_NoScrollbar);
    
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Adapter Mode:");
    ImGui::SameLine();

    bool isStandard = (m_selectedAdapterModeIdx == 0);
    if (ImGui::RadioButton("Direct USB-to-RS485 Dongle (Auto-Transceiver)", isStandard)) {
        m_selectedAdapterModeIdx = 0;
        m_controller.setAdapterMode(AdapterMode::STANDARD_RS485);
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("For direct USB-RS485 converters (CH340/FT232 with automatic hardware direction control).");

    ImGui::SameLine();
    ImGui::Spacing();
    ImGui::SameLine();

    bool isCD4069 = (m_selectedAdapterModeIdx == 1);
    if (ImGui::RadioButton("4-Pin MAX485 + CD4069 / TTL Module (RC Turnaround Mode)", isCD4069)) {
        m_selectedAdapterModeIdx = 1;
        m_controller.setAdapterMode(AdapterMode::CD4069_AUTO_TTL);
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Special mode for 4-pin MAX485+CD4069 auto-direction boards. Enables RC settling delay and sliding frame alignment to fix read drops.");

    if (m_selectedAdapterModeIdx == 1) {
        ImGui::SameLine();
        ImGui::TextDisabled("| Post-TX Settle:");
        ImGui::SameLine();
        ImGui::PushItemWidth(70.0f);
        if (ImGui::SliderInt("##PostTxDelay", &m_cd4069PostTxMs, 4, 30, "%d ms")) {
            m_controller.setCD4069Timings(m_cd4069PreTxMs, m_cd4069PostTxMs);
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Turnaround delay in ms for the CD4069 RC capacitor to discharge and switch DE->RE before reading VFD response.");
        ImGui::PopItemWidth();
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void AppUI::renderStatusBadge(const VFDTelemetry& telemetry) {
    ImVec4 badgeColor;
    const char* statusText = "UNKNOWN";

    if (!m_controller.isConnected()) {
        badgeColor = Theme::COLOR_GRAY_DIM;
        statusText = "DISCONNECTED / OFFLINE";
    } else if (telemetry.isFaulted) {
        badgeColor = Theme::COLOR_RED_ESTOP;
        statusText = "TRIPPED / FAULT DETECTED";
    } else if (telemetry.isRunning) {
        if (telemetry.isReverse) {
            badgeColor = Theme::COLOR_CYAN_ACCENT;
            statusText = "RUNNING (REVERSE)";
        } else {
            badgeColor = Theme::COLOR_GREEN_RUN;
            statusText = "RUNNING (FORWARD)";
        }
    } else {
        badgeColor = Theme::COLOR_AMBER_STOP;
        statusText = "STANDBY / STOPPED";
    }

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float width = ImGui::GetContentRegionAvail().x;
    float height = 36.0f;

    drawList->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(ImVec4(badgeColor.x, badgeColor.y, badgeColor.z, 0.15f)), 6.0f);
    drawList->AddRect(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(badgeColor), 6.0f, 0, 1.5f);

    // Glowing LED Dot
    ImVec2 dotPos = ImVec2(pos.x + 18.0f, pos.y + height * 0.5f);
    drawList->AddCircleFilled(dotPos, 6.0f, ImGui::GetColorU32(badgeColor));

    ImGui::SetCursorScreenPos(ImVec2(pos.x + 36.0f, pos.y + 8.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, badgeColor);
    ImGui::Text("STATUS: %s", statusText);
    ImGui::PopStyleColor();

    if (telemetry.isFaulted) {
        ImGui::SameLine();
        ImGui::TextDisabled("| Code: %d (%s: %s)", telemetry.faultCode, telemetry.faultMnemonic.c_str(), telemetry.faultTitle.c_str());
    } else if (telemetry.isRunning) {
        ImGui::SameLine();
        ImGui::TextDisabled("| Frequency: %.2f Hz | Speed: %d RPM", telemetry.runFreq, telemetry.motorRPM);
    }

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + height + 10.0f));
}

void AppUI::renderMetricCard(const char* label, const char* value, const char* unit, const ImVec4& accentColor, const char* sublabel) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.12f, 0.15f, 0.20f, 0.90f));
    ImGui::BeginChild(label, ImVec2(0, 88.0f), true, ImGuiWindowFlags_NoScrollbar);

    // Top Accent line
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 minP = ImGui::GetWindowPos();
    ImVec2 maxP = ImVec2(minP.x + ImGui::GetWindowWidth(), minP.y + 3.0f);
    dl->AddRectFilled(minP, maxP, ImGui::GetColorU32(accentColor));

    ImGui::TextDisabled("%s", label);

    ImGui::PushStyleColor(ImGuiCol_Text, accentColor);
    ImGui::SetWindowFontScale(1.4f);
    ImGui::Text("%s", value);
    ImGui::SetWindowFontScale(1.0f);
    ImGui::PopStyleColor();

    ImGui::SameLine();
    ImGui::TextDisabled("%s", unit);

    if (sublabel) {
        ImGui::TextDisabled("%s", sublabel);
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void AppUI::renderDashboardTab() {
    auto telemetry = m_controller.getTelemetry();
    auto stats = m_controller.getCommStats();

    // 1. Prominent Status Banner
    renderStatusBadge(telemetry);

    // 2. Main Two Column Split: Telemetry (Left) | Controls (Right)
    ImGui::Columns(2, "DashColumns", false);
    ImGui::SetColumnWidth(0, ImGui::GetWindowWidth() * 0.52f);

    // -------------------------------------------------------------
    // LEFT COLUMN: TELEMETRY & GAUGES
    // -------------------------------------------------------------
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "LIVE DRIVE TELEMETRY (0x3000..0x3009)");
    ImGui::Spacing();

    // Grid of metric cards
    char valBuf[64];

    // Row 1: Operating Frequency & Motor Speed
    ImGui::Columns(2, "Row1Cols", false);
    snprintf(valBuf, sizeof(valBuf), "%.2f", telemetry.runFreq);
    char subFreq[64];
    snprintf(subFreq, sizeof(subFreq), "Set: %.2f Hz", telemetry.setFreq);
    renderMetricCard("OPERATING FREQUENCY", valBuf, "Hz", Theme::COLOR_GREEN_RUN, subFreq);

    ImGui::NextColumn();
    snprintf(valBuf, sizeof(valBuf), "%d", telemetry.motorRPM);
    renderMetricCard("MOTOR SPEED", valBuf, "RPM", Theme::COLOR_CYAN_ACCENT, "2-Pole / 50Hz Base");

    ImGui::Columns(1);
    ImGui::Spacing();

    // Row 2: Current & Output Voltage
    ImGui::Columns(2, "Row2Cols", false);
    snprintf(valBuf, sizeof(valBuf), "%.1f", telemetry.outputCurrent);
    renderMetricCard("OUTPUT CURRENT", valBuf, "A", Theme::COLOR_AMBER_STOP, "Motor Phase Current");

    ImGui::NextColumn();
    snprintf(valBuf, sizeof(valBuf), "%.0f", telemetry.outputVoltage);
    renderMetricCard("OUTPUT VOLTAGE", valBuf, "V AC", ImVec4(0.85f, 0.40f, 1.00f, 1.0f), "V/f Inverter Output");

    ImGui::Columns(1);
    ImGui::Spacing();

    // Row 3: DC Bus Voltage & Power
    ImGui::Columns(2, "Row3Cols", false);
    snprintf(valBuf, sizeof(valBuf), "%.1f", telemetry.busVoltage);
    renderMetricCard("DC BUS VOLTAGE", valBuf, "V DC", ImVec4(0.20f, 0.80f, 1.00f, 1.0f), "Capacitor Bank (~540V)");

    ImGui::NextColumn();
    snprintf(valBuf, sizeof(valBuf), "%.2f", telemetry.outputPower);
    char subTorque[64];
    snprintf(subTorque, sizeof(subTorque), "Torque: %.1f %%", telemetry.outputTorque);
    renderMetricCard("OUTPUT POWER", valBuf, "kW", Theme::COLOR_GREEN_RUN, subTorque);

    ImGui::Columns(1);

    // RS485 Link Health mini badge
    ImGui::Spacing();
    ImGui::TextDisabled("Link Health: TX: %d | RX: %d | Timeouts: %d | CRC Errs: %d | Latency: %.1f ms",
        stats.txCount, stats.rxCount, stats.timeoutCount, stats.crcErrorCount, stats.lastResponseTimeMs);

    // -------------------------------------------------------------
    // RIGHT COLUMN: DRIVE CONTROLS (WRITE)
    // -------------------------------------------------------------
    ImGui::NextColumn();

    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "DRIVE CONTROL PANEL (0x2000 & 0x2001)");
    ImGui::Spacing();

    // Command Action Buttons
    float btnWidth = (ImGui::GetContentRegionAvail().x - 12.0f) * 0.5f;

    // START FORWARD
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.05f, 0.50f, 0.25f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.10f, 0.65f, 0.35f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.02f, 0.40f, 0.20f, 1.00f));
    if (ImGui::Button(" RUN FORWARD (0x0001) ", ImVec2(btnWidth, 42.0f))) {
        m_controller.cmdStartForward();
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine();

    // START REVERSE
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.40f, 0.55f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.00f, 0.55f, 0.70f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.00f, 0.30f, 0.45f, 1.00f));
    if (ImGui::Button(" RUN REVERSE (0x0002) ", ImVec2(btnWidth, 42.0f))) {
        m_controller.cmdStartReverse();
    }
    ImGui::PopStyleColor(3);

    ImGui::Spacing();

    // STOP (Decelerate)
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.60f, 0.45f, 0.00f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.75f, 0.55f, 0.00f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.50f, 0.35f, 0.00f, 1.00f));
    if (ImGui::Button(" DECEL STOP (0x0005) ", ImVec2(btnWidth, 42.0f))) {
        m_controller.cmdDecelStop();
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine();

    // COAST STOP / EMERGENCY STOP
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.12f, 0.15f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.90f, 0.20f, 0.25f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.60f, 0.08f, 0.10f, 1.00f));
    if (ImGui::Button(" COAST STOP / E-STOP (0x0006) ", ImVec2(btnWidth, 42.0f))) {
        m_controller.cmdCoastStop();
    }
    ImGui::PopStyleColor(3);

    ImGui::Spacing();

    // FAULT RESET
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.40f, 0.20f, 0.60f, 1.00f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.55f, 0.30f, 0.75f, 1.00f));
    if (ImGui::Button(" RESET FAULT (0x0007) ", ImVec2(ImGui::GetContentRegionAvail().x, 34.0f))) {
        m_controller.cmdFaultReset();
    }
    ImGui::PopStyleColor(2);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Frequency Setpoint Slider
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "SET FREQUENCY (REGISTER 0x2001)");
    ImGui::Spacing();

    ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - 110.0f);
    bool sliderChanged = ImGui::SliderFloat("##FreqSlider", &m_targetFreqHz, 0.0f, m_maxFreqHz, "%.2f Hz");
    ImGui::PopItemWidth();

    ImGui::SameLine();
    ImGui::PushItemWidth(100.0f);
    bool inputChanged = ImGui::InputFloat("##FreqInput", &m_targetFreqHz, 0.5f, 5.0f, "%.2f");
    ImGui::PopItemWidth();

    if (m_targetFreqHz < 0.0f) m_targetFreqHz = 0.0f;
    if (m_targetFreqHz > m_maxFreqHz) m_targetFreqHz = m_maxFreqHz;

    // Presets
    ImGui::TextDisabled("Quick Presets:");
    ImGui::SameLine();
    float presetBtnW = 46.0f;
    if (ImGui::Button("0 Hz", ImVec2(presetBtnW, 0))) { m_targetFreqHz = 0.0f; m_controller.cmdSetFrequencyHz(0.0f, m_maxFreqHz); }
    ImGui::SameLine();
    if (ImGui::Button("10 Hz", ImVec2(presetBtnW, 0))) { m_targetFreqHz = 10.0f; m_controller.cmdSetFrequencyHz(10.0f, m_maxFreqHz); }
    ImGui::SameLine();
    if (ImGui::Button("25 Hz", ImVec2(presetBtnW, 0))) { m_targetFreqHz = 25.0f; m_controller.cmdSetFrequencyHz(25.0f, m_maxFreqHz); }
    ImGui::SameLine();
    if (ImGui::Button("40 Hz", ImVec2(presetBtnW, 0))) { m_targetFreqHz = 40.0f; m_controller.cmdSetFrequencyHz(40.0f, m_maxFreqHz); }
    ImGui::SameLine();
    if (ImGui::Button("50 Hz", ImVec2(presetBtnW, 0))) { m_targetFreqHz = 50.0f; m_controller.cmdSetFrequencyHz(50.0f, m_maxFreqHz); }

    ImGui::Spacing();

    ImGui::Checkbox("Auto-apply when slider moves", &m_autoApplyFreq);
    ImGui::SameLine();

    if (ImGui::Button(" APPLY FREQUENCY (0x2001) ", ImVec2(200.0f, 32.0f)) || ((sliderChanged || inputChanged) && m_autoApplyFreq)) {
        m_controller.cmdSetFrequencyHz(m_targetFreqHz, m_maxFreqHz);
        m_lastSentFreq = m_targetFreqHz;
    }

    ImGui::Spacing();
    ImGui::TextDisabled("Note: Ensure P00.01=2 (Modbus Run) and P00.06/P00.07=2 (Modbus Freq) on VFD keypad.");

    ImGui::Columns(1);
}

void AppUI::renderWaveformTab() {
    RollingHistory history;
    m_controller.getHistory(history);

    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "REAL-TIME TELEMETRY WAVEFORM OSCILLOSCOPE");
    ImGui::SameLine();
    ImGui::Checkbox("Frequency", &m_showFreqTrace);
    ImGui::SameLine();
    ImGui::Checkbox("Current", &m_showCurrentTrace);
    ImGui::SameLine();
    ImGui::Checkbox("Bus Voltage", &m_showBusVoltTrace);
    ImGui::SameLine();
    ImGui::Checkbox("Output Voltage", &m_showOutVoltTrace);
    ImGui::SameLine();
    ImGui::Checkbox("Pause Scope", &m_plotPaused);

    ImGui::Spacing();

    ImVec2 plotSize = ImVec2(-1, ImGui::GetContentRegionAvail().y - 20.0f);

    if (ImPlot::BeginPlot("##DriveOscilloscope", plotSize, ImPlotFlags_None)) {
        ImPlot::SetupAxes("Time (s)", "Values", ImPlotAxisFlags_None, ImPlotAxisFlags_None);
        
        float curTime = history.time.empty() ? 0.0f : history.time.back();
        if (!m_plotPaused) {
            ImPlot::SetupAxisLimits(ImAxis_X1, curTime - m_plotHistoryWindow, curTime, ImPlotCond_Always);
        }
        ImPlot::SetupAxisLimits(ImAxis_Y1, 0, 600, ImPlotCond_Once);

        if (!history.time.empty()) {
            if (m_showFreqTrace) {
                ImPlot::SetNextLineStyle(Theme::COLOR_GREEN_RUN, 2.0f);
                ImPlot::PlotLine("Run Freq (Hz)", history.time.data(), history.runFreq.data(), (int)history.time.size());
            }
            if (m_showCurrentTrace) {
                ImPlot::SetNextLineStyle(Theme::COLOR_AMBER_STOP, 2.0f);
                ImPlot::PlotLine("Current (A)", history.time.data(), history.current.data(), (int)history.time.size());
            }
            if (m_showBusVoltTrace) {
                ImPlot::SetNextLineStyle(Theme::COLOR_CYAN_ACCENT, 1.5f);
                ImPlot::PlotLine("DC Bus (V)", history.time.data(), history.busVoltage.data(), (int)history.time.size());
            }
            if (m_showOutVoltTrace) {
                ImPlot::SetNextLineStyle(ImVec4(0.85f, 0.40f, 1.00f, 1.0f), 1.5f);
                ImPlot::PlotLine("Out Volt (V)", history.time.data(), history.outVoltage.data(), (int)history.time.size());
            }
        }

        ImPlot::EndPlot();
    }
}

void AppUI::renderDiagnosticsTab() {
    auto telemetry = m_controller.getTelemetry();

    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "FAULT DIAGNOSTICS & RESOLUTION ADVISOR");
    ImGui::Spacing();

    // Active Fault Card
    ImGui::PushStyleColor(ImGuiCol_ChildBg, telemetry.isFaulted ? ImVec4(0.25f, 0.08f, 0.08f, 0.9f) : ImVec4(0.08f, 0.18f, 0.12f, 0.9f));
    ImGui::BeginChild("ActiveFaultPanel", ImVec2(0, 140.0f), true);

    ImGui::Text("CURRENT FAULT STATUS: %s (Code %d / P07.27)", telemetry.faultMnemonic.c_str(), telemetry.faultCode);
    ImGui::Separator();

    ImGui::TextColored(telemetry.isFaulted ? Theme::COLOR_RED_ESTOP : Theme::COLOR_GREEN_RUN, "Title: %s", telemetry.faultTitle.c_str());
    ImGui::Spacing();
    ImGui::Text("Likely Causes: %s", telemetry.faultCauses.c_str());
    ImGui::Spacing();
    ImGui::Text("Recommended Actions: %s", telemetry.faultRemedies.c_str());

    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::Spacing();

    if (m_simulationMode) {
        ImGui::TextColored(Theme::COLOR_AMBER_STOP, "Simulation Fault Injector (Test UI Alarm Response):");
        if (ImGui::Button("Simulate OC1 (Overcurrent)")) m_controller.injectSimFault(4);
        ImGui::SameLine();
        if (ImGui::Button("Simulate OV2 (Overvoltage)")) m_controller.injectSimFault(8);
        ImGui::SameLine();
        if (ImGui::Button("Simulate UV (Undervoltage)")) m_controller.injectSimFault(10);
        ImGui::SameLine();
        if (ImGui::Button("Simulate OUt1 (IGBT Protection)")) m_controller.injectSimFault(1);
        ImGui::SameLine();
        if (ImGui::Button("Clear Sim Fault")) m_controller.clearSimFault();
        ImGui::Spacing();
        ImGui::Separator();
    }

    // Complete Fault Code Directory Table
    ImGui::Spacing();
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "GD200A Complete Fault Code Knowledge Base");

    const auto& faultTable = GD200A::getFaultTable();
    if (ImGui::BeginTable("FaultDictTable", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, 300.0f))) {
        ImGui::TableSetupColumn("Code", ImGuiTableColumnFlags_WidthFixed, 45.0f);
        ImGui::TableSetupColumn("Code Name", ImGuiTableColumnFlags_WidthFixed, 80.0f);
        ImGui::TableSetupColumn("Fault Description", ImGuiTableColumnFlags_WidthFixed, 220.0f);
        ImGui::TableSetupColumn("Probable Causes", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Troubleshooting Remedies", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();

        for (const auto& item : faultTable) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("%d", item.code);
            ImGui::TableNextColumn();
            ImGui::TextColored(Theme::COLOR_AMBER_STOP, "%s", item.mnemonic);
            ImGui::TableNextColumn();
            ImGui::Text("%s", item.title);
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", item.causes);
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", item.remedies);
        }
        ImGui::EndTable();
    }

    // CD4069 / TTL Hardware Guide & NodeMCU Integration Section
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "4-Pin MAX485 + CD4069 Module Hardware Guide & NodeMCU Tips:");
    
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.12f, 0.15f, 0.20f, 0.85f));
    ImGui::BeginChild("CD4069GuidePanel", ImVec2(0, 165.0f), true);
    ImGui::BulletText("Why Read Fails on standard Serial:");
    ImGui::Indent();
    ImGui::TextDisabled("The CD4069 CMOS inverter module uses an RC monostable timing circuit to hold DE HIGH during TX.\nWhen sending stops, the capacitor takes ~8-15ms to discharge before /RE flips LOW (Receive mode).\nIf the master reads too early or if TX is not pulled HIGH when idle, the MAX485 receiver stays muted.");
    ImGui::Unindent();
    ImGui::Spacing();

    ImGui::BulletText("Tips to make NodeMCU (ESP8266) read successfully with this module:");
    ImGui::Indent();
    ImGui::TextColored(Theme::COLOR_AMBER_STOP, "1. Add a 4.7k - 10k Ohm pull-up resistor between NodeMCU TX and 3.3V.");
    ImGui::TextColored(Theme::COLOR_AMBER_STOP, "2. In Arduino code, call pinMode(TX_PIN, OUTPUT); digitalWrite(TX_PIN, HIGH); when idle.");
    ImGui::TextColored(Theme::COLOR_AMBER_STOP, "3. Add delay(10); after mySerial.flush() before waiting for incoming response bytes.");
    ImGui::Unindent();
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void AppUI::renderPacketSnifferTab() {
    auto logs = m_controller.getPacketLogs(200);

    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "MODBUS RTU HEX PACKET INSPECTOR");
    ImGui::SameLine();
    if (ImGui::Button(" Clear Log ")) {
        m_controller.clearPacketLogs();
    }
    ImGui::SameLine();
    ImGui::Checkbox("Errors Only", &m_filterErrorsOnly);
    ImGui::SameLine();
    ImGui::Checkbox("Auto-Scroll", &m_autoScrollLogs);

    ImGui::Spacing();

    if (ImGui::BeginTable("PacketTable", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, -1))) {
        ImGui::TableSetupColumn("Time (s)", ImGuiTableColumnFlags_WidthFixed, 75.0f);
        ImGui::TableSetupColumn("Dir", ImGuiTableColumnFlags_WidthFixed, 50.0f);
        ImGui::TableSetupColumn("Hex Frame Data", ImGuiTableColumnFlags_WidthFixed, 320.0f);
        ImGui::TableSetupColumn("Transaction Description", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();

        for (const auto& entry : logs) {
            if (m_filterErrorsOnly && !entry.isError) continue;

            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::Text("%.2f", entry.timestamp);

            ImGui::TableNextColumn();
            if (entry.isTx) {
                ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "TX >>");
            } else {
                if (entry.isError) {
                    ImGui::TextColored(Theme::COLOR_RED_ESTOP, "ERR !");
                } else {
                    ImGui::TextColored(Theme::COLOR_GREEN_RUN, "<< RX");
                }
            }

            ImGui::TableNextColumn();
            ImGui::TextUnformatted(entry.hexData.c_str());

            ImGui::TableNextColumn();
            if (entry.isError) {
                ImGui::TextColored(Theme::COLOR_RED_ESTOP, "%s", entry.description.c_str());
            } else {
                ImGui::TextUnformatted(entry.description.c_str());
            }
        }

        if (m_autoScrollLogs && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
            ImGui::SetScrollHereY(1.0f);
        }

        ImGui::EndTable();
    }
}

void AppUI::renderCustomRegisterTab() {
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "ARBITRARY MODBUS REGISTER READ / WRITE TOOL");
    ImGui::TextDisabled("Allows manual reading and writing of any GD200A parameter (P00-P20 group or 0x2000/0x3000 series).");
    ImGui::Spacing();

    ImGui::PushItemWidth(120.0f);
    ImGui::InputText("Register Address (Hex/Dec)", m_customAddrStr, sizeof(m_customAddrStr));
    ImGui::SameLine();
    ImGui::Checkbox("Addr is Hex##AddrHex", &m_isAddrHex);

    ImGui::InputText("Value to Write (Hex/Dec)", m_customValStr, sizeof(m_customValStr));
    ImGui::SameLine();
    ImGui::Checkbox("Val is Hex##ValHex", &m_isValHex);
    ImGui::PopItemWidth();

    uint16_t addr = 0;
    if (m_isAddrHex) {
        sscanf_s(m_customAddrStr, "%hx", &addr);
    } else {
        int d = 0;
        sscanf_s(m_customAddrStr, "%d", &d);
        addr = (uint16_t)d;
    }

    uint16_t val = 0;
    if (m_isValHex) {
        sscanf_s(m_customValStr, "%hx", &val);
    } else {
        int d = 0;
        sscanf_s(m_customValStr, "%d", &d);
        val = (uint16_t)d;
    }

    ImGui::Spacing();

    // Read Button
    if (ImGui::Button(" READ REGISTER (FC 0x03) ", ImVec2(200.0f, 36.0f))) {
        m_controller.readCustomRegister(addr);
    }

    ImGui::SameLine();

    // Write Button
    if (ImGui::Button(" WRITE REGISTER (FC 0x06) ", ImVec2(200.0f, 36.0f))) {
        m_controller.writeCustomRegister(addr, val);
    }

    // Check for results
    CustomRegisterResult res;
    if (m_controller.getCustomRegisterResult(res)) {
        m_customResultStatus = (res.isWrite ? "[WRITE] " : "[READ] ") + res.message;
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text("Last Operation Result:");
    if (!m_customResultStatus.empty()) {
        ImGui::TextColored(Theme::COLOR_GREEN_RUN, "%s", m_customResultStatus.c_str());
    } else {
        ImGui::TextDisabled("No custom register operation performed yet.");
    }

    ImGui::Spacing();
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Quick Reference of Common GD200A Addresses:");
    ImGui::BulletText("0x2000 (8192): Control Command (1=FWD Run, 2=REV Run, 5=Stop, 6=Coast Stop, 7=Fault Reset)");
    ImGui::BulletText("0x2001 (8193): Frequency Reference (0-10000 -> 0.00-100.00% / 0-50.00Hz)");
    ImGui::BulletText("0x3000 (12288): Operating Frequency (0.01 Hz)");
    ImGui::BulletText("0x3002 (12290): DC Bus Voltage (0.1 V / 1 V)");
    ImGui::BulletText("0x3003 (12291): Output Voltage (1 V)");
    ImGui::BulletText("0x3004 (12292): Output Current (0.1 A)");
    ImGui::BulletText("0x3005 (12293): Motor Speed (1 RPM)");
    ImGui::BulletText("0x071B (1819): Parameter P07.27 (Latest Fault Code)");
}
