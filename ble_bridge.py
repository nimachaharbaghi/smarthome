#!/usr/bin/env python3
# ═══════════════════════════════════════════════════════════
#  eHealth BLE → MQTT Bridge
#  Runs on Raspberry Pi — started automatically by systemd
#
#  Connects to Arduino 2 ("eHealth-Mobile") over BLE and
#  forwards all sensor data to the local MQTT broker.
#
#  Manual run:  python3 ble_bridge.py
# ═══════════════════════════════════════════════════════════

import asyncio
import paho.mqtt.client as mqtt
from bleak import BleakClient, BleakScanner
from datetime import datetime

# ── BLE settings ──────────────────────────────────────────
DEVICE_NAME  = "eHealth-Mobile"

CHAR_TEMP    = "19b10001-e8f2-537e-4f6c-d104768a1214"
CHAR_STEPS   = "19b10002-e8f2-537e-4f6c-d104768a1214"
CHAR_FALL    = "19b10003-e8f2-537e-4f6c-d104768a1214"
CHAR_GPS     = "19b10004-e8f2-537e-4f6c-d104768a1214"

# ── MQTT settings ─────────────────────────────────────────
MQTT_HOST = "localhost"
MQTT_PORT = 1883
MQTT_USER = "nima"
MQTT_PASS = "nima"

# ─────────────────────────────────────────────────────────
def log(tag, msg):
    t = datetime.now().strftime("%H:%M:%S")
    print(f"[{t}] [{tag}] {msg}", flush=True)

# ── MQTT setup ────────────────────────────────────────────
mqtt_client = mqtt.Client(client_id="ble_bridge")
mqtt_client.username_pw_set(MQTT_USER, MQTT_PASS)

def on_connect(client, userdata, flags, rc):
    if rc == 0:
        log("MQTT", f"Connected to broker ✓")
    else:
        log("MQTT", f"Connection failed (code {rc})")

mqtt_client.on_connect = on_connect
mqtt_client.connect(MQTT_HOST, MQTT_PORT, keepalive=60)
mqtt_client.loop_start()

def publish(topic, value):
    mqtt_client.publish(topic, str(value), qos=0)
    log("→ MQTT", f"{topic}  =  {value}")

# ── BLE notification callbacks ────────────────────────────
def on_temp(sender, data):
    publish("/temperature/body", data.decode("utf-8").strip())

def on_steps(sender, data):
    publish("/steps", data.decode("utf-8").strip())

def on_fall(sender, data):
    value = data.decode("utf-8").strip()
    publish("/fall", value)
    if value == "1":
        log("BLE", "⚠️  FALL DETECTED — alert published")

def on_gps(sender, data):
    publish("/gps", data.decode("utf-8").strip())

# ── Main loop ─────────────────────────────────────────────
async def main():
    print("╔══════════════════════════════════════╗")
    print("║  eHealth BLE → MQTT Bridge           ║")
    print("║  Looking for: eHealth-Mobile         ║")
    print("╚══════════════════════════════════════╝")

    while True:
        try:
            log("BLE", f"Scanning for '{DEVICE_NAME}'...")
            device = await BleakScanner.find_device_by_name(DEVICE_NAME, timeout=15.0)

            if device is None:
                log("BLE", "Not found — retrying in 5s...")
                await asyncio.sleep(5)
                continue

            log("BLE", f"Found: {device.address} — connecting...")

            async with BleakClient(device, timeout=20.0) as client:
                log("BLE", "Connected ✓ — subscribing to characteristics...")

                await client.start_notify(CHAR_TEMP,  on_temp)
                await client.start_notify(CHAR_STEPS, on_steps)
                await client.start_notify(CHAR_FALL,  on_fall)
                await client.start_notify(CHAR_GPS,   on_gps)

                log("BLE", "All notifications active — forwarding to MQTT\n")

                while client.is_connected:
                    await asyncio.sleep(1)

                log("BLE", "Arduino 2 disconnected")

        except KeyboardInterrupt:
            log("SYS", "Stopped by user")
            break
        except Exception as e:
            log("ERR", f"{type(e).__name__}: {e} — retrying in 5s...")
            await asyncio.sleep(5)

    mqtt_client.loop_stop()
    mqtt_client.disconnect()

if __name__ == "__main__":
    asyncio.run(main())
