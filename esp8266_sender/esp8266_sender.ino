/*
 * ESP8266 Wi-Fi Telemetry Bridge (Mega + WiFi R3 onboard ESP8266)
 *
 * Receives comma-separated sensor frames from ATmega2560 over hardware Serial
 * (DIP switches 1 & 2 ON) and pushes JSON payloads to the Node/Express backend.
 */

#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "config.h"

unsigned long lastReconnectAttempt = 0;
const unsigned long RECONNECT_INTERVAL = 10000;

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 12000) {
    delay(400);
  }
}

void setup() {
  Serial.begin(9600);
  delay(200);
  connectWiFi();
}

bool parseAndSend(String line) {
  line.trim();
  if (!line.startsWith("DATA,")) return false;

  // Strip "DATA," prefix
  line = line.substring(5);

  String fields[9];
  int idx = 0;
  int start = 0;

  for (int i = 0; i <= line.length() && idx < 9; i++) {
    if (i == line.length() || line.charAt(i) == ',') {
      fields[idx++] = line.substring(start, i);
      start = i + 1;
    }
  }

  if (idx < 8) return false;

  if (WiFi.status() != WL_CONNECTED) {
    unsigned long now = millis();
    if (now - lastReconnectAttempt > RECONNECT_INTERVAL) {
      lastReconnectAttempt = now;
      connectWiFi();
    }
    if (WiFi.status() != WL_CONNECTED) return false;
  }

  StaticJsonDocument<256> doc;
  doc["temp"]  = fields[0].toFloat();
  doc["hum"]   = fields[1].toFloat();
  doc["mq4"]   = fields[2].toFloat();
  doc["mq7"]   = fields[3].toFloat();
  doc["co2"]   = fields[4].toInt();
  doc["dist"]  = fields[5].toFloat();
  doc["flow"]  = fields[6].toFloat();
  doc["metal"] = fields[7];
  if (idx == 9) {
    doc["risk"] = fields[8].toFloat();
  }

  String payload;
  serializeJson(doc, payload);

  WiFiClientSecure client;
  client.setInsecure(); // Skip root CA pinning for Render HTTPS endpoint

  HTTPClient http;
  if (!http.begin(client, SERVER_URL)) {
    return false;
  }

  http.addHeader("Content-Type", "application/json");
  http.setTimeout(8000);

  int httpCode = http.POST(payload);
  http.end();

  return (httpCode >= 200 && httpCode < 300);
}

void loop() {
  if (Serial.available()) {
    String incoming = Serial.readStringUntil('\n');
    parseAndSend(incoming);
  }
}
