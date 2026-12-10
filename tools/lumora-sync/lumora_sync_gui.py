#!/usr/bin/env python3
"""Lumora Sync mit Oberfläche.

Startet einen kleinen Server nur auf 127.0.0.1 und öffnet die Oberfläche im Browser.
Funktionen: PSP/Memory Stick erkennen, Spiele per Drag & Drop einsortieren (auch ZIPs und
BIOS-Dateien), Cover/Infos/Beschreibungen laden, Lumora auf die PSP installieren,
Spielstände sichern. Nur Python-Standardbibliothek.

Texte für die Oberfläche übersetzt der Browser (web/index.html, fünf Sprachen): Der Server
schickt statt fertiger Sätze Schlüssel (Status "new"/"duplicate"/…, "msg" bzw. "error" und
Protokolleinträge {"k": …}) plus Werte. Nur die Sprache der Spielbeschreibungen kommt als
"lang" beim Synchronisieren mit (siehe lumora_sync.DESC_LANGS).

  python3 tools/lumora-sync/lumora_sync_gui.py [--port 8777] [--no-browser] [--memory-stick PFAD]
"""
from __future__ import annotations

import argparse
import datetime
import io
import json
import os
import pathlib
import platform
import re
import secrets
import shutil
import string
import subprocess
import sys
import threading
import time
import urllib.request
import uuid
import webbrowser
import zipfile
import zlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, unquote, urlparse

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(HERE))
import lumora_sync as core  # noqa: E402

PPSSPP_MS = pathlib.Path.home() / ".config" / "ppsspp"
BACKUP_DIR = pathlib.Path.home() / "Documents" / "Lumora-Backups"
REPORT_DIR = pathlib.Path.home() / "Documents" / "Lumora-Berichte"
# Ziel für Fehlerberichte („Problem melden“): Adresse des Cloudflare Workers aus tools/report-inbox
# (Einrichtung siehe tools/report-inbox/LIESMICH.md). Leer = nur als ZIP speichern. Ein Discord-Webhook
# (https://discord.com/api/webhooks/…) wird erkannt; jede andere Adresse bekommt ein multipart/form-data-POST
# mit den Feldern id, note und file (ZIP). Zum Ausprobieren: Umgebungsvariable LUMORA_REPORT_URL.
REPORT_URL = os.environ.get("LUMORA_REPORT_URL", "https://lumora-berichte.kskhugo.workers.dev")
REPORT_FILES = ("lumora.log", "boot.log", "settings.txt")
REPORT_TAIL = 512 * 1024   # je Protokoll höchstens das letzte halbe MB
# Höchstgrößen je Datei in Bytes – müssen zu ALLOWED in tools/report-inbox/worker.js passen, der Server
# weist jede andere Datei und jeden Nicht-Text ab
REPORT_LIMITS = {"LUMORA/lumora.log": REPORT_TAIL, "LUMORA/boot.log": REPORT_TAIL,
                 "LUMORA/settings.txt": 64 * 1024, "info.json": 64 * 1024, "note.txt": 16 * 1024}
# Im Release-Paket liegen Grafiken neben dem Skript und das fertige Lumora eine Ebene höher;
# im Quellcode-Repository unter assets/ bzw. build/dist/.
ASSETS = HERE / "assets" if (HERE / "assets").is_dir() else ROOT / "assets"
# PSP-Teil zum Installieren: die Mac-App nennt ihn über LUMORA_DIST (sie selbst liegt in einem App-Paket),
# sonst liegt er neben dem Ordner „Lumora Sync“ (Release-Paket) oder im Build-Ordner (Entwicklung)
_DIST_ENV = [pathlib.Path(os.environ["LUMORA_DIST"])] if os.environ.get("LUMORA_DIST") else []
DIST = next((d for d in (*_DIST_ENV, HERE.parent / "PSP" / "GAME" / "LUMORA", ROOT / "build" / "dist" / "PSP" / "GAME" / "LUMORA")
             if (d / "EBOOT.PBP").exists()), ROOT / "build" / "dist" / "PSP" / "GAME" / "LUMORA")

SYSTEM_NAMES = {"GBA": "Game Boy Advance", "GB": "Game Boy / Color", "NES": "NES / Famicom",
                "SNES": "Super Nintendo", "MD": "Mega Drive", "SMS": "Master System", "GG": "Game Gear",
                "NGP": "Neo Geo Pocket", "PCE": "PC Engine", "WS": "WonderSwan", "LYNX": "Atari Lynx"}
