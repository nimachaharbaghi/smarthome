// ═══════════════════════════════════════════════════════════
//  eHealth Mobile Platform — Arduino 2
//  Board  : Arduino UNO R4 WiFi
//  Sensors: NTC (body temp), ADXL345 (fall), BMA456 (steps), GPS
//  Comms  : Bluetooth Low Energy (BLE) → Raspberry Pi bridge
//
//  NO WiFi needed — data goes via BLE to the Pi,
//  which forwards it to MQTT automatically.
//
//  BLE device name: "eHealth-Mobile"
//  Characteristics:
//    19B10001 → /temperature/body
//    19B10002 → /steps
//    19B10003 → /fall
//    19B10004 → /gps
// ═══════════════════════════════════════════════════════════

#include <ArduinoBLE.h>
#include <Wire.h>
#include <math.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>
#include "rgb_lcd.h"
#include "arduino_bma456.h"
#include <TinyGPSPlus.h>

// ── Pin ───────────────────────────────────────────────────
#define TEMP_PIN A0

// ── NTC thermistor constants ──────────────────────────────
const int      B  = 4275;
const uint32_t R0 = 100000;

// ── Fall detection threshold (m/s²) ─────────────────────
const float FALL_THRESHOLD = 35.0;
// Increase if too many false alerts, decrease if falls not detected

// ── Publish interval ─────────────────────────────────────
const unsigned long INTERVAL = 2000;
unsigned long lastUpdate = 0;

// ── BLE service and characteristics ──────────────────────
BLEService eHealthService("19B10000-E8F2-537E-4F6C-D104768A1214");

BLEStringCharacteristic tempChar(  "19B10001-E8F2-537E-4F6C-D104768A1214", BLERead|BLENotify, 10);
BLEStringCharacteristic stepsChar( "19B10002-E8F2-537E-4F6C-D104768A1214", BLERead|BLENotify, 12);
BLEStringCharacteristic fallChar(  "19B10003-E8F2-537E-4F6C-D104768A1214", BLERead|BLENotify,  4);
BLEStringCharacteristic gpsChar(   "19B10004-E8F2-537E-4F6C-D104768A1214", BLERead|BLENotify, 50);

// ── Sensor objects ────────────────────────────────────────
Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified(12345);
rgb_lcd     lcd;
TinyGPSPlus gps;

// ─────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n=== eHealth Mobile Platform (BLE) ===");

  Serial1.begin(9600);    // GPS

  // LCD
  lcd.begin(16, 2);
  lcd.setRGB(0, 128, 255);
  lcd.print("Starting BLE...");

  // ADXL345
  if (!accel.begin()) {
    Serial.println("[ADXL345] Not found — check I2C wiring");
    lcd.setRGB(255,0,0); lcd.clear(); lcd.print("ADXL345 ERROR");
    while (1);
  }
  accel.setRange(ADXL345_RANGE_16_G);
  Serial.println("[ADXL345] Ready ✓");

  // BMA456
  bma456.initialize(RANGE_4G, ODR_1600_HZ, NORMAL_AVG4, CONTINUOUS);
  bma456.stepCounterEnable();
  Serial.println("[BMA456] Pedometer active ✓");

  // BLE
  if (!BLE.begin()) {
    Serial.println("[BLE] FAILED — check board");
    lcd.setRGB(255,0,0); lcd.clear(); lcd.print("BLE FAILED");
    while (1);
  }

  BLE.setLocalName("eHealth-Mobile");
  BLE.setAdvertisedService(eHealthService);
  eHealthService.addCharacteristic(tempChar);
  eHealthService.addCharacteristic(stepsChar);
  eHealthService.addCharacteristic(fallChar);
  eHealthService.addCharacteristic(gpsChar);
  BLE.addService(eHealthService);

  // Initial values
  tempChar.writeValue("0.0");
  stepsChar.writeValue("0");
  fallChar.writeValue("0");
  gpsChar.writeValue("{\"lat\":null,\"lon\":null}");

  BLE.advertise();
  Serial.println("[BLE] Advertising as 'eHealth-Mobile'");
  Serial.println("[BLE] Waiting for Raspberry Pi...");

  lcd.setRGB(255, 140, 0);
  lcd.clear();
  lcd.print("BLE Advertising");
  lcd.setCursor(0,1);
  lcd.print("Waiting for Pi..");
}

