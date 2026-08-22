#pragma once

#include "imgui.h"
#include "VFDController.h"
#include "Theme.h"
#include "GD200A_Parameters.h"
#include <string>
#include <vector>
#include <utility>
#include <map>

struct AppSettings {
    float uiScale = 1.25f;              // Real-time continuous font & UI scaling (0.75x to 2.50x)
    int themeIdx = Theme::THEME_CYBER_OBSIDIAN;
    int motorPoles = 4;                 // 2-pole (3000rpm), 4-pole (1500rpm), 6-pole (1000rpm)
    float motorRatedPowerKw = 7.5f;     // P02.01 Rated motor power (for % to kW calculation)
    float motorRatedFreq = 50.0f;       // Base frequency (50Hz / 60Hz)
    float motorMaxFreq = 50.0f;         // P00.03 Upper limit
    int freqScalingMode = 0;            // 0: 0-10000 (0-100% of P00.03), 1: 0.01Hz direct (0-5000)
    float freqOffsetHz = 0.0f;          // Calibration offset (+/- Hz)
    int pollIntervalMs = 100;           // Background poll rate
    int readTimeoutMs = 250;            // RS485 read timeout
    bool autoReconnect = false;
    bool flashOnTrip = true;
};

class AppUI {
public:
    AppUI();
    ~AppUI();

    void setFonts(ImFont* regular, ImFont* bold, ImFont* large, ImFont* mono);
    void init();
    void render();
    void refreshPorts();
    void applyScale(float scale);
    void updateScaleIfNeeded();

private:
    void renderMainMenuBar();
    void renderHeaderBar();
    void renderDashboardTab();
    void renderParameterManagerTab();
    void renderWaveformTab();
    void renderDiagnosticsTab();
    void renderPacketSnifferTab();
    void renderCustomRegisterTab();

    // Modals & Tool Windows
    void renderSettingsModal();
    void renderWiringDiagramModal();
    void renderRegisterScannerModal();
    void renderManualCheatSheetModal();
    void renderAboutModal();
    void renderBackupModal();
    void renderRestoreModal();

    void handleShortcuts();
    void renderStatusBadge(const VFDTelemetry& telemetry);
    void renderMetricCard(const char* label, const char* value, const char* unit, const ImVec4& accentColor, const char* sublabel = nullptr);

    VFDController m_controller;
    AppSettings m_settings;
    float m_appliedScale = 1.25f;

    // Font references
    ImFont* m_fontRegular = nullptr;
    ImFont* m_fontBold = nullptr;
    ImFont* m_fontLarge = nullptr;
    ImFont* m_fontMono = nullptr;

    // Connection configuration
    std::vector<std::string> m_availablePorts;
    int m_selectedPortIdx = 0;
    int m_selectedBaudIdx = 3;      // Index in BaudRates array (default 9600)
    int m_selectedParityIdx = 0;    // 0: None, 1: Odd, 2: Even
    int m_selectedStopBitsIdx = 0;  // 0: 1 bit, 1: 2 bits
    int m_slaveId = 1;
    bool m_rtsToggle = false;
    bool m_simulationMode = false;
    std::string m_connectionStatusMsg;

    // Control parameters
    float m_targetFreqHz = 25.0f;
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

    // Parameter Manager UI State
    int m_selectedParamGroupIdx = 0; // 0 = All Groups
    char m_paramSearchText[64] = "";
    uint16_t m_selectedParamAddr = 0x0001; // Currently inspected parameter
    std::map<uint16_t, float> m_paramEditValues; // UI staged edit inputs
    std::string m_paramStatusMsg;

    // Backup & Restore State
    bool m_showBackupModal = false;
    bool m_showRestoreModal = false;
    char m_backupFilePath[256] = "GD200A_Backup_Profile.json";
    char m_restoreFilePath[256] = "GD200A_Backup_Profile.json";
    std::vector<std::pair<uint16_t, uint16_t>> m_loadedRestoreParams;
    std::string m_restoreStatusNotes;
    std::string m_restoreErrorMsg;
    bool m_restoreEeprom = true;

    // Modals Visibility
    bool m_showSettingsModal = false;
    bool m_showWiringModal = false;
    bool m_showScannerModal = false;
    bool m_showManualModal = false;
    bool m_showAboutModal = false;

    // Register Scanner state
    char m_scanStartHexStr[32] = "3000";
    int m_scanCount = 10;
    std::vector<std::pair<uint16_t, uint16_t>> m_scannedResults;
    bool m_scannerPending = false;
};
