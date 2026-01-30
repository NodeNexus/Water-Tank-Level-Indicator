/*
 * ESP32 tank level controller
 * Ultrasonic level, a float switch as a second opinion, and an automatic pump.
 * The safety stops apply in manual mode too.
 */
#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include "page.h"
#if __has_include("secrets.h")
#include "secrets.h"  // your Wi-Fi details, kept out of Git
#else
#define WIFI_SSID "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#endif

constexpr uint8_t TRIG_PIN = 5;
constexpr uint8_t ECHO_PIN = 18;   // through a 1k/2k divider, the HC-SR04 answers at 5 V
constexpr uint8_t FLOAT_PIN = 19;  // closes to GND when the tank is full
constexpr uint8_t PUMP_PIN = 27;

constexpr float EMPTY_CM = 95, FULL_CM = 10;  // sensor to water
constexpr int START_PCT = 20, STOP_PCT = 95;
constexpr uint8_t MAX_MISSES = 3;
constexpr uint32_t MAX_RUN_MS = 20UL * 60000;  // longer than a normal fill

WebServer server(80);
float level = NAN;
bool autoMode = true, pumpOn = false, floatFull = false;
bool timedOut = false;  // stays set until someone looks at it
uint32_t pumpStartedAt = 0;
const char *reason = "Starting up.";

void readSensors() {
  static uint8_t misses = 0;
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  const unsigned long echo = pulseIn(ECHO_PIN, HIGH, 15000);  // about 2.5 m
  const float distance = echo * 0.0343f / 2;
  if (echo == 0 || distance > EMPTY_CM * 1.5f) {
    if (misses < MAX_MISSES) misses++;
    if (misses == MAX_MISSES) level = NAN;
  } else {
    misses = 0;
    const float now = constrain((EMPTY_CM - distance) / (EMPTY_CM - FULL_CM) * 100.0f, 0.0f, 100.0f);
    level = isnan(level) ? now : level + (now - level) * 0.4f;  // smooth out ripples
  }
  floatFull = digitalRead(FLOAT_PIN) == LOW;
}

// The reason the pump must not run right now, or nullptr if it may.
const char *blocked() {
  if (floatFull) return "Stopped: the float switch says the tank is full.";
  if (isnan(level)) return "Stopped: the level sensor is not answering.";
  if (level >= STOP_PCT) return "Stopped: the tank is full.";
  if (timedOut) return "Stopped: it ran for 20 minutes without filling. Check the supply, then change the mode to reset.";
  return nullptr;
}

void setPump(bool on, const char *why) {
  if (on && !pumpOn) pumpStartedAt = millis();
  if (on != pumpOn) Serial.printf("Pump %s: %s\n", on ? "on" : "off", why);
  pumpOn = on;
  reason = why;
  digitalWrite(PUMP_PIN, on ? HIGH : LOW);
}

void runPump() {
  if (pumpOn && millis() - pumpStartedAt >= MAX_RUN_MS) timedOut = true;
  if (const char *why = blocked()) setPump(false, why);
  else if (autoMode && !pumpOn && level <= START_PCT) setPump(true, "Filling: the level was low.");
  else if (autoMode && !pumpOn) reason = "Waiting for the level to drop.";
  else if (!autoMode && !pumpOn) reason = "Manual mode.";
}

// Everything else keeps working without Wi-Fi. This only prints the address when it connects.
void reportWifi() {
  static bool wasUp = false;
  const bool up = WiFi.status() == WL_CONNECTED;
  if (up && !wasUp) Serial.printf("Open http://%s\n", WiFi.localIP().toString().c_str());
  wasUp = up;
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(FLOAT_PIN, INPUT_PULLUP);
  digitalWrite(PUMP_PIN, LOW);
  pinMode(PUMP_PIN, OUTPUT);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", PAGE); });
  server.on("/api/state", HTTP_GET, []() {
    JsonDocument doc;
    doc["level"] = level;
    doc["floatFull"] = floatFull;
    doc["pump"] = pumpOn;
    doc["auto"] = autoMode;
    doc["reason"] = reason;
    doc["startAt"] = START_PCT;
    doc["stopAt"] = STOP_PCT;
    String body;
    serializeJson(doc, body);
    server.send(200, "application/json", body);
  });
  server.on("/api/mode", HTTP_POST, []() {
    const String mode = server.arg("mode");
    if (mode != "auto" && mode != "manual") {
      server.send(400, "text/plain", "Send mode=auto or mode=manual.");
      return;
    }
    autoMode = mode == "auto";
    timedOut = false;
    if (!autoMode) setPump(false, "Manual mode.");
    server.send(200, "text/plain", "Saved.");
  });
  server.on("/api/pump", HTTP_POST, []() {
    const String state = server.arg("state");
    if (state != "on" && state != "off") {
      server.send(400, "text/plain", "Send state=on or state=off.");
    } else if (autoMode) {
      server.send(409, "text/plain", "Switch to manual mode first.");
    } else if (state == "on" && blocked()) {
      server.send(409, "text/plain", blocked());
    } else {
      setPump(state == "on", state == "on" ? "Started by hand." : "Manual mode.");
      server.send(200, "text/plain", state == "on" ? "Pump started." : "Pump stopped.");
    }
  });
  server.begin();
}

void loop() {
  static uint32_t lastCheck = 0;
  server.handleClient();
  reportWifi();
  if (millis() - lastCheck >= 500) {
    lastCheck = millis();
    readSensors();
    runPump();
  }
  delay(2);
}
