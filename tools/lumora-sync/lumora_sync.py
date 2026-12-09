#!/usr/bin/env python3
"""Lumora Sync – Cover und Spielinformationen für Lumora auf den Memory Stick bringen.

Ablauf je ROM in <Memory Stick>/LUMORA/ROMS/<SYSTEM>/:
  1. CRC32 berechnen (bei NES/Lynx ohne Kopfzeile) und in der No-Intro-Liste der
     libretro-Datenbank nachschlagen → offizieller Name.
  2. Metadaten aus der libretro-Datenbank: Entwickler, Publisher, Genre, Jahr, Spielerzahl.
  3. Box-Cover aus libretro-thumbnails (GitHub) laden und für die PSP verkleinern.
  4. Beschreibung: ScreenScraper (wenn Zugangsdaten gesetzt), sonst Wikipedia (de, sonst en;
     die Oberfläche gibt die Sprache vor, siehe DESC_LANGS).
  5. Schreiben nach <Memory Stick>/LUMORA/COVERS/<SYSTEM>/<ROM-Name>.png
                und <Memory Stick>/LUMORA/META/<SYSTEM>/<ROM-Name>.txt

Nur Python-Standardbibliothek. Verkleinern über `sips` (macOS) oder ImageMagick.

Tempo: Mehrere Spiele laufen gleichzeitig (Netzwerk), der Memory Stick wird aber nur von einem
Faden gelesen/beschrieben. Prüfsummen merkt sich LUMORA/.lumora-sync-cache.json (Größe + Änderungszeit),
damit ROMs nur einmal über USB gelesen werden. Welche Cover es gibt, verrät eine Dateiliste je
System (GitHub-API, 7 Tage zwischengespeichert) – das spart vergebliche Anfragen.

Aufruf:
  python3 tools/lumora-sync/lumora_sync.py /Volumes/PSP
  python3 tools/lumora-sync/lumora_sync.py ~/.config/ppsspp --systems GBA,SNES --force
"""
from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import http.client
import json
import os
import pathlib
import re
import shutil
import ssl
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
import zlib

# Kennung nach den Regeln von Wikimedia (Name/Version und Kontaktadresse). Mit einer allgemeinen Kennung
# drosselt Wikipedia schon nach wenigen Anfragen (HTTP 429).
UA = os.environ.get("LUMORA_SYNC_UA", "LumoraSync/0.1 (https://github.com/KSKHugo/lumora) python-http.client")
DB_RAW = "https://raw.githubusercontent.com/libretro/libretro-database/master/metadat"
THUMB_RAW = "https://raw.githubusercontent.com/libretro-thumbnails/{repo}/master/Named_Boxarts/{name}.png"
CACHE = pathlib.Path(os.environ.get("XDG_CACHE_HOME", pathlib.Path.home() / ".cache")) / "lumora-sync"
TREE_API = "https://api.github.com/repos/libretro-thumbnails/{repo}/git/trees/master?recursive=1"
COVER_MAX = 160          # längste Kante in Pixeln – passt zur Anzeige auf der PSP
CACHE_DAYS = 7
WORKERS = 6              # Spiele, die gleichzeitig bearbeitet werden
CRC_CACHE = ".lumora-sync-cache.json"

# Lumora-Ordner → libretro-Systemname(n), je Dateiendung
SYSTEMS = {
    "GBA":  {"*": "Nintendo - Game Boy Advance"},
    "GB":   {"gbc": "Nintendo - Game Boy Color", "*": "Nintendo - Game Boy"},
    "NES":  {"*": "Nintendo - Nintendo Entertainment System"},
    "SNES": {"*": "Nintendo - Super Nintendo Entertainment System"},
    "MD":   {"*": "Sega - Mega Drive - Genesis"},
    "SMS":  {"*": "Sega - Master System - Mark III"},
    "GG":   {"*": "Sega - Game Gear"},
    "NGP":  {"ngc": "SNK - Neo Geo Pocket Color", "*": "SNK - Neo Geo Pocket"},
    "PCE":  {"*": "NEC - PC Engine - TurboGrafx 16"},
    "WS":   {"wsc": "Bandai - WonderSwan Color", "*": "Bandai - WonderSwan"},
    "LYNX": {"*": "Atari - Lynx"},
}
ROM_EXT = {"gba", "agb", "bin", "gb", "gbc", "dmg", "nes", "unf", "unif", "smc", "sfc", "swc", "fig",
           "md", "gen", "smd", "68k", "sms", "gg", "ngp", "ngc", "pce", "ws", "wsc", "lnx", "o"}
META_FIELDS = {"developer": "developer", "publisher": "publisher", "genre": "genre",
               "releaseyear": "releaseyear", "maxusers": "users"}


GENRE_DE = {
    "action": "Action", "adventure": "Abenteuer", "platform": "Plattformer", "role-playing (rpg)": "Rollenspiel",
    "rpg": "Rollenspiel", "role-playing": "Rollenspiel", "sports": "Sport", "racing": "Rennspiel", "puzzle": "Puzzle",
    "shooter": "Shooter", "shoot'em up": "Shoot ’em up", "shoot 'em up": "Shoot ’em up", "fighting": "Kampfspiel",
    "beat'em up": "Beat ’em up", "beat 'em up": "Beat ’em up", "strategy": "Strategie", "simulation": "Simulation",
    "board game": "Brettspiel", "card game": "Kartenspiel", "compilation": "Sammlung", "educational": "Lernspiel",
    "music": "Musik", "party": "Party", "pinball": "Flipper", "quiz": "Quiz", "casino": "Casino",
    "action-adventure": "Action-Adventure", "action rpg": "Action-Rollenspiel", "fps": "Ego-Shooter",
}


