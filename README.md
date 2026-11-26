# Multiparameter Measurement Smart Sensor Node

> An IoT-enabled, low-cost embedded platform that monitors gases, water, proximity, temperature and humidity from a single node and streams live data to a cloud dashboard.

![Platform](https://img.shields.io/badge/MCU-ATmega2560%20%2B%20ESP8266-blue)
![Language](https://img.shields.io/badge/Firmware-Embedded%20C%2FC%2B%2B-green)
![Connectivity](https://img.shields.io/badge/Connectivity-Wi--Fi%20(HTTP%20%2F%20MQTT)-orange)
![Status](https://img.shields.io/badge/Status-Academic%20Project-lightgrey)

---

## Table of Contents

1. [Overview](#overview)
2. [Problem Statement](#problem-statement)
3. [Key Features](#key-features)
4. [System Architecture](#system-architecture)
5. [Hardware Components](#hardware-components)
6. [Wiring Reference](#wiring-reference)
7. [Measurement Models](#measurement-models)
8. [Firmware and Data Flow](#firmware-and-data-flow)
9. [Getting Started](#getting-started)
10. [Test Results](#test-results)
11. [Limitations](#limitations)
12. [Future Scope](#future-scope)
13. [Applications](#applications)
14. [Project Team](#project-team)
15. [References](#references)

---

## Overview

Industrial plants, water networks and urban infrastructure need continuous monitoring, yet most deployments still depend on manual checks or standalone single-purpose devices. This project integrates multiple sensors into **one compact node** built around an **Arduino Mega + WiFi R3 (ATmega2560 + ESP8266)** board. The node reads all sensors in real time, evaluates them against safety thresholds, and publishes the readings to a **cloud dashboard** viewable from any connected device.

The design goals are to be **low-cost, compact, modular and energy-efficient**.

## Problem Statement

Traditional monitoring systems typically:

- Track only **one parameter per device**, so several devices are needed for full coverage.
- Rely on **manual observation**, which delays response to hazards such as toxic gas leaks or abnormal water levels.
- Offer little **real-time analysis or alerting**, and are hard to scale.

This project addresses these gaps with an integrated, threshold-aware, cloud-connected multi-parameter node.

## Key Features

- **Multi-parameter sensing:** methane, carbon monoxide, CO2, temperature, humidity, water level, water flow and metallic-object proximity.
- **Real-time cloud dashboard:** live readings, graphs and status indicators for remote monitoring.
- **Threshold-based alerts:** each parameter is compared with predefined safety limits and combined into a composite risk index.
- **Manhole cover monitoring:** an inductive proximity sensor reports "Open" or "Closed" status.
- **Hybrid interfacing:** analog, digital I/O, UART and interrupt-driven inputs on one board.
- **Modular and scalable:** extra sensors or nodes can be added without redesigning the system.
- **Fault tolerance:** automatic Wi-Fi reconnection after network interruptions.

## System Architecture

The system follows a three-layer design:

```
┌─────────────────────────────────────────────────────────────────┐
│  SENSING LAYER                                                  │
│  MQ-4 · MQ-7 · MH-Z19 · DHT11 · JSN-SR04T · YF-S401 · LJ12A3     │
└───────────────────────────────┬─────────────────────────────────┘
                                │ analog / digital / UART / pulse
┌───────────────────────────────▼─────────────────────────────────┐
│  PROCESSING LAYER                                               │
│  ATmega2560: acquisition, filtering, calibration, risk index    │
└───────────────────────────────┬─────────────────────────────────┘
                                │ serial link to on-board ESP8266
┌───────────────────────────────▼─────────────────────────────────┐
│  COMMUNICATION & CLOUD LAYER                                    │
│  Wi-Fi (HTTP / MQTT) → storage · dashboard · alerts             │
└─────────────────────────────────────────────────────────────────┘
```

**Workflow:** sensors collect data → firmware processes and formats it → data is sent over Wi-Fi → the cloud stores and displays it → alerts fire when thresholds are exceeded.

## Hardware Components

| Component | Measures | Key specifications |
|---|---|---|
| **Mega + WiFi R3 (ATmega2560 + ESP8266)** | Controller and Wi-Fi | Combined MCU and Wi-Fi module with analog and digital I/O |
| **MQ-4** | Methane / flammable gas | 300 to 10,000 ppm, 5 V heater |
| **MQ-7** | Carbon monoxide | 5 V circuit, alternating heating cycle (5 V / 1.4 V) |
| **MH-Z19 (NDIR)** | CO2 | 0 to 2000 / 5000 ppm (variant dependent), 4.5 to 5.5 V, UART output |
| **DHT11** | Temperature and humidity | 0 to 50 °C, 20 to 90 % RH, 3.3 to 5.5 V |
| **JSN-SR04T-2.0** | Water level (ultrasonic) | Waterproof, 20 to 600 cm range, 5 V |
| **YF-S401** | Water flow | 0.1 to 5 L/min, pulse output, F = 98 × Q, ±2 % error |
| **LJ12A3 inductive sensor** | Metal / manhole cover detection | 6 to 36 V DC, -25 to +65 °C |

**Power:** a regulated 5 V supply for the controller and most sensors, and a separate 12 V supply for the proximity sensor, with common grounding.

## Wiring Reference

| Sensor | Sensor pin | Controller pin |
|---|---|---|
| **MQ-4** | VCC / GND / AO | 5V / GND / **A2** |
| **MQ-7** | VCC / GND / AO | 5V / GND / **A0** |
| **YF-S401** | Red / Black / Yellow (signal) | 5V / GND / interrupt-capable digital pin (**D2** in the example firmware) |
| **JSN-SR04T** | VCC / GND / Trig / Echo | 5V / GND / **D12** / **D11** |
| **LJ12A3** | Brown / Blue / Black | 5V or external supply / GND / digital input (**D8** in the example firmware) |
| **MH-Z19** | VCC / GND / TX / RX | 5V / GND / controller RX / controller TX (UART) |
| **DHT11** | VCC / Data / NC / GND | 5V / **D2** / unconnected / GND |

> **Note:** When combining all sensors on one board, assign each a unique pin. Several of the standalone examples reuse the same pins (for example D2 and D12).

## Measurement Models

Raw sensor outputs are converted into physical quantities as follows:

| Parameter | Method |
|---|---|
| **Gas (MQ-4 / MQ-7)** | Sensor resistance `Rs = RL · (Vc − Vout) / Vout`, then ppm estimated from a logarithmic relationship using `Rs/R0` and datasheet constants |
| **CO2 (MH-Z19)** | Direct ppm output over UART, no external calibration equation needed |
| **Water level** | Distance `d = v · t / 2` with `v = 343 m/s`, then level `L = H − d` where `H` is tank height |
| **Flow rate** | `Q = f / k`, from pulse frequency `f` and calibration constant `k` |
| **Temperature / humidity** | Calibrated digital output from the DHT sensor |
| **Proximity** | Binary output (0 = no detection, 1 = detection) |

**Composite risk index:**

```
R(t) = Σ wᵢ · Iᵢ(t)
```

where `wᵢ` is the weight of parameter *i* and `Iᵢ(t)` is 1 if its threshold is exceeded, otherwise 0. An alert is raised when `R(t)` crosses a predefined limit.

## Firmware and Data Flow

- **Language / IDE:** embedded C/C++ in the Arduino environment.
- **Main loop:** initialise sensors and interfaces → acquire data periodically → filter and calibrate → format packet → transmit → handle errors.
- **Interfaces used:** analog inputs (gas), UART (CO2), digital I/O (ultrasonic, proximity, DHT), and interrupts (flow pulses).
- **Protocols:** HTTP and MQTT over Wi-Fi.
- **Cloud services:** live dashboards, historical storage, remote access from mobile or desktop, and threshold alerts.

## Getting Started

### Prerequisites

- Arduino Mega + WiFi R3 (ATmega2560 + ESP8266) board
- Sensors listed above and a 5 V / 12 V power supply
- [Arduino IDE](https://www.arduino.cc/en/software)
- Libraries: DHT sensor library, plus an MH-Z19 UART library (or manual UART parsing)
- A 2.4 GHz Wi-Fi network and a cloud account for your chosen platform

### Setup

1. **Configure the board.** Set the DIP switches for the mode you need (ATmega2560 programming, ESP8266 programming, or ATmega2560 ↔ ESP8266 communication).
2. **Wire the sensors** following the [Wiring Reference](#wiring-reference), making sure no two sensors share a pin.
3. **Open the firmware** in the Arduino IDE and select the *Arduino Mega 2560* board.
4. **Set your credentials** (Wi-Fi SSID, password and cloud endpoint or API key) in the sketch.
5. **Calibrate** the MQ-4 and MQ-7 sensors in clean air to find `R0`, and allow the usual warm-up time.
6. **Upload** the sketch and open the Serial Monitor to verify readings.
7. **Open the dashboard** and confirm live data is arriving.

## Test Results

The node was tested under controlled conditions for responsiveness, stability and transmission reliability.

| Test | Observation |
|---|---|
| **Methane (MQ-4)** | Output rose with gas exposure, and the cloud dashboard reflected the increase in real time |
| **Carbon monoxide (MQ-7)** | Clear output increase, with a slight delay caused by the heating cycle, then stable readings |
| **Manhole cover (LJ12A3)** | Immediate, reliable "Open" / "Closed" transitions shown on the dashboard |
| **Humidity (DHT)** | Readings tracked moisture changes with minimal fluctuation |
| **Water level / flow / proximity** | Consistent trends and correct step-like digital behavior |
| **Cloud performance** | Average update latency of **2 to 3 seconds**, with minimal data loss on a stable network |

## Limitations

- Depends on a stable Wi-Fi connection for cloud updates.
- Gas sensors (especially MQ-series) need periodic calibration and warm-up.
- Readings show minor noise from the environment.

## Future Scope

- Machine-learning-based anomaly detection and predictive alerts
- Multi-node networks for smart-city scale deployments
- Low-power long-range links such as **LoRa** or **NB-IoT**
- Mobile app for easier monitoring
- Automated responses (ventilation, valves, alarms) triggered by sensor data
- Improved sensor calibration and accuracy

## Applications

- Industrial safety and hazardous gas detection
- Smart-city manhole and sewer monitoring
- Water resource and tank management
- Environmental and indoor air-quality monitoring
- Agriculture and greenhouse monitoring

## Project Team

**Design and Development of Multiparameter Measurement Smart Sensor Node**
Bachelor of Engineering in Electronics & Telecommunication Engineering
Government College of Engineering, Chandrapur, affiliated to Gondwana University, Gadchiroli (2025-2026)

| Name |
|---|
| Shantanu Subhash Paulzagade |
| Mayur Vijay Thakre |
| Abhishek Ghanshyam Yadav |
| Shadab Ali Haidar Ali Sayyad |

**Project Guide:** Dr. V. S. Gawali
**Head of Department:** Prof. H. M. Raza
**Principal:** Dr. P. V. Washimkar

## References

1. Hanwei Electronics, *MQ-4 and MQ-7 Gas Sensor Datasheet*.
2. Winsen Electronics, *MH-Z19 CO2 Sensor Datasheet*.
3. *JSN-SR04T Ultrasonic Sensor Module Datasheet*.
4. A. Bahga and V. Madisetti, *Internet of Things: A Hands-On Approach*, Universities Press, 2014.
5. OASIS, *MQTT Version 3.1.1 Specification*, 2014.
6. [ThingSpeak](https://thingspeak.com/) and [Firebase Realtime Database](https://firebase.google.com/) documentation.

---

*Developed as a final-year engineering project. Feel free to open an issue or reach out with questions.*