EXT_SYSTEM = {"gba": "GBA", "agb": "GBA", "gb": "GB", "gbc": "GB", "dmg": "GB", "nes": "NES", "fds": "NES",
              "unf": "NES", "unif": "NES", "smc": "SNES", "sfc": "SNES", "swc": "SNES", "fig": "SNES",
              "md": "MD", "gen": "MD", "smd": "MD", "68k": "MD", "sms": "SMS", "gg": "GG", "ngp": "NGP",
              "ngc": "NGP", "pce": "PCE", "ws": "WS", "wsc": "WS", "lnx": "LYNX"}
BIOS_FILES = {"gba_bios.bin", "lynxboot.img", "syscard1.pce", "syscard2.pce", "syscard3.pce", "gb_bios.bin",
              "gbc_bios.bin", "sgb_bios.bin", "disksys.rom", "bios_cd_e.bin", "bios_cd_u.bin", "bios_cd_j.bin"}


# ---------------------------------------------------------------- Memory Stick finden

def find_targets() -> list[dict]:
    """Angeschlossene PSPs (Ordner PSP/ im Wurzelverzeichnis) und der PPSSPP-Memory-Stick."""
    cands: list[tuple[pathlib.Path, str]] = []
    system = platform.system()
    if system == "Darwin":
        vol = pathlib.Path("/Volumes")
        cands += [(p, p.name) for p in vol.iterdir()] if vol.is_dir() else []
    elif system == "Windows":
        cands += [(pathlib.Path(f"{d}:\\"), f"{d}:") for d in string.ascii_uppercase if os.path.exists(f"{d}:\\")]
    else:
        user = os.environ.get("USER", "")
        for base in (pathlib.Path("/media") / user, pathlib.Path("/run/media") / user, pathlib.Path("/mnt")):
            if base.is_dir():
                cands += [(p, p.name) for p in base.iterdir()]
    out = []
    for path, label in cands:
        try:
            if (path / "PSP").is_dir():
                out.append(describe(path, label, "psp"))
        except OSError:
            pass
    if (PPSSPP_MS / "PSP").is_dir():
        out.append(describe(PPSSPP_MS, "PPSSPP", "ppsspp"))   # Beschriftung übersetzt die Oberfläche
    return out


def describe(path: pathlib.Path, label: str, kind: str) -> dict:
    try:
        du = shutil.disk_usage(path)
        total, free = du.total, du.free
    except OSError:
        total = free = 0
    return {"path": str(path), "label": label, "kind": kind, "total": total, "free": free}


def count_files(folder: pathlib.Path, exts: set[str] | None = None, pattern: str = "*") -> int:
    if not folder.is_dir():
        return 0
    return sum(1 for p in folder.glob(pattern) if p.is_file() and (exts is None or p.suffix[1:].lower() in exts))


# Ob eine Infodatei eine Beschreibung enthält – gemerkt je Datei (Größe, Änderungszeit), damit die
# Übersicht nicht bei jeder Abfrage alle Infodateien über USB liest.
_TEXT_FLAGS: dict[str, tuple[int, float, bool]] = {}


def has_text(meta: pathlib.Path) -> bool:
    st = meta.stat()
    e = _TEXT_FLAGS.get(str(meta))
    if e and e[0] == st.st_size and e[1] == st.st_mtime:
        return e[2]
    flag = "\ndescription=" in meta.read_text(encoding="utf-8", errors="ignore")
    _TEXT_FLAGS[str(meta)] = (st.st_size, st.st_mtime, flag)
    return flag


def prepare_volume(path: pathlib.Path) -> None:
    """macOS: Spotlight soll die PSP nicht durchsuchen – das Indexieren liest jede neue Datei
    gleich wieder über USB und bremst das Kopieren stark. Eine leere Datei .metadata_never_index
    im Wurzelordner schaltet das ab (die PSP ignoriert sie)."""
    if platform.system() != "Darwin":
        return
    flag = path / ".metadata_never_index"
    try:
        if not flag.exists():
            flag.touch()
    except OSError:
        pass


