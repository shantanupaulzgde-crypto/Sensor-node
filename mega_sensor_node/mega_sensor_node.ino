/*
 * Multiparameter Measurement Smart Sensor Node - Main Firmware (ATmega2560)
 * Board: Arduino Mega + WiFi R3 (ATmega2560 + ESP8266)
 *
 * Reads all 7 sensors on the Mega side, converts raw values to engineering
 * units (ppm, cm, L/min, C, %RH), computes the composite risk index, and
 * forwards a comma-separated frame over Serial3 to the onboard ESP8266.
 *
 * Note on Mega+WiFi R3 DIP switches (normal run mode):
 *   DIP 1, 2 ON  -> ATmega2560 Serial3 <-> ESP8266 Serial
 *   DIP 3, 4 ON  -> USB <-> ATmega2560 Serial (for Serial Monitor debugging)
 *   DIP 5, 6, 7 OFF
 */

#include <DHT.h>

// Pin definitions (resolved so none of the sensors overlap)
#define PIN_MQ7_AO      A0
#define PIN_MQ4_AO      A2
#define PIN_FLOW_INT    2     // YF-S401 hall sensor (INT0 on Mega)
#define PIN_DHT         4     // Moved from D2 so flow sensor gets hardware interrupt
#define PIN_PROXIMITY   8     // LJ12A3-4-Z/BX via 10k/6.8k voltage divider (12V -> ~4.8V)
#define PIN_TRIG        12    // JSN-SR04T ultrasonic trigger
#define PIN_ECHO        11    // JSN-SR04T ultrasonic echo

#define DHTTYPE         DHT11
DHT dht(PIN_DHT, DHTTYPE);

// Calibration & physical constants
const float VCC_BOARD       = 5.0;
const float RL_MQ4          = 10.0;   // kOhm load resistor on MQ-4 breakout
const float RL_MQ7          = 10.0;   // kOhm load resistor on MQ-7 breakout
const float R0_MQ4          = 4.4;    // Clean-air baseline resistance (calibrate per module)
const float R0_MQ7          = 10.0;   // Clean-air baseline resistance
const float TANK_HEIGHT_CM  = 200.0;  // Empty distance from ultrasonic sensor to tank bottom
const float FLOW_CAL_FACTOR = 98.0;   // YF-S401 datasheet: F(Hz) = 98 * Q(L/min)

// Thresholds for composite risk index R(t)
const float TH_CH4_PPM   = 1000.0;
const float TH_CO_PPM    = 50.0;
const float TH_CO2_PPM   = 1200.0;
const float TH_TEMP_C    = 45.0;
const float TH_LEVEL_CM  = 170.0;

// Flow interrupt counter
volatile unsigned long flowPulseCount = 0;

// Timing variables
unsigned long lastSampleMs = 0;
const unsigned long SAMPLE_INTERVAL_MS = 3000;

// MH-Z19B NDIR CO2 command frame
const byte mhz19Cmd[9] = {0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79};
int lastValidCo2 = 420;

void flowISR() {
  flowPulseCount++;
}

void setup() {
  Serial.begin(9600);     // USB debug monitor
  Serial1.begin(9600);    // MH-Z19B CO2 sensor (RX1=19, TX1=18)
  Serial3.begin(9600);    // Link to onboard ESP8266

  pinMode(PIN_PROXIMITY, INPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_FLOW_INT, INPUT_PULLUP);

  dht.begin();
  attachInterrupt(digitalPinToInterrupt(PIN_FLOW_INT), flowISR, FALLING);

  Serial.println(F("Sensor node booted. Allow ~2 min warm-up for MQ heaters."));
}

// Average 5 ADC readings to cut down supply ripple noise
float readAnalogAvg(uint8_t pin) {
  long sum = 0;
  for (int i = 0; i < 5; i++) {
    sum += analogRead(pin);
    delay(4);
  }
  return sum / 5.0;
}

float readMq4Ppm() {
  float adc = readAnalogAvg(PIN_MQ4_AO);
  float vOut = (adc / 1023.0) * VCC_BOARD;
  if (vOut <= 0.05) return 0.0;

  float rs = RL_MQ4 * (VCC_BOARD - vOut) / vOut;
  float ratio = rs / R0_MQ4;
  // Log-log curve fit from Hanwei MQ-4 sensitivity chart (CH4)
  float ppm = 1000.0 * pow(ratio / 1.0, -2.95);
  return constrain(ppm, 0.0, 10000.0);
}