def genre_de(g: str) -> str:
    return " / ".join(GENRE_DE.get(p.strip().lower(), p.strip()) for p in g.split("/")) if g else ""


# Sprache der Oberfläche → bevorzugte Sprachen für Beschreibungen (in dieser Reihenfolge).
# Wikipedia wird nur auf de/en abgefragt (Kategorien unten), ScreenScraper liefert auch es/fr.
# Japanisch: Beschreibungen laufen durch to_font (FONT_CHARS, nur lateinische Zeichen) – die
# PSP-Schrift hat höchstens die Kanji/Kana der eigenen Oberfläche, daher Englisch.
DESC_LANGS = {"de": ("de", "en"), "en": ("en",), "es": ("es", "en"), "fr": ("fr", "en"), "ja": ("en",)}
DEFAULT_LANGS = ("de", "en")


def desc_langs(ui_lang: str | None) -> tuple[str, ...]:
    """Ohne Angabe bleibt es beim bisherigen Verhalten (de, sonst en); unbekannte Sprachen → en."""
    if not ui_lang:
        return DEFAULT_LANGS
    return DESC_LANGS.get(str(ui_lang).lower()[:2], ("en",))


# ---------------------------------------------------------------- Beschreibungen (Wikipedia, CC BY-SA)

WIKI_API = "https://{lang}.wikipedia.org/w/api.php"
# Plattform-Kategorien zur Bestätigung, dass der Artikel das richtige Spiel beschreibt
WIKI_PLATFORM = {
    "de": {"GBA": "Game-Boy-Advance-Spiel", "GB": "Game-Boy-Spiel|Game-Boy-Color-Spiel", "NES": "NES-Spiel",
           "SNES": "SNES-Spiel", "MD": "Mega-Drive-Spiel", "SMS": "Master-System-Spiel", "GG": "Game-Gear-Spiel",
           "NGP": "Neo-Geo-Pocket", "PCE": "PC-Engine-Spiel", "WS": "WonderSwan-Spiel", "LYNX": "Lynx-Spiel"},
    "en": {"GBA": "Game Boy Advance games", "GB": "Game Boy games|Game Boy Color games",
           "NES": "Nintendo Entertainment System games", "SNES": "Super Nintendo Entertainment System games",
           "MD": "Sega Genesis games|Mega Drive games", "SMS": "Master System games", "GG": "Game Gear games",
           "NGP": "Neo Geo Pocket", "PCE": "TurboGrafx-16 games|PC Engine games", "WS": "WonderSwan",
           "LYNX": "Atari Lynx games"},
}
GAME_CAT = {"de": re.compile(r"^(Computerspiel \d{4}|.*-Spiel)$"), "en": re.compile(r"^(\d{4} video games|.* games)$")}
SERIES_CAT = re.compile(r"(Computerspielreihe|video game franchises|video game series)", re.I)
NON_LATIN = re.compile(r"[\u0370-\u1FFF\u3000-\uFFFF]")


def norm(t: str) -> str:
    t = t.lower().replace("’", "'").replace("&", "and")
    t = re.sub(r"\s*\((computerspiel|videospiel|video game|\d{4} video game)\)$", "", t)
    return re.sub(r"[^a-z0-9äöüß]+", "", t)


def wiki_api(lang: str, params: dict) -> dict:
    """Anfrage an die Wikipedia-API mit Zwischenspeicher auf dem Rechner (wiederholte Läufe oder ein
    zweiter Memory Stick fragen nicht erneut) und nacheinander, wie Wikimedia es erwartet."""
    url = WIKI_API.format(lang=lang) + "?" + urllib.parse.urlencode(params)
    key = CACHE / "wiki" / f"{hashlib.sha1(url.encode()).hexdigest()[:20]}.json"
    data = None
    try:
        if time.time() - key.stat().st_mtime < CACHE_DAYS * 86400:
            data = key.read_bytes()
    except OSError:
        pass
    if data is None:
        with WIKI_LIMIT:
            data = fetch(url, attempts=4)
        if data:
            key.parent.mkdir(parents=True, exist_ok=True)
            key.write_bytes(data)
    try:
        return json.loads(data) if data else {}
    except ValueError:
        return {}


WIKI_PAGE = {"prop": "extracts|categories|info", "inprop": "url", "exintro": "1", "explaintext": "1",
             "exlimit": "max", "cllimit": "max", "redirects": "1"}


def wiki_query(lang: str, title: str) -> list[dict]:
    params = {"action": "query", "format": "json", "generator": "search", "gsrsearch": f'intitle:"{title}"',
              "gsrlimit": "6", **WIKI_PAGE}
    pages = wiki_api(lang, params).get("query", {}).get("pages", {})
    return sorted(pages.values(), key=lambda p: p.get("index", 0))


WIKI_SUFFIX = {"de": " (Computerspiel)", "en": " (video game)"}
ARTICLE_END = re.compile(r"^(.*), (The|A|An|Der|Die|Das|Le|La|Les|El|Los)$")


def wiki_title(title: str) -> str:
    """No-Intro-Schreibweise → Wikipedia: „Sternenbrücke - Die Rückkehr“ → „Sternenbrücke: Die Rückkehr“,
    „Lighthouse Keeper, The“ → „The Lighthouse Keeper“ (erfundene Beispiele)."""
    m = ARTICLE_END.match(title)
    if m:
        title = f"{m.group(2)} {m.group(1)}"
    return title.replace(" - ", ": ")


