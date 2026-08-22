#include "AppUI.h"
#include "Theme.h"
#include "imgui.h"
#include "implot.h"

#include <cstdio>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <fstream>
#include <cmath>

static const int BAUD_RATES[] = { 1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200 };
static const char* BAUD_NAMES[] = { "1200", "2400", "4800", "9600", "19200", "38400", "57600", "115200" };
static const char* PARITY_NAMES[] = { "None (8-N-1)", "Odd (8-O-1)", "Even (8-E-1)" };
static const char* STOP_BIT_NAMES[] = { "1 Stop Bit", "2 Stop Bits" };

AppUI::AppUI() {
}

AppUI::~AppUI() {
    m_controller.disconnect();
}

void AppUI::setFonts(ImFont* regular, ImFont* bold, ImFont* large, ImFont* mono) {
    m_fontRegular = regular;
    m_fontBold = bold;
    m_fontLarge = large;
    m_fontMono = mono;
}

void AppUI::applyScale(float scale) {
    if (scale < 0.75f) scale = 0.75f;
    if (scale > 2.50f) scale = 2.50f;
    m_settings.uiScale = scale;
}

void AppUI::updateScaleIfNeeded() {
    if (std::abs(m_appliedScale - m_settings.uiScale) > 0.005f) {
        m_appliedScale = m_settings.uiScale;
        ImGui::GetIO().FontGlobalScale = m_appliedScale;
        Theme::applyTheme(m_settings.themeIdx, m_appliedScale);
    }
}

void AppUI::init() {
    m_appliedScale = m_settings.uiScale;
    ImGui::GetIO().FontGlobalScale = m_appliedScale;
    Theme::applyTheme(m_settings.themeIdx, m_appliedScale);
    refreshPorts();

    // Prepopulate staged edit values with defaults from DB
    const auto& params = GD200AParameterDB::getAllParameters();
    for (const auto& p : params) {
        m_paramEditValues[p.address] = p.defaultVal;
    }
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

void AppUI::handleShortcuts() {
    ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsKeyPressed(ImGuiKey_F5, false)) {
        m_controller.cmdStartForward();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F6, false)) {
        m_controller.cmdStartReverse();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Space, false) && !io.WantTextInput) {
        m_controller.cmdDecelStop();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        m_controller.cmdCoastStop();
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F9, false)) {
        m_controller.cmdFaultReset();
    }
}

