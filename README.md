# 🏠 eHealth Smart Home Platform

> Real-time health and environment monitoring for smart homes — built with Arduino, Raspberry Pi, Node-RED, and an Android PWA.

**ISEP · IX 2431 · Team Alpha — Group 1**
Supervised by Dr. Saad EL JAOUHARI & Ketul Sanjaykumar PATEL

---

## What It Does

Monitors an elderly person living alone:

| Sensor | Data | Source |
|---|---|---|
| Pulse sensor | Heart rate (BPM) | Arduino 1 (fixed) |
| DHT11 | Home temperature & humidity | Arduino 1 (fixed) |
| SGP30 | CO₂ level (ppm) | Arduino 1 (fixed) |
| HC-SR04 | Presence detection (cm) | Arduino 1 (fixed) |
| NTC thermistor | Body temperature (°C) | Arduino 2 (wearable) |
| BMA456 | Step count | Arduino 2 (wearable) |
| ADXL345 | Fall detection | Arduino 2 (wearable) |
| GPS module | Location | Arduino 2 (wearable) |
| Phone GPS + accelerometer | GPS + steps + fall | Android PWA (bonus) |

---

## Architecture

```
Arduino 1 ──── WiFi/MQTT ────► Raspberry Pi ◄─── BLE ──── Arduino 2
                                     │
                               Mosquitto broker
                               Node-RED server
                                     │
                              Browser Dashboard
                              http://PI_IP:1880/ui

Android Phone ── WebSocket/MQTT ──►  Mosquitto (port 9001)
```

---

## Repo Structure

```
ehealth-smart-home/
│
├── README.md
│
├── arduino/
│   ├── fix_platform/
│   │   └── fix_platform.ino          ← Arduino 1 (WiFi + sensors)
│   └── mobile_platform/
│       └── mobile_platform.ino       ← Arduino 2 (BLE + wearable sensors)
│
├── raspberry_pi/
│   ├── setup.sh                      ← Run this ONCE to set everything up
│   └── ble_bridge.py                 ← Runs forever: BLE → MQTT
│
├── nodered/
│   └── flows.json                    ← Import this into Node-RED
│
└── mobile_app/
    ├── index.html                    ← Android PWA app
    ├── manifest.json                 ← Makes it installable
    └── sw.js                         ← Offline support
```

---

## Prerequisites

| What | Where to get |
|---|---|
| Raspberry Pi 4 (any RAM) | — |
| Arduino UNO R4 WiFi × 2 | — |
| Arduino IDE 2.x | https://www.arduino.cc/en/software |
| Chrome on Android (for PWA) | Play Store |

**Arduino libraries** — install via Arduino IDE → Library Manager:
- `ArduinoBLE`
- `ArduinoMqttClient`
- `DHT sensor library` (by Adafruit)
- `Adafruit SGP30`
- `Adafruit ADXL345`
- `TinyGPS++`
- `Grove BMA456` (arduino_bma456)
- `rgb_lcd`

---

## Quick Start — 5 Steps

### Step 1 — Set up the Raspberry Pi

SSH into your Pi and run:

```bash
git clone https://github.com/YOUR_USERNAME/ehealth-smart-home.git
cd ehealth-smart-home/raspberry_pi
chmod +x setup.sh
./setup.sh
```

This installs Mosquitto, Node-RED, the dashboard plugin, Python libraries, and configures everything automatically.

> ⚠️ When prompted for an MQTT password, type: **nima**

After it finishes, reboot:
```bash
sudo reboot
```

---

### Step 2 — Import the Node-RED Dashboard

1. Open your browser → `http://PI_IP:1880`
2. Menu (☰) → **Import** → paste the contents of `nodered/flows.json` → **Import**
3. Click any MQTT node → edit the broker → **Security** tab → enter:
   - Username: `nima`
   - Password: `nima`
4. Click **Deploy**
5. View dashboard: `http://PI_IP:1880/ui`

---

