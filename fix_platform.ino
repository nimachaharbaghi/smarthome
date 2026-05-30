// ═══════════════════════════════════════════════════════════
//  eHealth Fix Platform — Arduino 1
//  Board  : Arduino UNO R4 WiFi
//  Sensors: DHT11, SGP30 (CO2), HC-SR04 (ultrasonic), Pulse
//
//  Publishes every 2s via WiFi → MQTT:
//    /distance        cm
//    /temperature/home °C
//    /humidity        %
//    /co2             ppm
//    /pulse           BPM  (uncomment when sensor wired)
// ═══════════════════════════════════════════════════════════

#include <ArduinoMqttClient.h>
#include "WiFiS3.h"
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_SGP30.h>

// ── ⚙️  CONFIGURE THESE ────────────────────────────────────
const char SSID[]   = "YOUR_WIFI_NAME";       // must be 2.4 GHz
const char PASS[]   = "YOUR_WIFI_PASSWORD";
const char BROKER[] = "192.168.1.100";        // Raspberry Pi IP
// ───────────────────────────────────────────────────────────

const int   PORT      = 1883;
const char  MQTT_USER[] = "nima";
const char  MQTT_PASS[] = "nima";

#define DHT_PIN    2
#define DHT_TYPE   DHT11
#define SONIC_PIN  9      // single-pin ultrasonic (trig + echo)
// #define PULSE_PIN A0   // uncomment when pulse sensor wired

const unsigned long INTERVAL = 2000;   // publish every 2 seconds
unsigned long lastPublish = 0;

DHT            dht(DHT_PIN, DHT_TYPE);
Adafruit_SGP30 sgp;
WiFiClient     wifiClient;
MqttClient     mqttClient(wifiClient);

// ─────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  while (!Serial);

  Serial.println("\n=== eHealth Fix Platform ===");

  dht.begin();

  if (!sgp.begin()) {
    Serial.println("[SGP30] Not found — check I2C wiring");
  } else {
    Serial.println("[SGP30] Ready (15s warmup for accurate CO2)");
  }

  connectWiFi();
  connectMQTT();
  Serial.println("=== Publishing sensor data ===");
}

void loop() {
  mqttClient.poll();

  if (WiFi.status() != WL_CONNECTED)  connectWiFi();
  if (!mqttClient.connected())         connectMQTT();

  if (millis() - lastPublish >= INTERVAL) {
    lastPublish = millis();
    publishAll();
  }
}

// ── Publish all sensors ───────────────────────────────────
void publishAll() {
  // Distance
  float dist = readDistance();
  Serial.print("Distance: "); Serial.print(dist); Serial.println(" cm");
  pub("/distance", dist, 1);

  // Temperature & Humidity
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (!isnan(h) && !isnan(t)) {
    Serial.print("Temp: "); Serial.print(t); Serial.print("°C  Hum: "); Serial.print(h); Serial.println("%");
    pub("/temperature/home", t, 1);
    pub("/humidity",         h, 1);
  } else {
    Serial.println("[DHT11] Read failed");
  }

  // CO2
  if (sgp.IAQmeasure()) {
    Serial.print("CO2: "); Serial.print(sgp.eCO2); Serial.println(" ppm");
    pubInt("/co2", sgp.eCO2);
  }

  // Pulse (uncomment when sensor is wired to A0)
  // int bpm = readPulse();
  // if (bpm > 30 && bpm < 200) pubInt("/pulse", bpm);

  Serial.println("---");
}

// ── Ultrasonic distance (single pin) ─────────────────────
float readDistance() {
  pinMode(SONIC_PIN, OUTPUT);
  digitalWrite(SONIC_PIN, LOW);  delayMicroseconds(2);
  digitalWrite(SONIC_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(SONIC_PIN, LOW);
  pinMode(SONIC_PIN, INPUT);
  long dur = pulseIn(SONIC_PIN, HIGH, 30000);
  return dur == 0 ? -1 : (dur * 0.0343) / 2.0;
}

// ── MQTT helpers ─────────────────────────────────────────
void pub(const char* topic, float val, int decimals) {
  mqttClient.beginMessage(topic);
  mqttClient.print(val, decimals);
  mqttClient.endMessage();
}
void pubInt(const char* topic, int val) {
  mqttClient.beginMessage(topic);
  mqttClient.print(val);
  mqttClient.endMessage();
}

// ── WiFi connection ───────────────────────────────────────
void connectWiFi() {
  Serial.print("[WiFi] Connecting to "); Serial.println(SSID);
  WiFi.begin(SSID, PASS);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
    if (++attempts > 60) {
      Serial.println("\n[WiFi] FAILED — check SSID/password (must be 2.4 GHz)");
      while (1);
    }
  }

  // Wait for real IP (not 0.0.0.0)
  while (WiFi.localIP() == IPAddress(0,0,0,0)) { delay(500); }

  Serial.println("\n[WiFi] Connected ✓  IP: " + WiFi.localIP().toString());
}

// ── MQTT connection ───────────────────────────────────────
void connectMQTT() {
  mqttClient.setUsernamePassword(MQTT_USER, MQTT_PASS);
  Serial.print("[MQTT] Connecting to "); Serial.println(BROKER);

  int attempts = 0;
  while (!mqttClient.connect(BROKER, PORT)) {
    int err = mqttClient.connectError();
    Serial.print("[MQTT] Failed (error "); Serial.print(err); Serial.println(")");
    if (err == -2) Serial.println("       → Check broker IP address");
    if (err ==  4) Serial.println("       → Wrong username or password");
    if (++attempts >= 5) { Serial.println("[MQTT] Giving up"); while (1); }
    delay(3000);
  }
  Serial.println("[MQTT] Connected ✓");
}
