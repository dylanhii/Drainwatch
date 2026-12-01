# IoT-Based Drainage Monitoring with Automated Alerts and Forecasting
**Majlis Daerah Limbang (MDL) | Final Year Project (Dylan Hii, UTS)**

## System Architecture (3× ESP32-S3)
1. **Sensor Node A** (`CoreFiles/ESPNodeA.ino`) — ESP32-S3 #1 at Drainage Location A
   - Ultrasonic Sensor (Water Level) + Rain Sensor + Solar Panel & Rechargeable Battery
   - Transmits readings every 30 seconds via **ESP-NOW** to the Main Hub.
2. **Sensor Node B** (`CoreFiles/ESPNodeB.ino`) — ESP32-S3 #2 at Drainage Location B
   - Ultrasonic Sensor (Water Level) + Rain Sensor + Solar Panel & Rechargeable Battery
   - Transmits readings every 30 seconds via **ESP-NOW** to the Main Hub.
3. **Main Hub** (`CoreFiles/ESPBase.ino`) — ESP32-S3 #3
   - Receives ESP-NOW packets from Node A and Node B and forwards them over Wi-Fi/HTTP to the Backend Server.
4. **Backend / Cloud Server** (`server.js`)
   - Stores historical readings (`data/history.json`), runs the Threshold Algorithm (`SAFE` / `WARNING` / `DANGER`), and runs LSTM-based multi-step forecasting (+5m, +10m, +15m).
5. **IoT Web Dashboard** (`index.html`)
   - **Simulation Prototype Mode**: Works standalone in any browser with scenario presets (*Dry*, *Moderate Rain*, *Monsoon Surge*, *Flash Flood*), manual sliders, real-time + LSTM forecast chart, and **Automated Early Warning Notifications** (Requirement #5).
   - **Live ESP32-S3 Hub Mode**: Connects to `server.js` to display live hardware telemetry.

## ESP32-S3 Pinout (Node A & Node B)
| Component | ESP32-S3 GPIO |
|---|---|
| Ultrasonic TRIG | GPIO 4 |
| Ultrasonic ECHO | GPIO 5 |
| Rain Sensor Analog (AO) | GPIO 6 |
| Rain Sensor Digital (DO) | GPIO 7 |
| Battery Voltage ADC | GPIO 8 |
| Solar Voltage ADC | GPIO 9 |
| Status LED | GPIO 2 |

## Quick Start
1. **Run the Backend & Dashboard**:
   ```bash
   node server.js
   ```
   Open `http://localhost:3000` in your browser (or open `index.html` directly for standalone Simulation Mode).
2. **Flash the 3× ESP32-S3 Boards**:
   - Flash `CoreFiles/ESPBase.ino` to ESP32-S3 #3 (Main Hub), open Serial Monitor to copy its STA MAC address, and set your Wi-Fi SSID/password + PC IP (`http://<YOUR_IP>:3000/api/telemetry`).
   - Paste the Main Hub MAC address into `MAIN_HUB_MAC` in `CoreFiles/ESPNodeA.ino` and `CoreFiles/ESPNodeB.ino`, then flash them to ESP32-S3 #1 and #2.
