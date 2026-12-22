# Feuchtkugelalarm

ESP32-C3 Super Mini + Sensirion **SHT10** (FS400-Sonde, −40…+123 °C) → HTTPS → Cloudflare Worker (API, Datenbank, Alarm-Mail). Oberfläche: GitHub Pages (`web/`).

## Verdrahtung (SHT10-Sonde)
| Ader | ESP32-C3 Super Mini |
|---|---|
| Rot (VCC) | **3V3** (nicht 5V!) |
| Schwarz (GND) | **G** |
| Grün (DATA) | **GPIO6** |
| Gelb (SCK) | **GPIO7** |

Der SHT10 ist kein I²C-Sensor, sondern nutzt das Sensirion-2-Draht-Protokoll (Treiber ist in der Firmware). Die Zuordnung wurde mit `firmware/sensorscan` verifiziert. Meide GPIO2, 8, 9 (Strapping-Pins).

## Firmware
- `firmware/feuchtkugelalarm` – Hauptprogramm. WLAN-Daten und Schlüssel in `secrets.h` (Vorlage `secrets.example.h`, nicht im Repo). Mehrere WLANs möglich.
- `firmware/sensorscan` – Diagnose: findet heraus, welcher Sensor an welchen Pins hängt.
- Flashen: `arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc -u -p COM7 feuchtkugelalarm`

## Wie der ESP ins Internet kommt – Optionen
| Option | Aufwand | Bewertung |
|---|---|---|
| **HTTPS-POST an Cloudflare Worker + D1** (gewählt) | gering | Gratis, ein Ort für API/Web-App/Mail, ESP-Code klein |
| Firebase Realtime DB (REST) | mittel | Geht auch (REST statt SDK, dann ist es nicht zu groß), aber Mail braucht Cloud Functions (Bezahlplan) |
| MQTT (HiveMQ/Mosquitto) + Node-RED/Grafana | mittel | Gut bei eigenem Server/Raspberry |
| ESPHome + Home Assistant | gering | Am bequemsten, wenn HA schon läuft |
| ESP als eigener Webserver | gering | Nur im LAN erreichbar, kein Alarm bei Ausfall |
| E-Mail direkt per SMTP vom ESP | mittel | Möglich, aber Passwort auf dem Gerät und Verlust von Alarmen bei WLAN-Ausfall |

Der C3 (4 MB Flash, WLAN + TLS) schafft HTTPS locker. Der Alarm läuft **auf dem Server**: Er erkennt auch, wenn der ESP ausfällt (Offline-Mail).

## Einrichtung (einmalig)
1. `cd server`, dann `npm i -g wrangler` und `wrangler login`
2. `wrangler d1 create feuchtkugelalarm` → `database_id` in `wrangler.toml` eintragen
3. `wrangler d1 execute feuchtkugelalarm --remote --file=schema.sql`
4. Secrets setzen: `wrangler secret put DEVICE_KEY`, `ADMIN_PASSWORD`, `RESEND_API_KEY`
   (Resend-Konto gratis auf resend.com; ohne eigene Domain kann an die Adresse des Resend-Kontos gesendet werden)
5. `wrangler deploy` → URL notieren
6. `firmware/feuchtkugelalarm/secrets.h` aus `secrets.example.h` anlegen (WLAN, `SERVER_URL`, `DEVICE_KEY`), Bibliothek ArduinoJson installieren, flashen.
7. Web-App öffnen, Admin-Passwort eingeben, Grenzwert + E-Mail setzen, Testmail drücken.

## Funktionen
- Feuchtkugeltemperatur (Stull-Formel) aus Temperatur + rel. Feuchte
- Verlauf 6 h bis 1 Jahr, Grenzwertlinie
- Einstellbar: Grenzwert, Hysterese, E-Mail, Offsets (Temp/Feuchte), Intervall, Offline-Zeit
- Mail bei Alarm, Entwarnung und Sensor-Ausfall

## Deployment über GitHub
- **Web-App** (`web/`) → GitHub Pages per Workflow `pages.yml` (Repo → Settings → Pages → Source: *GitHub Actions*).
  Beim ersten Öffnen fragt die Seite nach der Worker-URL (oder `https://USER.github.io/REPO/?api=https://…workers.dev`).
- **Worker** (`server/`) → Cloudflare per Workflow `worker.yml`. Repo-Secrets: `CLOUDFLARE_API_TOKEN` (Vorlage „Edit Cloudflare Workers“ + D1 Edit), `CLOUDFLARE_ACCOUNT_ID`.
  GitHub Pages kann keine Datenbank/API/Mails – deshalb bleibt der Worker bei Cloudflare.
- Worker-Secrets (`DEVICE_KEY`, `ADMIN_PASSWORD`, `RESEND_API_KEY`) werden einmalig lokal mit `wrangler secret put` gesetzt, **nie** ins Repo.