void AppUI::render() {
    // Safely apply pending scale changes before drawing widgets
    updateScaleIfNeeded();
    handleShortcuts();

    // 1. Top Menu Bar
    renderMainMenuBar();

    // 2. Main Fullscreen Workspace Canvas
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoTitleBar |
                                   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
                                   ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
                                   ImGuiWindowFlags_NoNavFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));

    ImGui::Begin("GD200A Main Workspace", nullptr, windowFlags);
    ImGui::PopStyleVar(3);

    // Header Ribbon (Port selection, Connect/Disconnect, Settings button)
    renderHeaderBar();

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // Navigation Tabs
    if (ImGui::BeginTabBar("MainTabBar", ImGuiTabBarFlags_None)) {
        if (ImGui::BeginTabItem("  Dashboard & Controls  ")) {
            renderDashboardTab();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("  Parameter Manager (P00-P14)  ")) {
            renderParameterManagerTab();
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

    // Render Modal Dialogs
    if (m_showSettingsModal) renderSettingsModal();
    if (m_showWiringModal) renderWiringDiagramModal();
    if (m_showScannerModal) renderRegisterScannerModal();
    if (m_showManualModal) renderManualCheatSheetModal();
    if (m_showAboutModal) renderAboutModal();
    if (m_showBackupModal) renderBackupModal();
    if (m_showRestoreModal) renderRestoreModal();
}

void AppUI::renderMainMenuBar() {
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            bool connected = m_controller.isConnected();
            if (ImGui::MenuItem(connected ? "Disconnect (Ctrl+C)" : "Connect (Ctrl+C)")) {
                if (connected) m_controller.disconnect();
                else {
                    SerialConfig cfg;
                    cfg.portName = m_availablePorts.empty() ? "COM1" : m_availablePorts[m_selectedPortIdx];
                    cfg.baudRate = BAUD_RATES[m_selectedBaudIdx];
                    cfg.parity = m_selectedParityIdx;
                    cfg.stopBits = (m_selectedStopBitsIdx == 1) ? 2 : 1;
                    cfg.rtsToggle = m_rtsToggle;
                    cfg.timeoutMs = m_settings.readTimeoutMs;
                    m_controller.connect(cfg, (uint8_t)m_slaveId);
                }
            }
            ImGui::MenuItem("Auto-Connect on Startup", nullptr, &m_settings.autoReconnect);
            ImGui::Separator();
            if (ImGui::MenuItem("Backup Parameters to JSON...")) {
                m_showBackupModal = true;
            }
            if (ImGui::MenuItem("Restore Parameters from JSON...")) {
                m_showRestoreModal = true;
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Export Packet Log to CSV...")) {
                auto logs = m_controller.getPacketLogs(1000);
                std::ofstream ofs("gd200a_packet_log.csv");
                if (ofs.is_open()) {
                    ofs << "Timestamp_s,Direction,HexData,Description,IsError\n";
                    for (const auto& log : logs) {
                        ofs << log.timestamp << "," << (log.isTx ? "TX" : "RX") << ",\"" << log.hexData << "\",\"" << log.description << "\"," << (log.isError ? 1 : 0) << "\n";
                    }
                    ofs.close();
                }
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Exit", "Alt+F4")) {
                exit(0);
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Drive Control")) {
            if (ImGui::MenuItem("Run Forward", "F5")) m_controller.cmdStartForward();
            if (ImGui::MenuItem("Run Reverse", "F6")) m_controller.cmdStartReverse();
            ImGui::Separator();
            if (ImGui::MenuItem("Decelerate Stop", "Space")) m_controller.cmdDecelStop();
            if (ImGui::MenuItem("Emergency Coast Stop", "Esc")) m_controller.cmdCoastStop();
            ImGui::Separator();
            if (ImGui::MenuItem("Reset Fault", "F9")) m_controller.cmdFaultReset();
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("View")) {
            ImGui::TextDisabled("Quick UI Scaling:");
            if (ImGui::MenuItem("100% (Compact)", nullptr, m_settings.uiScale == 1.0f)) applyScale(1.0f);
            if (ImGui::MenuItem("125% (Standard)", nullptr, m_settings.uiScale == 1.25f)) applyScale(1.25f);
            if (ImGui::MenuItem("150% (Recommended 14\")", nullptr, m_settings.uiScale == 1.50f)) applyScale(1.50f);
            if (ImGui::MenuItem("175% (Large)", nullptr, m_settings.uiScale == 1.75f)) applyScale(1.75f);
            if (ImGui::MenuItem("200% (Extra Large)", nullptr, m_settings.uiScale == 2.0f)) applyScale(2.0f);

            ImGui::Separator();
            if (ImGui::BeginMenu("Color Theme")) {
                for (int i = 0; i < Theme::THEME_COUNT; ++i) {
                    bool isCur = (m_settings.themeIdx == i);
                    if (ImGui::MenuItem(Theme::getThemeName(i), nullptr, isCur)) {
                        m_settings.themeIdx = i;
                        applyScale(m_settings.uiScale);
                    }
                }
                ImGui::EndMenu();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Tools")) {
            if (ImGui::MenuItem("Backup Parameters to JSON...")) m_showBackupModal = true;
            if (ImGui::MenuItem("Restore Parameters from File...")) m_showRestoreModal = true;
            ImGui::Separator();
            if (ImGui::MenuItem("RS485 Wiring & Pinout Guide...")) m_showWiringModal = true;
            if (ImGui::MenuItem("Batch Register Scanner...")) m_showScannerModal = true;
            if (ImGui::MenuItem("Settings Configuration...")) m_showSettingsModal = true;
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help")) {
            if (ImGui::MenuItem("GD200A Keypad & Memory Cheat Sheet...")) m_showManualModal = true;
            ImGui::Separator();
            if (ImGui::MenuItem("About GD200A Tester...")) m_showAboutModal = true;
            ImGui::EndMenu();
        }

        // Live text scale slider + Stepper buttons directly on top bar
        float sliderAreaW = ImGui::GetFontSize() * 21.0f;
        ImGui::SameLine((std::max)(ImGui::GetCursorPosX(), ImGui::GetWindowWidth() - sliderAreaW));
        
        ImGui::TextDisabled("Scale:");
        ImGui::SameLine();
        if (ImGui::SmallButton("-##ScaleMinus")) {
            applyScale(m_settings.uiScale - 0.10f);
        }
        ImGui::SameLine();
        ImGui::Text("%.2fx", m_settings.uiScale);
        ImGui::SameLine();
        if (ImGui::SmallButton("+##ScalePlus")) {
            applyScale(m_settings.uiScale + 0.10f);
        }
        ImGui::SameLine();
        ImGui::PushItemWidth(ImGui::GetFontSize() * 4.5f);
        float tempScale = m_settings.uiScale;
        if (ImGui::SliderFloat("##TopScaleSlider", &tempScale, 0.75f, 2.50f, "")) {
            applyScale(tempScale);
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Adjust Font & UI Scaling (0.75x to 2.50x)");
        ImGui::PopItemWidth();

        ImGui::SameLine();
        auto stats = m_controller.getCommStats();
        if (m_controller.isConnected()) {
            ImGui::TextColored(Theme::COLOR_GREEN_RUN, "[%.0fms]", stats.lastResponseTimeMs);
        } else {
            ImGui::TextColored(Theme::COLOR_GRAY_DIM, "[OFF]");
        }

        ImGui::SameLine();
        if (ImGui::SmallButton(" ⚙ ")) {
            m_showSettingsModal = true;
        }

        ImGui::EndMainMenuBar();
    }
}

void AppUI::renderHeaderBar() {
    bool connected = m_controller.isConnected();
    float fontH = ImGui::GetFontSize();

    ImGui::Columns(2, "HeaderColumns", false);
    ImGui::SetColumnWidth(0, fontH * 18.0f);

    // Title / Header
    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "INVT Goodrive200A");
    if (m_fontBold) ImGui::PopFont();

    ImGui::SameLine();
    ImGui::TextDisabled("| RS485");

    // Right Column: Connection controls
    ImGui::NextColumn();

    // Port Combo
    ImGui::PushItemWidth(fontH * 6.5f);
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
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Serial COM Port (USB-to-RS485)");

    ImGui::SameLine();
    if (ImGui::Button("Rescan")) {
        refreshPorts();
    }

    ImGui::SameLine();
    // Baud Combo
    ImGui::PushItemWidth(fontH * 5.8f);
    ImGui::Combo("##BaudCombo", &m_selectedBaudIdx, BAUD_NAMES, IM_ARRAYSIZE(BAUD_NAMES));
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Baud Rate (GD200A Default: 9600 or 19200)");

    ImGui::SameLine();
    // Parity Combo
    ImGui::PushItemWidth(fontH * 7.5f);
    ImGui::Combo("##ParityCombo", &m_selectedParityIdx, PARITY_NAMES, IM_ARRAYSIZE(PARITY_NAMES));
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Parity Setting (P14.02)");

    ImGui::SameLine();
    // Slave ID
    ImGui::PushItemWidth(fontH * 3.2f);
    ImGui::InputInt("##SlaveId", &m_slaveId, 0, 0);
    if (m_slaveId < 1) m_slaveId = 1;
    if (m_slaveId > 247) m_slaveId = 247;
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Slave ID (P14.00, Default: 1)");

    ImGui::SameLine();
    // Connect / Disconnect button
    if (!connected) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.55f, 0.35f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.00f, 0.75f, 0.45f, 1.0f));
        if (ImGui::Button(" Connect ")) {
            SerialConfig cfg;
            cfg.portName = m_availablePorts.empty() ? "COM1" : m_availablePorts[m_selectedPortIdx];
            cfg.baudRate = BAUD_RATES[m_selectedBaudIdx];
            cfg.parity = m_selectedParityIdx;
            cfg.stopBits = (m_selectedStopBitsIdx == 1) ? 2 : 1;
            cfg.rtsToggle = m_rtsToggle;
            cfg.timeoutMs = m_settings.readTimeoutMs;

            m_controller.setSimulationMode(m_simulationMode);
            m_controller.setPollIntervalMs(m_settings.pollIntervalMs);
            m_controller.connect(cfg, (uint8_t)m_slaveId);
        }
        ImGui::PopStyleColor(2);
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.70f, 0.15f, 0.15f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
        if (ImGui::Button(" Disconnect ")) {
            m_controller.disconnect();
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

    float fontH = ImGui::GetFontSize();
    float height = fontH * 2.2f;
    float dotRadius = fontH * 0.32f;
    float dotX = fontH * 1.1f;
    float textX = fontH * 2.2f;

    ImDrawList* drawList = ImGui::GetWindowDrawList();
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float width = ImGui::GetContentRegionAvail().x;

    drawList->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(ImVec4(badgeColor.x, badgeColor.y, badgeColor.z, 0.15f)), 6.0f);
    drawList->AddRect(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(badgeColor), 6.0f, 0, 1.5f);

    // Glowing LED Dot
    ImVec2 dotPos = ImVec2(pos.x + dotX, pos.y + height * 0.5f);
    drawList->AddCircleFilled(dotPos, dotRadius, ImGui::GetColorU32(badgeColor));

    ImGui::SetCursorScreenPos(ImVec2(pos.x + textX, pos.y + (height - fontH) * 0.45f));
    
    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::PushStyleColor(ImGuiCol_Text, badgeColor);
    ImGui::Text("STATUS: %s", statusText);
    ImGui::PopStyleColor();
    if (m_fontBold) ImGui::PopFont();

    if (telemetry.isFaulted) {
        ImGui::SameLine();
        ImGui::TextDisabled("| Code: %d (%s: %s)", telemetry.faultCode, telemetry.faultMnemonic.c_str(), telemetry.faultTitle.c_str());
    } else if (telemetry.isRunning) {
        ImGui::SameLine();
        ImGui::TextDisabled("| Frequency: %.2f Hz | Speed: %d RPM", telemetry.runFreq, telemetry.motorRPM);
    }

    ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + height + ImGui::GetStyle().ItemSpacing.y));
}

