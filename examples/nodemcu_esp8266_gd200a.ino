/*
 * INVT Goodrive200A (GD200A) RS485 Modbus RTU Interface for NodeMCU (ESP8266)
 * Specifically configured for 4-Pin MAX485 + CD4069 Auto-Direction Modules
 *
 * Wiring:
 *   NodeMCU 3V3 / VIN (5V) ---> MAX485 Module VCC (5V from VIN recommended for MAX485)
 *   NodeMCU GND           ---> MAX485 Module GND
 *   NodeMCU D2 (GPIO4 TX) ---> MAX485 Module TXD
 *   NodeMCU D1 (GPIO5 RX) ---> MAX485 Module RXD
 *   MAX485 Module A       ---> GD200A Inverter 485+
 *   MAX485 Module B       ---> GD200A Inverter 485-
 *
 * IMPORTANT FOR CD4069 AUTO-DIRECTION BOARDS:
 * 1. Add a 4.7k to 10k Ohm pull-up resistor from NodeMCU D2 (TX) to 3.3V.
 * 2. Keep TX pin explicitly HIGH when in receive mode.
 * 3. Give 10-15ms settling delay after flush() before reading response.
 */

#include <SoftwareSerial.h>

#define RX_PIN 5  // NodeMCU D1 (GPIO5)
#define TX_PIN 4  // NodeMCU D2 (GPIO4)

SoftwareSerial vfdSerial(RX_PIN, TX_PIN);

const uint8_t SLAVE_ID = 1;

// Modbus CRC16 Calculation
uint16_t calculateCRC(const uint8_t* buf, uint8_t len) {
  uint16_t crc = 0xFFFF;
  for (uint8_t pos = 0; pos < len; pos++) {
    crc ^= (uint16_t)buf[pos];
    for (uint8_t i = 8; i != 0; i--) {
      if ((crc & 0x0001) != 0) {
        crc >>= 1;
        crc ^= 0xA001;
      } else {
        crc >>= 1;
      }
    }
  }
  return crc;
}

// Send Modbus Packet with CD4069 RC Turnaround Delay
void sendModbusPacket(uint8_t* frame, uint8_t len) {
  // Ensure line is HIGH before sending
  digitalWrite(TX_PIN, HIGH);
  delayMicroseconds(50);

  // Transmit bytes
  vfdSerial.write(frame, len);
  vfdSerial.flush(); // Wait until all bytes physically left the UART buffer

  // CRITICAL FOR CD4069 MODULE:
  // The CD4069 RC circuit holds DE high for ~10ms before discharging back to /RE LOW.
  // Hold TX pin HIGH and wait 12ms for the inverter to switch back to RECEIVE mode.
  digitalWrite(TX_PIN, HIGH);
  delay(12);
}

// 1. Control Command (0x2000): 1=Start FWD, 2=Start REV, 5=Decel Stop, 6=Coast Stop, 7=Reset
bool vfdWriteControl(uint16_t commandValue) {
  uint8_t frame[8];
  frame[0] = SLAVE_ID;
  frame[1] = 0x06;         // Function Code 06 (Write Single Register)
  frame[2] = 0x20;         // Address High (0x2000)
  frame[3] = 0x00;         // Address Low
  frame[4] = (commandValue >> 8) & 0xFF;
  frame[5] = commandValue & 0xFF;

  uint16_t crc = calculateCRC(frame, 6);
  frame[6] = crc & 0xFF;        // Low byte first
  frame[7] = (crc >> 8) & 0xFF; // High byte second

  sendModbusPacket(frame, 8);
  return true;
}

// 2. Set Frequency (0x2001): e.g. 50.00 Hz = 5000 (0-10000 -> 0.00-100.00%)
bool vfdSetFrequency(float freqHz, float maxFreq = 50.0f) {
  uint16_t regVal = (uint16_t)((freqHz / maxFreq) * 10000.0f);
  if (regVal > 10000) regVal = 10000;

  uint8_t frame[8];
  frame[0] = SLAVE_ID;
  frame[1] = 0x06;
  frame[2] = 0x20; // 0x2001
  frame[3] = 0x01;
  frame[4] = (regVal >> 8) & 0xFF;
  frame[5] = regVal & 0xFF;

  uint16_t crc = calculateCRC(frame, 6);
  frame[6] = crc & 0xFF;
  frame[7] = (crc >> 8) & 0xFF;

  sendModbusPacket(frame, 8);
  return true;
}

