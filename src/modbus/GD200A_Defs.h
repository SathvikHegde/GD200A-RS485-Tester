#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>

namespace GD200A {

// ==========================================
// 1. Modbus Control Addresses (Write/Read)
// ==========================================
constexpr uint16_t ADDR_CMD_CONTROL        = 0x2000; // Communication control command register
constexpr uint16_t ADDR_CMD_FREQ           = 0x2001; // Communication frequency setting (0-10000 -> 0.00-100.00% / 0.01Hz)
constexpr uint16_t ADDR_CMD_PID            = 0x2002; // PID setting (0-1000 -> 0.0-100.0%)
constexpr uint16_t ADDR_CMD_TORQUE         = 0x2003; // Torque setting (-3000 to +3000 -> -300.0% to +300.0%)

// Control Command Words (Write to 0x2000)
constexpr uint16_t CMD_FORWARD_RUN         = 0x0001; // Forward running
constexpr uint16_t CMD_REVERSE_RUN         = 0x0002; // Reverse running
constexpr uint16_t CMD_FORWARD_JOG         = 0x0003; // Forward jogging
constexpr uint16_t CMD_REVERSE_JOG         = 0x0004; // Reverse jogging
constexpr uint16_t CMD_DECEL_STOP          = 0x0005; // Decelerate to stop
constexpr uint16_t CMD_COAST_STOP          = 0x0006; // Coast to stop (Free stop / Emergency stop)
constexpr uint16_t CMD_FAULT_RESET         = 0x0007; // Fault reset
constexpr uint16_t CMD_JOG_STOP            = 0x0008; // Jogging stop

// ==========================================
// 2. Modbus Monitoring Addresses (Read Only)
// ==========================================
constexpr uint16_t ADDR_MONITOR_BASE       = 0x3000; // Base address for reading telemetry block
constexpr uint16_t MONITOR_REG_COUNT       = 10;     // Number of registers in standard block

constexpr uint16_t ADDR_RUN_FREQ           = 0x3000; // Operating frequency (Unit: 0.01 Hz)
constexpr uint16_t ADDR_SET_FREQ           = 0x3001; // Setting frequency (Unit: 0.01 Hz)
constexpr uint16_t ADDR_BUS_VOLTAGE        = 0x3002; // DC Bus voltage (Unit: 0.1 V or 1 V)
constexpr uint16_t ADDR_OUTPUT_VOLTAGE     = 0x3003; // Output voltage (Unit: 1 V)
constexpr uint16_t ADDR_OUTPUT_CURRENT     = 0x3004; // Output current (Unit: 0.1 A)
constexpr uint16_t ADDR_OPERATION_SPEED    = 0x3005; // Operating speed / Motor RPM (Unit: 1 RPM)
constexpr uint16_t ADDR_OUTPUT_POWER       = 0x3006; // Output power (Unit: 0.1% or 0.1 kW)
constexpr uint16_t ADDR_OUTPUT_TORQUE      = 0x3007; // Output torque (Unit: 0.1%)
constexpr uint16_t ADDR_PID_SETTING        = 0x3008; // Closed loop PID setting (Unit: 0.1%)
constexpr uint16_t ADDR_PID_FEEDBACK       = 0x3009; // Closed loop PID feedback (Unit: 0.1%)

// Parameter Monitoring (P07 group / Fault registers)
constexpr uint16_t ADDR_FAULT_CODE_P07_27  = 0x071B; // P07.27: Current / latest fault type
constexpr uint16_t ADDR_FAULT_CODE_P07_28  = 0x071C; // P07.28: Previous fault 1
constexpr uint16_t ADDR_FAULT_CODE_P07_29  = 0x071D; // P07.29: Previous fault 2

// ==========================================
// 3. Fault Code Details & Knowledge Base
// ==========================================
struct FaultInfo {
    uint16_t code;
    const char* mnemonic;
    const char* title;
    const char* causes;
    const char* remedies;
};

inline const std::vector<FaultInfo>& getFaultTable() {
    static const std::vector<FaultInfo> table = {
        { 0,  "NONE", "Normal / No Fault", "Drive is healthy with no active trips.", "N/A" },
        { 1,  "OUt1", "U-phase IGBT Protection", "Phase U short circuit, ground fault, or IGBT driver failure.", "Inspect motor insulation, U-phase wiring, or check drive module." },
        { 2,  "OUt2", "V-phase IGBT Protection", "Phase V short circuit, ground fault, or IGBT driver failure.", "Inspect motor insulation, V-phase wiring, or check drive module." },
        { 3,  "OUt3", "W-phase IGBT Protection", "Phase W short circuit, ground fault, or IGBT driver failure.", "Inspect motor insulation, W-phase wiring, or check drive module." },
        { 4,  "OC1",  "Overcurrent during Acceleration", "Accel time too short, motor jam, or sudden heavy load.", "Increase P00.11 accel time, check motor shaft for mechanical jam." },
        { 5,  "OC2",  "Overcurrent during Deceleration", "Decel time too short or regenerative inertia too high.", "Increase P00.12 decel time, install braking resistor unit." },
        { 6,  "OC3",  "Overcurrent at Constant Speed", "Sudden load fluctuation or grid voltage instability.", "Check load stability, mechanical transmission, or motor rating." },
        { 7,  "OV1",  "Overvoltage during Acceleration", "Input voltage too high or regenerative feedback during accel.", "Verify AC line voltage (380V/220V), check motor back-EMF." },
        { 8,  "OV2",  "Overvoltage during Deceleration", "Decel time too fast with high inertia load.", "Increase decel time, enable stall overvoltage protection, add braking resistor." },
        { 9,  "OV3",  "Overvoltage at Constant Speed", "High grid voltage or driving load (e.g. unwinder).", "Check AC input voltage, verify braking unit connection." },
        { 10, "UV",   "DC Bus Undervoltage", "AC power lost, input phase loss, or weak utility line.", "Check input power fuses, wiring, contactor, and grid voltage." },
        { 11, "OL1",  "Motor Overload", "Motor running under prolonged heavy load or P02 motor params incorrect.", "Reduce motor load, adjust P02.00-P02.05 motor nameplate parameters." },
        { 12, "OL2",  "Inverter Overload", "VFD capacity undersized for motor load, excessive acceleration.", "Select higher kW VFD model, reduce load demand." },
        { 13, "SPI",  "Input Phase Loss", "Input 3-phase AC power has dropped a phase (R, S, or T).", "Check 3-phase AC supply line, circuit breakers, and terminal screws." },
        { 14, "SPO",  "Output Phase Loss", "Output wire disconnected from U, V, or W motor terminals.", "Check output cables between VFD and motor terminals." },
        { 15, "OH1",  "Rectifier Module Overheat", "Air duct clogged, cooling fan stopped, ambient temp too high.", "Clean dust from heat sink, replace cooling fan, lower room temp." },
        { 16, "OH2",  "Inverter Module Overheat", "Carrier frequency too high, heat sink clogged, cooling fan broken.", "Reduce P00.14 carrier frequency, clean heat sink fins." },
        { 17, "EF",   "External Fault", "External fault signal triggered on multi-function DI terminal.", "Inspect external trip switches/sensors connected to digital inputs." },
        { 18, "CE",   "RS485 Communication Fault", "Baud rate mismatch, parity error, noise on 485 lines, timeout.", "Check baud rate/parity in P14.01/P14.02, verify A+/B- wires and shielding." },
        { 19, "ItE",  "Current Detection Circuit Fault", "Current sensor (Hall sensor) or sampling circuit failure.", "Seek manufacturer service or power cycle inverter." },
        { 20, "tE",   "Motor Auto-Tuning Fault", "Auto-tuning failed or motor parameters invalid.", "Check motor connections and re-run P00.15 auto-tuning." },
        { 21, "EEP",  "EEPROM Read/Write Error", "Control board memory chip fault.", "Reset factory parameters or replace control board." },
        { 22, "PIDE", "PID Feedback Fault", "PID feedback wire disconnected or sensor out of range.", "Check analog feedback wiring (AI1/AI2/4-20mA sensor)." },
        { 23, "bCE",  "Braking Unit Fault", "Braking transistor damage or braking resistor short circuit.", "Inspect external braking resistor and its resistance value." },
        { 24, "END",  "Preset Operating Time Reached", "Inverter timer reached setting in P07.33/P07.34.", "Clear timer setting in P07.34." },
        { 25, "OL3",  "Electronic Overload Protection", "Load exceeded predefined threshold for set duration.", "Inspect mechanical system for wear or blockage." }
    };
    return table;
}

inline FaultInfo lookupFault(uint16_t code) {
    const auto& table = getFaultTable();
    for (const auto& item : table) {
        if (item.code == code) return item;
    }
    FaultInfo unknown = { code, "ERR", "Unknown Fault Code", "Unrecognized error code returned by drive.", "Refer to GD200A user manual." };
    return unknown;
}

} // namespace GD200A