void AppUI::renderMetricCard(const char* label, const char* value, const char* unit, const ImVec4& accentColor, const char* sublabel) {
    float fontH = ImGui::GetFontSize();
    float cardHeight = fontH * 5.8f;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.12f, 0.15f, 0.20f, 0.90f));
    ImGui::BeginChild(label, ImVec2(0, cardHeight), true, ImGuiWindowFlags_NoScrollbar);

    // Top Accent line
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 minP = ImGui::GetWindowPos();
    ImVec2 maxP = ImVec2(minP.x + ImGui::GetWindowWidth(), minP.y + 3.0f);
    dl->AddRectFilled(minP, maxP, ImGui::GetColorU32(accentColor));

    ImGui::TextDisabled("%s", label);

    ImGui::PushStyleColor(ImGuiCol_Text, accentColor);
    if (m_fontLarge) {
        ImGui::PushFont(m_fontLarge);
        ImGui::Text("%s", value);
        ImGui::PopFont();
    } else {
        ImGui::SetWindowFontScale(1.4f);
        ImGui::Text("%s", value);
        ImGui::SetWindowFontScale(1.0f);
    }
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

    // 1. Status Banner
    renderStatusBadge(telemetry);

    // 2. Main 2-Panel Layout: Left = Telemetry (52%), Right = Controls (48%)
    if (ImGui::BeginTable("MainDashboardSplit", 2, ImGuiTableFlags_None)) {
        ImGui::TableSetupColumn("TelemetryCol", ImGuiTableColumnFlags_WidthStretch, 0.52f);
        ImGui::TableSetupColumn("ControlsCol", ImGuiTableColumnFlags_WidthStretch, 0.48f);

        ImGui::TableNextRow();

        // -------------------------------------------------------------
        // LEFT COLUMN: TELEMETRY
        // -------------------------------------------------------------
        ImGui::TableNextColumn();

        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "LIVE DRIVE TELEMETRY (0x3000..0x3009)");
        if (m_fontBold) ImGui::PopFont();
        ImGui::Spacing();

        char valBuf[64];

        // 2x3 Grid of Telemetry Cards using a nested Table
        if (ImGui::BeginTable("TelemetryGrid", 2, ImGuiTableFlags_None)) {
            ImGui::TableSetupColumn("GridCol1", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("GridCol2", ImGuiTableColumnFlags_WidthStretch);

            // Row 1: Operating Frequency & Motor Speed
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            snprintf(valBuf, sizeof(valBuf), "%.2f", telemetry.runFreq);
            char subFreq[64];
            snprintf(subFreq, sizeof(subFreq), "Set: %.2f Hz", telemetry.setFreq);
            renderMetricCard("OPERATING FREQUENCY", valBuf, "Hz", Theme::COLOR_GREEN_RUN, subFreq);

            ImGui::TableNextColumn();
            int calculatedRPM = (telemetry.motorRPM > 0) ? telemetry.motorRPM : (int)(telemetry.runFreq * (120.0f / (float)m_settings.motorPoles) * 0.96f);
            snprintf(valBuf, sizeof(valBuf), "%d", calculatedRPM);
            char subPoles[64];
            snprintf(subPoles, sizeof(subPoles), "%d-Pole Motor (%d RPM Base)", m_settings.motorPoles, (int)(m_settings.motorRatedFreq * 120.0f / m_settings.motorPoles));
            renderMetricCard("MOTOR SPEED", valBuf, "RPM", Theme::COLOR_CYAN_ACCENT, subPoles);

            // Row 2: Current & Output Voltage
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            snprintf(valBuf, sizeof(valBuf), "%.1f", telemetry.outputCurrent);
            renderMetricCard("OUTPUT CURRENT", valBuf, "A", Theme::COLOR_AMBER_STOP, "Motor Phase Current");

            ImGui::TableNextColumn();
            snprintf(valBuf, sizeof(valBuf), "%.0f", telemetry.outputVoltage);
            renderMetricCard("OUTPUT VOLTAGE", valBuf, "V AC", ImVec4(0.85f, 0.40f, 1.00f, 1.0f), "V/f Inverter Output");

            // Row 3: DC Bus Voltage & Power
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            snprintf(valBuf, sizeof(valBuf), "%.1f", telemetry.busVoltage);
            renderMetricCard("DC BUS VOLTAGE", valBuf, "V DC", ImVec4(0.20f, 0.80f, 1.00f, 1.0f), "Capacitor Bank (~540V)");

            ImGui::TableNextColumn();
            snprintf(valBuf, sizeof(valBuf), "%+.1f", telemetry.outputPower);
            char subPower[64];
            float ratedKw = m_settings.motorRatedPowerKw;
            float actualKw = (telemetry.outputPower / 100.0f) * ratedKw;
            snprintf(subPower, sizeof(subPower), "%.2f kW (Rated: %.1fkW) | Trq: %+.1f%%", actualKw, ratedKw, telemetry.outputTorque);
            renderMetricCard("OUTPUT POWER", valBuf, "%", Theme::COLOR_GREEN_RUN, subPower);

            ImGui::EndTable();
        }

        // Link Health text
        ImGui::Spacing();
        ImGui::TextDisabled("RS485 Link: TX: %d | RX: %d | Timeouts: %d | CRC Errs: %d | Latency: %.1f ms",
            stats.txCount, stats.rxCount, stats.timeoutCount, stats.crcErrorCount, stats.lastResponseTimeMs);

        // -------------------------------------------------------------
        // RIGHT COLUMN: DRIVE CONTROLS (WRITE)
        // -------------------------------------------------------------
        ImGui::TableNextColumn();

        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "DRIVE CONTROL PANEL (0x2000 & 0x2001)");
        if (m_fontBold) ImGui::PopFont();
        ImGui::Spacing();

        float btnWidth = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
        float btnHeight = ImGui::GetFrameHeight() * 1.55f;

        // START FORWARD (F5)
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.05f, 0.50f, 0.25f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.10f, 0.65f, 0.35f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.02f, 0.40f, 0.20f, 1.00f));
        if (ImGui::Button(" RUN FORWARD [F5] ", ImVec2(btnWidth, btnHeight))) {
            m_controller.cmdStartForward();
        }
        ImGui::PopStyleColor(3);

        ImGui::SameLine();

        // START REVERSE (F6)
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.00f, 0.40f, 0.55f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.00f, 0.55f, 0.70f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.00f, 0.30f, 0.45f, 1.00f));
        if (ImGui::Button(" RUN REVERSE [F6] ", ImVec2(btnWidth, btnHeight))) {
            m_controller.cmdStartReverse();
        }
        ImGui::PopStyleColor(3);

        ImGui::Spacing();

        // DECEL STOP (Space)
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.60f, 0.45f, 0.00f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.75f, 0.55f, 0.00f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.50f, 0.35f, 0.00f, 1.00f));
        if (ImGui::Button(" DECEL STOP [Space] ", ImVec2(btnWidth, btnHeight))) {
            m_controller.cmdDecelStop();
        }
        ImGui::PopStyleColor(3);

        ImGui::SameLine();

        // COAST STOP / EMERGENCY STOP (Esc)
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.12f, 0.15f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.90f, 0.20f, 0.25f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.60f, 0.08f, 0.10f, 1.00f));
        if (ImGui::Button(" COAST STOP [Esc] ", ImVec2(btnWidth, btnHeight))) {
            m_controller.cmdCoastStop();
        }
        ImGui::PopStyleColor(3);

        ImGui::Spacing();

        // FAULT RESET (F9)
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.40f, 0.20f, 0.60f, 1.00f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.55f, 0.30f, 0.75f, 1.00f));
        if (ImGui::Button(" RESET FAULT [F9] ", ImVec2(ImGui::GetContentRegionAvail().x, btnHeight * 0.9f))) {
            m_controller.cmdFaultReset();
        }
        ImGui::PopStyleColor(2);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // Frequency Setpoint Slider
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "SET FREQUENCY (REGISTER 0x2001)");
        if (m_fontBold) ImGui::PopFont();
        ImGui::Spacing();

        float numInputW = ImGui::GetFontSize() * 7.5f;
        ImGui::PushItemWidth(ImGui::GetContentRegionAvail().x - numInputW - ImGui::GetStyle().ItemSpacing.x);
        bool sliderChanged = ImGui::SliderFloat("##FreqSlider", &m_targetFreqHz, 0.0f, m_settings.motorMaxFreq, "%.2f Hz");
        ImGui::PopItemWidth();

        ImGui::SameLine();
        ImGui::PushItemWidth(numInputW);
        bool inputChanged = ImGui::InputFloat("##FreqInput", &m_targetFreqHz, 0.5f, 5.0f, "%.2f");
        ImGui::PopItemWidth();

        if (m_targetFreqHz < 0.0f) m_targetFreqHz = 0.0f;
        if (m_targetFreqHz > m_settings.motorMaxFreq) m_targetFreqHz = m_settings.motorMaxFreq;

        // Presets
        ImGui::TextDisabled("Quick Presets:");
        ImGui::SameLine();
        float presetBtnW = ImGui::GetFontSize() * 3.6f;
        if (ImGui::Button("0 Hz", ImVec2(presetBtnW, 0))) { m_targetFreqHz = 0.0f; m_controller.cmdSetFrequencyHz(0.0f, m_settings.motorMaxFreq, m_settings.freqScalingMode, m_settings.freqOffsetHz); }
        ImGui::SameLine();
        if (ImGui::Button("10 Hz", ImVec2(presetBtnW, 0))) { m_targetFreqHz = 10.0f; m_controller.cmdSetFrequencyHz(10.0f, m_settings.motorMaxFreq, m_settings.freqScalingMode, m_settings.freqOffsetHz); }
        ImGui::SameLine();
        if (ImGui::Button("25 Hz", ImVec2(presetBtnW, 0))) { m_targetFreqHz = 25.0f; m_controller.cmdSetFrequencyHz(25.0f, m_settings.motorMaxFreq, m_settings.freqScalingMode, m_settings.freqOffsetHz); }
        ImGui::SameLine();
        if (ImGui::Button("40 Hz", ImVec2(presetBtnW, 0))) { m_targetFreqHz = 40.0f; m_controller.cmdSetFrequencyHz(40.0f, m_settings.motorMaxFreq, m_settings.freqScalingMode, m_settings.freqOffsetHz); }
        ImGui::SameLine();
        if (ImGui::Button("50 Hz", ImVec2(presetBtnW, 0))) { m_targetFreqHz = 50.0f; m_controller.cmdSetFrequencyHz(50.0f, m_settings.motorMaxFreq, m_settings.freqScalingMode, m_settings.freqOffsetHz); }

        ImGui::Spacing();

        ImGui::Checkbox("Auto-apply when slider moves", &m_autoApplyFreq);
        ImGui::SameLine();

        if (ImGui::Button(" APPLY FREQUENCY (0x2001) ", ImVec2(0, 0)) || ((sliderChanged || inputChanged) && m_autoApplyFreq)) {
            m_controller.cmdSetFrequencyHz(m_targetFreqHz, m_settings.motorMaxFreq, m_settings.freqScalingMode, m_settings.freqOffsetHz);
            m_lastSentFreq = m_targetFreqHz;
        }

        ImGui::Spacing();

        uint16_t rawTx = 0;
        float effHz = m_targetFreqHz + m_settings.freqOffsetHz;
        if (m_settings.freqScalingMode == 0) {
            float r = (m_settings.motorMaxFreq > 0.0f) ? (effHz / m_settings.motorMaxFreq) : 0.0f;
            rawTx = (uint16_t)(std::clamp(r, 0.0f, 1.0f) * 10000.0f + 0.5f);
        } else {
            rawTx = (uint16_t)(std::clamp(effHz, 0.0f, m_settings.motorMaxFreq) * 100.0f + 0.5f);
        }

        ImGui::TextDisabled("Modbus 0x2001 Transmitted: %u (0x%04X) | Mode: %s %s",
            rawTx, rawTx,
            (m_settings.freqScalingMode == 0) ? "0..10000 (0.00%..100.00% of P00.03)" : "0..5000 (0.01 Hz Direct)",
            (std::abs(m_settings.freqOffsetHz) > 0.001f) ? "(Offset Active)" : "");

        ImGui::TextDisabled("Note: Ensure P00.01=2 (Modbus Run) and P00.06/P00.07=8 or 2 (Modbus Freq) on keypad.");

        ImGui::EndTable();
    }
}

