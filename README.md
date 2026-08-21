# INVT Goodrive200A (GD200A) RS485 Modbus RTU Tester & Monitor (C++)

A native C++ desktop software with **Dear ImGui + DirectX 11 + ImPlot** for monitoring and controlling the **INVT Goodrive200A (GD200A)** Variable Frequency Drive over RS485 / Modbus RTU.

---

## 📌 Hardware Wiring & Connection

```
[ PC / Laptop ] 
      │ (USB)
[ TTL-to-USB Adapter ] (CH340 / FT232 / CP2102)
      │ TX, RX, 5V, GND
[ MAX485 / RS485 Converter Module ]
      │ 485+ (A), 485- (B)
[ INVT GD200A Inverter Control Terminals ]
      ├── 485+  --> Connect to MAX485 A (Pin 6)
      ├── 485-  --> Connect to MAX485 B (Pin 7)
      └── GND / PE --> Connect to Shield / Ground
```

> **Note on MAX485 DE/RE Pins:**
> If you are using a standard 8-pin MAX485 breakout module without automatic direction control, connect DE and RE together to a GPIO or RTS/DTR pin, or enable the "RTS Flow Control" toggle in the app. Automatic direction converter modules (e.g. MAX13487 or auto-switching USB-to-RS485 dongles) do not require RTS toggling.

---

## ⚙️ Inverter Parameter Setup (Keypad)

Before testing Modbus commands, ensure the following parameters are configured on the GD200A keypad:

| Parameter | Function | Recommended Setting | Description |
| :--- | :--- | :--- | :--- |
| **`P00.01`** | Run Command Channel | **`2`** (Communication) | Enables Start / Stop commands via RS485 |
| **`P00.06`** | Frequency A Command Channel | **`2`** (Modbus Communication) | Allows frequency setpoint via Modbus |
| **`P00.07`** | Frequency B Command Channel | **`2`** (Modbus Communication) | Secondary frequency channel |
| **`P14.00`** | Modbus Station Address / Slave ID | **`1`** (Default: 1) | Drive Slave ID (1..247) |
| **`P14.01`** | Baud Rate | **`3` (9600 bps)** or **`4` (19200 bps)** | Set to match GUI app setting |
| **`P14.02`** | Data Format / Parity | **`0` (8-N-1)** or **`1` (8-E-1)** | 8 data bits, 1 stop bit, No/Even parity |
| **`P14.03`** | Response Delay | **`5 ms`** | Communication turnaround delay |
| **`P14.04`** | Communication Timeout | **`0.0 s` (Disabled)** or **`1.0 s`** | Triggers CE fault on communication loss |

---

## 📖 GD200A Modbus Register Mapping

### 1. Control Commands (Function Code `0x06` - Single Register Write)
- **Register Address `0x2000` (8192)**:
  - `0x0001`: **Run Forward**
  - `0x0002`: **Run Reverse**
  - `0x0003`: **Forward Jog**
  - `0x0004`: **Reverse Jog**
  - `0x0005`: **Decelerate Stop**
  - `0x0006`: **Coast Stop (Emergency Stop / Free Stop)**
  - `0x0007`: **Fault Reset**
  - `0x0008`: **Jog Stop**

### 2. Frequency Reference (Function Code `0x06` - Single Register Write)
- **Register Address `0x2001` (8193)**:
  - Range: `0 ~ 10000` corresponds to `0.00% ~ 100.00%` of Max Frequency (`P00.03`, typically 50.00 Hz).
  - Example: `5000` sets `50.00 Hz` (50.00%).

### 3. Monitoring Parameters (Function Code `0x03` - Read Holding Registers)
- **Continuous Block Starting at `0x3000` (12288)**:
  - `0x3000` (12288): **Operating Frequency** (Scale: `0.01 Hz`)
  - `0x3001` (12289): **Setting Frequency** (Scale: `0.01 Hz`)
  - `0x3002` (12290): **DC Bus Voltage** (Scale: `0.1 V` / `1 V`)
  - `0x3003` (12291): **Output Voltage** (Scale: `1 V AC`)
  - `0x3004` (12292): **Output Current** (Scale: `0.1 A`)
  - `0x3005` (12293): **Motor Speed** (Scale: `1 RPM`)
  - `0x3006` (12294): **Output Power** (Scale: `0.1%` / `0.1 kW`)
  - `0x3007` (12295): **Output Torque** (Scale: `0.1%`)
  - `0x3008` (12296): **PID Setting** (Scale: `0.1%`)
  - `0x3009` (12297): **PID Feedback** (Scale: `0.1%`)

### 4. Fault Diagnostics
- **Parameter `P07.27` (`0x071B` / 1819)**: Latest Active Fault Code
  - Decoded automatically with built-in GD200A root cause advisor and troubleshooting instructions (`OUt1`, `OC1`, `OV2`, `UV`, `OL1`, `OH2`, `CE`, etc.).

---

## 🛠️ Building & Running

### Prerequisites
- Windows 10 / 11
- Visual Studio 2022 or 2019 (with C++ Desktop workload) or MinGW `g++`
- CMake 3.20+ (already installed)

### 1-Click Build
Double-click `build.bat` or run in terminal:
```cmd
build.bat
```

### Run
Double-click `run.bat` or launch the compiled executable:
```cmd
build\Release\GD200A_Tester.exe
```

---

## 💡 Features
- **SCADA Dashboard**: High-contrast dark industrial theme with large digital LED readouts for Frequency, RPM, Current, Voltage, Bus Voltage, and Power.
- **Drive Control**: Forward Run, Reverse Run, Decel Stop, Coast Stop (E-Stop), Fault Reset, and Frequency Setpoint (Slider + Numpad + Quick presets).
- **Waveform Scope**: Real-time multi-channel oscilloscope (ImPlot) plotting live frequency, motor current, DC bus voltage, and output voltage.
- **Fault Diagnostics**: Instant fault code translation with probable causes and step-by-step resolution advice.
- **Packet Sniffer**: Live Modbus RTU hex frame logger (TX/RX byte streams, timestamps, CRC validation, error tagging).
- **Raw Register Tool**: Read or write any arbitrary GD200A parameter in Hex or Decimal.
- **Built-in Simulation Mode**: Allows full UI testing, motor ramp animation, and fault injection without requiring physical hardware connected.
