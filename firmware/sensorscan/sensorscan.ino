// Sensor-Diagnose fuer ESP32-C3 Super Mini: findet heraus, welcher Sensor an welchen Pins haengt.
// Sensor nur an 3V3 + G + beliebige Signalpins aus PINS[] anschliessen. NIEMALS 5V.
#include <Wire.h>

const int PINS[] = {0, 1, 2, 3, 4, 5, 6, 7, 10, 20, 21};   // ohne 8/9 (Strapping) und 18/19 (USB)
const int N = sizeof(PINS) / sizeof(PINS[0]);

// ---- SHT1x (Sensirion 2-Draht) ----
static void low(int p)  { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
static void high(int p) { pinMode(p, INPUT_PULLUP); }          // offener Kollektor nachgebildet
static void tick(int s) { delayMicroseconds(10); digitalWrite(s, HIGH); delayMicroseconds(10); digitalWrite(s, LOW); }

bool sht1xProbe(int d, int s) {
  pinMode(s, OUTPUT); digitalWrite(s, LOW); high(d); delay(2);
  if (digitalRead(d) == LOW) return false;                       // Datenleitung haengt nicht hoch -> nichts da
  // Verbindungs-Reset: DATA hoch, 9x SCK
  for (int i = 0; i < 9; i++) tick(s);
  // Transmission Start
  digitalWrite(s, HIGH); delayMicroseconds(5); low(d); delayMicroseconds(5);
  digitalWrite(s, LOW); delayMicroseconds(5); digitalWrite(s, HIGH); delayMicroseconds(5);
  high(d); delayMicroseconds(5); digitalWrite(s, LOW); delayMicroseconds(10);
  // Kommando 0x1E (Soft-Reset), MSB zuerst
  const uint8_t cmd = 0x1E;
  for (int b = 7; b >= 0; b--) { if (cmd & (1 << b)) high(d); else low(d); delayMicroseconds(5); tick(s); }
  high(d); delayMicroseconds(5);
  digitalWrite(s, HIGH); delayMicroseconds(5);
  bool ack = digitalRead(d) == LOW;                              // Sensor zieht DATA auf LOW = ACK
  digitalWrite(s, LOW); delayMicroseconds(10);
  high(d);
  return ack;
}

void setup() {
  Serial.begin(115200);
  delay(3000);
  Serial.println("\n=== Sensor-Diagnose ===");
  Serial.println("Sensor an 3V3 + G, Signaldraehte an GPIO 0-7 / 10 / 20 / 21 stecken.");
}

void loop() {
  static int run = 0;
  Serial.printf("\n--- Durchlauf %d ---\n", ++run);
  int hits = 0;

  // 1) I2C auf allen Pin-Paaren
  Wire.setTimeOut(5);
  for (int a = 0; a < N; a++) for (int b = 0; b < N; b++) {
    if (a == b) continue;
    Wire.end(); Wire.begin(PINS[a], PINS[b], 100000);            // SDA=PINS[a], SCL=PINS[b]
    for (uint8_t adr = 1; adr < 127; adr++) {
      Wire.beginTransmission(adr);
      if (Wire.endTransmission() == 0) {
        Serial.printf("I2C: Geraet 0x%02X  (SDA=GPIO%d, SCL=GPIO%d)\n", adr, PINS[a], PINS[b]); hits++;
      }
    }
  }
  Wire.end();

  // 2) SHT1x auf allen Pin-Paaren
  for (int a = 0; a < N; a++) for (int b = 0; b < N; b++) {
    if (a == b) continue;
    if (sht1xProbe(PINS[a], PINS[b])) { Serial.printf("SHT1x: Antwort  (DATA=GPIO%d, SCK=GPIO%d)\n", PINS[a], PINS[b]); hits++; }
    pinMode(PINS[a], INPUT); pinMode(PINS[b], INPUT);
  }

  // 3) Analogspannungen (ADC1: GPIO0-4)
  Serial.print("Analog [mV]:");
  for (int p = 0; p <= 4; p++) Serial.printf("  GPIO%d=%d", p, analogReadMilliVolts(p));
  Serial.println();

  Serial.println(hits ? "=> Treffer oben." : "=> Kein digitaler Sensor gefunden (Verkabelung/Versorgung pruefen oder analoger Ausgang).");
  delay(4000);
}