// -------------------------------------------------------------
// PARAMETER MANAGER (P00 - P14) TAB
// -------------------------------------------------------------

void AppUI::renderParameterManagerTab() {
    float fontH = ImGui::GetFontSize();
    const auto& allParams = GD200AParameterDB::getAllParameters();
    auto groupNames = GD200AParameterDB::getGroupNames();

    // 1. Top Action Toolbar
    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "GD200A PARAMETER EXPLORER & FLASH EEPROM MANAGER");
    if (m_fontBold) ImGui::PopFont();
    ImGui::Spacing();

    // Group Filter Selector
    ImGui::PushItemWidth(fontH * 14.0f);
    if (ImGui::BeginCombo("##ParamGroupCombo", groupNames[m_selectedParamGroupIdx].c_str())) {
        for (int i = 0; i < (int)groupNames.size(); ++i) {
            bool isSel = (m_selectedParamGroupIdx == i);
            if (ImGui::Selectable(groupNames[i].c_str(), isSel)) {
                m_selectedParamGroupIdx = i;
            }
            if (isSel) ImGui::SetItemDefaultFocus();
        }
        ImGui::EndCombo();
    }
    ImGui::PopItemWidth();

    ImGui::SameLine();
    // Search Box
    ImGui::PushItemWidth(fontH * 10.0f);
    ImGui::InputTextWithHint("##ParamSearch", "Search parameters...", m_paramSearchText, sizeof(m_paramSearchText));
    ImGui::PopItemWidth();

    ImGui::SameLine();
    // Action: Read Current Group
    if (ImGui::Button(" ⚡ Read Group ")) {
        std::vector<uint16_t> addrsToScan;
        for (const auto& p : allParams) {
            if (m_selectedParamGroupIdx == 0 || groupNames[m_selectedParamGroupIdx].find(p.groupName) != std::string::npos) {
                addrsToScan.push_back(p.address);
            }
        }
        m_controller.startBatchScan(addrsToScan);
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Scan and read all parameters in the currently selected group over RS485");

    ImGui::SameLine();
    // Action: Read All Parameters
    if (ImGui::Button(" ⚡ Read All (Full Scan) ")) {
        std::vector<uint16_t> addrsToScan;
        for (const auto& p : allParams) {
            addrsToScan.push_back(p.address);
        }
        m_controller.startBatchScan(addrsToScan);
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Comprehensive full scan of all GD200A functional parameters");

    ImGui::SameLine();
    if (m_controller.isScanning()) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.7f, 0.2f, 0.2f, 1.0f));
        if (ImGui::Button(" ⏹ Cancel Scan ")) {
            m_controller.cancelBatchScan();
        }
        ImGui::PopStyleColor();
    } else {
        // Backup / Restore buttons
        if (ImGui::Button(" 💾 Backup... ")) {
            m_showBackupModal = true;
        }
        ImGui::SameLine();
        if (ImGui::Button(" 📂 Restore... ")) {
            m_showRestoreModal = true;
        }
    }

    // Live Progress Bar when scanning
    if (m_controller.isScanning()) {
        ImGui::Spacing();
        float progress = m_controller.getScanProgress();
        char overlay[128];
        snprintf(overlay, sizeof(overlay), "%.0f%% - %s", progress * 100.0f, m_controller.getScanStatusText().c_str());
        ImGui::ProgressBar(progress, ImVec2(-1, fontH * 1.5f), overlay);
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    // 2. Two-Pane Split Layout (Left: Table 68%, Right: Detail Inspector 32%)
    if (ImGui::BeginTable("ParamManagerSplit", 2, ImGuiTableFlags_None)) {
        ImGui::TableSetupColumn("ParamTableCol", ImGuiTableColumnFlags_WidthStretch, 0.66f);
        ImGui::TableSetupColumn("InspectorCol", ImGuiTableColumnFlags_WidthStretch, 0.34f);
        ImGui::TableNextRow();

        // -------------------------------------------------------------
        // LEFT PANE: PARAMETERS TABLE
        // -------------------------------------------------------------
        ImGui::TableNextColumn();

        std::string searchLower = m_paramSearchText;
        std::transform(searchLower.begin(), searchLower.end(), searchLower.begin(), [](unsigned char c) { return (char)::tolower(c); });

        if (ImGui::BeginTable("ParamsTable", 6, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, -1))) {
            ImGui::TableSetupColumn("Code", ImGuiTableColumnFlags_WidthFixed, fontH * 4.8f);
            ImGui::TableSetupColumn("Addr", ImGuiTableColumnFlags_WidthFixed, fontH * 4.4f);
            ImGui::TableSetupColumn("Parameter Name", ImGuiTableColumnFlags_WidthStretch, 0.35f);
            ImGui::TableSetupColumn("VFD Value", ImGuiTableColumnFlags_WidthStretch, 0.25f);
            ImGui::TableSetupColumn("Edit / Set", ImGuiTableColumnFlags_WidthStretch, 0.30f);
            ImGui::TableSetupColumn("Actions", ImGuiTableColumnFlags_WidthFixed, fontH * 8.5f);
            ImGui::TableHeadersRow();

            for (const auto& p : allParams) {
                // Group filtering
                if (m_selectedParamGroupIdx > 0 && groupNames[m_selectedParamGroupIdx].find(p.groupName) == std::string::npos) {
                    continue;
                }

                // Search filtering
                if (!searchLower.empty()) {
                    std::string codeLow = p.code;
                    std::string nameLow = p.name;
                    std::transform(codeLow.begin(), codeLow.end(), codeLow.begin(), [](unsigned char c) { return (char)::tolower(c); });
                    std::transform(nameLow.begin(), nameLow.end(), nameLow.begin(), [](unsigned char c) { return (char)::tolower(c); });
                    if (codeLow.find(searchLower) == std::string::npos && nameLow.find(searchLower) == std::string::npos) {
                        continue;
                    }
                }

                bool isRead = false;
                uint16_t rawVal = m_controller.getCachedParamValue(p.address, &isRead);
                bool isSelected = (m_selectedParamAddr == p.address);

                ImGui::TableNextRow();

                // Highlight selected row background cleanly without mouse hit-box interference
                if (isSelected) {
                    ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ImGui::GetColorU32(ImVec4(0.0f, 0.45f, 0.70f, 0.30f)));
                }

                ImGui::PushID((int)p.address);

                // Column 1: Code (Click to inspect)
                ImGui::TableNextColumn();
                if (ImGui::Selectable(p.code.c_str(), isSelected, ImGuiSelectableFlags_None)) {
                    m_selectedParamAddr = p.address;
                }

                // Column 2: Address
                ImGui::TableNextColumn();
                ImGui::TextDisabled("0x%04X", p.address);

                // Column 3: Name (Click to inspect)
                ImGui::TableNextColumn();
                if (ImGui::Selectable(p.name.c_str(), isSelected, ImGuiSelectableFlags_None)) {
                    m_selectedParamAddr = p.address;
                }

                // Column 4: Current VFD Value
                ImGui::TableNextColumn();
                if (isRead) {
                    ImGui::TextColored(Theme::COLOR_GREEN_RUN, "%s", p.formatValue(rawVal).c_str());
                } else {
                    ImGui::TextDisabled("Unread");
                }

                // Column 5: Edit / Set Widget
                ImGui::TableNextColumn();
                if (p.isReadOnly) {
                    ImGui::TextDisabled("[Read Only]");
                } else if (!p.options.empty()) {
                    // Enum combo box
                    int curOptVal = (int)m_paramEditValues[p.address];
                    const char* preview = "Select...";
                    for (const auto& opt : p.options) {
                        if (opt.value == curOptVal) { preview = opt.label.c_str(); break; }
                    }
                    ImGui::PushItemWidth(-1);
                    if (ImGui::BeginCombo("##OptCombo", preview)) {
                        for (const auto& opt : p.options) {
                            bool isOptSel = (opt.value == curOptVal);
                            if (ImGui::Selectable(opt.label.c_str(), isOptSel)) {
                                m_paramEditValues[p.address] = (float)opt.value;
                            }
                            if (isOptSel) ImGui::SetItemDefaultFocus();
                        }
                        ImGui::EndCombo();
                    }
                    ImGui::PopItemWidth();
                } else {
                    // Numeric input box
                    ImGui::PushItemWidth(-1);
                    float curVal = m_paramEditValues[p.address];
                    if (ImGui::InputFloat("##NumInput", &curVal, p.scale, p.scale * 10.0f, (p.decimals == 2) ? "%.2f" : ((p.decimals == 1) ? "%.1f" : "%.0f"))) {
                        if (curVal < p.minVal) curVal = p.minVal;
                        if (curVal > p.maxVal) curVal = p.maxVal;
                        m_paramEditValues[p.address] = curVal;
                    }
                    ImGui::PopItemWidth();
                }

                // Column 6: Actions (Write EEPROM / Read)
                ImGui::TableNextColumn();
                if (ImGui::SmallButton(" Read ")) {
                    m_controller.readParameter(p.address);
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Read this single parameter from VFD");

                if (!p.isReadOnly) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton(" Write ")) {
                        uint16_t toWrite = p.toRawValue(m_paramEditValues[p.address]);
                        m_controller.writeParameter(p.address, toWrite, true);
                    }
                    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Write and save to permanent EEPROM Flash");
                }

                ImGui::PopID();
            }
            ImGui::EndTable();
        }

        // -------------------------------------------------------------
        // RIGHT PANE: PARAMETER DETAIL INSPECTOR
        // -------------------------------------------------------------
        ImGui::TableNextColumn();

        const ParameterDef* selDef = GD200AParameterDB::findByAddress(m_selectedParamAddr);
        if (!selDef) selDef = &allParams[0];

        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.10f, 0.13f, 0.18f, 0.95f));
        ImGui::BeginChild("ParamInspectorPanel", ImVec2(0, -1), true);

        // Header
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "%s: %s", selDef->code.c_str(), selDef->name.c_str());
        if (m_fontBold) ImGui::PopFont();
        ImGui::Separator();
        ImGui::Spacing();

        // Address & Range Metrics
        ImGui::TextDisabled("Modbus Register:");
        ImGui::SameLine();
        ImGui::Text("0x%04X (%u Decimal)", selDef->address, selDef->address);

        ImGui::TextDisabled("Setting Range:");
        ImGui::SameLine();
        if (selDef->options.empty()) {
            ImGui::Text("%.2f to %.2f %s", selDef->minVal, selDef->maxVal, selDef->unit.c_str());
        } else {
            ImGui::Text("0 to %d (Enumerated)", (int)selDef->options.size() - 1);
        }

        ImGui::TextDisabled("Factory Default:");
        ImGui::SameLine();
        ImGui::TextColored(Theme::COLOR_AMBER_STOP, "%s", selDef->formatValue(selDef->toRawValue(selDef->defaultVal)).c_str());

        bool isRead = false;
        uint16_t currentRaw = m_controller.getCachedParamValue(selDef->address, &isRead);
        ImGui::TextDisabled("Current VFD Value:");
        ImGui::SameLine();
        if (isRead) {
            ImGui::TextColored(Theme::COLOR_GREEN_RUN, "%s (Raw: 0x%04X / %u)", selDef->formatValue(currentRaw).c_str(), currentRaw, currentRaw);
        } else {
            ImGui::TextDisabled("Not Read Yet");
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // Operational Description
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Operational Details & Function:");
        if (m_fontBold) ImGui::PopFont();
        ImGui::Spacing();

        ImGui::TextWrapped("%s", selDef->description.c_str());

        // Option Breakdown Table for enumerated parameters
        if (!selDef->options.empty()) {
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            if (m_fontBold) ImGui::PushFont(m_fontBold);
            ImGui::TextColored(Theme::COLOR_AMBER_STOP, "Valid Setting Choices:");
            if (m_fontBold) ImGui::PopFont();
            ImGui::Spacing();

            if (ImGui::BeginTable("OptionDetailsTable", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("Val", ImGuiTableColumnFlags_WidthFixed, fontH * 2.5f);
                ImGui::TableSetupColumn("Option Label", ImGuiTableColumnFlags_WidthFixed, fontH * 8.5f);
                ImGui::TableSetupColumn("Description / Function", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableHeadersRow();

                for (const auto& opt : selDef->options) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::Text("%d", opt.value);
                    ImGui::TableNextColumn();
                    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "%s", opt.label.c_str());
                    ImGui::TableNextColumn();
                    ImGui::TextWrapped("%s", opt.description.c_str());
                }
                ImGui::EndTable();
            }
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // Quick Action Buttons
        if (!selDef->isReadOnly) {
            if (ImGui::Button(" 💾 Save to EEPROM (Permanent) ")) {
                uint16_t toWrite = selDef->toRawValue(m_paramEditValues[selDef->address]);
                m_controller.writeParameter(selDef->address, toWrite, true);
            }
            ImGui::SameLine();
            if (ImGui::Button(" ⚡ Test in RAM (Temporary) ")) {
                uint16_t toWrite = selDef->toRawValue(m_paramEditValues[selDef->address]);
                m_controller.writeParameter(selDef->address, toWrite, false);
            }
            ImGui::Spacing();
            if (ImGui::Button(" Reset to Factory Default ")) {
                m_paramEditValues[selDef->address] = selDef->defaultVal;
            }
        }

        ImGui::EndChild();
        ImGui::PopStyleColor();

        ImGui::EndTable();
    }
}