def wiki_prefetch(titles: list[str], langs=DEFAULT_LANGS, progress=None,
                  years: dict[str, str] | None = None) -> dict[str, dict[str, list[dict]]]:
    """Artikel für viele Spiele auf einmal holen: je Anfrage zehn Titel (jeweils „Titel“ und
    „Titel (video game)“). Ergebnis: {Sprache: {norm(Artikeltitel): [Seiten]}}. Nur wer hier nichts
    Passendes bekommt, wird danach einzeln gesucht – das spart die meisten Anfragen."""
    out: dict[str, dict[str, list[dict]]] = {}
    left = list(dict.fromkeys(t for t in titles if t))
    for lang in (l for l in langs if l in WIKI_PLATFORM):
        found: dict[str, list[dict]] = {}
        step = 6   # bis zu drei Schreibweisen je Spiel, höchstens 20 Artikel je Anfrage
        for i in range(0, len(left), step):
            chunk = left[i:i + step]
            if progress:
                progress(lang, i, len(left))
            names = []
            for t in chunk:
                names += [t, t + WIKI_SUFFIX[lang]]
                year = (years or {}).get(t)
                if lang == "en" and year:
                    names.append(f"{t} ({year} video game)")
            names = [n for n in names if "|" not in n]
            data = wiki_api(lang, {"action": "query", "format": "json", "titles": "|".join(names), **WIKI_PAGE})
            for page in data.get("query", {}).get("pages", {}).values():
                if "missing" not in page and "invalid" not in page:
                    found.setdefault(norm(page["title"]), []).append(page)
        out[lang] = found
        # Für die nächste Sprache nur, was hier keinen Spielartikel hatte
        left = [t for t in left if not any(wiki_is_game(p, lang) for p in found.get(norm(t), []))]
        if not left:
            break
    return out


def wiki_is_game(page: dict, lang: str) -> bool:
    cats = [c["title"].split(":", 1)[1] for c in page.get("categories", [])]
    return bool(page.get("extract")) and not any(SERIES_CAT.search(c) for c in cats) \
        and any(GAME_CAT[lang].match(c) for c in cats)


def clean_text(text: str, limit: int = 900) -> str:
    text = re.sub(r"\s*\([^()]*[\u0370-\u1FFF\u3000-\uFFFF][^()]*\)", "", text)   # z. B. (jap. メトロイド …)
    text = re.sub(r"\s+", " ", text.replace("\n", " ")).strip()
    if len(text) > limit:
        cut = text[:limit]
        end = max(cut.rfind(". "), cut.rfind("! "), cut.rfind("? "))
        text = cut[:end + 1] if end > limit // 3 else cut.rstrip() + " …"
    return text


def wiki_description(title: str, sys_id: str, langs=DEFAULT_LANGS,
                     pre: dict[str, dict[str, list[dict]]] | None = None) -> tuple[str, str, str] | None:
    """Gibt (Text, Sprache, URL) zurück – nur bei eindeutigem Treffer. pre: Ergebnis von wiki_prefetch."""
    title = wiki_title(title)
    want = norm(title)
    for lang in (l for l in langs if l in WIKI_PLATFORM):
        def pick(pages):
            best, best_score = None, 0
            for p in pages:
                if not wiki_is_game(p, lang) or norm(p["title"]) != want:
                    continue
                cats = [c["title"].split(":", 1)[1] for c in p.get("categories", [])]
                score = 1 + (2 if any(re.search(WIKI_PLATFORM[lang][sys_id], c) for c in cats) else 0)
                if score > best_score:
                    best, best_score = p, score
            return best
        best = pick((pre or {}).get(lang, {}).get(want, []))
        if best is None and (pre is None or lang in pre):
            best = pick(wiki_query(lang, title))
        if best:
            return clean_text(best["extract"]), lang, best.get("fullurl", "")
    return None


# ---------------------------------------------------------------- Beschreibungen (ScreenScraper, optional mit Konto)

def screenscraper_description(crc: str, rom: pathlib.Path, sys_id: str,
                              langs=DEFAULT_LANGS) -> tuple[str, str, str] | None:
    """Nur mit Zugangsdaten in der Umgebung: SS_DEVID, SS_DEVPASSWORD (App-Zugang) und
    SS_USER, SS_PASSWORD (Benutzerkonto). Liefert den Text in der ersten verfügbaren Sprache aus langs."""
    env = {k: os.environ.get(k) for k in ("SS_DEVID", "SS_DEVPASSWORD", "SS_USER", "SS_PASSWORD")}
    if not all(env.values()):
        return None
    ids = {"GBA": 12, "GB": 9, "NES": 3, "SNES": 4, "MD": 1, "SMS": 2, "GG": 21, "NGP": 25,
           "PCE": 31, "WS": 45, "LYNX": 28}
    params = {"devid": env["SS_DEVID"], "devpassword": env["SS_DEVPASSWORD"], "softname": "lumora-sync",
              "ssid": env["SS_USER"], "sspassword": env["SS_PASSWORD"], "output": "json",
              "crc": crc, "systemeid": str(ids.get(sys_id, 0)), "romtype": "rom",
              "romnom": rom.name, "romtaille": str(rom.stat().st_size)}
    with SS_LIMIT:     # ScreenScraper erlaubt ohne Förderstatus nur eine Anfrage gleichzeitig
        data = fetch("https://api.screenscraper.fr/api2/jeuInfos.php?" + urllib.parse.urlencode(params))
    if not data:
        return None
    try:
        jeu = json.loads(data)["response"]["jeu"]
    except (ValueError, KeyError):
        return None
    texts = {s.get("langue"): s.get("text", "") for s in jeu.get("synopsis", [])}
    for lang in langs:
        if texts.get(lang):
            return clean_text(texts[lang]), lang, "https://www.screenscraper.fr"
    return None


def log(msg: str) -> None:
    print(msg, flush=True)


# ---------------------------------------------------------------- Netzwerk & Cache