// 3. Read Telemetry (0x3000..0x3005: Run Freq, Set Freq, Bus Volt, Out Volt, Current, RPM)
bool vfdReadTelemetry(float &runFreq, float &busVolt, float &outVolt, float &outCurrent, int &rpm) {
  // Clear any leftover noise bytes
  while (vfdSerial.available()) vfdSerial.read();

  uint8_t frame[8];
  frame[0] = SLAVE_ID;
  frame[1] = 0x03; // Function Code 03 (Read Holding Registers)
  frame[2] = 0x30; // Start Address 0x3000
  frame[3] = 0x00;
  frame[4] = 0x00; // Read 6 registers (0x3000 to 0x3005)
  frame[5] = 0x06;

  uint16_t crc = calculateCRC(frame, 6);
  frame[6] = crc & 0xFF;
  frame[7] = (crc >> 8) & 0xFF;

  sendModbusPacket(frame, 8);

  // Wait for response (up to 200ms timeout)
  unsigned long startT = millis();
  uint8_t rxBuf[32];
  uint8_t rxCount = 0;

  while (millis() - startT < 200) {
    if (vfdSerial.available()) {
      rxBuf[rxCount++] = vfdSerial.read();
      if (rxCount >= 17) break; // Expected 17 bytes: 1 slave + 1 FC + 1 byteCount(12) + 12 data + 2 CRC
    }
  }

  // Look for valid response frame (sliding window to bypass any CD4069 line switch noise)
  for (uint8_t offset = 0; offset + 17 <= rxCount; offset++) {
    if (rxBuf[offset] == SLAVE_ID && rxBuf[offset + 1] == 0x03 && rxBuf[offset + 2] == 12) {
      uint16_t expectedCrc = calculateCRC(rxBuf + offset, 15);
      uint16_t actualCrc = rxBuf[offset + 15] | ((uint16_t)rxBuf[offset + 16] << 8);
      if (expectedCrc == actualCrc) {
        uint16_t rFreq  = ((uint16_t)rxBuf[offset + 3] << 8) | rxBuf[offset + 4];
        uint16_t bVolt  = ((uint16_t)rxBuf[offset + 7] << 8) | rxBuf[offset + 8];
        uint16_t oVolt  = ((uint16_t)rxBuf[offset + 9] << 8) | rxBuf[offset + 10];
        uint16_t oCurr  = ((uint16_t)rxBuf[offset + 11] << 8) | rxBuf[offset + 12];
        uint16_t mRPM   = ((uint16_t)rxBuf[offset + 13] << 8) | rxBuf[offset + 14];

        runFreq    = (float)rFreq / 100.0f;
        busVolt    = (bVolt > 1500) ? ((float)bVolt / 10.0f) : (float)bVolt;
        outVolt    = (float)oVolt;
        outCurrent = (float)oCurr / 10.0f;
        rpm        = (int)mRPM;
        return true;
      }
    }
  }

  return false;
}

void setup() {
  Serial.begin(115200); // Debug serial monitor
  delay(500);
  Serial.println("\n--- INVT GD200A Modbus RTU (NodeMCU + CD4069 Auto-TTL) ---");

  pinMode(TX_PIN, OUTPUT);
  digitalWrite(TX_PIN, HIGH); // CRITICAL: Hold TX HIGH so CD4069 stays in listen mode

  vfdSerial.begin(9600); // Set baud to match GD200A P14.01 (9600 or 19200)

  // Example: Set initial setpoint frequency to 30.00 Hz
  delay(1000);
  Serial.println("Setting frequency to 30.00 Hz...");
  vfdSetFrequency(30.0f);
}

void loop() {
  float runFreq = 0, busVolt = 0, outVolt = 0, outCurr = 0;
  int rpm = 0;

  if (vfdReadTelemetry(runFreq, busVolt, outVolt, outCurr, rpm)) {
    Serial.printf("[TELEMETRY] Freq: %.2f Hz | Speed: %d RPM | Current: %.1f A | Volt: %.0f V | Bus: %.1f V\n",
                  runFreq, rpm, outCurr, outVolt, busVolt);
  } else {
    Serial.println("[WARN] Read Telemetry Timeout / No Response");
  }

  delay(250); // Poll every 250ms
}