void AppUI::renderWaveformTab() {
    RollingHistory history;
    m_controller.getHistory(history);

    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "REAL-TIME TELEMETRY WAVEFORM OSCILLOSCOPE");
    if (m_fontBold) ImGui::PopFont();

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
    float fontH = ImGui::GetFontSize();

    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "FAULT DIAGNOSTICS & RESOLUTION ADVISOR");
    if (m_fontBold) ImGui::PopFont();
    ImGui::Spacing();

    // Active Fault Card
    ImGui::PushStyleColor(ImGuiCol_ChildBg, telemetry.isFaulted ? ImVec4(0.25f, 0.08f, 0.08f, 0.9f) : ImVec4(0.08f, 0.18f, 0.12f, 0.9f));
    ImGui::BeginChild("ActiveFaultPanel", ImVec2(0, fontH * 8.0f), true);

    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::Text("CURRENT FAULT STATUS: %s (Code %d / Parameter P07.27)", telemetry.faultMnemonic.c_str(), telemetry.faultCode);
    if (m_fontBold) ImGui::PopFont();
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

    // Fault Code Directory Table
    ImGui::Spacing();
    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "GD200A Complete Fault Code Knowledge Base");
    if (m_fontBold) ImGui::PopFont();

    const auto& faultTable = GD200A::getFaultTable();
    if (ImGui::BeginTable("FaultDictTable", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, fontH * 16.0f))) {
        ImGui::TableSetupColumn("Code", ImGuiTableColumnFlags_WidthFixed, fontH * 3.2f);
        ImGui::TableSetupColumn("Code Name", ImGuiTableColumnFlags_WidthFixed, fontH * 5.5f);
        ImGui::TableSetupColumn("Fault Description", ImGuiTableColumnFlags_WidthFixed, fontH * 14.0f);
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
}

