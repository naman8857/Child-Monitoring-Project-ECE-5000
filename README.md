<div align="center">

# Smart Child Monitoring & Comfort Control System

**ECE 5000 Electrical Engineering Design Project**  
Low-voltage room monitoring, alerting, and remote comfort control using an **ESP32-S3 CAM**.

<p>
  <img src="https://img.shields.io/badge/Course-ECE%205000-1f6feb" alt="ECE 5000 badge" />
  <img src="https://img.shields.io/badge/Controller-ESP32--S3%20CAM-0ea5e9" alt="ESP32-S3 CAM badge" />
  <img src="https://img.shields.io/badge/Power-12V%20Protected-22c55e" alt="12V protected badge" />
  <img src="https://img.shields.io/badge/Status-Prototype%20Validated-brightgreen" alt="validated badge" />
</p>

</div>

---

## Preview

| Prototype Build | Dashboard View |
|---|---|
| ![Prototype preview](assets/prototype-preview.png) | ![Dashboard preview](assets/dashboard-preview.png) |

> [!NOTE]
> The **ESP32-S3 CAM** was selected to support camera-based monitoring, but camera reliability was **not fully validated under higher overall system load** in the final prototype. The final demonstrated system focuses on **stable sensing, alerting, dashboard monitoring, and comfort control**.

## Table of Contents

- [Overview](#overview)
- [What the System Does](#what-the-system-does)
- [System Architecture](#system-architecture)
- [Hardware Stack](#hardware-stack)
- [How It Works](#how-it-works)
- [Validated Functions](#validated-functions)
- [Project Highlights](#project-highlights)
- [Future Improvements](#future-improvements)
- [Author](#author)

## Overview

This project was developed to help a caregiver monitor a child’s room in a **safe, low-voltage** way and respond when environmental conditions become uncomfortable or unsafe.

The system continuously measures:

- **Temperature**
- **Humidity**
- **Ambient light intensity**
- **Sound level**

When readings exceed programmed thresholds, the system can trigger alerts through the **dashboard**, **buzzer**, and **indicator LEDs**. The caregiver can also remotely control a **12V fan** and **12V LED strip** through a web-based dashboard.

---

## What the System Does

| Category | Capability |
|---|---|
| Monitoring | Reads room temperature, humidity, light, and sound in real time |
| Alerting | Detects abnormal conditions and switches to alert mode |
| Local Feedback | Activates buzzer and LEDs for immediate indication |
| Remote Control | Lets the caregiver turn the fan and light ON/OFF from a dashboard |
| Power Safety | Uses fused 12V input, buck conversion, and isolated load switching |
| Packaging | Integrates electronics into a cleaner 3D-printed enclosure |

---

## System Architecture

```mermaid
flowchart LR
    A[12V DC Adapter] --> B[Inline Fuse]
    B --> C[12V Rail]
    B --> D[LM2596 Buck Converter 12V to 5V]

    D --> E[ESP32-S3 CAM]
    E --> F[DHT11 Temp and Humidity Sensor]
    E --> G[BH1750 Light Sensor]
    E --> H[Analog Sound Sensor]

    E --> I[Web Dashboard]
    E --> J[Buzzer and Status LEDs]
    E --> K[MOSFET Driver Modules]

    K --> L[12V Fan]
    K --> M[12V LED Strip]
```

### Main subsystems

1. **Power and regulation** – accepts 12V input, protects it with an inline fuse, and generates 5V for logic and sensors.
2. **Sensor subsystem** – gathers environmental data from temperature/humidity, light, and sound sensors.
3. **Controller and decision logic** – compares sensor data against thresholds and determines whether the room is in a normal or alert state.
4. **Actuation subsystem** – switches the 12V fan and LED strip through MOSFET driver modules.
5. **Dashboard and user interaction** – displays live readings and allows remote comfort control.

---

## Hardware Stack

| Category | Components |
|---|---|
| Controller | Freenove **ESP32-S3 CAM** |
| Power | 12V DC adapter, DC barrel jack, inline fuse, **LM2596 buck converter**, bulk and decoupling capacitors |
| Sensors | **DHT11** temperature/humidity sensor, **BH1750** light sensor, analog sound sensor |
| Outputs | 12V DC fan, 12V LED strip, 2 × MOSFET driver modules |
| Indicators | Active buzzer, status LEDs, 220 ohm resistors |
| Build Materials | Perfboard, terminal blocks, jumper wires, heat shrink, standoffs, 3D-printed enclosure |

---

## How It Works

1. A **12V adapter** powers the system.
2. The input passes through an **inline fuse** for protection.
3. The **12V rail** powers the fan and LED strip through MOSFET drivers.
4. An **LM2596 buck converter** steps 12V down to **5V** for the ESP32-S3 CAM and sensors.
5. The microcontroller reads sensor data and compares it to threshold values.
6. If the room becomes too bright, too noisy, or otherwise abnormal, the system enters **alert mode**.
7. In alert mode, the dashboard updates and local indicators can activate.
8. The caregiver can use the dashboard to manually control the **fan** and **light**.

---

## Validated Functions

Final prototype testing confirmed the following features:

- [x] Safe startup of the full system
- [x] Temperature and humidity sensing
- [x] Light sensing
- [x] Sound-based alert triggering
- [x] Manual fan control
- [x] Manual light control
- [x] Local buzzer and LED alert indication
- [x] Return to normal state after abnormal conditions are removed
- [x] Short-term stable operation without freezing or unexpected resets
- [ ] Camera reliability under full system load

---

## Project Highlights

### Electrical design focus
- Protected **12V input architecture**
- Efficient **12V to 5V** regulation using LM2596
- Safer switching of 12V loads using **MOSFET driver modules**
- Separation of control electronics from higher-current output loads

### Embedded systems focus
- Multi-sensor data acquisition
- Threshold-based decision logic
- Alert-state handling
- Web-based monitoring and manual control

### Product design focus
- Cleaner internal layout using perfboard and organized wiring
- 3D-printed enclosure for better presentation and safer packaging
- Practical prototype intended to look more like a real product than a loose breadboard build

---

## Future Improvements

Possible next-version improvements include:

- Improved power design for reliable camera operation under full load
- Custom PCB instead of module-based perfboard wiring
- Smarter alert filtering to reduce false alarms
- Better classification of alert cause (sound, light, temperature, etc.)
- Cleaner and more user-friendly dashboard design
- More polished enclosure and internal cable management

---

## Main Firmware

The primary firmware referenced in the project documentation is:

```text
Child_Monitoring_System.ino
```

---

## Author

**Naman Arora**  
ECE 5000 – Electrical Engineering Design

---

## Acknowledgment

Developed as part of the **Smart Child Monitoring & Comfort Control System** design project for **ECE 5000**.
