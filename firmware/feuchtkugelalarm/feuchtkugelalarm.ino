// Feuchtkugelalarm - ESP32-C3 Super Mini + Sensirion SHT10 (FS400-Sonde)
// Bibliothek (Arduino Library Manager): "ArduinoJson" (v7). Der SHT1x-Treiber ist eingebaut.
// Board: "ESP32C3 Dev Module", USB CDC On Boot: Enabled
// Verdrahtung: Rot=3V3, Schwarz=G, Gruen=DATA (GPIO6), Gelb=SCK (GPIO7)
#include <WiFi.h>
#include <WiFiMulti.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

#include "secrets.h"   // WIFI_LIST, SERVER_URL, DEVICE_KEY (Vorlage: secrets.example.h)

#define SHT_DATA  6
#define SHT_SCK   7
#define LED_PIN   8    // Onboard-LED des Super Mini (active low)

WiFiMulti wifiMulti;
uint32_t intervalSec = 60;
uint32_t lastSend = 0;
bool first = true;

// ================= SHT1x-Treiber (Sensirion 2-Draht, 3,3 V) =================
static const int HALF = 15;   // us pro Taktphase (~30 kHz, genuegt fuer die schwache interne Pull-up)
static inline void dLow()  { pinMode(SHT_DATA, OUTPUT); digitalWrite(SHT_DATA, LOW); }
static inline void dHigh() { pinMode(SHT_DATA, INPUT_PULLUP); }
static inline void clk(bool v) { digitalWrite(SHT_SCK, v); delayMicroseconds(HALF); }

static void shtStart() {   // Transmission Start
  dHigh(); clk(LOW); clk(HIGH); dLow(); delayMicroseconds(HALF);
  clk(LOW); clk(HIGH); dHigh(); delayMicroseconds(HALF); clk(LOW);
}
static void shtReset() {   // Verbindungs-Reset: DATA hoch, 9 Takte
  dHigh(); clk(LOW);
  for (int i = 0; i < 9; i++) { clk(HIGH); clk(LOW); }
  shtStart();
}
static bool shtWrite(uint8_t b) {   // Byte senden, ACK pruefen
  for (int i = 7; i >= 0; i--) { if (b & (1 << i)) dHigh(); else dLow(); delayMicroseconds(HALF); clk(HIGH); clk(LOW); }
  dHigh(); clk(HIGH);
  bool ack = digitalRead(SHT_DATA) == LOW;
  clk(LOW);
  return ack;
}
static uint8_t shtRead(bool ack) {  // Byte lesen, danach ACK (DATA low) oder Ende (DATA high)
  uint8_t v = 0; dHigh();
  for (int i = 0; i < 8; i++) { clk(HIGH); v = (v << 1) | (digitalRead(SHT_DATA) ? 1 : 0); clk(LOW); }
  if (ack) dLow(); else dHigh();
  delayMicroseconds(HALF); clk(HIGH); clk(LOW); dHigh();
  return v;
}
static bool shtMeasure(uint8_t cmd, uint16_t &raw) {   // 0x03 = Temperatur, 0x05 = Feuchte
  shtReset();
  if (!shtWrite(cmd)) return false;
  uint32_t t0 = millis();
  while (digitalRead(SHT_DATA) == HIGH) { if (millis() - t0 > 600) return false; delay(2); }   // Sensor zieht DATA nach der Messung low
  uint8_t hi = shtRead(true), lo = shtRead(true);
  shtRead(false);                                        // CRC-Byte lesen und Uebertragung beenden
  raw = (hi << 8) | lo;
  return true;
}
// Rueckgabe: true bei Erfolg. Umrechnung nach Sensirion-Datenblatt (VDD 3,3 V, 14 Bit Temp / 12 Bit RH)
bool readSHT10(float &tC, float &rh) {
  uint16_t st, sr;
  if (!shtMeasure(0x03, st)) return false;
  if (!shtMeasure(0x05, sr)) return false;
  tC = -39.66f + 0.01f * st;
  float lin = -2.0468f + 0.0367f * sr - 1.5955e-6f * sr * (float)sr;
  rh = (tC - 25.0f) * (0.01f + 0.00008f * sr) + lin;
  if (rh > 100) rh = 100; if (rh < 0.1f) rh = 0.1f;
  return tC > -45 && tC < 125;
}
// =============================================================================

void wifiConnect() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);  // Super-Mini-Boards haben oft Probleme bei vollem TX
  static bool added = false;
  if (!added) { for (auto& c : WIFI_LIST) wifiMulti.addAP(c.ssid, c.pass); added = true; }
  uint32_t t0 = millis();
  while (wifiMulti.run(15000) != WL_CONNECTED && millis() - t0 < 20000) { delay(250); }
  Serial.println(WiFi.status() == WL_CONNECTED ? "WLAN ok: " + WiFi.SSID() : "WLAN fehlgeschlagen");
}

void sendReading() {
  float t, h;
  if (!readSHT10(t, h)) { Serial.println("Sensorfehler (Verkabelung pruefen: Gruen=GPIO6, Gelb=GPIO7)"); return; }
  Serial.printf("T=%.2f C  RH=%.1f %%\n", t, h);

  wifiConnect();
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClientSecure client;
  client.setInsecure();  // Zertifikat wird nicht geprueft; die Daten sind unkritisch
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
    Serial.println("Server: OK");
    digitalWrite(LED_PIN, LOW); delay(60); digitalWrite(LED_PIN, HIGH);
  } else {
    Serial.printf("HTTP-Fehler: %d\n", code);
  }
  http.end();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT); digitalWrite(LED_PIN, HIGH);
  pinMode(SHT_SCK, OUTPUT); digitalWrite(SHT_SCK, LOW); dHigh();
  delay(1500);   // Sensor braucht ~11 ms nach dem Einschalten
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