class RateLimit:
    """Höchstens `parallel` gleichzeitige Anfragen und mindestens `gap` Sekunden zwischen zwei Starts."""

    def __init__(self, parallel: int, gap: float):
        self.sem = threading.Semaphore(parallel)
        self.lock = threading.Lock()
        self.gap, self.next = gap, 0.0

    def __enter__(self):
        self.sem.acquire()
        with self.lock:
            now = time.monotonic()
            wait = self.next - now
            self.next = max(now, self.next) + self.gap
        if wait > 0:
            time.sleep(wait)

    def __exit__(self, *exc):
        self.sem.release()


WIKI_LIMIT = RateLimit(1, 0.1)
SS_LIMIT = RateLimit(1, 0.0)

# Offene Verbindungen je Faden und Server wiederverwenden (spart den TLS-Aufbau bei jeder Anfrage).
_tls = threading.local()
_SSL = ssl.create_default_context()


def _connection(host: str, fresh: bool = False) -> http.client.HTTPSConnection:
    pool = getattr(_tls, "pool", None)
    if pool is None:
        pool = _tls.pool = {}
    if fresh and host in pool:
        pool.pop(host).close()
    if host not in pool:
        pool[host] = http.client.HTTPSConnection(host, timeout=30, context=_SSL)
    return pool[host]


def fetch(url: str, _redirects: int = 3, attempts: int = 3) -> bytes | None:
    u = urllib.parse.urlsplit(url)
    path = (u.path or "/") + (f"?{u.query}" if u.query else "")
    for attempt in range(attempts):
        conn = _connection(u.netloc, fresh=attempt > 0)
        try:
            conn.request("GET", path, headers={"User-Agent": UA})
            r = conn.getresponse()
            body = r.read()
        except (OSError, http.client.HTTPException):
            _connection(u.netloc, fresh=True)
            time.sleep(1 + attempt * 2)
            continue
        if r.status == 200:
            return body
        if r.status == 404:
            return None
        if r.status in (301, 302, 303, 307, 308) and _redirects and r.getheader("Location"):
            return fetch(urllib.parse.urljoin(url, r.getheader("Location")), _redirects - 1, attempts)
        wait = 1 + attempt * 2
        if r.status in (429, 503) and (r.getheader("Retry-After") or "").isdigit():
            wait = min(int(r.getheader("Retry-After")), 60)   # der Server sagt, wie lange
        time.sleep(wait)
    return None


def cached_db(kind: str, system: str) -> str:
    """Lädt eine DAT-Datei der libretro-Datenbank (mit Cache)."""
    CACHE.mkdir(parents=True, exist_ok=True)
    key = hashlib.sha1(f"{kind}/{system}".encode()).hexdigest()[:16]
    path = CACHE / f"{kind}-{key}.dat"
    if path.exists() and time.time() - path.stat().st_mtime < CACHE_DAYS * 86400:
        return path.read_text(encoding="utf-8", errors="replace")
    data = fetch(f"{DB_RAW}/{kind}/{urllib.parse.quote(system)}.dat")
    if data is None:
        return path.read_text(encoding="utf-8", errors="replace") if path.exists() else ""
    path.write_bytes(data)
    return data.decode("utf-8", errors="replace")


# ---------------------------------------------------------------- DAT-Dateien (clrmamepro-Format)

GAME_RE = re.compile(r'game \((.*?)\n\)', re.S)
FIELD_RE = re.compile(r'^\s*(\w+)\s+(?:"([^"]*)"|(\S+))', re.M)
CRC_RE = re.compile(r'crc\s+([0-9A-Fa-f]{8})')


def parse_dat(text: str, field: str | None = None) -> dict[str, str]:
    """CRC → Name (field=None, No-Intro) bzw. CRC → Wert des Feldes."""
    out = {}
    for block in GAME_RE.findall(text):
        crcs = CRC_RE.findall(block)
        if not crcs:
            continue
        values = {m.group(1): m.group(2) if m.group(2) is not None else m.group(3) for m in FIELD_RE.finditer(block)}
        value = values.get("name") if field is None else values.get(field)
        if value:
            for crc in crcs:
                out[crc.upper()] = value
    return out


class SystemDB:
    def __init__(self, name: str, progress=None):
        """progress(i, n): nach jeder der n geladenen DAT-Dateien (für die Fortschrittsanzeige)."""
        step = progress or (lambda i, n: None)
        kinds = [("no-intro", None)] + list(META_FIELDS.items())
        n = len(kinds)
        self.name = name
        step(0, n)
        done = 0
        parsed = {}
        # Die sieben DAT-Dateien gleichzeitig laden
        with concurrent.futures.ThreadPoolExecutor(max_workers=n) as pool:
            futs = {pool.submit(lambda k=k, f=f: parse_dat(cached_db(k, name), f)): k for k, f in kinds}
            for fut in concurrent.futures.as_completed(futs):
                parsed[futs[fut]] = fut.result()
                done += 1
                step(done, n)
        self.names = parsed["no-intro"]
        self.by_name = {n.lower(): c for c, n in self.names.items()}
        self.meta = {k: parsed[k] for k in META_FIELDS}
        self.loaded = time.time()

    def lookup(self, crc: str, stem: str) -> tuple[str | None, str, dict[str, str]]:
        """Erst per Prüfsumme, sonst per exaktem No-Intro-Dateinamen. Rückgabe: Name, Art, Metadaten."""
        how = "Prüfsumme"
        name = self.names.get(crc)
        if not name and stem.lower() in self.by_name:
            crc = self.by_name[stem.lower()]
            name, how = self.names[crc], "Dateiname"
        return name, how, {k: v[crc] for k, v in self.meta.items() if crc in v}


# ---------------------------------------------------------------- ROMs