void AppUI::renderPacketSnifferTab() {
    auto logs = m_controller.getPacketLogs(200);
    float fontH = ImGui::GetFontSize();

    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "MODBUS RTU HEX PACKET INSPECTOR");
    if (m_fontBold) ImGui::PopFont();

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
        ImGui::TableSetupColumn("Time (s)", ImGuiTableColumnFlags_WidthFixed, fontH * 5.5f);
        ImGui::TableSetupColumn("Dir", ImGuiTableColumnFlags_WidthFixed, fontH * 3.5f);
        ImGui::TableSetupColumn("Hex Frame Data", ImGuiTableColumnFlags_WidthFixed, fontH * 22.0f);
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
            if (m_fontMono) ImGui::PushFont(m_fontMono);
            ImGui::TextUnformatted(entry.hexData.c_str());
            if (m_fontMono) ImGui::PopFont();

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
    float fontH = ImGui::GetFontSize();
    if (m_fontBold) ImGui::PushFont(m_fontBold);
    ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "ARBITRARY MODBUS REGISTER READ / WRITE TOOL");
    if (m_fontBold) ImGui::PopFont();
    ImGui::TextDisabled("Allows manual reading and writing of any GD200A parameter (P00-P20 group or 0x2000/0x3000 series).");
    ImGui::Spacing();

    ImGui::PushItemWidth(fontH * 8.5f);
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
    if (ImGui::Button(" READ REGISTER (FC 0x03) ")) {
        m_controller.readCustomRegister(addr);
    }

    ImGui::SameLine();

    // Write Button
    if (ImGui::Button(" WRITE REGISTER (FC 0x06) ")) {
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

// -------------------------------------------------------------
// BACKUP & RESTORE MODALS
// -------------------------------------------------------------

void AppUI::renderBackupModal() {
    float fontH = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(fontH * 32.0f, fontH * 16.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Backup Parameters to File 💾", &m_showBackupModal)) {
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Export GD200A Parameter Snapshot to JSON");
        if (m_fontBold) ImGui::PopFont();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Text("File Destination Path:");
        ImGui::PushItemWidth(-1);
        ImGui::InputText("##BackupFilePath", m_backupFilePath, sizeof(m_backupFilePath));
        ImGui::PopItemWidth();

        ImGui::Spacing();
        auto cache = m_controller.getAllCachedParams();
        ImGui::TextDisabled("Currently cached parameters in memory: %zu", cache.size());
        if (cache.empty()) {
            ImGui::TextColored(Theme::COLOR_AMBER_STOP, "Notice: Perform a parameter scan before saving.");
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button(" Save Backup JSON ", ImVec2(140.0f, 0))) {
            std::string err;
            if (m_controller.saveBackupToFile(m_backupFilePath, err)) {
                m_paramStatusMsg = "Backup saved successfully to " + std::string(m_backupFilePath);
                m_showBackupModal = false;
            } else {
                m_paramStatusMsg = "Error: " + err;
            }
        }

        ImGui::SameLine();
        if (ImGui::Button(" Cancel ")) {
            m_showBackupModal = false;
        }

        if (!m_paramStatusMsg.empty()) {
            ImGui::Spacing();
            ImGui::TextColored(Theme::COLOR_GREEN_RUN, "%s", m_paramStatusMsg.c_str());
        }
    }
    ImGui::End();
}

void AppUI::renderRestoreModal() {
    float fontH = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(fontH * 36.0f, fontH * 22.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Restore Parameters from File 📂", &m_showRestoreModal)) {
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Upload & Flash Saved Profile into GD200A");
        if (m_fontBold) ImGui::PopFont();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Text("Source Backup File Path:");
        ImGui::PushItemWidth(-1);
        ImGui::InputText("##RestoreFilePath", m_restoreFilePath, sizeof(m_restoreFilePath));
        ImGui::PopItemWidth();

        ImGui::Spacing();
        if (ImGui::Button(" Load & Verify File ")) {
            m_restoreErrorMsg.clear();
            m_controller.loadBackupFromFile(m_restoreFilePath, m_loadedRestoreParams, m_restoreStatusNotes, m_restoreErrorMsg);
        }

        if (!m_restoreErrorMsg.empty()) {
            ImGui::TextColored(Theme::COLOR_RED_ESTOP, "%s", m_restoreErrorMsg.c_str());
        } else if (!m_loadedRestoreParams.empty()) {
            ImGui::TextColored(Theme::COLOR_GREEN_RUN, "%s", m_restoreStatusNotes.c_str());

            ImGui::Spacing();
            ImGui::Checkbox("Permanent Save to EEPROM (Retained after Power-Off)", &m_restoreEeprom);

            ImGui::Spacing();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.55f, 0.35f, 1.0f));
            if (ImGui::Button(" ⚡ Flash All Loaded Parameters to VFD ", ImVec2(-1, fontH * 2.2f))) {
                m_controller.applyBatchRestore(m_loadedRestoreParams, m_restoreEeprom);
                m_showRestoreModal = false;
            }
            ImGui::PopStyleColor();
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        if (ImGui::Button(" Close ")) m_showRestoreModal = false;
    }
    ImGui::End();
}

// -------------------------------------------------------------
// OTHER MODALS & CONFIGURATION DIALOGS
// -------------------------------------------------------------

