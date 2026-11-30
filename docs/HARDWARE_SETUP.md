# Hardware Setup & Calibration Notes

Practical bench notes for assembling and flashing the **Arduino Mega + WiFi R3 (ATmega2560 + ESP8266)** sensor node.

## 1. Unified Pin Mapping (Conflict-Free)

In individual test sketches, both the YF-S401 flow sensor and DHT11 used `D2`. When integrating all 7 sensors onto the ATmega2560, `D2` is reserved for the flow sensor's hardware interrupt (`INT0`) and the DHT11 moves to `D4`:

| Sensor | Signal Pin(s) | ATmega2560 Pin | Notes |
|---|---|---|---|
| **MQ-7 (CO)** | AO | `A0` | 5V supply; allow ~2 min heater warm-up |
| **MQ-4 (CH4)** | AO | `A2` | 5V supply; 10k load resistor on module |
| **YF-S401 (Flow)** | Yellow (Pulse) | `D2` (`INT0`) | 10k pull-up to 5V recommended |
| **DHT11 (Temp/RH)** | Data | `D4` | 3.3V-5V supply |
| **LJ12A3 (Proximity)** | Black (Signal) | `D8` | Powered from 12V; step down signal to ~4.8V using 10k / 6.8k divider |
| **JSN-SR04T (Level)** | Trig / Echo | `D12` / `D11` | Waterproof probe; minimum blind distance is ~20 cm |
| **MH-Z19B (CO2)** | TX / RX | `RX1 (19)` / `TX1 (18)` | Hardware `Serial1` at 9600 baud (cross TX->RX, RX->TX) |

> **Important (LJ12A3 12V Protection):** The LJ12A3 inductive sensor runs on a 12V supply. Do not feed its black signal wire directly into ATmega2560 `D8` without a resistor voltage divider (`10k` series + `6.8k` to GND) or an optocoupler, otherwise the 12V swing will damage the GPIO pin.

## 2. Mega + WiFi R3 DIP Switch Settings

The onboard 8-position DIP switch block routes serial lines between the CH340G USB chip, ATmega2560, and ESP8266:

| Operating Mode | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| **Flash ATmega2560 via USB** | OFF | OFF | ON | ON | OFF | OFF | OFF | OFF |
| **Flash ESP8266 via USB** | OFF | OFF | OFF | OFF | ON | ON | ON | OFF |
| **Normal Run (Mega `Serial3` <-> ESP8266 + USB Debug)** | ON | ON | ON | ON | OFF | OFF | OFF | OFF |

*Note: When flashing the ESP8266, hold the `MODE` button while pressing `RESET` to enter UART bootloader mode, and switch DIP 5-6-7 back OFF afterwards.*

## 3. Clean-Air `R0` Calibration (MQ-4 & MQ-7)

Before deploying, power the MQ-4 and MQ-7 modules in clean outdoor/indoor air for at least 15-20 minutes so the heater stabilizes, then measure `Vout`:

1. Compute sensor resistance in clean air:
   `Rs_air = RL * (5.0 - Vout) / Vout`
2. Divide by the datasheet clean-air factor (`Rs/R0` in fresh air is ~`4.4` for MQ-4 and ~`27` for MQ-7, or use your lab baseline) to update `R0_MQ4` and `R0_MQ7` in `mega_sensor_node/mega_sensor_node.ino`.