def db_crc(data: bytes, system: str) -> str:
    """Prüfsumme wie in No-Intro (ohne Kopfzeilen von Kopierern bzw. Emulatoren)."""
    if system == "NES" and data[:4] == b"NES\x1a":
        data = data[16:]                       # No-Intro zählt ohne iNES-Kopf
    elif system == "LYNX" and data[:4] == b"LYNX":
        data = data[64:]
    elif system == "SNES" and len(data) % 1024 == 512:
        data = data[512:]                      # Kopierer-Kopf
    return f"{zlib.crc32(data) & 0xFFFFFFFF:08X}"


def rom_crc(path: pathlib.Path, system: str, root: pathlib.Path | None = None) -> str:
    """No-Intro-Prüfsumme; root = Memory-Stick-Wurzel (Standard: drei Ebenen über der ROM)."""
    root = root or path.parents[3]
    return cache_for(root).get(path, system)[1]


# Der Memory Stick hängt per USB an der PSP und ist langsam: immer nur ein Faden liest oder schreibt.
DISK = threading.RLock()


class CrcCache:
    """Prüfsummen der Dateien auf dem Memory Stick (ganze Datei für Duplikate, No-Intro-Prüfsumme
    für die Datenbank). Gilt, solange Größe und Änderungszeit stimmen. Liegt in
    LUMORA/.lumora-sync-cache.json, reist also mit dem Memory Stick."""

    def __init__(self, root: pathlib.Path):
        self.root = root
        self.path = root / "LUMORA" / CRC_CACHE
        self.lock = threading.Lock()
        self.dirty = False
        self.timer: threading.Timer | None = None
        try:
            raw = json.loads(self.path.read_text(encoding="utf-8"))
            self.files = raw["files"] if raw.get("v") == 1 else {}
        except (OSError, ValueError, KeyError):
            self.files = {}

    def _key(self, p: pathlib.Path) -> str:
        return p.relative_to(self.root).as_posix()

    def get(self, p: pathlib.Path, system: str | None = None) -> tuple[str, str | None]:
        """(Prüfsumme der Datei, No-Intro-Prüfsumme oder None). Liest die Datei nur, wenn nötig."""
        st = p.stat()
        with self.lock:
            e = self.files.get(self._key(p))
        if e and e[0] == st.st_size and e[1] == int(st.st_mtime) and (system is None or e[3]):
            return e[2], e[3]
        with DISK:
            data = p.read_bytes()
        return self.put(p, data, system)

    def put(self, p: pathlib.Path, data: bytes, system: str | None = None) -> tuple[str, str | None]:
        st = p.stat()
        fc = f"{zlib.crc32(data) & 0xFFFFFFFF:08X}"
        dc = db_crc(data, system) if system in SYSTEMS else None
        with self.lock:
            self.files[self._key(p)] = [st.st_size, int(st.st_mtime), fc, dc]
            self.dirty = True
        self.save_soon()
        return fc, dc

    def forget_missing(self, prefix: str, keep: set[str]) -> None:
        with self.lock:
            for k in [k for k in self.files if k.startswith(prefix) and k not in keep]:
                del self.files[k]
                self.dirty = True

    def save_soon(self, delay: float = 4.0) -> None:
        """Gesammelt speichern (nicht nach jeder Datei auf den langsamen Stick schreiben)."""
        with self.lock:
            if self.timer is None:
                self.timer = threading.Timer(delay, self.save)
                self.timer.daemon = True
                self.timer.start()

    def save(self) -> None:
        with self.lock:
            self.timer = None
            if not self.dirty:
                return
            body = json.dumps({"v": 1, "files": self.files}, separators=(",", ":"))
            self.dirty = False
        try:
            tmp = self.path.with_suffix(".tmp")
            with DISK:
                tmp.write_text(body, encoding="utf-8")
                os.replace(tmp, self.path)
        except OSError:
            pass


_CACHES: dict[str, CrcCache] = {}
_CACHES_LOCK = threading.Lock()


def cache_for(root: pathlib.Path) -> CrcCache:
    """Prüfsummen-Cache eines Memory Sticks (eine Instanz je Wurzelordner)."""
    with _CACHES_LOCK:
        key = str(pathlib.Path(root).resolve())
        if key not in _CACHES:
            _CACHES[key] = CrcCache(pathlib.Path(root).resolve())
        return _CACHES[key]


def clean_title(name: str) -> str:
    """'Sternenbrücke (Japan, USA) (En,Ja)' → 'Sternenbrücke' (erfundenes Beispiel)"""
    t = re.sub(r"\s*[\(\[].*?[\)\]]", "", name).strip()
    return t or name


def thumb_name(name: str) -> str:
    return re.sub(r'[&*/:`<>?\\|"]', "_", name)


_COVER_INDEX: dict[str, dict | None] = {}
_COVER_LOCK = threading.Lock()


