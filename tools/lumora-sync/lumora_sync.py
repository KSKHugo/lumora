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

Aufruf:
  python3 tools/lumora-sync/lumora_sync.py /Volumes/PSP
  python3 tools/lumora-sync/lumora_sync.py ~/.config/ppsspp --systems GBA,SNES --force
"""
from __future__ import annotations

import argparse
import hashlib
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request
import zlib

UA = os.environ.get("LUMORA_SYNC_UA", "retro-metadata-sync/0.2 (personal game library tool)")
DB_RAW = "https://raw.githubusercontent.com/libretro/libretro-database/master/metadat"
THUMB_RAW = "https://raw.githubusercontent.com/libretro-thumbnails/{repo}/master/Named_Boxarts/{name}.png"
CACHE = pathlib.Path(os.environ.get("XDG_CACHE_HOME", pathlib.Path.home() / ".cache")) / "lumora-sync"
COVER_MAX = 160          # längste Kante in Pixeln – passt zur Anzeige auf der PSP
CACHE_DAYS = 7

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


def wiki_query(lang: str, title: str) -> list[dict]:
    params = {"action": "query", "format": "json", "generator": "search", "gsrsearch": f'intitle:"{title}"',
              "gsrlimit": "6", "prop": "extracts|categories|info", "inprop": "url", "exintro": "1",
              "explaintext": "1", "exlimit": "max", "cllimit": "max", "redirects": "1"}
    data = fetch(WIKI_API.format(lang=lang) + "?" + urllib.parse.urlencode(params))
    time.sleep(0.5)   # Wikimedia schonen
    if not data:
        return []
    import json
    pages = json.loads(data).get("query", {}).get("pages", {})
    return sorted(pages.values(), key=lambda p: p.get("index", 0))


def clean_text(text: str, limit: int = 900) -> str:
    text = re.sub(r"\s*\([^()]*[\u0370-\u1FFF\u3000-\uFFFF][^()]*\)", "", text)   # z. B. (jap. メトロイド …)
    text = re.sub(r"\s+", " ", text.replace("\n", " ")).strip()
    if len(text) > limit:
        cut = text[:limit]
        end = max(cut.rfind(". "), cut.rfind("! "), cut.rfind("? "))
        text = cut[:end + 1] if end > limit // 3 else cut.rstrip() + " …"
    return text


def wiki_description(title: str, sys_id: str, langs=DEFAULT_LANGS) -> tuple[str, str, str] | None:
    """Gibt (Text, Sprache, URL) zurück – nur bei eindeutigem Treffer."""
    want = norm(title)
    for lang in (l for l in langs if l in WIKI_PLATFORM):
        best, best_score = None, 0
        for p in wiki_query(lang, title):
            cats = [c["title"].split(":", 1)[1] for c in p.get("categories", [])]
            if any(SERIES_CAT.search(c) for c in cats) or not any(GAME_CAT[lang].match(c) for c in cats):
                continue
            if norm(p["title"]) != want:
                continue
            score = 1 + (2 if any(re.search(WIKI_PLATFORM[lang][sys_id], c) for c in cats) else 0)
            if score > best_score and p.get("extract"):
                best, best_score = p, score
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
    data = fetch("https://api.screenscraper.fr/api2/jeuInfos.php?" + urllib.parse.urlencode(params))
    if not data:
        return None
    import json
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

def fetch(url: str) -> bytes | None:
    req = urllib.request.Request(url, headers={"User-Agent": UA})
    for attempt in range(3):
        try:
            with urllib.request.urlopen(req, timeout=30) as r:
                return r.read()
        except urllib.error.HTTPError as e:
            if e.code == 404:
                return None
            time.sleep(1 + attempt * 2)
        except (urllib.error.URLError, TimeoutError):
            time.sleep(1 + attempt * 2)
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
        """progress(i, n): wird vor jeder der n DAT-Dateien aufgerufen (für die Fortschrittsanzeige)."""
        step = progress or (lambda i, n: None)
        n = 1 + len(META_FIELDS)
        self.name = name
        step(1, n)
        self.names = parse_dat(cached_db("no-intro", name))
        self.by_name = {n.lower(): c for c, n in self.names.items()}
        self.meta = {}
        for i, (k, f) in enumerate(META_FIELDS.items(), 2):
            step(i, n)
            self.meta[k] = parse_dat(cached_db(k, name), f)

    def lookup(self, crc: str, stem: str) -> tuple[str | None, str, dict[str, str]]:
        """Erst per Prüfsumme, sonst per exaktem No-Intro-Dateinamen. Rückgabe: Name, Art, Metadaten."""
        how = "Prüfsumme"
        name = self.names.get(crc)
        if not name and stem.lower() in self.by_name:
            crc = self.by_name[stem.lower()]
            name, how = self.names[crc], "Dateiname"
        return name, how, {k: v[crc] for k, v in self.meta.items() if crc in v}


# ---------------------------------------------------------------- ROMs

def rom_crc(path: pathlib.Path, system: str) -> str:
    data = path.read_bytes()
    if system == "NES" and data[:4] == b"NES\x1a":
        data = data[16:]                       # No-Intro zählt ohne iNES-Kopf
    elif system == "LYNX" and data[:4] == b"LYNX":
        data = data[64:]
    elif system == "SNES" and len(data) % 1024 == 512:
        data = data[512:]                      # Kopierer-Kopf
    return f"{zlib.crc32(data) & 0xFFFFFFFF:08X}"


def clean_title(name: str) -> str:
    """'Super Metroid (Japan, USA) (En,Ja)' → 'Super Metroid'"""
    t = re.sub(r"\s*[\(\[].*?[\)\]]", "", name).strip()
    return t or name


def thumb_name(name: str) -> str:
    return re.sub(r'[&*/:`<>?\\|"]', "_", name)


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


# ---------------------------------------------------------------- Hauptablauf

def sync(root: pathlib.Path, only: set[str] | None, force: bool, covers: bool, texts: bool = True,
         on_event=None, stop=None, langs: tuple[str, ...] = DEFAULT_LANGS) -> int:
    """on_event(dict): Fortschritt für die Oberfläche; stop: threading.Event zum Abbrechen;
    langs: bevorzugte Sprachen für Beschreibungen (Genres nur bei Deutsch übersetzt)."""
    emit = on_event or (lambda e: None)
    lumora = root / "LUMORA"
    roms_root = lumora / "ROMS"
    if not roms_root.is_dir():
        log(f"Kein Ordner {roms_root} – ist das der Memory Stick (bzw. ~/.config/ppsspp)?")
        empty = {"roms": 0, "erkannt": 0, "cover": 0, "meta": 0, "texte": 0, "übersprungen": 0}
        emit({"type": "start", "total": 0, "games": 0, "stats": empty})
        emit({"type": "finished", "stats": empty})
        return 2
    dbs: dict[str, SystemDB] = {}
    stats = {"roms": 0, "erkannt": 0, "cover": 0, "meta": 0, "texte": 0, "übersprungen": 0}

    jobs = []
    for sys_id, mapping in SYSTEMS.items():
        if only and sys_id not in only:
            continue
        folder = roms_root / sys_id
        if folder.is_dir():
            jobs += [(sys_id, p) for p in sorted(folder.iterdir()) if p.is_file() and p.suffix[1:].lower() in ROM_EXT]

    # Vorab aussortieren, was schon Infos (und ggf. Cover) hat – so zählt der Fortschritt nur echte Arbeit.
    todo = []
    for sys_id, rom in jobs:
        meta_path = lumora / "META" / sys_id / f"{rom.stem}.txt"
        cover_path = lumora / "COVERS" / sys_id / f"{rom.stem}.png"
        if not force and meta_path.exists() and (cover_path.exists() or not covers):
            stats["übersprungen"] += 1
        else:
            todo.append((sys_id, rom))
    stats["roms"] = len(jobs)
    emit({"type": "start", "total": len(todo), "games": len(jobs), "stats": dict(stats),
          "covers": covers, "texts": texts})

    current_sys = None
    for index, (sys_id, rom) in enumerate(todo):
        if stop is not None and stop.is_set():
            emit({"type": "cancelled", "stats": dict(stats)})
            log("Abgebrochen.")
            return 1
        mapping = SYSTEMS[sys_id]
        if sys_id != current_sys:
            current_sys = sys_id
            log(f"\n{sys_id}: {sum(1 for j in todo if j[0] == sys_id)} Spiele")
        emit({"type": "rom", "index": index, "total": len(todo), "system": sys_id, "file": rom.name})
        stem = rom.stem
        meta_path = lumora / "META" / sys_id / f"{stem}.txt"
        cover_path = lumora / "COVERS" / sys_id / f"{stem}.png"

        lr_system = mapping.get(rom.suffix[1:].lower(), mapping["*"])
        if lr_system not in dbs:
            log(f"  Lade Datenbank „{lr_system}“ …")
            dbs[lr_system] = SystemDB(lr_system, lambda i, n, lr=lr_system:
                                      emit({"type": "step", "step": "db", "name": lr, "i": i, "n": n}))
        db = dbs[lr_system]
        emit({"type": "step", "step": "lookup"})
        crc = rom_crc(rom, sys_id)
        name, how, meta = db.lookup(crc, stem)
        if name:
            stats["erkannt"] += 1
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
        if texts:
            emit({"type": "step", "step": "text"})
            desc = screenscraper_description(crc, rom, sys_id, langs)
            source = "ScreenScraper"
            if not desc:
                desc = wiki_description(fields["title"], sys_id, langs)
                source = "Wikipedia"
            if desc:
                text, lang, url = desc
                fields["description"] = to_font(text)
                fields["description_source"] = f"{source} ({lang})"
                fields["description_url"] = url
                fields["description_license"] = "CC BY-SA 4.0" if source == "Wikipedia" else ""
                stats["texte"] += 1
        write_meta(meta_path, fields)
        stats["meta"] += 1

        cover_ok = False
        if covers:
            emit({"type": "step", "step": "cover"})
            repo = lr_system.replace(" ", "_")
            for candidate in ([name] if name else []) + [stem]:
                png = fetch(THUMB_RAW.format(repo=urllib.parse.quote(repo),
                                             name=urllib.parse.quote(thumb_name(candidate))))
                if png and png[:8] == b"\x89PNG\r\n\x1a\n":
                    with tempfile.TemporaryDirectory() as tmp:
                        src = pathlib.Path(tmp) / "src.png"
                        src.write_bytes(png)
                        cover_path.parent.mkdir(parents=True, exist_ok=True)
                        cover_ok = resize(src, cover_path)
                    break
            if cover_ok:
                stats["cover"] += 1
        mark = ("✓" if how == "Prüfsumme" else "≈") if name else "?"
        log(f"  {mark} {stem}  →  {fields['title']}"
            f"{'  · ' + fields['year'] if fields['year'] else ''}{'  · Cover' if cover_ok else ''}"
            f"{'  · Text (' + fields['description_source'] + ')' if fields.get('description') else ''}")
        emit({"type": "done", "index": index, "system": sys_id, "file": rom.name, "title": fields["title"],
              "recognized": bool(name), "cover": cover_ok, "text": bool(fields.get("description")),
              "stats": dict(stats)})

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
    a = ap.parse_args()
    only = {s.strip().upper() for s in a.systems.split(",")} if a.systems else None
    return sync(a.memory_stick.expanduser(), only, a.force, not a.no_covers, not a.no_texts)


if __name__ == "__main__":
    sys.exit(main())