// ─────────────────────────────────────────────────────────
void loop() {
  BLEDevice central = BLE.central();

  if (central) {
    Serial.print("[BLE] Connected: "); Serial.println(central.address());
    lcd.setRGB(0, 255, 0);
    lcd.clear(); lcd.print("Pi Connected!");
    delay(1000); lcd.clear();

    while (central.connected()) {
      // Feed GPS
      while (Serial1.available()) gps.encode(Serial1.read());

      // Read accelerometer
      sensors_event_t ev;
      accel.getEvent(&ev);
      float svm = sqrt(pow(ev.acceleration.x,2) +
                       pow(ev.acceleration.y,2) +
                       pow(ev.acceleration.z,2));

      // Fall detection — highest priority
      if (svm > FALL_THRESHOLD) {
        handleFall(central);
        continue;
      }

      // Regular updates
      if (millis() - lastUpdate >= INTERVAL) {
        lastUpdate = millis();
        float    temp  = readTemp();
        uint32_t steps = bma456.getStepCounterOutput();
        updateBLE(temp, steps);
        updateLCD(temp, steps);
      }
    }

    Serial.println("[BLE] Raspberry Pi disconnected");
    lcd.setRGB(255, 140, 0);
    lcd.clear(); lcd.print("Pi disconnected");
    lcd.setCursor(0,1); lcd.print("Advertising...");
    BLE.advertise();
  }
}

// ── Update all BLE characteristics ───────────────────────
void updateBLE(float temp, uint32_t steps) {
  tempChar.writeValue(String(temp, 2));
  stepsChar.writeValue(String(steps));

  String gpsjson;
  if (gps.location.isValid()) {
    gpsjson = "{\"lat\":" + String(gps.location.lat(), 6) +
              ",\"lon\":" + String(gps.location.lng(), 6) + "}";
    Serial.print("[GPS] "); Serial.println(gpsjson);
  } else {
    gpsjson = "{\"lat\":null,\"lon\":null}";
  }
  gpsChar.writeValue(gpsjson);

  Serial.print("Temp: "); Serial.print(temp,2); Serial.print("°C  Steps: "); Serial.println(steps);
}

// ── Fall alert ────────────────────────────────────────────
void handleFall(BLEDevice& central) {
  Serial.println(">>> FALL DETECTED!");
  lcd.setRGB(255, 0, 0); lcd.clear();
  lcd.print("!!! FALL !!!");
  lcd.setCursor(0,1); lcd.print("Alert sent");

  fallChar.writeValue("1");   // triggers dashboard alert

  for (int i = 5; i > 0 && central.connected(); i--) {
    lcd.setCursor(0,1); lcd.print("Clearing in "); lcd.print(i); lcd.print("s");
    delay(1000);
  }

  if (central.connected()) fallChar.writeValue("0");  // clear alert

  lcd.setRGB(0, 255, 0); lcd.clear();
}

// ── LCD status ────────────────────────────────────────────
void updateLCD(float t, uint32_t p) {
  lcd.setCursor(0,0);
  lcd.print("T:"); lcd.print(t,1); lcd.print("C ");
  lcd.print(gps.location.isValid() ? "GPS:OK" : "GPS:--");
  lcd.setCursor(0,1);
  lcd.print("Steps:"); lcd.print(p); lcd.print("      ");
}

// ── NTC body temperature ──────────────────────────────────
float readTemp() {
  int a = analogRead(TEMP_PIN);
  if (a <= 0) return 0;
  float r = (float)(1023 - a) * R0 / a;
  return 1.0 / (log(r / R0) / B + 1.0 / 298.15) - 273.15;
}