def cover_index(lr_system: str) -> dict | None:
    """Welche Box-Cover es für ein System gibt: {"names": set, "by_title": {Titel normiert: [Namen]}}.
    Aus der Dateiliste des libretro-thumbnails-Repositorys (7 Tage zwischengespeichert). None, wenn
    die Liste nicht zu bekommen ist – dann wird wie früher einfach probiert."""
    with _COVER_LOCK:
        if lr_system in _COVER_INDEX:
            return _COVER_INDEX[lr_system]
        repo = lr_system.replace(" ", "_")
        CACHE.mkdir(parents=True, exist_ok=True)
        path = CACHE / f"covers-{hashlib.sha1(repo.encode()).hexdigest()[:16]}.txt"
        names = None
        if path.exists() and time.time() - path.stat().st_mtime < CACHE_DAYS * 86400:
            names = path.read_text(encoding="utf-8").splitlines()
        else:
            data = fetch(TREE_API.format(repo=urllib.parse.quote(repo)))
            try:
                tree = json.loads(data) if data else None
            except ValueError:
                tree = None
            if tree and not tree.get("truncated"):
                names = [e["path"][len("Named_Boxarts/"):-4] for e in tree.get("tree", [])
                         if e.get("path", "").startswith("Named_Boxarts/") and e["path"].endswith(".png")]
                path.write_text("\n".join(names), encoding="utf-8")
            elif path.exists():
                names = path.read_text(encoding="utf-8").splitlines()
        index = None
        if names:
            by_title: dict[str, list[str]] = {}
            for n in names:
                by_title.setdefault(norm(clean_title(n)), []).append(n)
            index = {"names": set(names), "by_title": by_title}
        _COVER_INDEX[lr_system] = index
        return index


REGION_ORDER = ("Europe", "Germany", "USA", "World", "Japan")


def cover_candidates(lr_system: str, name: str | None, stem: str) -> list[str]:
    """Dateinamen (ohne .png), unter denen ein Cover liegen dürfte – die besten zuerst."""
    wanted = [thumb_name(c) for c in ([name] if name else []) + [stem]]
    index = cover_index(lr_system)
    if index is None:
        return wanted
    hits = [c for c in wanted if c in index["names"]]
    if hits:
        return hits[:1]
    # Kein exakter Treffer: gleicher Spieltitel in einer anderen Fassung (Region, Revision)
    same = index["by_title"].get(norm(clean_title(name or stem)), [])
    tags = (name or stem)
    return sorted(same, key=lambda n: (0 if any(r in n and r in tags for r in REGION_ORDER) else 1,
                                       next((i for i, r in enumerate(REGION_ORDER) if r in n), 9), len(n)))[:1]


def resize(src: pathlib.Path, dst: pathlib.Path) -> bool:
    if shutil.which("sips"):
        r = subprocess.run(["sips", "-Z", str(COVER_MAX), "-s", "format", "png", str(src), "--out", str(dst)],
                           capture_output=True)
        return r.returncode == 0 and dst.exists()
    for tool in ("magick", "convert"):
        if shutil.which(tool):
            r = subprocess.run([tool, str(src), "-resize", f"{COVER_MAX}x{COVER_MAX}>", "-strip", f"PNG32:{dst}"],
                               capture_output=True)
            return r.returncode == 0 and dst.exists()
    log("  ! Kein Werkzeug zum Verkleinern gefunden (sips oder ImageMagick) – Cover übersprungen")
    return False


# Zeichen, die die eingebettete Lumora-Schrift enthält (siehe tools/fontgen/fontgen.html)
FONT_CHARS = set(chr(c) for c in range(32, 127)) | set(chr(c) for c in range(0xA0, 0x100)) | set("‘’‚“”„–—…•€™‹›")


def to_font(text: str) -> str:
    """Ersetzt Zeichen, die die PSP-Schrift nicht kennt (z. B. ō → o)."""
    import unicodedata
    out = []
    for ch in text:
        if ch in FONT_CHARS:
            out.append(ch)
            continue
        base = "".join(c for c in unicodedata.normalize("NFKD", ch) if not unicodedata.combining(c))
        out.append(base if base and all(c in FONT_CHARS for c in base) else "")
    return re.sub(r"\s{2,}", " ", "".join(out)).strip()


