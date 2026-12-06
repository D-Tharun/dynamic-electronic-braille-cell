# Dynamic Electronic Braille Cell Display Node

[![Platform](https://img.shields.io/badge/MCU-ESP32%20DevKit%20V1%20%7C%20PCA9685-00979D.svg)](#4-circuit-diagram--hardware-design)
[![Actuators](https://img.shields.io/badge/Actuators-6x%20MG90S%20Metal--Gear%20Servos-purple.svg)](#4-circuit-diagram--hardware-design)
[![Cost](https://img.shields.io/badge/BOM%20Cost-%3C%20%E2%82%B92%2C350%20(%2428)-green.svg)](#6-experimental-outputs--results)

A low-cost, high-torque **Dynamic Electronic Braille Cell Display Node** designed to make real-time tactile Braille literacy accessible for visually impaired learners and special-education schools. Built with an **ESP32 DevKit V1**, an **NXP PCA9685 16-channel 12-bit I2C PWM driver**, and **six TowerPro MG90S metal-gear micro servos** powered by an isolated **5V 5A** rail with **1000 µF** bulk decoupling.

> **Full Project Report:** [docs/BRAILLE_REPORT.pdf](docs/BRAILLE_REPORT.pdf)

---

## Table of Contents

1. [Project Photos](#1-project-photos)
2. [What We Tried to Establish (Problem & Objectives)](#2-what-we-tried-to-establish-problem--objectives)
3. [What We Built (System Architecture & Mechanical Design)](#3-what-we-built-system-architecture--mechanical-design)
4. [Circuit Diagram & Hardware Design](#4-circuit-diagram--hardware-design)
5. [Firmware & Translation Logic](#5-firmware--translation-logic)
6. [Experimental Outputs & Results](#6-experimental-outputs--results)
7. [How It Is Useful (Community Impact & Future Scope)](#7-how-it-is-useful-community-impact--future-scope)
8. [Getting Started](#8-getting-started)

---

## 1. Project Photos

| Benchtop Prototype Setup | Top-Down 6-Servo Matrix Assembly |
| :---: | :---: |
| ![Benchtop Prototype Photo](docs/images/prototype_bench_photo.jpg) | ![Top-Down Prototype View](docs/images/prototype_top_view.jpg) |

---

## 2. What We Tried to Establish (Problem & Objectives)

Tactile Braille literacy is essential for spelling, grammar, mathematical notation, and independent education—capabilities that audio screen readers alone cannot replace. However, existing options face severe barriers:
- **Commercial Piezoelectric Displays:** Cost **$2,000–$5,000**, require **100V–200V** drive electronics, and are mechanically fragile—making them unaffordable for most public schools and students in developing regions.
- **Low-Cost Solenoid Prototypes:** Electromagnetic push-pull solenoids suffer from rapid thermal runaway ($> 75\,^\circ\text{C}$) during continuous dot holding, coil burnout, and weak holding force ($< 0.2\text{ N}$) that collapses under fingertip reading pressure.

### Engineering Objectives
1. **Standard Tactile Ergonomics:** Actuate a 2×3 Braille grid following BANA spacing criteria (**2.5 mm** dot pitch, **0.8–1.0 mm** raised elevation).
2. **High Holding Torque:** Deliver $> 2.0\text{ kg}\cdot\text{cm}$ stall torque ($> 2.0\text{ N}$ vertical holding force) using **MG90S metal-gear micro servos** at safe **5V DC** and low operating temperatures ($< 35\,^\circ\text{C}$).
3. **Hardware PWM Offloading:** Offload 50 Hz timing-critical PWM generation from the ESP32 to an **NXP PCA9685** over **100 kHz I2C**, eliminating interrupt/serial jitter.
4. **Brownout-Free Inrush Power Integrity:** Isolate the **5V 5A** servo rail with a **1000 µF 16V low-ESR capacitor** to absorb **2.85 A** simultaneous 6-servo inrush surges without resetting the ESP32.
5. **Dual Input & Software Calibration:** Support **USB-UART (115200 bps)** and **Bluetooth SPP**, Grade-1 ASCII-to-Braille translation, and per-servo direction/pulse calibration.
6. **Extreme Affordability:** Keep total Bill of Materials strictly under **₹2,500**.

---

## 3. What We Built (System Architecture & Mechanical Design)

The node operates as a four-stage mechatronic pipeline:
1. **User Input Stage:** Receives ASCII characters (`A–Z`, `a–z`, `0–9`, punctuation, space) via **USB-UART** or **2.4 GHz Bluetooth SPP**.
2. **Controller Stage (ESP32 DevKit V1):** Normalizes lowercase to uppercase, looks up the 6-bit Grade-1 Braille bitmask, applies per-servo direction/pulse calibration, and sends commands over I2C (`GPIO 21` SDA, `GPIO 22` SCL).
3. **PWM Driver Stage (PCA9685 @ `0x40`):** Uses its onboard 25 MHz oscillator to generate 12-bit, 50 Hz PWM signals across 6 channels.
4. **Electro-Mechanical Actuation Stage:** Six **MG90S** servos rotate between $0^\circ$ (flush $0\text{ mm}$) and $90^\circ$ ($0.8\text{–}1.0\text{ mm}$ raised), pushing guided vertical brass pins assisted by light return springs.

### System Architecture

```mermaid
flowchart LR
    A["User Input Stream<br/>USB-UART (115200 bps)<br/>or Bluetooth SPP"] --> B["ESP32 DevKit V1<br/>ASCII Normalization<br/>+ 6-Bit Grade-1 Lookup"]
    B -->|"I2C Bus 100 kHz<br/>GPIO 21 SDA / 22 SCL"| C["NXP PCA9685 (0x40)<br/>16-Ch 12-Bit PWM<br/>50 Hz Frame (25 MHz Osc)"]
    C -->|"6x PWM (Ch 0,1,2,5,3,4)"| D["6x TowerPro MG90S<br/>Metal-Gear Servos<br/>2.2 kg.cm Torque"]
    D -->|"0 deg / 90 deg Pushrods"| E["2x3 Braille Cell<br/>2.5 mm BANA Pitch<br/>0.88 mm Raised Lift"]
    P["5V 5A DC Adapter<br/>+ 1000 uF Low-ESR Cap"] -->|"Isolated Servo Rail"| C
    P -->|"Shared Common GND"| B
```

### Mechanical Assembly Guide
![Servo Based Braille Dot Assembly Guide](docs/images/assembly_guide.png)

---

## 4. Circuit Diagram & Hardware Design

![Hardware Circuit Schematic](docs/images/circuit_diagram.png)

### Pin-to-Pin & Channel Allocation Matrix

| Signal / Module | ESP32 / Power Connection | Notes |
| :--- | :--- | :--- |
| **PCA9685 `SDA`** | `GPIO 21` | I2C data line (`100 kHz` standard mode) |
| **PCA9685 `SCL`** | `GPIO 22` | I2C clock line (`100 kHz` standard mode) |
| **PCA9685 `VCC`** | `3V3` Pin | 3.3 V logic supply for PCA9685 controller |
| **PCA9685 `GND`** | `GND` (Common Bus) | Shared 0 V logic/power reference |
| **5V 5A PSU `(+)`** | PCA9685 `V+` Screw Terminal | High-current 5.0 V rail dedicated to 6 servos |
| **5V 5A PSU `(-)`** | Common Ground Bus | Joined with ESP32 `GND` & PCA9685 `GND` |
| **1000 µF 16V Cap** | Across PCA9685 `V+` and `GND` | Low-ESR bulk reservoir; keeps ripple $< 74\text{ mV}$ |
| **Braille Dots 1–6** | PCA9685 Channels `0, 1, 2, 5, 3, 4` | 3-pin headers (Orange: PWM, Red: 5V, Brown: GND) |

> **2×3 Braille Matrix Channel Map:** `Dot 1 (Top-L) -> Ch 0`, `Dot 2 (Mid-L) -> Ch 1`, `Dot 3 (Bot-L) -> Ch 2`, `Dot 4 (Top-R) -> Ch 5`, `Dot 5 (Mid-R) -> Ch 3`, `Dot 6 (Bot-R) -> Ch 4`.

### Hardware Bill of Materials (BOM)

| Component | Role | Key Specifications | Qty |
| :--- | :--- | :--- | :---: |
| **ESP32 DevKit V1 (30-pin)** | Master controller | Dual-core Xtensa LX6 @ 240 MHz, Bluetooth/Wi-Fi, Hardware I2C | 1 |
| **NXP PCA9685 PWM Driver** | 16-ch 12-bit PWM generator | I2C slave `0x40`, 50 Hz output, 25 MHz internal oscillator | 1 |
| **TowerPro MG90S Servos** | Tactile dot actuators | Metal gears, $2.2\text{ kg}\cdot\text{cm}$ stall torque @ 4.8 V, $0.10\text{ s}/60^\circ$ | 6 |
| **5V 5A DC Power Adapter** | Isolated servo supply | Dedicated high-current rail for simultaneous 6-servo motion | 1 |
| **1000 µF 16V Capacitor** | Bulk decoupling reservoir | Low-ESR electrolytic capacitor absorbing $2.85\text{ A}$ inrush transients | 1 |
| **Tactile Pins, Tubes & Springs** | Vertical guidance & retraction | 2.0 mm rounded brass pins, low-friction sleeves, return springs | 6 sets |
| **Breadboard, Jumpers & USB Cable** | Interconnect & UART link | Common ground bonding bus + 115200 bps USB programming/console | 1 set |

---

## 5. Firmware & Translation Logic

- **Firmware File:** [`firmware/esp32_braille_node/esp32_braille_node.ino`](firmware/esp32_braille_node/esp32_braille_node.ino) *(synthesized from the architecture, lookup tables, channel mapping, and pulse calibration equations documented in `BRAILLE_REPORT.pdf`)*
- **12-Bit PWM Calibration (@ 50 Hz, $20\text{ ms}/4096 \approx 4.8828\text{ }\mu\text{s/tick}$):**
  - Unraised / Flush ($0^\circ$, $0\text{ mm}$): `downPulse = 205` counts ($\sim 1.0\text{ ms}$)
  - Raised ($90^\circ$, $0.8\text{–}1.0\text{ mm}$): `upPulse = 307` counts ($\sim 1.5\text{ ms}$)
  - Direction inversion per channel:
    ```cpp
    pulse = reverseDir[i]
        ? (isRaised ? downPulse[i] : upPulse[i])
        : (isRaised ? upPulse[i]   : downPulse[i]);
    ```
- **Deterministic Non-Blocking State Machine:** Uses a FIFO ring buffer and `millis()` timing (`IDLE -> CHARACTER_RECEIVED -> TRANSLATING -> ACTUATING -> HOLDING (2000 ms) -> CLEARING`) so incoming USB-UART and Bluetooth characters never drop during actuation.

### Closed-Loop Translation & Actuation Workflow

```mermaid
flowchart TD
    S(["START / POWER-ON"]) --> I["Init UART (115200 bps), Bluetooth SPP,<br/>I2C (100 kHz), PCA9685 (0x40 @ 50 Hz)<br/>Clear Cell to 0 deg (205 counts)"]
    I --> Q{"IDLE: Character in<br/>FIFO Ring Queue?"}
    Q -- "No" --> Q
    Q -- "Yes" --> N["Normalize Lowercase (a-z -> A-Z)<br/>Lookup 6-Bit Grade-1 Braille Bitmask"]
    N --> P["Compute Per-Dot PWM Ticks<br/>Apply reverseDir[6], downPulse (205), upPulse (307)"]
    P --> A["Dispatch 6x PWM over I2C to PCA9685<br/>Actuate MG90S Servos (< 78 ms)"]
    A --> SP{"Space / Clear<br/>Character?"}
    SP -- "No" --> H["HOLDING State (2000 ms)<br/>Maintain 2.35 N Tactile Holding Force"]
    H --> CL["Clear All 6 Dots to 0.00 mm<br/>(120 ms Return-Spring Settle)"]
    SP -- "Yes" --> CL
    CL --> Q
```

---

## 6. Experimental Outputs & Results

### Empirical Benchmark Summary

| Evaluation Metric | Target Specification | Measured Output |
| :--- | :--- | :--- |
| **Character Recognition Accuracy** | 100% (A–Z, 0–9, punctuation) | **100%** verified (`A=0x01`, `B=0x03`, `C=0x09`, `Z=0x35`, etc.) |
| **Mechanical Refresh Latency** | $< 100\text{ ms}$ | **78 ms** total command-to-pin-lock transition |
| **Tactile Dot Elevation** | $0.80\text{–}1.00\text{ mm}$ | **0.88 mm** raised / **0.00 mm** flush |
| **Dot Pitch Spacing** | $2.50\text{ mm} \pm 0.1\text{ mm}$ (BANA) | **Compliant** (2.5 mm center-to-center) |
| **Tactile Holding Force** | $> 2.00\text{ N}$ per dot | **2.35 N** average (zero back-driving under 2.0 N finger test) |
| **Supply Rail Ripple (6-Servo Inrush)** | $< 100\text{ mV}$ peak-to-peak | **74 mV** under **2.85 A** surge (zero ESP32 brownouts) |
| **Thermal Rise (60 min Continuous Run)** | $< 35.0\,^\circ\text{C}$ | **31.8 °C** stabilized (at $25.5\,^\circ\text{C}$ ambient) |
| **I2C Initialization Time** | Address `0x40` @ 50 Hz | **320 ms** startup init (`prescaler 0x79`) |
| **Total Prototype Fabrication Cost** | $< ₹2,500$ | **< ₹2,350 (~\$28)** — $> 90\%$ reduction vs. commercial units |

### Functional Test Plan Results (`T1`–`T12`)
All 12 bench validation tests passed—covering I2C `0x40` enumeration (`T1`), single-dot sweep (`T2`), alphabet spot checks `'A'`, `'B'`, `'C'`, `'Z'` (`T3`–`T6`), instant space clearing (`T7`), lowercase normalization (`T8`), simultaneous 6-dot actuation ripple (`T9`), 2.0 N fingertip depression resistance (`T10`), 20-character streaming at 2 s intervals with zero drops (`T11`), and 60-minute continuous thermal cycling (`T12`).

---

## 7. How It Is Useful (Community Impact & Future Scope)

- **Bridges the Tactile Literacy Divide:** Delivers durable refreshable Braille hardware for **< ₹2,350**, enabling special-education schools and NGOs in developing regions to deploy multi-unit interactive learning stations instead of relying on $2,000+ commercial imports.
- **Public Accessibility Integration:** Can be adapted for railway/transit announcement panels, hospital queuing displays, and ATM keypad overlays.
- **Modular Multi-Cell Scalability:** Up to **62 PCA9685** boards can share the same 2-wire I2C bus to build **20-cell or 40-cell** continuous reading lines.
- **Planned Enhancements:** Dedicated Android/iOS BLE reader app, SLA 3D-printed micro-linkages (60% size reduction), dual-18650 Li-Ion BMS for 8+ hours portable runtime, **SSD1306 128×64 OLED** debug screen (at I2C `0x3C`, visible on the breadboard in the bench prototype), Perkins-style 6-key input, and Grade-2 contracted Braille parsing.

---

## 8. Getting Started

1. Open [`firmware/esp32_braille_node/esp32_braille_node.ino`](firmware/esp32_braille_node/esp32_braille_node.ino) in **Arduino IDE 2.3+** with the **Espressif ESP32** board package installed.
2. Install the **Adafruit PWM Servo Driver Library** (`Adafruit_PWMServoDriver`).
3. Wire the hardware per the [Circuit Diagram](docs/images/circuit_diagram.png) (ensure the external **5V 5A** supply powers PCA9685 `V+` with the **1000 µF** decoupling capacitor and shared `GND` bus).
4. Select **ESP32 Dev Module**, upload, and open Serial Monitor at **115200 baud** (or pair via Bluetooth to **`Braille_Cell_Node`**).
5. Send text characters (`A–Z`, `0–9`, punctuation) to actuate the 6-dot Braille cell, or `~` to immediately reset all pins to $0^\circ$ baseline.
