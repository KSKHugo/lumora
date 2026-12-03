/* Lumora – Empfang für Fehlerberichte aus Lumora Sync („Problem melden“). MIT-Lizenz.
 *
 * Läuft als Cloudflare Worker (Einrichtung: LIESMICH.md).
 *
 * POST /            Bericht abgeben (multipart/form-data, so schickt ihn Lumora Sync):
 *                     id    Bericht-Nummer (6 Zeichen, 0-9/A-F)
 *                     note  Beschreibung des Nutzers (optional)
 *                     file  ZIP mit Protokollen und info.json
 *                   Ablage in Workers KV unter berichte/<Datum>/<Uhrzeit>_<id>.zip, nach 90 Tagen gelöscht.
 * GET /berichte     Liste der Berichte (nur mit „Authorization: Bearer <ADMIN_KEY>“)
 * GET /berichte/…   einen Bericht herunterladen (ebenso)
 *
 * Anonym: Gespeichert werden nur die ZIP und die Beschreibung – keine IP-Adresse, keine Kopfzeilen.
 * Die IP dient nur kurz als Schlüssel für die Begrenzung (5 Berichte pro Minute je Absender).
 *
 * Bindungen: REPORTS (KV-Namensraum), LIMITER (Rate-Limiting, optional), ADMIN_KEY (Secret).
 */

const MAX_ZIP = 2 * 1024 * 1024;   // Lumora Sync schickt höchstens ~1,5 MB (je Protokoll 512 KB, gepackt)
const MAX_NOTE = 4000;
const KEEP_DAYS = 90;
const ID_RE = /^[0-9A-F]{6}$/;

function reply(status, body) {
  return new Response(JSON.stringify(body), {
    status,
    headers: { "Content-Type": "application/json; charset=utf-8", "Cache-Control": "no-store" },
  });
}

async function sha256(text) {
  return new Uint8Array(await crypto.subtle.digest("SHA-256", new TextEncoder().encode(text)));
}

/* Schlüssel vergleichen, ohne über die Laufzeit etwas zu verraten */
async function authorized(request, env) {
  if (!env.ADMIN_KEY) return false;
  const given = (request.headers.get("Authorization") || "").replace(/^Bearer\s+/i, "");
  const [a, b] = await Promise.all([sha256(given), sha256(env.ADMIN_KEY)]);
  let diff = 0;
  for (let i = 0; i < a.length; i++) diff |= a[i] ^ b[i];
  return diff === 0;
}

async function receive(request, env) {
  // Begrenzung je Absender (die IP wird nur dafür verwendet und nicht gespeichert)
  if (env.LIMITER) {
    const { success } = await env.LIMITER.limit({ key: request.headers.get("CF-Connecting-IP") || "?" });
    if (!success) return reply(429, { error: "too_many" });
  }
  if (Number(request.headers.get("Content-Length") || 0) > MAX_ZIP + 64 * 1024) return reply(413, { error: "too_big" });
  if (!(request.headers.get("Content-Type") || "").startsWith("multipart/form-data")) return reply(415, { error: "type" });

  let form;
  try {
    form = await request.formData();
  } catch (e) {
    return reply(400, { error: "form" });
  }
  const id = String(form.get("id") || "");
  const note = String(form.get("note") || "").slice(0, MAX_NOTE);
  const file = form.get("file");
  if (!ID_RE.test(id)) return reply(400, { error: "id" });
  if (!file || typeof file === "string") return reply(400, { error: "file" });
  if (file.size > MAX_ZIP) return reply(413, { error: "too_big" });
  const data = await file.arrayBuffer();
  const head = new Uint8Array(data, 0, Math.min(4, data.byteLength));
  if (head.length < 4 || head[0] !== 0x50 || head[1] !== 0x4b || head[2] !== 0x03 || head[3] !== 0x04)
    return reply(400, { error: "not_zip" });   // nur ZIP-Dateien („PK\x03\x04“)

  const now = new Date().toISOString();         // z. B. 2026-12-03T12:01:30.123Z
  const key = `berichte/${now.slice(0, 10)}/${now.slice(11, 19).replace(/:/g, "-")}_${id}.zip`;
  await env.REPORTS.put(key, data, {
    expirationTtl: KEEP_DAYS * 86400,
    metadata: { id, size: data.byteLength, note: note.slice(0, 300) },
  });
  return reply(200, { ok: true, id });
}

async function admin(request, env, path) {
  if (!(await authorized(request, env))) return reply(401, { error: "unauthorized" });
  if (path === "/berichte" || path === "/berichte/") {
    const out = [];
    let cursor;
    do {
      const page = await env.REPORTS.list({ prefix: "berichte/", cursor });
      for (const k of page.keys) out.push({ key: k.name, ...(k.metadata || {}), expires: k.expiration || null });
      cursor = page.list_complete ? undefined : page.cursor;
    } while (cursor);
    return reply(200, { reports: out });
  }
  const key = decodeURIComponent(path.slice(1));
  const data = await env.REPORTS.get(key, "arrayBuffer");
  if (!data) return reply(404, { error: "missing" });
  return new Response(data, { headers: { "Content-Type": "application/zip", "Cache-Control": "no-store" } });
}

export default {
  async fetch(request, env) {
    const path = new URL(request.url).pathname;
    if (request.method === "POST" && path === "/") return receive(request, env);
    if (request.method === "GET" && path.startsWith("/berichte")) return admin(request, env, path);
    return reply(404, { error: "not_found" });
  },
};