def summary(root: pathlib.Path) -> dict:
    lum = root / "LUMORA"
    systems = []
    for sid, name in SYSTEM_NAMES.items():
        roms = count_files(lum / "ROMS" / sid, core.ROM_EXT)
        metas = list((lum / "META" / sid).glob("*.txt")) if (lum / "META" / sid).is_dir() else []
        texts = sum(1 for m in metas if has_text(m))
        systems.append({"id": sid, "name": name, "roms": roms, "meta": len(metas),
                        "covers": count_files(lum / "COVERS" / sid, {"png"}), "texts": texts})
    psp_games = count_files(root / "ISO", {"iso", "cso", "zso"}, "**/*")
    game_dir = root / "PSP" / "GAME"
    eboots = sum(1 for p in game_dir.glob("*/EBOOT.PBP") if not p.parent.name.upper().startswith("LUMORA")) \
        if game_dir.is_dir() else 0
    saves = count_files(lum / "SAVES", None, "**/*")
    installed = (root / "PSP" / "GAME" / "LUMORA" / "EBOOT.PBP").exists()
    return {"systems": systems, "psp_games": psp_games, "eboots": eboots, "saves": saves,
            "lumora_installed": installed, "dist_available": (DIST / "EBOOT.PBP").exists()}


# ---------------------------------------------------------------- Spiele einsortieren

def classify(name: str, data: bytes) -> tuple[str, str] | None:
    """Gibt (Zielordner relativ zur Memory-Stick-Wurzel, Art) zurück. Art: System-ID, "BIOS" oder "PSP"."""
    low = name.lower()
    ext = low.rsplit(".", 1)[-1] if "." in low else ""
    if low in BIOS_FILES:
        return "LUMORA/BIOS", "BIOS"
    if ext in ("iso", "cso", "zso"):
        return "ISO", "PSP"
    if ext == "bin":
        if len(data) > 0xB3 and data[0xB2] == 0x96:
            return "LUMORA/ROMS/GBA", "GBA"
        if data[0x100:0x104] == b"SEGA" or data[0x100:0x108] == b"SEGA MEG":
            return "LUMORA/ROMS/MD", "MD"
        return None
    if ext in EXT_SYSTEM:
        return f"LUMORA/ROMS/{EXT_SYSTEM[ext]}", EXT_SYSTEM[ext]
    return None


def safe_name(name: str) -> str:
    name = pathlib.PurePath(name.replace("\\", "/")).name
    return "".join(c for c in name if c not in '<>:"|?*\0').strip() or "unbenannt"


def result(name: str, status: str, msg: str = "", arg: str = "", system: str = "") -> dict:
    """Ergebnis einer Datei. status: new/duplicate/unknown/error; msg: Textschlüssel der Oberfläche."""
    r = {"file": name, "status": status, "msg": msg, "arg": arg}
    if system:
        r["system"] = system
    return r


def import_file(root: pathlib.Path, name: str, data: bytes) -> list[dict]:
    """Legt eine Datei passend ab. ZIP-Archive werden entpackt."""
    name = safe_name(name)
    if name.lower().endswith(".zip"):
        results = []
        try:
            with zipfile.ZipFile(io.BytesIO(data)) as z:
                for info in z.infolist():
                    if info.is_dir() or info.file_size > 512 * 1024 * 1024:
                        continue
                    for r in import_file(root, info.filename, z.read(info)):
                        r["archive"] = name
                        results.append(r)
        except zipfile.BadZipFile:
            return [result(name, "error", "zip_bad")]
        return results or [result(name, "unknown", "zip_empty")]
    if name.lower().endswith(".7z") or name.lower().endswith(".rar"):
        return [result(name, "unknown", "unpack_first")]
    target = classify(name, data)
    if not target:
        return [result(name, "unknown", "unknown_system")]
    folder, kind = target
    return [store(root, folder, name, data, kind)]


