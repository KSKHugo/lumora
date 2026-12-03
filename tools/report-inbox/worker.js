/* Lumora – Empfang für Fehlerberichte aus Lumora Sync („Problem melden“). MIT-Lizenz.
 *
 * Läuft als Cloudflare Worker (Einrichtung: LIESMICH.md).
 *
 * POST /            Bericht abgeben (multipart/form-data, so schickt ihn Lumora Sync):
 *                     id    Bericht-Nummer (6 Zeichen, 0-9/A-F)
 *                     note  Beschreibung des Nutzers (optional)
 *                     file  ZIP mit Protokollen und info.json – nur die Dateien aus ALLOWED, nur Text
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

/* Nur diese Dateien darf ein Bericht enthalten, jeweils reiner UTF-8-Text bis zur angegebenen Größe.
 * Alles andere (Spiele, Bilder, Programme, weitere Dateien) wird abgewiesen. */
const ALLOWED = {
  "LUMORA/lumora.log": 512 * 1024,
  "LUMORA/boot.log": 512 * 1024,
  "LUMORA/settings.txt": 64 * 1024,
  "info.json": 64 * 1024,
  "note.txt": 16 * 1024,
};
const CONTROL_RE = /[\u0000-\u0008\u000B\u000C\u000E-\u001F\u007F]/;   // erlaubt: Tab, Zeilenumbruch

async function inflate(bytes, method, max) {
  if (method === 0) return bytes;
  const reader = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("deflate-raw")).getReader();
  const parts = [];
  let total = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    total += value.length;
    if (total > max) {             // gepackte „Bomben“ gar nicht erst ganz entpacken
      await reader.cancel();
      throw new Error("size");
    }
    parts.push(value);
  }
  const out = new Uint8Array(total);
  let pos = 0;
  for (const p of parts) { out.set(p, pos); pos += p.length; }
  return out;
}

/* Prüft eine ZIP-Datei vollständig. Gibt null zurück, wenn alles stimmt, sonst den Grund.
 * Verlangt eine lückenlose ZIP ohne Kommentare, Zusatzfelder, Verschlüsselung oder angehängte Daten,
 * damit sich nichts zwischen oder hinter den erlaubten Dateien verstecken kann. */
async function checkZip(buf) {
  const v = new DataView(buf);
  const len = buf.byteLength;
  const bytes = new Uint8Array(buf);
  const utf8 = new TextDecoder("utf-8", { fatal: true });
  if (len < 22) return "zip";
  const eocd = len - 22;                                         // Endsatz ohne Kommentar
  if (v.getUint32(eocd, true) !== 0x06054b50) return "zip";
  const count = v.getUint16(eocd + 10, true);
  const cdSize = v.getUint32(eocd + 12, true);
  const cdOff = v.getUint32(eocd + 16, true);
  if (v.getUint16(eocd + 4, true) || v.getUint16(eocd + 6, true) || v.getUint16(eocd + 8, true) !== count) return "zip";
  if (count < 1 || count > Object.keys(ALLOWED).length) return "files";
  if (cdOff + cdSize !== eocd) return "zip";

  const entries = [];
  const seen = new Set();
  let p = cdOff;
  for (let i = 0; i < count; i++) {
    if (p + 46 > eocd || v.getUint32(p, true) !== 0x02014b50) return "zip";
    const e = {
      flags: v.getUint16(p + 8, true), method: v.getUint16(p + 10, true),
      csize: v.getUint32(p + 20, true), usize: v.getUint32(p + 24, true), off: v.getUint32(p + 42, true),
    };
    const nlen = v.getUint16(p + 28, true), elen = v.getUint16(p + 30, true), clen = v.getUint16(p + 32, true);
    if (elen || clen || v.getUint16(p + 34, true)) return "zip";
    if (p + 46 + nlen > eocd) return "zip";
    e.name = new TextDecoder().decode(bytes.subarray(p + 46, p + 46 + nlen));
    if (!(e.name in ALLOWED) || seen.has(e.name)) return "files";
    seen.add(e.name);
    if (e.flags & 0x0049) return "zip";                          // verschlüsselt oder mit Nachspann
    if (e.method !== 0 && e.method !== 8) return "zip";
    if (e.method === 0 && e.csize !== e.usize) return "zip";
    if (e.usize > ALLOWED[e.name]) return "too_big";
    entries.push(e);
    p += 46 + nlen;
  }
  if (p !== eocd) return "zip";

  entries.sort((a, b) => a.off - b.off);
  let expect = 0;                                                // keine Lücken, nichts davor
  for (const e of entries) {
    const o = e.off;
    if (o !== expect || o + 30 > cdOff || v.getUint32(o, true) !== 0x04034b50) return "zip";
    const nlen = v.getUint16(o + 26, true), elen = v.getUint16(o + 28, true);
    if (elen || v.getUint16(o + 6, true) !== e.flags || v.getUint16(o + 8, true) !== e.method ||
        v.getUint32(o + 18, true) !== e.csize || v.getUint32(o + 22, true) !== e.usize) return "zip";
    const start = o + 30 + nlen;
    if (new TextDecoder().decode(bytes.subarray(o + 30, start)) !== e.name) return "zip";
    if (start + e.csize > cdOff) return "zip";
    let data;
    try {
      data = await inflate(bytes.subarray(start, start + e.csize), e.method, e.usize);
    } catch (err) {
      return "zip";
    }
    if (data.length !== e.usize) return "zip";
    let text;
    try {
      text = utf8.decode(data);
    } catch (err) {
      return "not_text";
    }
    if (CONTROL_RE.test(text)) return "not_text";
    if (e.name === "info.json") {
      try {
        const j = JSON.parse(text);
        if (!j || typeof j !== "object" || Array.isArray(j)) return "not_text";
      } catch (err) {
        return "not_text";
      }
    }
    expect = start + e.csize;
  }
  if (expect !== cdOff) return "zip";                            // nichts zwischen Daten und Verzeichnis
  return null;
}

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
  const bad = await checkZip(data);             // nur die erlaubten Protokolle und Begleitdateien
  if (bad) return reply(bad === "too_big" ? 413 : 400, { error: bad });
  if (CONTROL_RE.test(note)) return reply(400, { error: "not_text" });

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