float readMq7Ppm() {
  float adc = readAnalogAvg(PIN_MQ7_AO);
  float vOut = (adc / 1023.0) * VCC_BOARD;
  if (vOut <= 0.05) return 0.0;

  float rs = RL_MQ7 * (VCC_BOARD - vOut) / vOut;
  float ratio = rs / R0_MQ7;
  // Curve fit from Hanwei MQ-7 datasheet (CO)
  float ppm = 100.0 * pow(ratio, -1.52);
  return constrain(ppm, 0.0, 2000.0);
}

int readMhz19Co2() {
  // Flush stale bytes if any
  while (Serial1.available() > 0) {
    Serial1.read();
  }

  Serial1.write(mhz19Cmd, 9);
  delay(25);

  byte resp[9];
  if (Serial1.available() >= 9) {
    Serial1.readBytes(resp, 9);
    byte checksum = 0;
    for (int i = 1; i < 8; i++) checksum += resp[i];
    checksum = 0xFF - checksum + 1;

    if (resp[0] == 0xFF && resp[1] == 0x86 && resp[8] == checksum) {
      int ppm = ((int)resp[2] << 8) | resp[3];
      if (ppm > 0 && ppm <= 5000) {
        lastValidCo2 = ppm;
      }
    }
  }
  return lastValidCo2;
}

float readWaterLevelCm() {
  // Take 3 pings and pick the valid one to avoid JSN-SR04T blind-zone glitches
  float validDist = -1.0;

  for (int i = 0; i < 3; i++) {
    digitalWrite(PIN_TRIG, LOW);
    delayMicroseconds(4);
    digitalWrite(PIN_TRIG, HIGH);
    delayMicroseconds(15);
    digitalWrite(PIN_TRIG, LOW);

    long duration = pulseIn(PIN_ECHO, HIGH, 30000); // 30ms timeout (~5m max)
    if (duration > 0) {
      float distCm = (duration * 0.0343) / 2.0;
      if (distCm >= 20.0 && distCm <= 600.0) {
        validDist = distCm;
        break;
      }
    }
    delay(20);
  }

  if (validDist < 0) return 0.0;
  float level = TANK_HEIGHT_CM - validDist;
  return (level > 0.0) ? level : 0.0;
}

float computeRiskIndex(float ch4, float co, int co2, float temp, float level, bool coverOpen) {
  float risk = 0.0;
  if (ch4 > TH_CH4_PPM)   risk += 0.30;
  if (co > TH_CO_PPM)     risk += 0.25;
  if (co2 > TH_CO2_PPM)   risk += 0.15;
  if (temp > TH_TEMP_C)   risk += 0.10;
  if (level > TH_LEVEL_CM) risk += 0.10;
  if (coverOpen)          risk += 0.10;
  return risk;
}

void loop() {
  unsigned long now = millis();
  if (now - lastSampleMs < SAMPLE_INTERVAL_MS) {
    return;
  }

  float dtSec = (now - lastSampleMs) / 1000.0;
  lastSampleMs = now;

  // Safely snapshot and reset flow pulse counter
  noInterrupts();
  unsigned long pulses = flowPulseCount;
  flowPulseCount = 0;
  interrupts();

  float freqHz = pulses / dtSec;
  float flowLpm = freqHz / FLOW_CAL_FACTOR;

  float temp = dht.readTemperature();
  float hum  = dht.readHumidity();
  if (isnan(temp)) temp = 0.0;
  if (isnan(hum))  hum  = 0.0;

  float mq4Ppm   = readMq4Ppm();
  float mq7Ppm   = readMq7Ppm();
  int   co2Ppm   = readMhz19Co2();
  float levelCm  = readWaterLevelCm();

  // NPN NO inductive sensor pulls line LOW when metal target is present
  bool metalDetected = (digitalRead(PIN_PROXIMITY) == LOW);
  const char* metalStr = metalDetected ? "DETECTED" : "NONE";

  float risk = computeRiskIndex(mq4Ppm, mq7Ppm, co2Ppm, temp, levelCm, !metalDetected);

  // Packet format sent to ESP8266:
  // DATA,temp,hum,mq4,mq7,co2,dist,flow,metal,risk
  String packet = "DATA,";
  packet += String(temp, 1) + ",";
  packet += String(hum, 1) + ",";
  packet += String(mq4Ppm, 0) + ",";
  packet += String(mq7Ppm, 0) + ",";
  packet += String(co2Ppm) + ",";
  packet += String(levelCm, 1) + ",";
  packet += String(flowLpm, 2) + ",";
  packet += String(metalStr) + ",";
  packet += String(risk, 2);

  Serial3.println(packet);
  Serial.println("[TX -> ESP] " + packet);
}