def store(root: pathlib.Path, folder: str, name: str, data: bytes, kind: str) -> dict:
    """Datei ablegen, wenn sie noch nicht da ist. Für den Vergleich mit gleich großen Dateien dient der
    Prüfsummen-Cache: Früher wurde jede gleich große Datei vom Memory Stick zurückgelesen – bei
    GBA-ROMs (meist 4, 8, 16 oder 32 MB) wurde das Kopieren dadurch mit jeder Datei langsamer."""
    dest_dir = root / folder
    dest_dir.mkdir(parents=True, exist_ok=True)
    cache = core.cache_for(root)
    crc = f"{zlib.crc32(data) & 0xFFFFFFFF:08X}"
    for existing in dest_dir.iterdir():
        try:
            if existing.is_file() and not existing.name.endswith(".part") and existing.stat().st_size == len(data) \
                    and cache.get(existing)[0] == crc:
                return result(name, "duplicate", "dup_as", existing.name, kind)
        except OSError:
            continue
    dest = dest_dir / name
    n = 2
    while dest.exists():
        dest = dest_dir / f"{pathlib.Path(name).stem} ({n}){pathlib.Path(name).suffix}"
        n += 1
    tmp = dest.with_suffix(dest.suffix + ".part")
    with core.DISK:
        tmp.write_bytes(data)
        tmp.rename(dest)
    cache.put(dest, data, kind)
    return result(name, "new", "path", str(dest.relative_to(root)), kind)


# ---------------------------------------------------------------- Hintergrundaufgaben

# Anteil eines Spiels, der beim Beginn eines Schritts schon erledigt ist (für einen gleichmäßigen Balken).
# Reihenfolge: erkennen → Cover (Durchgang 1, parallel) → Beschreibung (Durchgang 2, nacheinander).
STEP_FRAC = {"lookup": 0.03, "text": 0.5}


class Job:
    """Eine Hintergrundaufgabe (Synchronisieren, Installieren, Sichern).

    progress (an die Oberfläche): total/index = erledigte Einheiten (Spiele bzw. Dateien), frac = Anteil
    der laufenden Einheit, system/file bzw. current, step/step_args = was gerade passiert, stats.
    snapshot() ergänzt elapsed und eta (Sekunden)."""

    def __init__(self):
        self.lock = threading.Lock()
        self.running = False
        self.id = 0
        self.kind = ""
        self.progress = {}
        self.log: list[str | dict] = []   # dict = übersetzbarer Eintrag {"k": Schlüssel, …}, str = Rohtext
        self.stop = threading.Event()
        self.idle = threading.Event()
        self.idle.set()
        self.t0 = self.t_work = self.t_end = 0.0
        self.inflight: dict[str, float] = {}
        self.u0 = 0.0   # bei t_work schon erledigte Einheiten

    def snapshot(self) -> dict:
        with self.lock:
            p = dict(self.progress)
            now = time.monotonic()
            if self.id:
                p["elapsed"] = round((now if self.running else self.t_end) - self.t0, 1)
            units = p.get("index", 0) + p.get("frac", 0.0)
            total = p.get("total", 0)
            worked = now - self.t_work
            rate_units = units - self.u0
            # Restzeit erst schätzen, wenn genug gemessen wurde
            if self.running and total and rate_units >= 0.5 and worked >= 2:
                p["eta"] = round(worked / rate_units * max(total - units, 0), 1)
            return {"id": self.id, "running": self.running, "kind": self.kind, "progress": p, "log": self.log[-14:]}

    def start(self, kind: str, fn) -> bool:
        with self.lock:
            if self.running:
                return False
            self.running, self.kind, self.progress, self.log = True, kind, {}, []
            self.id += 1
            self.t0 = self.t_work = time.monotonic()
            self.stop.clear()
            self.idle.clear()

        def run():
            try:
                fn()
            except Exception as e:  # noqa: BLE001 – Fehler sichtbar machen statt abstürzen
                self.add_log({"k": "error", "text": str(e)})
                with self.lock:
                    self.progress["error"] = str(e)
            finally:
                with self.lock:
                    self.running = False
                    self.t_end = time.monotonic()
                self.idle.set()
        threading.Thread(target=run, daemon=True).start()
        return True

    def set_progress(self, **kw):
        with self.lock:
            self.progress.update(kw)

    def add_log(self, line: str | dict):
        with self.lock:
            self.log.append(line)

    def event(self, e: dict):
        with self.lock:
            p = self.progress
            t = e["type"]
            # Mehrere Spiele laufen gleichzeitig: index = fertige Spiele, frac = Summe der Anteile der
            # gerade bearbeiteten Spiele; angezeigt wird das zuletzt aktive Spiel.
            inflight = self.inflight
            if t == "start":
                self.progress = {"unit": "games", "total": e["total"], "games": e["games"], "index": 0, "frac": 0.0,
                                 "stats": e["stats"], "cover_frac": 0.1}
                inflight.clear()
                self.t_work = time.monotonic()
                self.u0 = 0.0
            elif t == "rom":
                inflight[e["file"]] = 0.0
                p.update(system=SYSTEM_NAMES.get(e["system"], e["system"]), file=e["file"], step="", step_args={},
                         frac=sum(inflight.values()))
            elif t == "step":
                p.update(step=e["step"], step_args={k: v for k, v in e.items()
                                                    if k not in ("type", "step", "system", "file", "clear")})
                if e.get("clear"):   # Spiel erkannt – bis zur eigentlichen Arbeit nicht mehr „in Arbeit“
                    inflight.pop(e["file"], None)
                    p["frac"] = sum(inflight.values())
                elif "file" in e:
                    p.update(system=SYSTEM_NAMES.get(e["system"], e["system"]), file=e["file"])
                    if e["step"] == "cover":
                        inflight[e["file"]] = p.get("cover_frac", 0.55)
                    elif e["step"] in STEP_FRAC:
                        inflight[e["file"]] = STEP_FRAC[e["step"]]
                    p["frac"] = sum(inflight.values())
                else:   # Datenbank bzw. Wikipedia: Restzeit ab hier neu messen
                    p.update(file="", system="")
                    self.t_work = time.monotonic()
                    self.u0 = p.get("index", 0) + p.get("frac", 0.0)
            elif t == "stats":
                p["stats"] = e["stats"]
            elif t == "done":
                inflight.pop(e["file"], None)
                p.update(index=e.get("completed", e["index"] + 1), frac=sum(inflight.values()),
                         stats=e.get("stats", p.get("stats")))
                if not inflight:
                    p["step"] = ""
                if not e.get("skipped"):
                    marks = [x for x, ok in (("recognized", e.get("recognized")), ("cover", e.get("cover")),
                                             ("text", e.get("text"))) if ok]
                    self.log.append({"k": "rom", "system": e["system"], "title": e.get("title") or e["file"],
                                     "marks": marks})
            elif t in ("finished", "cancelled"):
                p.update(index=p.get("total", 0) if t == "finished" else p.get("index", 0), frac=0.0, step="",
                         done=True, stats=e["stats"], cancelled=t == "cancelled")