def write_meta(path: pathlib.Path, fields: dict[str, str]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("".join(f"{k}={v.replace(chr(10), ' ')}\n" for k, v in fields.items() if v), encoding="utf-8")


SEARCH_FIELDS = ("title", "genre", "developer", "publisher", "description")
SEARCH_TEXT_MAX = 1200   # Zeichen je Spiel: genug für die Beschreibung, begrenzt den Speicher auf der PSP


def write_search_index(lumora: pathlib.Path) -> int:
    """Alle Infodateien in LUMORA/META/search.txt zusammenfassen, eine Zeile je Spiel:
    SYSTEM<Tab>ROM-Name ohne Endung<Tab>Titel Genre Entwickler Herausgeber Beschreibung.
    Lumora durchsucht damit auch die Beschreibungen – die tausenden Einzeldateien auf der PSP
    zu öffnen, dauerte Minuten. Wird nach jedem Abgleich komplett neu geschrieben."""
    meta = lumora / "META"
    if not meta.is_dir():
        return 0
    lines = []
    for sys_dir in sorted(p for p in meta.iterdir() if p.is_dir()):
        for f in sorted(sys_dir.glob("*.txt")):
            if f.name.startswith("."):
                continue   # macOS-Begleitdateien (._*)
            fields = {}
            for raw in f.read_text(encoding="utf-8", errors="ignore").splitlines():
                k, sep, v = raw.partition("=")
                if sep and k in SEARCH_FIELDS:
                    fields[k] = v
            text = " ".join(fields[k] for k in SEARCH_FIELDS if fields.get(k))
            text = re.sub(r"\s+", " ", text).strip()[:SEARCH_TEXT_MAX]
            if text:
                lines.append(f"{sys_dir.name}\t{f.stem}\t{text}\n")
    tmp = meta / "search.tmp"
    tmp.write_text("".join(lines), encoding="utf-8")
    tmp.replace(meta / "search.txt")
    return len(lines)


# ---------------------------------------------------------------- Hauptablauf

_DBS: dict[str, SystemDB] = {}   # bleibt im Speicher (Lumora Sync mit Oberfläche synchronisiert öfter)


def load_db(lr_system: str, progress=None) -> SystemDB:
    db = _DBS.get(lr_system)
    if db is None or time.time() - db.loaded > 3600:
        db = _DBS[lr_system] = SystemDB(lr_system, progress)
    return db


def sync(root: pathlib.Path, only: set[str] | None, force: bool, covers: bool, texts: bool = True,
         on_event=None, stop=None, langs: tuple[str, ...] = DEFAULT_LANGS, workers: int = WORKERS) -> int:
    """on_event(dict): Fortschritt für die Oberfläche; stop: threading.Event zum Abbrechen;
    langs: bevorzugte Sprachen für Beschreibungen (Genres nur bei Deutsch übersetzt);
    workers: Spiele, die gleichzeitig bearbeitet werden."""
    emit_raw = on_event or (lambda e: None)
    emit_lock = threading.Lock()

    def emit(e: dict) -> None:
        with emit_lock:
            emit_raw(e)

    root = pathlib.Path(root).resolve()   # der CRC-Zwischenspeicher rechnet mit absoluten Pfaden
    lumora = root / "LUMORA"
    roms_root = lumora / "ROMS"
    if not roms_root.is_dir():
        log(f"Kein Ordner {roms_root} – ist das der Memory Stick (bzw. ~/.config/ppsspp)?")
        empty = {"roms": 0, "erkannt": 0, "cover": 0, "meta": 0, "texte": 0, "übersprungen": 0}
        emit({"type": "start", "total": 0, "games": 0, "stats": empty})
        emit({"type": "finished", "stats": empty})
        return 2
    stats = {"roms": 0, "erkannt": 0, "cover": 0, "meta": 0, "texte": 0, "übersprungen": 0}
    stats_lock = threading.Lock()
    cache = cache_for(root)

    jobs = []
    for sys_id, mapping in SYSTEMS.items():
        if only and sys_id not in only:
            continue
        folder = roms_root / sys_id
        if folder.is_dir():
            jobs += [(sys_id, p) for p in sorted(folder.iterdir()) if p.is_file() and p.suffix[1:].lower() in ROM_EXT]
    if not only:   # gelöschte ROMs aus dem Prüfsummen-Cache entfernen
        cache.forget_missing("LUMORA/ROMS/", {p.relative_to(cache.root).as_posix() for _, p in jobs})

    # Vorab aussortieren, was schon Infos (und ggf. Cover) hat – so zählt der Fortschritt nur echte Arbeit.
    # Die Ordner einmal auflisten statt jede Datei einzeln abzufragen (schneller über USB).
    def listing(folder: pathlib.Path) -> set[str]:
        return {p.name for p in folder.iterdir()} if folder.is_dir() else set()

    have_meta = {sid: listing(lumora / "META" / sid) for sid in SYSTEMS}
    have_cover = {sid: listing(lumora / "COVERS" / sid) for sid in SYSTEMS}
    todo = []
    for sys_id, rom in jobs:
        if not force and f"{rom.stem}.txt" in have_meta[sys_id] and (f"{rom.stem}.png" in have_cover[sys_id] or not covers):
            stats["übersprungen"] += 1
        else:
            todo.append((sys_id, rom))
    stats["roms"] = len(jobs)
    total = len(todo)
    emit({"type": "start", "total": total, "games": len(jobs), "stats": dict(stats),
          "covers": covers, "texts": texts})

    # Datenbanken (und Cover-Listen) der benötigten Systeme vorab laden
    def lr_of(sys_id: str, rom: pathlib.Path) -> str:
        mapping = SYSTEMS[sys_id]
        return mapping.get(rom.suffix[1:].lower(), mapping["*"])

    needed = list(dict.fromkeys(lr_of(s, r) for s, r in todo))
    dbs: dict[str, SystemDB] = {}
    for lr in needed:
        if stop is not None and stop.is_set():
            break
        log(f"  Lade Datenbank „{lr}“ …")
        dbs[lr] = load_db(lr, lambda i, n, lr=lr: emit({"type": "step", "step": "db", "name": lr, "i": i, "n": n}))
        if covers:
            cover_index(lr)

    completed = 0

    # Spiele erkennen (liest nur ROMs, deren Prüfsumme noch nicht im Cache steht – nacheinander, USB)
    found: dict[pathlib.Path, tuple[str, str | None, str, dict]] = {}
    for sys_id, rom in todo:
        if stop is not None and stop.is_set():
            break
        emit({"type": "step", "step": "lookup", "system": sys_id, "file": rom.name})
        crc = cache.get(rom, sys_id)[1]
        found[rom] = (crc, *dbs[lr_of(sys_id, rom)].lookup(crc, rom.stem))
        emit({"type": "step", "step": "lookup", "system": sys_id, "file": rom.name, "clear": True})
    cache.save()

    stopped = lambda: stop is not None and stop.is_set()  # noqa: E731
    results: dict[pathlib.Path, dict] = {}

    def finish(sys_id: str, rom: pathlib.Path, fields: dict, cover_ok: bool) -> None:
        nonlocal completed
        with stats_lock:
            stats["texte"] += bool(fields.get("description"))
            completed += 1
            done_now, snap = completed, dict(stats)
        how = fields["source"]
        mark = ("✓" if "Prüfsumme" in how else "≈") if fields["name"] else "?"
        log(f"  {mark} {rom.stem}  →  {fields['title']}"
            f"{'  · ' + fields['year'] if fields['year'] else ''}{'  · Cover' if cover_ok else ''}"
            f"{'  · Text (' + fields['description_source'] + ')' if fields.get('description') else ''}")
        emit({"type": "done", "index": done_now - 1, "completed": done_now, "system": sys_id, "file": rom.name,
              "title": fields["title"], "recognized": bool(fields["name"]), "cover": cover_ok,
              "text": bool(fields.get("description")), "stats": snap})

    # Durchgang 1 (parallel): Infos schreiben und Cover laden – geht schnell, auch bei großen Sammlungen.
    def work(sys_id: str, rom: pathlib.Path) -> None:
        if stopped() or rom not in found:
            return
        emit({"type": "rom", "index": completed, "total": total, "system": sys_id, "file": rom.name})
        stem = rom.stem
        lr_system = lr_of(sys_id, rom)
        crc, name, how, meta = found[rom]
        fields = {
            "title": clean_title(name or stem),
            "name": name or "",
            "year": meta.get("releaseyear", ""),
            "genre": genre_de(meta.get("genre", "")) if langs[0] == "de" else meta.get("genre", ""),
            "developer": meta.get("developer", ""),
            "publisher": meta.get("publisher", ""),
            "players": meta.get("maxusers", ""),
            "crc": crc,
            "system": lr_system,
            "source": f"libretro-database ({how})" if name else "Dateiname",
        }
        cover_ok = False
        if covers:
            emit({"type": "step", "step": "cover", "system": sys_id, "file": rom.name})
            cover_path = lumora / "COVERS" / sys_id / f"{stem}.png"
            repo = lr_system.replace(" ", "_")
            for candidate in cover_candidates(lr_system, name, stem):
                png = fetch(THUMB_RAW.format(repo=urllib.parse.quote(repo), name=urllib.parse.quote(candidate)))
                if png and png[:8] == b"\x89PNG\r\n\x1a\n":
                    with tempfile.TemporaryDirectory() as tmp:
                        src, dst = pathlib.Path(tmp) / "src.png", pathlib.Path(tmp) / "out.png"
                        src.write_bytes(png)
                        if resize(src, dst):
                            with DISK:
                                cover_path.parent.mkdir(parents=True, exist_ok=True)
                                shutil.copyfile(dst, cover_path)
                            cover_ok = True
                    break
        with DISK:
            write_meta(lumora / "META" / sys_id / f"{stem}.txt", fields)
        with stats_lock:
            stats["erkannt"] += bool(name)
            stats["meta"] += 1
            stats["cover"] += cover_ok
        emit({"type": "stats", "stats": dict(stats)})
        if texts:
            results[rom] = {"fields": fields, "cover": cover_ok}
        else:
            finish(sys_id, rom, fields, cover_ok)

    if total and not stopped():
        log(f"\n{total} Spiele, {workers} gleichzeitig")
        with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, workers)) as pool:
            futures = [pool.submit(work, s, r) for s, r in todo]
            for f in concurrent.futures.as_completed(futures):
                f.result()   # Fehler sichtbar machen

    # Durchgang 2: Beschreibungen. Wikipedia erwartet Anfragen nacheinander und bremst sonst –
    # deshalb erst gebündelt holen, dann nur Fehlendes einzeln suchen.
    if texts and results and not stopped():
        order = [(s, r) for s, r in todo if r in results]
        wiki_titles = [wiki_title(results[r]["fields"]["title"]) for _, r in order]
        years = {wiki_title(results[r]["fields"]["title"]): results[r]["fields"]["year"] for _, r in order}
        pre = wiki_prefetch(wiki_titles, langs, lambda lang, i, n: emit({"type": "step", "step": "wiki", "i": i, "n": n}),
                            years=years)
        for sys_id, rom in order:
            if stopped():
                break
            fields = results[rom]["fields"]
            emit({"type": "step", "step": "text", "system": sys_id, "file": rom.name})
            desc = screenscraper_description(fields["crc"], rom, sys_id, langs)
            source = "ScreenScraper"
            if not desc:
                desc = wiki_description(fields["title"], sys_id, langs, pre)
                source = "Wikipedia"
            if desc:
                text, lang, url = desc
                fields["description"] = to_font(text)
                fields["description_source"] = f"{source} ({lang})"
                fields["description_url"] = url
                fields["description_license"] = "CC BY-SA 4.0" if source == "Wikipedia" else ""
                with DISK:
                    write_meta(lumora / "META" / sys_id / f"{rom.stem}.txt", fields)
            finish(sys_id, rom, fields, results[rom]["cover"])
    cache.save()
    with DISK:
        n = write_search_index(lumora)
    log(f"Suchdatei: {n} Spiele mit Infos in META/search.txt")
    if stop is not None and stop.is_set():
        emit({"type": "cancelled", "stats": dict(stats)})
        log("Abgebrochen.")
        return 1

    log(f"\nFertig: {stats['roms']} Spiele, {stats['erkannt']} erkannt, {stats['meta']} Infos, "
        f"{stats['cover']} Cover, {stats['texte']} Beschreibungen, {stats['übersprungen']} unverändert.")
    emit({"type": "finished", "stats": dict(stats)})
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Cover und Spielinformationen für Lumora auf den Memory Stick bringen.")
    ap.add_argument("memory_stick", type=pathlib.Path, help="Wurzel des Memory Sticks (enthält LUMORA/ROMS)")
    ap.add_argument("--systems", help="nur diese Systeme, z. B. GBA,SNES")
    ap.add_argument("--force", action="store_true", help="vorhandene Daten neu laden")
    ap.add_argument("--no-covers", action="store_true", help="nur Spielinformationen, keine Cover")
    ap.add_argument("--no-texts", action="store_true", help="keine Beschreibungstexte laden")
    ap.add_argument("--workers", type=int, default=WORKERS, help=f"Spiele gleichzeitig (Standard {WORKERS})")
    a = ap.parse_args()
    only = {s.strip().upper() for s in a.systems.split(",")} if a.systems else None
    return sync(a.memory_stick.expanduser(), only, a.force, not a.no_covers, not a.no_texts, workers=a.workers)


if __name__ == "__main__":
    sys.exit(main())