void AppUI::renderSettingsModal() {
    float fontH = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(fontH * 36.0f, fontH * 28.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Settings & Configuration ⚙", &m_showSettingsModal, ImGuiWindowFlags_NoCollapse)) {
        if (ImGui::BeginTabBar("SettingsTabBar")) {
            // Tab 1: Display & Scaling
            if (ImGui::BeginTabItem("Display & Scaling")) {
                ImGui::Spacing();
                ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Continuous Text & UI Scaling Slider (0.75x to 2.50x):");
                ImGui::Spacing();

                float currentScale = m_settings.uiScale;
                if (ImGui::SliderFloat("Scale Slider", &currentScale, 0.75f, 2.50f, "%.2fx")) {
                    applyScale(currentScale);
                }
                
                ImGui::Spacing();
                ImGui::TextDisabled("Quick Presets (or drag slider continuously above):");
                if (ImGui::Button("1.00x (Compact)")) applyScale(1.00f);
                ImGui::SameLine();
                if (ImGui::Button("1.25x (Default)")) applyScale(1.25f);
                ImGui::SameLine();
                if (ImGui::Button("1.50x (Recommended 14\")")) applyScale(1.50f);
                ImGui::SameLine();
                if (ImGui::Button("1.75x (Large)")) applyScale(1.75f);
                ImGui::SameLine();
                if (ImGui::Button("2.00x (Extra Large)")) applyScale(2.00f);

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Color Theme:");
                const char* themeNames[] = { "Cyber Obsidian (Neon Cyan)", "Slate Industrial (Deep Navy)", "High-Contrast SCADA (Black/Yellow)", "Amber Monochromatic (Industrial CRT)" };
                if (ImGui::Combo("Active Theme", &m_settings.themeIdx, themeNames, IM_ARRAYSIZE(themeNames))) {
                    applyScale(m_settings.uiScale);
                }

                ImGui::Spacing();
                ImGui::SliderFloat("Scope Time Window", &m_plotHistoryWindow, 10.0f, 120.0f, "%.0f seconds");

                ImGui::EndTabItem();
            }

            // Tab 2: Modbus & Communication
            if (ImGui::BeginTabItem("Communication & Modbus")) {
                ImGui::Spacing();
                ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Modbus RTU Polling & Timing:");
                ImGui::Spacing();

                int oldPoll = m_settings.pollIntervalMs;
                ImGui::SliderInt("Telemetry Poll Interval", &m_settings.pollIntervalMs, 20, 500, "%d ms");
                if (oldPoll != m_settings.pollIntervalMs) {
                    m_controller.setPollIntervalMs(m_settings.pollIntervalMs);
                }
                ImGui::TextDisabled("Lower values give smoother 60fps graph updates; 50-100ms recommended for RS485.");

                ImGui::Spacing();
                ImGui::SliderInt("Serial Read Timeout", &m_settings.readTimeoutMs, 50, 1000, "%d ms");

                ImGui::Spacing();
                ImGui::Checkbox("RTS Flow Control Toggle (for manual MAX485 DE/RE pins)", &m_rtsToggle);
                ImGui::Checkbox("Auto-reconnect if line drops", &m_settings.autoReconnect);

                ImGui::EndTabItem();
            }

            // Tab 3: Motor & Drive Limits
            if (ImGui::BeginTabItem("Motor & Drive Limits")) {
                ImGui::Spacing();
                ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Motor Nameplate & Speed Parameters:");
                ImGui::Spacing();

                const char* poleOptions[] = { "2-Pole (3000 RPM @ 50Hz / 3600 RPM @ 60Hz)", "4-Pole (1500 RPM @ 50Hz / 1800 RPM @ 60Hz)", "6-Pole (1000 RPM @ 50Hz / 1200 RPM @ 60Hz)", "8-Pole (750 RPM @ 50Hz / 900 RPM @ 60Hz)" };
                int poleIdx = (m_settings.motorPoles == 2) ? 0 : (m_settings.motorPoles == 4) ? 1 : (m_settings.motorPoles == 6) ? 2 : 3;
                if (ImGui::Combo("Motor Poles", &poleIdx, poleOptions, IM_ARRAYSIZE(poleOptions))) {
                    if (poleIdx == 0) m_settings.motorPoles = 2;
                    else if (poleIdx == 1) m_settings.motorPoles = 4;
                    else if (poleIdx == 2) m_settings.motorPoles = 6;
                    else m_settings.motorPoles = 8;
                }

                ImGui::SliderFloat("Base Motor Frequency", &m_settings.motorRatedFreq, 40.0f, 100.0f, "%.1f Hz");
                ImGui::SliderFloat("Max Frequency Limit (P00.03)", &m_settings.motorMaxFreq, 10.0f, 120.0f, "%.1f Hz");
                ImGui::SliderFloat("Rated Motor Power (P02.01)", &m_settings.motorRatedPowerKw, 0.1f, 250.0f, "%.1f kW");

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::Spacing();

                ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Modbus Frequency (0x2001) Scaling & Calibration:");
                ImGui::Spacing();

                const char* freqModes[] = {
                    "Mode A: 0..10000 = 0.00%..100.00% of P00.03 (GD200A Standard)",
                    "Mode B: 0.01 Hz Direct (0..5000 = 0.00..50.00 Hz)"
                };
                ImGui::Combo("0x2001 Modbus Scaling", &m_settings.freqScalingMode, freqModes, IM_ARRAYSIZE(freqModes));

                ImGui::SliderFloat("Frequency Calibration Offset", &m_settings.freqOffsetHz, -5.0f, +5.0f, "%+.2f Hz");
                ImGui::SameLine();
                if (ImGui::SmallButton(" Reset to 0 ")) m_settings.freqOffsetHz = 0.0f;
                ImGui::TextDisabled("Compensates for fixed frequency offset between software and inverter display.");

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::TextDisabled("Theoretical Sync Speed: %.0f RPM | Rated Speed with ~3%% Slip: %.0f RPM",
                    m_settings.motorRatedFreq * (120.0f / (float)m_settings.motorPoles),
                    m_settings.motorRatedFreq * (120.0f / (float)m_settings.motorPoles) * 0.97f);

                ImGui::EndTabItem();
            }

            // Tab 4: Alarms & Safety
            if (ImGui::BeginTabItem("Alarms & Safety")) {
                ImGui::Spacing();
                ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Alarm Notification Settings:");
                ImGui::Spacing();

                ImGui::Checkbox("Flashing Red Status Badge on Fault Trip", &m_settings.flashOnTrip);
                ImGui::Spacing();
                ImGui::TextDisabled("When the drive trips, the status ribbon and diagnostics tab will highlight the fault code with troubleshooting remedies.");

                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Button(" Close Settings ")) {
            m_showSettingsModal = false;
        }
    }
    ImGui::End();
}

void AppUI::renderWiringDiagramModal() {
    float fontH = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(fontH * 38.0f, fontH * 28.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("RS485 Hardware Wiring & Pinout Guide", &m_showWiringModal)) {
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Connection Schematics for INVT GD200A");
        if (m_fontBold) ImGui::PopFont();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Text("Option A: Direct USB-to-RS485 Converter Dongle (Recommended):");
        if (m_fontMono) ImGui::PushFont(m_fontMono);
        ImGui::TextColored(Theme::COLOR_GREEN_RUN, 
            "  [ PC USB Port ]\n"
            "         │\n"
            "  [ USB-to-RS485 Dongle ] (CH340 / FT232 / CP2102)\n"
            "         ├── Terminal A (D+)  ─────────────►  VFD Terminal: 485+\n"
            "         ├── Terminal B (D-)  ─────────────►  VFD Terminal: 485-\n"
            "         └── GND / Shield     ─────────────►  VFD Terminal: PE / Ground\n"
        );
        if (m_fontMono) ImGui::PopFont();

        ImGui::Spacing();
        ImGui::Text("Option B: MAX485 Board + TTL-to-USB Converter:");
        if (m_fontMono) ImGui::PushFont(m_fontMono);
        ImGui::TextColored(Theme::COLOR_AMBER_STOP, 
            "  [ USB-to-TTL Adapter ]          [ MAX485 Module ]          [ INVT GD200A ]\n"
            "        TXD  ────────────────────────►  DI (Driver In)\n"
            "        RXD  ◄────────────────────────  RO (Receiver Out)\n"
            "        5V   ────────────────────────►  VCC\n"
            "        GND  ────────────────────────►  GND\n"
            "        RTS  ────────────────────────►  DE & RE (tied together)\n"
            "                                        Pin A (6) ────────► 485+\n"
            "                                        Pin B (7) ────────► 485-\n"
        );
        if (m_fontMono) ImGui::PopFont();

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Important Keypad Parameter Checklist:");
        ImGui::BulletText("P00.01 = 2 (Enable Run/Stop via Communication)");
        ImGui::BulletText("P00.06 = 2 (Enable Frequency Setpoint via Modbus)");
        ImGui::BulletText("P14.00 = 1 (Slave Address matching app setting)");
        ImGui::BulletText("P14.01 = 3 or 4 (Baud Rate: 3=9600, 4=19200)");
        ImGui::BulletText("P14.02 = 0 (8-N-1: 8 data bits, no parity, 1 stop bit)");

        ImGui::Spacing();
        if (ImGui::Button("Close Guide")) m_showWiringModal = false;
    }
    ImGui::End();
}

void AppUI::renderRegisterScannerModal() {
    float fontH = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(fontH * 36.0f, fontH * 26.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Batch Register Scanner Tool", &m_showScannerModal)) {
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "Scan and Read Consecutive GD200A Holding Registers");
        if (m_fontBold) ImGui::PopFont();
        ImGui::Spacing();

        ImGui::PushItemWidth(fontH * 7.5f);
        ImGui::InputText("Start Address (Hex)", m_scanStartHexStr, sizeof(m_scanStartHexStr));
        ImGui::SameLine();
        ImGui::SliderInt("Register Count", &m_scanCount, 1, 20);
        ImGui::PopItemWidth();

        uint16_t startAddr = 0x3000;
        sscanf_s(m_scanStartHexStr, "%hx", &startAddr);

        ImGui::SameLine();
        if (ImGui::Button(" Start Scan ")) {
            m_scannedResults.clear();
            for (int i = 0; i < m_scanCount; ++i) {
                m_controller.readCustomRegister((uint16_t)(startAddr + i));
            }
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::BeginTable("ScanTable", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY, ImVec2(0, fontH * 14.0f))) {
            ImGui::TableSetupColumn("Offset", ImGuiTableColumnFlags_WidthFixed, fontH * 3.5f);
            ImGui::TableSetupColumn("Hex Address", ImGuiTableColumnFlags_WidthFixed, fontH * 7.0f);
            ImGui::TableSetupColumn("Parameter Name", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("Raw Hex / Dec Value", ImGuiTableColumnFlags_WidthFixed, fontH * 10.0f);
            ImGui::TableHeadersRow();

            for (int i = 0; i < m_scanCount; ++i) {
                uint16_t curAddr = (uint16_t)(startAddr + i);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("+%d", i);

                ImGui::TableNextColumn();
                ImGui::Text("0x%04X (%d)", curAddr, curAddr);

                ImGui::TableNextColumn();
                if (curAddr == 0x3000) ImGui::Text("Operating Frequency (0.01 Hz)");
                else if (curAddr == 0x3001) ImGui::Text("Setting Frequency (0.01 Hz)");
                else if (curAddr == 0x3002) ImGui::Text("DC Bus Voltage (0.1 V / 1 V)");
                else if (curAddr == 0x3003) ImGui::Text("Output Voltage (1 V)");
                else if (curAddr == 0x3004) ImGui::Text("Output Current (0.1 A)");
                else if (curAddr == 0x3005) ImGui::Text("Motor Speed (1 RPM)");
                else if (curAddr == 0x3006) ImGui::Text("Output Power (0.1%)");
                else if (curAddr == 0x3007) ImGui::Text("Output Torque (0.1%)");
                else if (curAddr == 0x2000) ImGui::Text("Communication Control Command");
                else if (curAddr == 0x2001) ImGui::Text("Communication Frequency Setting");
                else if (curAddr == 0x071B) ImGui::Text("Parameter P07.27 (Fault Code)");
                else ImGui::TextDisabled("General Inverter Parameter");

                ImGui::TableNextColumn();
                ImGui::TextColored(Theme::COLOR_GREEN_RUN, "Polls in background");
            }
            ImGui::EndTable();
        }

        ImGui::Spacing();
        if (ImGui::Button("Close Scanner")) m_showScannerModal = false;
    }
    ImGui::End();
}

void AppUI::renderManualCheatSheetModal() {
    float fontH = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(fontH * 38.0f, fontH * 28.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("GD200A Manual & Register Cheat Sheet", &m_showManualModal)) {
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "INVT Goodrive200A Quick Reference Guide");
        if (m_fontBold) ImGui::PopFont();
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::TextColored(Theme::COLOR_GREEN_RUN, "1. Control Commands (Write Single Register 0x2000 / FC 0x06):");
        ImGui::BulletText("0x0001: Forward Run (Starts motor forward)");
        ImGui::BulletText("0x0002: Reverse Run (Starts motor in reverse)");
        ImGui::BulletText("0x0005: Decelerate Stop (Ramps down motor according to P00.12)");
        ImGui::BulletText("0x0006: Coast Stop / Emergency Stop (Cuts output immediately)");
        ImGui::BulletText("0x0007: Fault Reset (Clears active trip code)");

        ImGui::Spacing();
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "2. Frequency Reference (Write Single Register 0x2001 / FC 0x06):");
        ImGui::BulletText("0 to 10000 corresponds to 0.00% to 100.00% of Max Frequency (P00.03)");
        ImGui::BulletText("Example for 50.00Hz max: 5000 = 50.00 Hz (1 unit = 0.01 Hz)");

        ImGui::Spacing();
        ImGui::TextColored(Theme::COLOR_AMBER_STOP, "3. Monitoring Registers (Read Holding Registers 0x3000 / FC 0x03):");
        ImGui::BulletText("0x3000: Running Frequency (0.01 Hz)");
        ImGui::BulletText("0x3001: Setting Frequency (0.01 Hz)");
        ImGui::BulletText("0x3002: DC Bus Voltage (0.1 V / 1 V, typically ~540V DC)");
        ImGui::BulletText("0x3003: Output Voltage (1 V AC, typically 0 - 380V)");
        ImGui::BulletText("0x3004: Output Current (0.1 A)");
        ImGui::BulletText("0x3005: Motor Speed (1 RPM)");
        ImGui::BulletText("0x3006: Output Power (0.1% / 0.1 kW)");
        ImGui::BulletText("0x071B: Parameter P07.27 (Latest Active Fault Code)");

        ImGui::Spacing();
        if (ImGui::Button("Close Cheat Sheet")) m_showManualModal = false;
    }
    ImGui::End();
}

void AppUI::renderAboutModal() {
    float fontH = ImGui::GetFontSize();
    ImGui::SetNextWindowSize(ImVec2(fontH * 28.0f, fontH * 16.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("About GD200A Tester", &m_showAboutModal, ImGuiWindowFlags_NoResize)) {
        if (m_fontBold) ImGui::PushFont(m_fontBold);
        ImGui::TextColored(Theme::COLOR_CYAN_ACCENT, "INVT Goodrive200A (GD200A) RS485 Tester");
        if (m_fontBold) ImGui::PopFont();
        ImGui::TextDisabled("Version 1.4.0 (Parameter Flash Manager)");
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Text("Built with C++, Dear ImGui, DirectX 11, and ImPlot.");
        ImGui::Text("Native Win32 Serial Driver for low-latency RS485 Modbus RTU communication.");
        ImGui::Spacing();
        ImGui::TextDisabled("Developed for INVT VFD hardware testing, calibration, and monitoring.");

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();
        if (ImGui::Button("Close")) m_showAboutModal = false;
    }
    ImGui::End();
}