JOB = Job()
STATE = {"target": None}


def do_sync(root: pathlib.Path, opts: dict):
    core.log = JOB.add_log if opts.get("verbose") else (lambda m: None)
    core.sync(root, None, bool(opts.get("force")), bool(opts.get("covers", True)), bool(opts.get("texts", True)),
              on_event=JOB.event, stop=JOB.stop, langs=core.desc_langs(opts.get("lang")))


def do_install(root: pathlib.Path):
    if not (DIST / "EBOOT.PBP").exists():
        JOB.add_log({"k": "no_dist"})
        return
    dest = root / "PSP" / "GAME" / "LUMORA"
    files = [p for p in DIST.rglob("*") if p.is_file()]
    JOB.set_progress(unit="files", total=len(files), index=0)
    for i, src in enumerate(files):
        JOB.set_progress(current=str(src.relative_to(DIST)))
        out = dest / src.relative_to(DIST)
        out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, out)
        JOB.set_progress(index=i + 1)
    JOB.set_progress(done=True, current="")
    JOB.add_log({"k": "installed", "n": len(files)})


def do_backup(root: pathlib.Path):
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M")
    out = BACKUP_DIR / f"Lumora-Spielstaende_{stamp}.zip"
    sources = [root / "LUMORA" / "SAVES", root / "PSP" / "SAVEDATA"]
    files = [p for s in sources if s.is_dir() for p in s.rglob("*") if p.is_file()]
    JOB.set_progress(unit="files", total=len(files), index=0)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for i, p in enumerate(files):
            JOB.set_progress(current=p.name)
            z.write(p, p.relative_to(root))
            JOB.set_progress(index=i + 1)
    JOB.set_progress(done=True, current="")
    JOB.add_log({"k": "backup", "n": len(files), "path": str(out)})


