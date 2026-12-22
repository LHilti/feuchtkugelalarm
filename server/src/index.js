// Feuchtkugelalarm - Cloudflare Worker (API + Web-App + Alarm-Mails)
// Secrets: DEVICE_KEY, ADMIN_PASSWORD, RESEND_API_KEY ; optional Var: MAIL_FROM

const DEFAULTS = { alarm_wb: 28, alarm_mode: "above", hysteresis: 1, email: "", t_offset: 0, h_offset: 0, interval: 60, offline_min: 15 };

// Feuchtkugeltemperatur nach Stull (2011), gueltig ca. RH 5-99 %, -20..50 C
export function wetBulb(T, RH) {
  RH = Math.min(99, Math.max(5, RH));
  return T * Math.atan(0.151977 * Math.sqrt(RH + 8.313659)) + Math.atan(T + RH) - Math.atan(RH - 1.676331)
    + 0.00391838 * Math.pow(RH, 1.5) * Math.atan(0.023101 * RH) - 4.686035;
}

async function getSettings(db) {
  const { results } = await db.prepare("SELECT k,v FROM settings").all();
  const s = { ...DEFAULTS, alarm_active: 0, offline_notified: 0 };
  for (const { k, v } of results) s[k] = isNaN(Number(v)) || k === "email" || k === "alarm_mode" ? v : Number(v);
  return s;
}
const setKV = (db, k, v) => db.prepare("INSERT INTO settings(k,v) VALUES(?,?) ON CONFLICT(k) DO UPDATE SET v=excluded.v").bind(k, String(v)).run();

async function sendMail(env, to, subject, text) {
  if (!to || !env.RESEND_API_KEY) return false;
  const r = await fetch("https://api.resend.com/emails", {
    method: "POST",
    headers: { Authorization: `Bearer ${env.RESEND_API_KEY}`, "Content-Type": "application/json" },
    body: JSON.stringify({ from: env.MAIL_FROM || "Feuchtkugelalarm <onboarding@resend.dev>", to: [to], subject, text }),
  });
  return r.ok;
}

const CORS = { "Access-Control-Allow-Origin": "*", "Access-Control-Allow-Headers": "Authorization, Content-Type, X-Device-Key", "Access-Control-Allow-Methods": "GET, POST, OPTIONS" };
const json = (o, status = 200) => new Response(JSON.stringify(o), { status, headers: { "Content-Type": "application/json", ...CORS } });
const isAdmin = (req, env) => req.headers.get("Authorization") === `Bearer ${env.ADMIN_PASSWORD}`;

async function ingest(req, env) {
  if (req.headers.get("X-Device-Key") !== env.DEVICE_KEY) return json({ error: "unauthorized" }, 401);
  const b = await req.json();
  if (typeof b.t !== "number" || typeof b.h !== "number") return json({ error: "bad" }, 400);
  const ts = Math.floor(Date.now() / 1000);
  await env.DB.prepare("INSERT OR REPLACE INTO readings(ts,t,h,rssi) VALUES(?,?,?,?)").bind(ts, b.t, b.h, b.rssi ?? null).run();
  // alte Daten (>400 Tage) aufraeumen, gelegentlich
  if (ts % 50 === 0) await env.DB.prepare("DELETE FROM readings WHERE ts < ?").bind(ts - 400 * 86400).run();

  const s = await getSettings(env.DB);
  const t = b.t + s.t_offset, h = Math.min(100, Math.max(0, b.h + s.h_offset));
  const wb = wetBulb(t, h);
  const below = s.alarm_mode === "below";   // "below": Alarm, wenn die Feuchtkugel UNTER den Grenzwert faellt (Frost)
  const info = `Temperatur: ${t.toFixed(1)} °C\nLuftfeuchte: ${h.toFixed(1)} %\nFeuchtkugeltemperatur: ${wb.toFixed(1)} °C\nGrenzwert: ${below ? "≤" : "≥"} ${s.alarm_wb} °C`;
  const triggered = below ? wb <= s.alarm_wb : wb >= s.alarm_wb;
  const cleared = below ? wb > s.alarm_wb + s.hysteresis : wb < s.alarm_wb - s.hysteresis;
  if (!s.alarm_active && triggered) {
    await setKV(env.DB, "alarm_active", 1);
    await sendMail(env, s.email, `${below ? "❄️" : "🔥"} Feuchtkugelalarm: ${wb.toFixed(1)} °C`, `Grenzwert ${below ? "unterschritten" : "überschritten"}!\n\n${info}`);
  } else if (s.alarm_active && cleared) {
    await setKV(env.DB, "alarm_active", 0);
    await sendMail(env, s.email, `✅ Feuchtkugelalarm: Entwarnung (${wb.toFixed(1)} °C)`, `Wieder im Normalbereich.\n\n${info}`);
  }
  if (s.offline_notified) await setKV(env.DB, "offline_notified", 0);
  return json({ ok: true, interval: s.interval });
}

