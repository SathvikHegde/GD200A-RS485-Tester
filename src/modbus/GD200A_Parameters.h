#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <map>

struct ParameterOption {
    int value;
    std::string label;
    std::string description;
};

struct ParameterDef {
    uint8_t group;              // 0 for P00, 2 for P02, etc.
    uint8_t index;              // 1 for P00.01, 11 for P00.11
    uint16_t address;           // Modbus holding register (group << 8) | index
    std::string code;           // "P00.01"
    std::string groupName;      // "P00: Basic Function Group"
    std::string name;           // "Run Command Channel"
    std::string description;    // Detailed manual description
    std::string unit;           // "Hz", "s", "V", "A", "kW", "%", etc.
    float scale;                // 0.01, 0.1, 1.0
    int decimals;               // 0, 1, 2
    float minVal;
    float maxVal;
    float defaultVal;
    bool isReadOnly;
    std::vector<ParameterOption> options; // For enumerated settings (e.g. 0: Keypad, 1: Terminal, 2: Modbus)

    // Formats raw uint16 register value to human-readable string
    std::string formatValue(uint16_t rawVal) const {
        if (!options.empty()) {
            for (const auto& opt : options) {
                if (opt.value == (int)rawVal) {
                    return std::to_string(rawVal) + " (" + opt.label + ")";
                }
            }
            return std::to_string(rawVal);
        }
        float scaled = (float)rawVal * scale;
        char buf[64];
        if (decimals == 0) {
            snprintf(buf, sizeof(buf), "%.0f %s", scaled, unit.c_str());
        } else if (decimals == 1) {
            snprintf(buf, sizeof(buf), "%.1f %s", scaled, unit.c_str());
        } else {
            snprintf(buf, sizeof(buf), "%.2f %s", scaled, unit.c_str());
        }
        return std::string(buf);
    }

    // Converts float user input to raw uint16 register value
    uint16_t toRawValue(float userVal) const {
        if (scale <= 0.0f) return (uint16_t)userVal;
        float raw = userVal / scale;
        if (raw < 0.0f) raw = 0.0f;
        if (raw > 65535.0f) raw = 65535.0f;
        return (uint16_t)(raw + 0.5f);
    }
};

class GD200AParameterDB {
public:
    static const std::vector<ParameterDef>& getAllParameters() {
        static std::vector<ParameterDef> params = initParameters();
        return params;
    }

    static const ParameterDef* findByAddress(uint16_t address) {
        const auto& all = getAllParameters();
        for (const auto& p : all) {
            if (p.address == address) return &p;
        }
        return nullptr;
    }

    static const ParameterDef* findByCode(const std::string& code) {
        const auto& all = getAllParameters();
        for (const auto& p : all) {
            if (p.code == code) return &p;
        }
        return nullptr;
    }