def notify(title: str, body: str) -> bool:
    """Mitteilung des Betriebssystems (macOS: Mitteilungszentrale, Linux: notify-send)."""
    title, body = str(title)[:120], str(body)[:400]
    try:
        if platform.system() == "Darwin":
            q = lambda x: '"' + x.replace("\\", "\\\\").replace('"', '\\"') + '"'  # noqa: E731
            subprocess.Popen(["osascript", "-e", f"display notification {q(body)} with title {q(title)} sound name \"Glass\""],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            return True
        if shutil.which("notify-send"):
            subprocess.Popen(["notify-send", "-a", "Lumora Sync", title, body],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            return True
    except OSError:
        pass
    return False


# ---------------------------------------------------------------- Fehlerberichte („Problem melden“)

def anonymize(text: str, root: pathlib.Path) -> str:
    """Pfade mit Benutzer- oder Laufwerksnamen unkenntlich machen."""
    for path, mark in ((str(root), "<MemoryStick>"), (str(pathlib.Path.home()), "~")):
        if path and path not in ("/", "."):
            text = text.replace(path, mark)
    return text


_CONTROL = re.compile(r"[\x00-\x08\x0b\x0c\x0e-\x1f\x7f]")


def plain_text(text: str, limit: int) -> str:
    """Nur druckbarer Text (Tab und Zeilenumbruch bleiben), höchstens limit Bytes UTF-8 – bei Bedarf
    zählt das Ende, denn dort stehen bei Protokollen die neuesten Einträge."""
    text = _CONTROL.sub("", text.replace("\r\n", "\n"))
    data = text.encode("utf-8")
    if len(data) > limit:
        text = data[-limit:].decode("utf-8", errors="ignore")
    return text


def read_tail(path: pathlib.Path, limit: int = REPORT_TAIL) -> str:
    with open(path, "rb") as f:
        f.seek(0, os.SEEK_END)
        size = f.tell()
        f.seek(max(0, size - limit))
        data = f.read()
    text = data.decode("utf-8", errors="replace")
    if size > limit:   # an einer Zeilengrenze beginnen
        text = "[… gekürzt …]\n" + text[text.find("\n") + 1:]
    return text


def collect_report(root: pathlib.Path, note: str = "", ui_lang: str = "") -> tuple[str, dict[str, str]]:
    """Inhalt eines Berichts: (Nummer, {Dateiname: Text}). Nur Protokolle, Einstellungen und Zahlen –
    keine Spielstände, keine Spiele, keine Namen von Computer oder Benutzerkonto."""
    rid = secrets.token_hex(3).upper()
    files: dict[str, str] = {}
    for name in REPORT_FILES:
        p = root / "LUMORA" / name
        if p.is_file():
            try:
                key = f"LUMORA/{name}"
                files[key] = plain_text(anonymize(read_tail(p), root), REPORT_LIMITS[key])
            except OSError:
                pass
    try:
        du = shutil.disk_usage(root)
        disk = {"total_mb": du.total >> 20, "free_mb": du.free >> 20}
    except OSError:
        disk = {}
    kind = next((t["kind"] for t in find_targets() if t["path"] == str(root)), "")
    info = {
        "report": rid,
        "created_utc": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M"),
        "computer": f"{platform.system()} {platform.release()} ({platform.machine()})",
        "python": platform.python_version(),
        "target": kind,
        "memory_stick": disk,
        "ui_language": ui_lang,
        "library": summary(root),
    }
    files["info.json"] = json.dumps(info, ensure_ascii=False, indent=2)
    if note.strip():
        files["note.txt"] = plain_text(anonymize(note.strip()[:4000], root), REPORT_LIMITS["note.txt"])
    return rid, files


def report_zip(files: dict[str, str]) -> bytes:
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        for name, text in files.items():
            z.writestr(name, text)
    return buf.getvalue()


def send_report(rid: str, note: str, data: bytes) -> None:
    """Schickt den Bericht an REPORT_URL. Wirft bei einem Fehler eine Ausnahme."""
    boundary = uuid.uuid4().hex
    if "discord.com/api/webhooks/" in REPORT_URL or "discordapp.com/api/webhooks/" in REPORT_URL:
        content = f"Lumora-Bericht {rid}" + (f"\n> {note.strip()[:1500]}" if note.strip() else "")
        fields = {"payload_json": json.dumps({"content": content, "allowed_mentions": {"parse": []}})}
        file_field = "files[0]"
    else:
        fields = {"id": rid, "note": plain_text(note.strip()[:4000], REPORT_LIMITS["note.txt"])}
        file_field = "file"
    parts = []
    for k, v in fields.items():
        parts.append(f'--{boundary}\r\nContent-Disposition: form-data; name="{k}"\r\n\r\n{v}\r\n'.encode())
    parts.append(f'--{boundary}\r\nContent-Disposition: form-data; name="{file_field}"; '
                 f'filename="lumora-bericht-{rid}.zip"\r\nContent-Type: application/zip\r\n\r\n'.encode() + data + b"\r\n")
    parts.append(f"--{boundary}--\r\n".encode())
    req = urllib.request.Request(REPORT_URL, data=b"".join(parts), method="POST", headers={
        "Content-Type": f"multipart/form-data; boundary={boundary}", "User-Agent": "LumoraSync"})
    with urllib.request.urlopen(req, timeout=30) as r:
        if r.status >= 300:
            raise OSError(f"HTTP {r.status}")


def reveal(path: pathlib.Path) -> None:
    """Datei im Finder bzw. Explorer zeigen."""
    try:
        if platform.system() == "Darwin":
            subprocess.Popen(["open", "-R", str(path)])
        elif platform.system() == "Windows":
            subprocess.Popen(["explorer", "/select,", str(path)])
        else:
            subprocess.Popen(["xdg-open", str(path.parent)])
    except OSError:
        pass


# ---------------------------------------------------------------- HTTP

class Handler(BaseHTTPRequestHandler):
    server_version = "LumoraSync/1.0"

    def log_message(self, fmt, *args):  # leise
        pass

    def _host_ok(self) -> bool:
        host = (self.headers.get("Host") or "").split(":")[0]
        return host in ("127.0.0.1", "localhost")   # Schutz vor DNS-Rebinding

    def _json(self, obj, code=200):
        body = json.dumps(obj).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def _file(self, path: pathlib.Path, ctype: str):
        if not path.is_file():
            self.send_error(404)
            return
        data = path.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def _stream_psp_image(self, root: pathlib.Path, name: str, length: int) -> dict:
        """PSP-Abbilder (bis ~1,8 GB) direkt in ISO/ schreiben, ohne sie im Speicher zu halten."""
        dest_dir = root / "ISO"
        dest_dir.mkdir(parents=True, exist_ok=True)
        dest = dest_dir / name
        if dest.exists() and dest.stat().st_size == length:
            self.rfile.read(length)
            return result(name, "duplicate", "dup", system="PSP")
        tmp = dest.with_suffix(dest.suffix + ".part")
        left = length
        with open(tmp, "wb") as f:
            while left > 0:
                chunk = self.rfile.read(min(left, 4 * 1024 * 1024))
                if not chunk:
                    break
                f.write(chunk)
                left -= len(chunk)
        if left:
            tmp.unlink(missing_ok=True)
            return result(name, "error", "aborted")
        tmp.rename(dest)
        return result(name, "new", "path", str(dest.relative_to(root)), "PSP")

    def _root(self) -> pathlib.Path | None:
        return pathlib.Path(STATE["target"]) if STATE["target"] else None

    def do_GET(self):
        if not self._host_ok():
            return self.send_error(403)
        url = urlparse(self.path)
        if url.path in ("/", "/index.html"):
            return self._file(HERE / "web" / "index.html", "text/html; charset=utf-8")
        if url.path.startswith("/assets/"):
            rel = pathlib.Path(unquote(url.path[len("/assets/"):]))
            path = (ASSETS / rel).resolve()
            if not str(path).startswith(str(ASSETS.resolve())):
                return self.send_error(403)
            ctype = {".svg": "image/svg+xml", ".png": "image/png", ".jpg": "image/jpeg"}.get(path.suffix, "application/octet-stream")
            return self._file(path, ctype)
        if url.path == "/api/state":
            targets = find_targets()
            if STATE["target"] and not any(t["path"] == STATE["target"] for t in targets):
                STATE["target"] = None
            if not STATE["target"] and targets:
                STATE["target"] = targets[0]["path"]
            root = self._root()
            if root and any(t["path"] == STATE["target"] and t["kind"] == "psp" for t in targets):
                prepare_volume(root)
            return self._json({"targets": targets, "target": STATE["target"],
                               "summary": summary(root) if root else None, "job": JOB.snapshot()})
        if url.path == "/api/job":
            return self._json(JOB.snapshot())
        if url.path == "/api/report":
            root = self._root()
            if root is None:
                return self._json({"error": "no_psp"}, 400)
            _, files = collect_report(root)
            logs = {k: v for k, v in files.items() if k.startswith("LUMORA/")}
            return self._json({"files": [{"name": k, "size": len(v.encode())} for k, v in logs.items()],
                               "preview": files, "can_send": bool(REPORT_URL)})
        if url.path == "/api/wait":
            # Wartet, bis die laufende Aufgabe endet (höchstens 20 s). So erfährt die Seite das Ende
            # sofort, auch wenn der Browser die Zeitgeber eines Hintergrund-Tabs drosselt.
            JOB.idle.wait(20)
            return self._json(JOB.snapshot())
        self.send_error(404)

    def do_POST(self):
        # Nur Anfragen der eigenen Seite: Host prüfen und eigenen Header verlangen (verhindert CSRF)
        if not self._host_ok() or self.headers.get("X-Lumora") != "1":
            return self.send_error(403)
        url = urlparse(self.path)
        length = int(self.headers.get("Content-Length") or 0)
        root = self._root()
        if url.path == "/api/upload" and root is not None:
            name = safe_name(parse_qs(url.query).get("name", ["datei"])[0])
            if name.lower().rsplit(".", 1)[-1] in ("iso", "cso", "zso"):
                return self._json({"results": [self._stream_psp_image(root, name, length)]})
        if length > 512 * 1024 * 1024:
            return self._json({"error": "too_big"}, 413)
        body = self.rfile.read(length) if length else b""

        if url.path == "/api/target":
            path = json.loads(body or b"{}").get("path")
            if any(t["path"] == path for t in find_targets()):
                STATE["target"] = path
                return self._json({"ok": True})
            return self._json({"error": "target_missing"}, 400)
        if url.path == "/api/notify":
            data = json.loads(body or b"{}")
            return self._json({"ok": notify(data.get("title", "Lumora Sync"), data.get("body", ""))})
        if root is None:
            return self._json({"error": "no_psp"}, 400)
        if url.path == "/api/upload":
            name = parse_qs(url.query).get("name", ["datei"])[0]
            return self._json({"results": import_file(root, name, body)})
        if url.path in ("/api/report/send", "/api/report/save"):
            data = json.loads(body or b"{}")
            note = str(data.get("note", ""))
            rid, files = collect_report(root, note, str(data.get("lang", "")))
            blob = report_zip(files)
            if url.path == "/api/report/save":
                REPORT_DIR.mkdir(parents=True, exist_ok=True)
                stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M")
                out = REPORT_DIR / f"Lumora-Bericht_{stamp}_{rid}.zip"
                out.write_bytes(blob)
                reveal(out)
                return self._json({"ok": True, "id": rid, "path": str(out)})
            if not REPORT_URL:
                return self._json({"error": "no_endpoint"}, 400)
            try:
                send_report(rid, note, blob)
            except Exception as e:  # noqa: BLE001 – Grund an die Oberfläche geben
                return self._json({"error": "send_failed", "detail": str(e)[:200]}, 502)
            return self._json({"ok": True, "id": rid})
        if url.path == "/api/sync":
            opts = json.loads(body or b"{}")
            ok = JOB.start("sync", lambda: do_sync(root, opts))
            return self._json({"ok": ok})
        if url.path == "/api/install":
            return self._json({"ok": JOB.start("install", lambda: do_install(root))})
        if url.path == "/api/backup":
            return self._json({"ok": JOB.start("backup", lambda: do_backup(root))})
        if url.path == "/api/cancel":
            JOB.stop.set()
            return self._json({"ok": True})
        self.send_error(404)


def main() -> int:
    ap = argparse.ArgumentParser(description="Lumora Sync mit Oberfläche")
    ap.add_argument("--port", type=int, default=8777)
    ap.add_argument("--no-browser", action="store_true")
    ap.add_argument("--memory-stick", type=pathlib.Path, help="Memory Stick fest vorgeben (sonst automatisch)")
    a = ap.parse_args()
    if a.memory_stick:
        global find_targets
        fixed = describe(a.memory_stick.expanduser(), str(a.memory_stick), "manual")
        find_targets = lambda: [fixed]  # noqa: E731
    srv = ThreadingHTTPServer(("127.0.0.1", a.port), Handler)
    url = f"http://127.0.0.1:{a.port}/"
    print(f"Lumora Sync läuft: {url}  (Beenden mit Strg+C)", flush=True)
    if not a.no_browser:
        threading.Timer(0.6, lambda: webbrowser.open(url)).start()
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
