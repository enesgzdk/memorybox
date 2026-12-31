# Memory Box

## Project Overview

Memory Box is an IoT-enabled 3D-printed octagonal photo prism powered by an ESP32 microcontroller, a ULN2003 stepper motor driver, and internal LED lighting. This repository contains both the ESP32 firmware and the web control panel featuring a 3D CSS prism interface that synchronizes device state in real time via Firebase Realtime Database. When run without live credentials, the web interface automatically falls back to an offline Demo Mode for local UI previewing.

## System Architecture

```mermaid
flowchart LR
    UI["Web Control Panel<br/>(3D CSS Prism UI)"] <-->|"Realtime Sync<br/>(/device)"| RTDB[("Firebase Realtime<br/>Database")]
    RTDB <-->|"State Polling &<br/>Updates"| ESP["ESP32 Controller"]
    ESP -->|"GPIO 18, 19, 21, 22"| DRV["ULN2003 Driver &<br/>28BYJ-48 Stepper"]
    ESP -->|"GPIO 4, 5"| LED["LED Lighting"]
    BTN["Reset / Setup Button<br/>(GPIO 14)"] -->|"Wi-Fi Reset / Home"| ESP
```

## Wiring Diagram

![Memory Box Wiring Diagram](assets/wiring-diagram.jpeg)

## Bill of Materials (BOM)

| Component | Qty | Notes |
| --- | --- | --- |
| ESP32 NodeMCU (30/38-pin) | 1 | Main Wi-Fi microcontroller |
| ULN2003 Stepper Driver Board | 1 | Driven via GPIO 18, 19, 21, 22 |
| 28BYJ-48 5V Stepper Motor | 1 | Rotates the 8-face octagonal prism |
| Yellow / Warm White LEDs + 220Ω Resistors | 2 | Internal illumination (GPIO 4, 5) |
| Tactile Push Button | 1 | Wi-Fi reset / setup (GPIO 14, internal pull-up) |
| 1000µF 16V Capacitor | 1 | Power rail smoothing |
| DC 5V 2A Power Supply & Barrel Jack | 1 | Continuous power input |
| 3D-Printed Enclosure | 1 | STL included under `cad/final 3d.stl` |

## Database Schema (JSON Mock)

The web interface and ESP32 firmware synchronize state under the `/device` node in Firebase Realtime Database:

```json
{
  "device": {
    "photoIndex": 1,
    "speed": 20,
    "led": true,
    "slideMode": false,
    "slideInterval": 60,
    "calibrate": false
  }
}
```

## Repository Structure

```text
memory-box/
├── index.html              # Main entry point and 3D prism layout
├── style.css               # 3D CSS transforms, dark theme, and responsive controls
├── app.js                  # Firebase sync, Demo Mode fallback, and UI state logic
├── config.example.js       # Template for local Firebase configuration (config.js)
├── assets/
│   ├── logo.jpg            # Project logo
│   └── wiring-diagram.jpeg # Hardware wiring schematic
├── cad/
│   └── final 3d.stl        # 3D-printable prism enclosure
├── firmware/
│   ├── memory-box.ino      # ESP32 Arduino firmware
│   └── config.example.h    # Firmware credential & AP configuration template
└── README.md
```

## Setup Note

Live Firebase credentials and personal media files have been removed from this public repository for security and privacy; copy `config.example.js` to `config.js` (and `firmware/config.example.h` to `config.h`) with your own Firebase project details to connect to hardware, or open `index.html` directly to use Demo Mode.