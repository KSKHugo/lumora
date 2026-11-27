#!/usr/bin/env python3
"""Lumora Sync – Cover und Spielinformationen für Lumora auf den Memory Stick bringen.

Ablauf je ROM in <Memory Stick>/LUMORA/ROMS/<SYSTEM>/:
  1. CRC32 berechnen (bei NES/Lynx ohne Kopfzeile) und in der No-Intro-Liste der
     libretro-Datenbank nachschlagen → offizieller Name.
  2. Metadaten aus der libretro-Datenbank: Entwickler, Publisher, Genre, Jahr, Spielerzahl.
  3. Box-Cover aus libretro-thumbnails (GitHub) laden und für die PSP verkleinern.
  4. Schreiben nach <Memory Stick>/LUMORA/COVERS/<SYSTEM>/<ROM-Name>.png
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

UA = "cover-sync/0.1 (+https://github.com/libretro/libretro-database)"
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
    def __init__(self, name: str):
        self.name = name
        self.names = parse_dat(cached_db("no-intro", name))
        self.by_name = {n.lower(): c for c, n in self.names.items()}
        self.meta = {k: parse_dat(cached_db(k, name), f) for k, f in META_FIELDS.items()}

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


def write_meta(path: pathlib.Path, fields: dict[str, str]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("".join(f"{k}={v.replace(chr(10), ' ')}\n" for k, v in fields.items() if v), encoding="utf-8")


# ---------------------------------------------------------------- Hauptablauf

def sync(root: pathlib.Path, only: set[str] | None, force: bool, covers: bool) -> int:
    lumora = root / "LUMORA"
    roms_root = lumora / "ROMS"
    if not roms_root.is_dir():
        log(f"Kein Ordner {roms_root} – ist das der Memory Stick (bzw. ~/.config/ppsspp)?")
        return 2
    dbs: dict[str, SystemDB] = {}
    stats = {"roms": 0, "erkannt": 0, "cover": 0, "meta": 0, "übersprungen": 0}

    for sys_id, mapping in SYSTEMS.items():
        if only and sys_id not in only:
            continue
        folder = roms_root / sys_id
        if not folder.is_dir():
            continue
        files = sorted(p for p in folder.iterdir() if p.is_file() and p.suffix[1:].lower() in ROM_EXT)
        if not files:
            continue
        log(f"\n{sys_id}: {len(files)} Spiele")
        for rom in files:
            stats["roms"] += 1
            stem = rom.stem
            meta_path = lumora / "META" / sys_id / f"{stem}.txt"
            cover_path = lumora / "COVERS" / sys_id / f"{stem}.png"
            if not force and meta_path.exists() and (cover_path.exists() or not covers):
                stats["übersprungen"] += 1
                continue

            lr_system = mapping.get(rom.suffix[1:].lower(), mapping["*"])
            if lr_system not in dbs:
                log(f"  Lade Datenbank „{lr_system}“ …")
                dbs[lr_system] = SystemDB(lr_system)
            db = dbs[lr_system]
            crc = rom_crc(rom, sys_id)
            name, how, meta = db.lookup(crc, stem)
            if name:
                stats["erkannt"] += 1
            fields = {
                "title": clean_title(name or stem),
                "name": name or "",
                "year": meta.get("releaseyear", ""),
                "genre": genre_de(meta.get("genre", "")),
                "developer": meta.get("developer", ""),
                "publisher": meta.get("publisher", ""),
                "players": meta.get("maxusers", ""),
                "crc": crc,
                "system": lr_system,
                "source": f"libretro-database ({how})" if name else "Dateiname",
            }
            write_meta(meta_path, fields)
            stats["meta"] += 1

            cover_ok = False
            if covers:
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
                f"{'  · ' + fields['year'] if fields['year'] else ''}{'  · Cover' if cover_ok else ''}")

    log(f"\nFertig: {stats['roms']} Spiele, {stats['erkannt']} erkannt, {stats['meta']} Infos, "
        f"{stats['cover']} Cover, {stats['übersprungen']} unverändert.")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Cover und Spielinformationen für Lumora auf den Memory Stick bringen.")
    ap.add_argument("memory_stick", type=pathlib.Path, help="Wurzel des Memory Sticks (enthält LUMORA/ROMS)")
    ap.add_argument("--systems", help="nur diese Systeme, z. B. GBA,SNES")
    ap.add_argument("--force", action="store_true", help="vorhandene Daten neu laden")
    ap.add_argument("--no-covers", action="store_true", help="nur Spielinformationen, keine Cover")
    a = ap.parse_args()
    only = {s.strip().upper() for s in a.systems.split(",")} if a.systems else None
    return sync(a.memory_stick.expanduser(), only, a.force, not a.no_covers)


if __name__ == "__main__":
    sys.exit(main())
