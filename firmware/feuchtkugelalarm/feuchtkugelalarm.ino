// Feuchtkugelalarm - ESP32-C3 Super Mini + DHT22/DHT11 (3-Pin-Modul)
// Bibliotheken (Arduino Library Manager): "DHT sensor library" (Adafruit), "Adafruit Unified Sensor", "ArduinoJson" (v7)
// Board: "ESP32C3 Dev Module", USB CDC On Boot: Enabled
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <DHT.h>

// ===== Konfiguration =====
const char* WIFI_SSID   = "DEIN_WLAN";
const char* WIFI_PASS   = "DEIN_PASSWORT";
const char* SERVER_URL  = "https://feuchtkugelalarm.DEIN-NAME.workers.dev/api/ingest";
const char* DEVICE_KEY  = "GEHEIMER_GERAETE_SCHLUESSEL";  // gleich wie im Worker (Secret DEVICE_KEY)

#define DHT_PIN   4        // Datenleitung des Sensors -> GPIO4
#define DHT_TYPE  DHT22    // DHT22 (AM2302) oder DHT11
#define LED_PIN   8        // Onboard-LED des Super Mini (active low)
// ==========================

DHT dht(DHT_PIN, DHT_TYPE);
uint32_t intervalSec = 60;
uint32_t lastSend = 0;
bool first = true;

void wifiConnect() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);  // Super-Mini-Boards haben oft schwache Antenne/Probleme bei vollem TX
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) { delay(250); }
  Serial.println(WiFi.status() == WL_CONNECTED ? "WLAN ok" : "WLAN fehlgeschlagen");
}

void sendReading() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (isnan(h) || isnan(t)) { Serial.println("Sensorfehler (Verkabelung/Pin pruefen)"); return; }
  Serial.printf("T=%.1f C  RH=%.1f %%\n", t, h);

  wifiConnect();
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();  // Zertifikat wird nicht geprueft (einfach); Daten sind unkritisch. Optional: client.setCACert(...)
  HTTPClient http;
  http.begin(client, SERVER_URL);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Device-Key", DEVICE_KEY);
  http.setTimeout(10000);

  JsonDocument doc;
  doc["t"] = t; doc["h"] = h; doc["rssi"] = WiFi.RSSI();
  String body; serializeJson(doc, body);

  int code = http.POST(body);
  if (code == 200) {
    JsonDocument res;
    if (!deserializeJson(res, http.getString())) {
      uint32_t i = res["interval"] | 60;
      if (i >= 10 && i <= 3600) intervalSec = i;   // Intervall kommt aus der Web-App
    }
    digitalWrite(LED_PIN, LOW); delay(60); digitalWrite(LED_PIN, HIGH);
  } else {
    Serial.printf("HTTP-Fehler: %d\n", code);
  }
  http.end();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT); digitalWrite(LED_PIN, HIGH);
  dht.begin();
  delay(2000);  // Sensor braucht ~2 s nach dem Einschalten
  wifiConnect();
}

void loop() {
  if (first || millis() - lastSend >= intervalSec * 1000UL) {
    first = false;
    lastSend = millis();
    sendReading();
  }
  delay(100);
}