### Step 3 — Upload Arduino 1 (Fix Platform)

1. Open `arduino/fix_platform/fix_platform.ino` in Arduino IDE
2. Edit these lines at the top:

```cpp
const char SSID[]   = "YOUR_WIFI_NAME";      // must be 2.4 GHz
const char PASS[]   = "YOUR_WIFI_PASSWORD";
const char BROKER[] = "YOUR_PI_IP";          // e.g. 192.168.1.100
```

3. Select board: **Arduino UNO R4 WiFi**
4. Upload → open Serial Monitor at **115200 baud**
5. You should see:
```
[WiFi] Connected ✓
[WiFi] IP: 192.168.x.x
[MQTT] Connected ✓
```

---

### Step 4 — Upload Arduino 2 (Mobile Platform)

1. Open `arduino/mobile_platform/mobile_platform.ino` in Arduino IDE
2. No WiFi config needed — it uses BLE only
3. Upload → LCD shows: `BLE Advertising — Waiting for Pi..`
4. Start the BLE bridge on the Pi:

```bash
python3 ~/ehealth-smart-home/raspberry_pi/ble_bridge.py
```

5. Within 15 seconds the Pi connects → Arduino LCD shows `Pi Connected!`

---

### Step 5 — Deploy the Android App

On the Raspberry Pi:

```bash
cd ~/ehealth-smart-home/mobile_app
python3 -m http.server 8080
```

On your Android phone (Chrome):

1. Open `http://PI_IP:8080`
2. Tap ⋮ → **Add to Home Screen** → **Add**
3. Open the app → tap ⚙️ → enter:
   - Broker IP: `YOUR_PI_IP`
   - Port: `9001`
   - Username: `nima`
   - Password: `nima`
4. Tap **Connect** → start GPS, Pedometer, Fall Detection

---

## MQTT Topics

All payloads are plain strings.

| Topic | Published by | Format | Example |
|---|---|---|---|
| `/pulse` | Arduino 1 | integer | `"72"` |
| `/temperature/home` | Arduino 1 | float | `"22.5"` |
| `/humidity` | Arduino 1 | float | `"48.0"` |
| `/co2` | Arduino 1 | integer | `"850"` |
| `/distance` | Arduino 1 | float | `"45.2"` |
| `/temperature/body` | Arduino 2 | float | `"36.8"` |
| `/steps` | Arduino 2 / Phone | integer | `"3450"` |
| `/fall` | Arduino 2 / Phone | `"1"` or `"0"` | `"1"` |
| `/gps` | Arduino 2 / Phone | JSON | `{"lat":48.85,"lon":2.35}` |

---

## Troubleshooting

**Arduino stuck on `Connecting to WiFi...`**
→ Network must be **2.4 GHz**. Arduino UNO R4 WiFi does not support 5 GHz.

**MQTT error code -2**
→ IP address is `0.0.0.0` — WiFi connected but no IP assigned yet. The provided code handles this automatically. Check your broker IP is correct.

**BLE bridge can't find Arduino 2**
→ Make sure `mobile_platform.ino` is uploaded and the board is powered. The bridge retries every 5 seconds automatically.

**Android app GPS says "access denied"**
→ Open `chrome://flags/#unsafely-treat-insecure-origin-as-secure` in Chrome on Android, add `http://PI_IP:8080`, set to **Enabled**, relaunch.

**Node-RED shows "Waiting for data..."**
→ Check MQTT credentials are set on the broker node (username + password). Click Deploy after any change.

---

## Dashboard

| Tab | Shows |
|---|---|
| ❤️ Vital Signs | Heart rate gauge + chart, body temperature gauge + chart |
| 🏠 Home Environment | Home temp, humidity, CO₂, presence detection |
| 🏃 Activity & Location | Steps + goal, fall status, GPS + Google Maps link |
| 🚨 Alerts | Live status for all 6 sensors + alert timeline |

---

## License

MIT — free to use, modify, and distribute.
