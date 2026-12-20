# Feuchtkugelalarm

ESP32-C3 Super Mini + DHT22/DHT11 (3-Pin-Modul) → HTTPS → Cloudflare Worker (Web-App, Datenbank, Alarm-Mail).

## Verdrahtung
| Sensor-Pin | Super Mini |
|---|---|
| `+` / VCC | **3V3** (nicht 5V!) |
| `OUT` / `S` / DATA | **GPIO4** |
| `-` / GND | **G** |

Die Beschriftung/Reihenfolge der drei Pins variiert je nach Modul – nach dem Aufdruck gehen, nicht nach der Position.
Das 3-Pin-Modul hat den nötigen Pull-up-Widerstand schon drauf. Bei 5V-Versorgung würde der Datenpin 5V liefern – das vertragen die GPIOs des C3 nicht.
Meidet GPIO2, 8, 9 (Strapping-Pins, 8 = Onboard-LED).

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
6. In `firmware/feuchtkugelalarm/feuchtkugelalarm.ino` WLAN, `SERVER_URL`, `DEVICE_KEY` eintragen, Bibliotheken installieren, flashen.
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