    static std::vector<std::string> getGroupNames() {
        return {
            "All Groups",
            "P00: Basic Function Group",
            "P01: Start & Stop Control",
            "P02: Motor 1 Ratings & Data",
            "P04: V/F Curve Control",
            "P05: Digital Input Terminals",
            "P06: Digital Output & Relays",
            "P07: HMI & Fault Diagnostics",
            "P08: Enhanced Protection",
            "P09: Built-in PID Controller",
            "P10: Simple PLC & Multi-Speed",
            "P14: Serial Communication"
        };
    }

private:
    static std::vector<ParameterDef> initParameters() {
        std::vector<ParameterDef> list;

        // Helper lambda to add parameter
        auto addParam = [&](uint8_t grp, uint8_t idx, const std::string& name, const std::string& desc,
                            const std::string& unit, float scale, int dec, float minV, float maxV, float defV,
                            bool ro, const std::vector<ParameterOption>& opts = {}) {
            ParameterDef p;
            p.group = grp;
            p.index = idx;
            p.address = (uint16_t)((grp << 8) | idx);
            
            char codeBuf[16];
            snprintf(codeBuf, sizeof(codeBuf), "P%02d.%02d", grp, idx);
            p.code = codeBuf;

            char grpBuf[64];
            snprintf(grpBuf, sizeof(grpBuf), "P%02d", grp);
            p.groupName = grpBuf;

            p.name = name;
            p.description = desc;
            p.unit = unit;
            p.scale = scale;
            p.decimals = dec;
            p.minVal = minV;
            p.maxVal = maxV;
            p.defaultVal = defV;
            p.isReadOnly = ro;
            p.options = opts;
            list.push_back(p);
        };

        // =========================================================================
        // GROUP P00: BASIC FUNCTION GROUP
        // =========================================================================
        addParam(0x00, 0x00, "User Password", 
            "Protects inverter parameters from unauthorized modification. When set to non-zero, the password must be verified before modifying parameters.", 
            "", 1.0f, 0, 0.0f, 65535.0f, 0.0f, false);

        addParam(0x00, 0x01, "Run Command Channel", 
            "Selects the channel that gives Start, Stop, Forward, Reverse, and Jog commands to the VFD.", 
            "", 1.0f, 0, 0.0f, 2.0f, 0.0f, false, {
                { 0, "Keypad Control", "Run/Stop keys on the VFD LED keypad panel" },
                { 1, "Terminal Control", "External digital inputs (S1..S4 / HDIA)" },
                { 2, "Communication Control", "RS485 Modbus RTU serial command (Register 0x2000)" }
            });

        addParam(0x00, 0x02, "Communication Command Channel", 
            "Selects which communication port handles remote run/stop commands.", 
            "", 1.0f, 0, 0.0f, 2.0f, 0.0f, false, {
                { 0, "Modbus RS485", "Built-in RS485 terminal (485+ / 485-)" },
                { 1, "Profibus/CANopen", "Optional expansion communication card" },
                { 2, "Ethernet", "Optional industrial Ethernet expansion card" }
            });

        addParam(0x00, 0x03, "Max Output Frequency", 
            "The maximum frequency the inverter is allowed to output. This serves as the 100.00% base for frequency reference scaling.", 
            "Hz", 0.01f, 2, 10.0f, 400.0f, 50.0f, false);

        addParam(0x00, 0x04, "Upper Limit Frequency", 
            "The highest running frequency reference permitted during normal operation.", 
            "Hz", 0.01f, 2, 0.0f, 400.0f, 50.0f, false);

        addParam(0x00, 0x05, "Lower Limit Frequency", 
            "The lowest running frequency reference permitted. If frequency drops below this, the VFD runs at lower limit or stops.", 
            "Hz", 0.01f, 2, 0.0f, 400.0f, 0.0f, false);

        addParam(0x00, 0x06, "Frequency Setting Source A", 
            "Selects the primary reference channel for setting motor operating frequency.", 
            "", 1.0f, 0, 0.0f, 8.0f, 0.0f, false, {
                { 0, "Keypad Digital", "Set via keypad potentiometer / UP/DOWN buttons" },
                { 1, "AI1 Analog (0-10V)", "Analog input voltage 0..10V on AI1 terminal" },
                { 2, "AI2 Analog (0-10V/4-20mA)", "Analog input voltage/current on AI2 terminal" },
                { 3, "AI3 Potentiometer", "Keypad analog potentiometer" },
                { 4, "High-Speed Pulse (HDIA)", "Pulse train frequency on HDIA terminal (0..50kHz)" },
                { 5, "Simple PLC", "Multi-stage automated PLC sequence (P10 group)" },
                { 6, "Multi-Step Speed", "16-step speed selection via digital inputs" },
                { 7, "PID Output", "Built-in process PID closed-loop output (P09 group)" },
                { 8, "Modbus RS485", "Serial communication reference (Register 0x2001, 0..10000)" }
            });

        addParam(0x00, 0x07, "Frequency Setting Source B", 
            "Selects the auxiliary reference channel for setting motor operating frequency.", 
            "", 1.0f, 0, 0.0f, 8.0f, 1.0f, false, {
                { 0, "Keypad Digital", "Set via keypad" },
                { 1, "AI1 Analog", "Analog voltage on AI1" },
                { 2, "AI2 Analog", "Analog voltage/current on AI2" },
                { 3, "AI3 Potentiometer", "Keypad potentiometer" },
                { 4, "HDIA Pulse", "Pulse input on HDIA" },
                { 5, "Simple PLC", "PLC sequence" },
                { 6, "Multi-Step Speed", "Multi-step speed" },
                { 7, "PID Output", "PID closed loop" },
                { 8, "Modbus RS485", "RS485 serial communication" }
            });

        addParam(0x00, 0x08, "Combination of A & B Frequency", 
            "Determines how Frequency Source A and Frequency Source B are combined mathematically.", 
            "", 1.0f, 0, 0.0f, 5.0f, 0.0f, false, {
                { 0, "Source A Only", "Target frequency equals Source A" },
                { 1, "Source B Only", "Target frequency equals Source B" },
                { 2, "Source A + Source B", "Addition of both channels" },
                { 3, "Source A - Source B", "Subtraction of Source B from Source A" },
                { 4, "Max(A, B)", "The larger value between Source A and Source B" },
                { 5, "Min(A, B)", "The smaller value between Source A and Source B" }
            });

        addParam(0x00, 0x11, "Acceleration Time 1", 
            "Time required for the VFD to accelerate the motor from 0.00 Hz up to Max Frequency (P00.03).", 
            "s", 0.1f, 1, 0.0f, 3600.0f, 10.0f, false);

        addParam(0x00, 0x12, "Deceleration Time 1", 
            "Time required for the VFD to decelerate the motor from Max Frequency (P00.03) down to 0.00 Hz.", 
            "s", 0.1f, 1, 0.0f, 3600.0f, 10.0f, false);

        addParam(0x00, 0x13, "Running Direction Selection", 
            "Controls motor rotation direction or prohibits reverse rotation for pump/fan safety.", 
            "", 1.0f, 0, 0.0f, 2.0f, 0.0f, false, {
                { 0, "Default Direction", "Forward and Reverse rotation allowed" },
                { 1, "Reverse Direction", "Reverses default phase sequence" },
                { 2, "Prohibit Reverse", "Reverse running is disabled (prevents back-spin)" }
            });

        addParam(0x00, 0x14, "Carrier Frequency Setting", 
            "PWM switching carrier frequency of the IGBT inverter bridge. Higher values reduce motor acoustic noise but increase inverter heating and EMI.", 
            "kHz", 0.1f, 1, 1.0f, 15.0f, 8.0f, false);

        addParam(0x00, 0x15, "Auto Carrier Frequency Adjust", 
            "Automatically reduces carrier frequency when the inverter temperature rises to prevent overheating trips.", 
            "", 1.0f, 0, 0.0f, 1.0f, 1.0f, false, {
                { 0, "Disabled", "Carrier frequency remains fixed at P00.14" },
                { 1, "Enabled", "Auto-reduces carrier frequency on high heatsink temperature" }
            });

        addParam(0x00, 0x16, "AVR (Auto Voltage Regulation)", 
            "Keeps the inverter output voltage stable when line input voltage fluctuates.", 
            "", 1.0f, 0, 0.0f, 2.0f, 1.0f, false, {
                { 0, "Invalid", "AVR function disabled" },
                { 1, "Always Valid", "AVR active during both steady running and deceleration" },
                { 2, "Invalid during Decel", "AVR disabled during decel to assist braking" }
            });

        addParam(0x00, 0x18, "Restore Factory Parameters", 
            "Restores all inverter parameters back to factory default values or clears the historical fault trip log.", 
            "", 1.0f, 0, 0.0f, 2.0f, 0.0f, false, {
                { 0, "No Action", "Normal running state" },
                { 1, "Restore Factory Defaults", "Resets all parameters except motor ratings and P14" },
                { 2, "Clear Fault History", "Clears P07.27..P07.32 trip records" }
            });

        // =========================================================================
        // GROUP P01: START & STOP CONTROL GROUP
        // =========================================================================
        addParam(0x01, 0x00, "Start Running Mode", 
            "Controls how the VFD starts rotating the motor from standstill.", 
            "", 1.0f, 0, 0.0f, 2.0f, 0.0f, false, {
                { 0, "Direct Start", "Starts immediately from start frequency (P01.01)" },
                { 1, "Speed Tracking Start", "Catches and synchronizes with a freewheeling spinning motor" },
                { 2, "Pre-excitation Start", "Pre-magnetizes the motor before accelerating" }
            });

        addParam(0x01, 0x01, "Start Frequency (Direct Start)", 
            "Initial starting frequency applied to overcome initial mechanical static friction.", 
            "Hz", 0.01f, 2, 0.0f, 50.0f, 0.5f, false);

        addParam(0x01, 0x02, "Start Frequency Hold Time", 
            "Duration to hold the starting frequency before ramping up.", 
            "s", 0.1f, 1, 0.0f, 50.0f, 0.0f, false);

        addParam(0x01, 0x03, "DC Braking Current before Start", 
            "DC current injected into stator windings to hold the rotor stationary before start.", 
            "%", 0.1f, 1, 0.0f, 100.0f, 0.0f, false);

        addParam(0x01, 0x04, "DC Braking Time before Start", 
            "Duration of DC pre-braking before motor begins acceleration.", 
            "s", 0.1f, 1, 0.0f, 50.0f, 0.0f, false);

        addParam(0x01, 0x05, "Acceleration/Deceleration Mode", 
            "Shape of the speed acceleration/deceleration ramp curve.", 
            "", 1.0f, 0, 0.0f, 2.0f, 0.0f, false, {
                { 0, "Linear Mode", "Standard straight linear ramp curve" },
                { 1, "S-Curve Mode A", "Smooth S-curve ramping for elevators and conveyors" },
                { 2, "S-Curve Mode B", "Fast initial response S-curve" }
            });

        addParam(0x01, 0x08, "Stop Mode", 
            "Defines how the VFD stops the motor when a Stop command is given.", 
            "", 1.0f, 0, 0.0f, 1.0f, 0.0f, false, {
                { 0, "Decelerate to Stop", "Ramps down frequency to 0Hz according to P00.12" },
                { 1, "Coast to Stop", "Immediately cuts IGBT output, allowing load to coast freely" }
            });

        addParam(0x01, 0x09, "Stop DC Braking Start Frequency", 
            "Frequency threshold where DC injection braking activates during deceleration to stop.", 
            "Hz", 0.01f, 2, 0.0f, 50.0f, 0.0f, false);

        addParam(0x01, 0x11, "Stop DC Braking Current", 
            "Magnitude of DC current injected during stopping to lock motor at zero speed.", 
            "%", 0.1f, 1, 0.0f, 100.0f, 0.0f, false);

        addParam(0x01, 0x12, "Stop DC Braking Time", 
            "Duration DC holding current is maintained at zero speed.", 
            "s", 0.1f, 1, 0.0f, 50.0f, 0.0f, false);

        // =========================================================================
        // GROUP P02: MOTOR 1 RATINGS & NAMEPLATE DATA
        // =========================================================================
        addParam(0x02, 0x00, "Motor Type Selection", 
            "Selects the type of electric motor connected to the inverter.", 
            "", 1.0f, 0, 0.0f, 1.0f, 0.0f, false, {
                { 0, "Asynchronous Motor (AM)", "Standard AC induction squirrel-cage motor" },
                { 1, "Permanent Magnet Synchronous (PMSM)", "High-efficiency permanent magnet AC motor" }
            });

        addParam(0x02, 0x01, "Rated Motor Power", 
            "Rated power from motor nameplate (kW).", 
            "kW", 0.1f, 1, 0.1f, 1000.0f, 7.5f, false);

        addParam(0x02, 0x02, "Rated Motor Frequency", 
            "Base rated operating frequency from motor nameplate (typically 50.00 Hz or 60.00 Hz).", 
            "Hz", 0.01f, 2, 0.01f, 400.0f, 50.0f, false);

        addParam(0x02, 0x03, "Rated Motor Speed", 
            "Rated full-load rotor speed from motor nameplate (RPM, e.g. 1440 RPM for 4-pole 50Hz).", 
            "RPM", 1.0f, 0, 1.0f, 36000.0f, 1440.0f, false);

        addParam(0x02, 0x04, "Rated Motor Voltage", 
            "Rated stator line voltage from motor nameplate (typically 380V, 415V, 220V, or 460V).", 
            "V", 1.0f, 0, 1.0f, 1200.0f, 380.0f, false);

        addParam(0x02, 0x05, "Rated Motor Current", 
            "Rated full-load line current from motor nameplate (Amperes). Used for thermal overload protection.", 
            "A", 0.1f, 1, 0.1f, 1000.0f, 15.0f, false);

        addParam(0x02, 0x06, "Stator Resistance (Rs)", 
            "Motor stator phase resistance (measured via autotuning or manual entry).", 
            "Ω", 0.001f, 3, 0.001f, 65.535f, 0.500f, false);

        addParam(0x02, 0x07, "Rotor Resistance (Rr)", 
            "Motor rotor phase resistance.", 
            "Ω", 0.001f, 3, 0.001f, 65.535f, 0.400f, false);

        addParam(0x02, 0x08, "Leakage Inductance (Lsigma)", 
            "Stator and rotor leakage inductance.", 
            "mH", 0.1f, 1, 0.1f, 6553.5f, 5.0f, false);

        addParam(0x02, 0x09, "Mutual Inductance (Lm)", 
            "Magnetizing mutual inductance of the motor.", 
            "mH", 0.1f, 1, 0.1f, 6553.5f, 50.0f, false);

        addParam(0x02, 0x10, "No-Load Current (I0)", 
            "Motor magnetizing no-load current (typically ~30-40% of rated current).", 
            "A", 0.1f, 1, 0.1f, 1000.0f, 6.0f, false);

        addParam(0x02, 0x15, "Motor Parameter Autotuning", 
            "Initiates automatic measurement of stator/rotor resistance, inductance, and no-load current.", 
            "", 1.0f, 0, 0.0f, 2.0f, 0.0f, false, {
                { 0, "No Operation", "Autotuning idle" },
                { 1, "Dynamic Autotuning (Rotational)", "Rotates uncoupled motor for comprehensive parameter tuning" },
                { 2, "Static Autotuning (Stationary)", "Tunes motor parameters without rotating shaft (for coupled loads)" }
            });

        // =========================================================================
        // GROUP P04: V/F CURVE CONTROL GROUP
        // =========================================================================
        addParam(0x04, 0x00, "V/F Curve Setting", 
            "Selects the voltage-to-frequency relationship curve matching the load torque characteristics.", 
            "", 1.0f, 0, 0.0f, 4.0f, 0.0f, false, {
                { 0, "Straight Line V/F", "Constant torque loads (conveyors, compressors, extruders)" },
                { 1, "Multi-Point Custom V/F", "Custom configured multi-point curve via P04.03..P04.08" },
                { 2, "1.3th Power Torque Drop", "Variable torque loads with light torque reduction" },
                { 3, "1.7th Power Torque Drop", "Centrifugal fans and blowers" },
                { 4, "2.0th Power Square Curve", "Centrifugal water pumps and heavy HVAC fans (max energy saving)" }
            });

        addParam(0x04, 0x01, "Torque Boost", 
            "Compensates for stator IR voltage drop at low speeds by boosting output voltage to increase startup torque.", 
            "%", 0.1f, 1, 0.0f, 10.0f, 0.0f, false);

        addParam(0x04, 0x02, "Torque Boost Cutoff Frequency", 
            "The frequency above which low-speed manual torque boost tapers off to zero.", 
            "Hz", 0.01f, 2, 0.0f, 50.0f, 50.0f, false);

        addParam(0x04, 0x09, "V/F Slip Compensation Gain", 
            "Compensates for motor load slip to keep rotor speed constant as mechanical load varies.", 
            "%", 0.1f, 1, 0.0f, 200.0f, 100.0f, false);

        // =========================================================================
        // GROUP P05: DIGITAL INPUT TERMINALS
        // =========================================================================
        addParam(0x05, 0x01, "S1 Terminal Function", 
            "Defines the function of digital input terminal S1.", 
            "", 1.0f, 0, 0.0f, 39.0f, 1.0f, false, {
                { 0, "No Function", "Terminal input ignored" },
                { 1, "Forward Run (FWD)", "Commands motor forward running" },
                { 2, "Reverse Run (REV)", "Commands motor reverse running" },
                { 3, "3-Wire Control", "3-wire start/stop control mode" },
                { 4, "Forward Jog (FJOG)", "Forward jog running" },
                { 5, "Reverse Jog (RJOG)", "Reverse jog running" },
                { 6, "Coast Stop", "Emergency coast to stop (cuts output)" },
                { 7, "Fault Reset (RESET)", "Clears active fault trip" }
            });

        addParam(0x05, 0x02, "S2 Terminal Function", 
            "Defines the function of digital input terminal S2.", 
            "", 1.0f, 0, 0.0f, 39.0f, 4.0f, false);

        addParam(0x05, 0x03, "S3 Terminal Function", 
            "Defines the function of digital input terminal S3.", 
            "", 1.0f, 0, 0.0f, 39.0f, 7.0f, false);

        addParam(0x05, 0x04, "S4 Terminal Function", 
            "Defines the function of digital input terminal S4.", 
            "", 1.0f, 0, 0.0f, 39.0f, 0.0f, false);

        // =========================================================================
        // GROUP P06: DIGITAL OUTPUTS & RELAYS
        // =========================================================================
        addParam(0x06, 0x01, "Y1 Digital Output Function", 
            "Function of open-collector transistor output Y1.", 
            "", 1.0f, 0, 0.0f, 30.0f, 0.0f, false, {
                { 0, "Invalid", "No output" },
                { 1, "Inverter Running", "Active when VFD output frequency > 0" },
                { 2, "Forward Running", "Active when running forward" },
                { 3, "Reverse Running", "Active when running reverse" },
                { 4, "Inverter Fault Trip", "Active when VFD trips on any fault" },
                { 5, "Frequency Detection (FDT1)", "Active when frequency reaches FDT1 level" }
            });

        addParam(0x06, 0x03, "Relay RO1 Output Function", 
            "Function of programmable relay RO1 (Normally Open / Normally Closed contacts).", 
            "", 1.0f, 0, 0.0f, 30.0f, 4.0f, false, {
                { 0, "Invalid", "No output" },
                { 1, "Inverter Running", "Active when motor is running" },
                { 4, "Inverter Fault Trip", "Relay closes on fault trip (Standard Alarm Contact)" },
                { 5, "Frequency Reached", "Active when running frequency reaches setpoint" }
            });

        addParam(0x06, 0x04, "Relay RO2 Output Function", 
            "Function of programmable relay RO2.", 
            "", 1.0f, 0, 0.0f, 30.0f, 1.0f, false);

        // =========================================================================
        // GROUP P07: HMI & FAULT DIAGNOSTICS (READ ONLY)
        // =========================================================================
        addParam(0x07, 0x27, "Current Fault Type (P07.27)", 
            "Fault code of the latest trip event currently active or most recently recorded.", 
            "", 1.0f, 0, 0.0f, 40.0f, 0.0f, true);

        addParam(0x07, 0x28, "Previous Fault 1 Type", 
            "Fault code of the trip event prior to the current fault.", 
            "", 1.0f, 0, 0.0f, 40.0f, 0.0f, true);

        addParam(0x07, 0x29, "Previous Fault 2 Type", 
            "Fault code of the trip event 2 cycles prior.", 
            "", 1.0f, 0, 0.0f, 40.0f, 0.0f, true);

        addParam(0x07, 0x30, "Operating Frequency at Current Fault", 
            "Output frequency recorded at the exact moment of the latest trip event.", 
            "Hz", 0.01f, 2, 0.0f, 400.0f, 0.0f, true);

        addParam(0x07, 0x31, "Output Current at Current Fault", 
            "Motor phase current recorded at the exact moment of the latest trip event.", 
            "A", 0.1f, 1, 0.0f, 1000.0f, 0.0f, true);

        addParam(0x07, 0x32, "DC Bus Voltage at Current Fault", 
            "DC bus capacitor voltage recorded at the exact moment of the latest trip event.", 
            "V", 0.1f, 1, 0.0f, 1000.0f, 0.0f, true);

        // =========================================================================
        // GROUP P08: ENHANCED PROTECTION GROUP
        // =========================================================================
        addParam(0x08, 0x00, "Overvoltage Stall Protection", 
            "Automatically limits deceleration rate or increases frequency to prevent regenerative overvoltage trips (OV) on high inertia loads.", 
            "", 1.0f, 0, 0.0f, 1.0f, 1.0f, false, {
                { 0, "Disabled", "Stall protection inactive" },
                { 1, "Enabled", "Auto-adjusts decel ramp to prevent OV trips" }
            });

        addParam(0x08, 0x02, "Overcurrent Stall Protection", 
            "Automatically reduces acceleration rate or output frequency when motor current exceeds stall level to prevent OC trips.", 
            "", 1.0f, 0, 0.0f, 1.0f, 1.0f, false, {
                { 0, "Disabled", "Overcurrent stall protection inactive" },
                { 1, "Enabled", "Auto-adjusts ramp to prevent OC trips" }
            });

        addParam(0x08, 0x28, "Motor Thermal Overload Protection", 
            "Inverse-time thermal protection modeled inside the VFD microcontroller according to rated current.", 
            "", 1.0f, 0, 0.0f, 2.0f, 1.0f, false, {
                { 0, "Disabled", "Motor overload protection disabled" },
                { 1, "Standard Motor (Fan cooled)", "Derated thermal curve for low-speed running" },
                { 2, "Inverter-Duty Motor (Forced cooling)", "Full rated current thermal curve at all speeds" }
            });

        addParam(0x08, 0x37, "Fault Auto-Reset Count", 
            "Number of times the VFD will automatically attempt to reset faults (such as OC or OV) and restart operation.", 
            "times", 1.0f, 0, 0.0f, 10.0f, 0.0f, false);

        addParam(0x08, 0x38, "Fault Auto-Reset Interval", 
            "Waiting time before attempting each automatic fault reset.", 
            "s", 0.1f, 1, 0.1f, 100.0f, 1.0f, false);

        // =========================================================================
        // GROUP P09: BUILT-IN PID CONTROLLER
        // =========================================================================
        addParam(0x09, 0x00, "PID Target Reference Source", 
            "Selects the source of the target setpoint for the built-in closed-loop PID controller.", 
            "", 1.0f, 0, 0.0f, 5.0f, 0.0f, false, {
                { 0, "Keypad Digital (P09.01)", "Target setpoint from parameter P09.01" },
                { 1, "AI1 Analog Input (0-10V)", "Target from AI1 transducer / potentiometer" },
                { 2, "AI2 Analog Input (4-20mA)", "Target from AI2 pressure transmitter" },
                { 3, "AI3 Potentiometer", "Keypad potentiometer" },
                { 4, "HDIA Pulse Input", "Target pulse frequency" },
                { 5, "Modbus RS485", "Target sent over RS485 communication" }
            });

        addParam(0x09, 0x01, "PID Preset Target Value", 
            "Preset target percentage (0.0..100.0% of sensor full scale, e.g. 50.0% of a 10 bar transducer = 5.0 bar).", 
            "%", 0.1f, 1, 0.0f, 100.0f, 50.0f, false);

        addParam(0x09, 0x02, "PID Feedback Sensor Source", 
            "Selects the analog input terminal connected to the feedback transducer (e.g. pressure/flow/temperature sensor).", 
            "", 1.0f, 0, 0.0f, 4.0f, 0.0f, false, {
                { 0, "AI1 Terminal (0-10V)", "Feedback on AI1" },
                { 1, "AI2 Terminal (4-20mA/0-10V)", "Feedback on AI2" },
                { 2, "AI3 Potentiometer", "Feedback on AI3" },
                { 3, "HDIA Pulse Input", "Pulse feedback" },
                { 4, "Modbus RS485", "Feedback sent via RS485 communication" }
            });

        addParam(0x09, 0x04, "Proportional Gain (Kp1)", 
            "Determines PID proportional reaction intensity. Higher values respond faster but may cause hunting/oscillation.", 
            "", 0.01f, 2, 0.0f, 100.0f, 1.0f, false);

        addParam(0x09, 0x05, "Integral Time (Ti1)", 
            "Determines integral correction speed for eliminating steady-state error. Smaller values integrate faster.", 
            "s", 0.01f, 2, 0.01f, 10.0f, 1.5f, false);

        addParam(0x09, 0x06, "Derivative Time (Td1)", 
            "Determines derivative response to the rate of error change. Useful for fast-changing loads.", 
            "s", 0.01f, 2, 0.0f, 10.0f, 0.0f, false);

        // =========================================================================
        // GROUP P10: MULTI-STEP SPEED GROUP
        // =========================================================================
        addParam(0x10, 0x02, "Multi-Step Speed 0 (P10.02)", "Preset frequency for speed step 0.", "Hz", 0.01f, 2, 0.0f, 400.0f, 5.0f, false);
        addParam(0x10, 0x04, "Multi-Step Speed 1 (P10.04)", "Preset frequency for speed step 1.", "Hz", 0.01f, 2, 0.0f, 400.0f, 10.0f, false);
        addParam(0x10, 0x06, "Multi-Step Speed 2 (P10.06)", "Preset frequency for speed step 2.", "Hz", 0.01f, 2, 0.0f, 400.0f, 20.0f, false);
        addParam(0x10, 0x08, "Multi-Step Speed 3 (P10.08)", "Preset frequency for speed step 3.", "Hz", 0.01f, 2, 0.0f, 400.0f, 30.0f, false);
        addParam(0x10, 0x0A, "Multi-Step Speed 4 (P10.10)", "Preset frequency for speed step 4.", "Hz", 0.01f, 2, 0.0f, 400.0f, 40.0f, false);
        addParam(0x10, 0x0C, "Multi-Step Speed 5 (P10.12)", "Preset frequency for speed step 5.", "Hz", 0.01f, 2, 0.0f, 400.0f, 50.0f, false);

        // =========================================================================
        // GROUP P14: SERIAL COMMUNICATION GROUP
        // =========================================================================
        addParam(0x0E, 0x00, "Local Slave Address (P14.00)", 
            "The Modbus RTU slave address of this inverter on the RS485 bus network (1..247). Address 0 is broadcast.", 
            "", 1.0f, 0, 1.0f, 247.0f, 1.0f, false);

        addParam(0x0E, 0x01, "Baud Rate (P14.01)", 
            "RS485 serial communication baud rate matching the PC controller.", 
            "", 1.0f, 0, 0.0f, 7.0f, 3.0f, false, {
                { 0, "1200 bps", "1200 baud" },
                { 1, "2400 bps", "2400 baud" },
                { 2, "4800 bps", "4800 baud" },
                { 3, "9600 bps", "9600 baud (Default)" },
                { 4, "19200 bps", "19200 baud (Recommended for fast polling)" },
                { 5, "38400 bps", "38400 baud" },
                { 6, "57600 bps", "57600 baud" },
                { 7, "115200 bps", "115200 baud (Maximum speed)" }
            });

        addParam(0x0E, 0x02, "Data Format & Parity (P14.02)", 
            "UART parity and framing configuration for the RS485 transceiver.", 
            "", 1.0f, 0, 0.0f, 5.0f, 0.0f, false, {
                { 0, "8-N-1 (None)", "8 data bits, no parity, 1 stop bit (Standard Default)" },
                { 1, "8-E-1 (Even)", "8 data bits, even parity, 1 stop bit" },
                { 2, "8-O-1 (Odd)", "8 data bits, odd parity, 1 stop bit" },
                { 3, "8-N-2 (None)", "8 data bits, no parity, 2 stop bits" },
                { 4, "8-E-2 (Even)", "8 data bits, even parity, 2 stop bits" },
                { 5, "8-O-2 (Odd)", "8 data bits, odd parity, 2 stop bits" }
            });

        addParam(0x0E, 0x03, "Response Delay Time (P14.03)", 
            "Delay before the inverter sends its Modbus response frame to allow RS485 line turnaround.", 
            "ms", 1.0f, 0, 0.0f, 200.0f, 5.0f, false);

        addParam(0x0E, 0x04, "Communication Timeout (P14.04)", 
            "Maximum duration without receiving a valid Modbus packet before declaring a communication fault (CE). 0.0 disables timeout check.", 
            "s", 0.1f, 1, 0.0f, 60.0f, 0.0f, false);

        addParam(0x0E, 0x05, "Action on Comm Timeout (P14.05)", 
            "Action taken by the VFD if the RS485 communication cable is disconnected or PC software stops polling.", 
            "", 1.0f, 0, 0.0f, 3.0f, 1.0f, false, {
                { 0, "Alarm & Coast to Stop", "Trips CE fault and coasts motor immediately (Safety Default)" },
                { 1, "No Alarm & Continue", "Continues running at last received speed setpoint" },
                { 2, "Alarm & Decel Stop", "Trips CE fault and ramps motor down to stop" },
                { 3, "Alarm & Jog Stop", "Trips CE fault and stops at jog deceleration rate" }
            });

        return list;
    }
};