async function data(url, env) {
  const ranges = { "6h": 6 * 3600, "24h": 86400, "7d": 7 * 86400, "30d": 30 * 86400, "365d": 365 * 86400 };
  const span = ranges[url.searchParams.get("range")] || 86400;
  const bucket = Math.max(1, Math.floor(span / 400));   // max ~400 Punkte
  const now = Math.floor(Date.now() / 1000);
  const s = await getSettings(env.DB);
  const { results } = await env.DB.prepare(
    "SELECT (ts/?1)*?1 AS ts, AVG(t) AS t, AVG(h) AS h FROM readings WHERE ts >= ?2 GROUP BY ts/?1 ORDER BY ts"
  ).bind(bucket, now - span).all();
  const series = results.map(r => {
    const t = r.t + s.t_offset, h = Math.min(100, Math.max(0, r.h + s.h_offset));
    return { ts: r.ts, t, h, wb: wetBulb(t, h) };
  });
  const last = await env.DB.prepare("SELECT * FROM readings ORDER BY ts DESC LIMIT 1").first();
  let latest = null;
  if (last) {
    const t = last.t + s.t_offset, h = Math.min(100, Math.max(0, last.h + s.h_offset));
    latest = { ts: last.ts, t, h, wb: wetBulb(t, h), rssi: last.rssi, t_raw: last.t, h_raw: last.h };
  }
  return json({ series, latest, settings: s, now });
}

async function saveSettings(req, env) {
  const b = await req.json();
  for (const k of Object.keys(DEFAULTS)) {
    if (b[k] === undefined) continue;
    if (k === "email") { if (b[k] && !/^\S+@\S+\.\S+$/.test(b[k])) return json({ error: "E-Mail ungültig" }, 400); }
    else if (k === "alarm_mode") { if (b[k] !== "above" && b[k] !== "below") return json({ error: "Alarmrichtung ungültig" }, 400); }
    else if (!isFinite(Number(b[k]))) return json({ error: `${k} ungültig` }, 400);
    await setKV(env.DB, k, b[k]);
  }
  return json({ ok: true });
}

export default {
  async fetch(req, env) {
    const url = new URL(req.url), p = url.pathname;
    if (req.method === "OPTIONS") return new Response(null, { headers: CORS });
    if (p === "/") return new Response("Feuchtkugelalarm API", { headers: CORS });
    if (p === "/api/ingest" && req.method === "POST") return ingest(req, env);
    if (p.startsWith("/api/")) {
      if (!isAdmin(req, env)) return json({ error: "unauthorized" }, 401);
      if (p === "/api/data") return data(url, env);
      if (p === "/api/settings" && req.method === "POST") return saveSettings(req, env);
      if (p === "/api/test-mail" && req.method === "POST") {
        const s = await getSettings(env.DB);
        return json({ ok: await sendMail(env, s.email, "Feuchtkugelalarm Testmail", "Die E-Mail-Benachrichtigung funktioniert.") });
      }
    }
    return new Response("Not found", { status: 404 });
  },

  // Cron: meldet, wenn der ESP keine Daten mehr schickt
  async scheduled(_e, env) {
    const s = await getSettings(env.DB);
    const last = await env.DB.prepare("SELECT ts FROM readings ORDER BY ts DESC LIMIT 1").first();
    if (!last || s.offline_notified) return;
    const age = (Date.now() / 1000 - last.ts) / 60;
    if (age > s.offline_min) {
      await setKV(env.DB, "offline_notified", 1);
      await sendMail(env, s.email, "⚠️ Feuchtkugelalarm: Sensor offline", `Seit ${Math.round(age)} Minuten keine Daten vom ESP (WLAN/Strom/Sensor prüfen).`);
    }
  },
};
