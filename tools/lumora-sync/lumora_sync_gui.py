#!/usr/bin/env python3
"""Lumora Sync mit Oberfläche.

Startet einen kleinen Server nur auf 127.0.0.1 und öffnet die Oberfläche im Browser.
Funktionen: PSP/Memory Stick erkennen, Spiele per Drag & Drop einsortieren (auch ZIPs und
BIOS-Dateien), Cover/Infos/Beschreibungen laden, Lumora auf die PSP installieren,
Spielstände sichern. Nur Python-Standardbibliothek.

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
import shutil
import string
import sys
import threading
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
DIST = ROOT / "build" / "dist" / "PSP" / "GAME" / "LUMORA"

SYSTEM_NAMES = {"GBA": "Game Boy Advance", "GB": "Game Boy / Color", "NES": "NES / Famicom",
                "SNES": "Super Nintendo", "MD": "Mega Drive", "SMS": "Master System", "GG": "Game Gear",
                "NGP": "Neo Geo Pocket", "PCE": "PC Engine", "WS": "WonderSwan", "LYNX": "Atari Lynx",
                "NEOGEO": "Neo Geo"}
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
        cands += [(pathlib.Path(f"{d}:\\"), f"Laufwerk {d}:") for d in string.ascii_uppercase if os.path.exists(f"{d}:\\")]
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
        out.append(describe(PPSSPP_MS, "PPSSPP (Emulator auf diesem Computer)", "ppsspp"))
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


def summary(root: pathlib.Path) -> dict:
    lum = root / "LUMORA"
    systems = []
    for sid, name in SYSTEM_NAMES.items():
        if sid == "NEOGEO":
            folder = lum / "ROMS" / "NEOGEO"
            roms = sum(1 for p in folder.glob("*.zip") if p.stem.lower() != "neogeo") if folder.is_dir() else 0
        else:
            roms = count_files(lum / "ROMS" / sid, core.ROM_EXT)
        metas = list((lum / "META" / sid).glob("*.txt")) if (lum / "META" / sid).is_dir() else []
        texts = sum(1 for m in metas if "\ndescription=" in m.read_text(encoding="utf-8", errors="ignore"))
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
    """Gibt (Zielordner relativ zur Memory-Stick-Wurzel, Art) zurück."""
    low = name.lower()
    ext = low.rsplit(".", 1)[-1] if "." in low else ""
    if low in BIOS_FILES:
        return "LUMORA/BIOS", "BIOS"
    if ext in ("iso", "cso", "zso"):
        return "ISO", "PSP-Spiel"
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


def import_file(root: pathlib.Path, name: str, data: bytes) -> list[dict]:
    """Legt eine Datei passend ab. ZIP-Archive werden entpackt."""
    name = safe_name(name)
    if name.lower().endswith(".zip"):
        neo = neogeo_kind(name, data)
        if neo:   # Neo-Geo-Romsets und das BIOS bleiben als ZIP erhalten (so erwartet es NJEMU)
            return [store(root, "LUMORA/ROMS/NEOGEO", name, data, neo)]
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
            return [{"file": name, "status": "Fehler", "detail": "ZIP-Archiv beschädigt"}]
        return results or [{"file": name, "status": "Unbekannt", "detail": "keine Spiele im Archiv"}]
    if name.lower().endswith(".7z") or name.lower().endswith(".rar"):
        return [{"file": name, "status": "Unbekannt", "detail": "7z/RAR bitte vorher entpacken"}]
    target = classify(name, data)
    if not target:
        return [{"file": name, "status": "Unbekannt", "detail": "System nicht erkannt"}]
    folder, kind = target
    return [store(root, folder, name, data, kind)]


NEO_NAMES: set[str] | None = None


def neogeo_kind(name: str, data: bytes) -> str | None:
    """'Neo-Geo-BIOS', 'Neo Geo' (Romset) oder None."""
    global NEO_NAMES
    stem = pathlib.Path(name).stem.lower()
    if stem == "neogeo":
        return "Neo-Geo-BIOS"
    if NEO_NAMES is None:
        NEO_NAMES = set(core.neogeo_names())
    if stem in NEO_NAMES:
        return "Neo Geo"
    try:
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            members = [m.lower() for m in z.namelist()]
    except zipfile.BadZipFile:
        return None
    has = lambda tag: any(tag in m for m in members)
    return "Neo Geo" if (has(".p1") or has("-p1")) and (has(".c1") or has("-c1")) else None


def store(root: pathlib.Path, folder: str, name: str, data: bytes, kind: str) -> dict:
    dest_dir = root / folder
    dest_dir.mkdir(parents=True, exist_ok=True)
    crc = zlib.crc32(data) & 0xFFFFFFFF
    for existing in dest_dir.iterdir():
        if existing.is_file() and existing.stat().st_size == len(data) and zlib.crc32(existing.read_bytes()) & 0xFFFFFFFF == crc:
            return {"file": name, "status": "Duplikat", "system": kind, "detail": f"schon vorhanden als {existing.name}"}
    dest = dest_dir / name
    n = 2
    while dest.exists():
        dest = dest_dir / f"{pathlib.Path(name).stem} ({n}){pathlib.Path(name).suffix}"
        n += 1
    tmp = dest.with_suffix(dest.suffix + ".part")
    tmp.write_bytes(data)
    tmp.rename(dest)
    return {"file": name, "status": "Neu", "system": kind, "detail": str(dest.relative_to(root))}


# ---------------------------------------------------------------- Hintergrundaufgaben

class Job:
    def __init__(self):
        self.lock = threading.Lock()
        self.running = False
        self.kind = ""
        self.progress = {}
        self.log: list[str] = []
        self.stop = threading.Event()

    def snapshot(self) -> dict:
        with self.lock:
            return {"running": self.running, "kind": self.kind, "progress": dict(self.progress), "log": self.log[-14:]}

    def start(self, kind: str, fn) -> bool:
        with self.lock:
            if self.running:
                return False
            self.running, self.kind, self.progress, self.log = True, kind, {}, []
            self.stop.clear()

        def run():
            try:
                fn()
            except Exception as e:  # noqa: BLE001 – Fehler sichtbar machen statt abstürzen
                self.add_log(f"Fehler: {e}")
            finally:
                with self.lock:
                    self.running = False
        threading.Thread(target=run, daemon=True).start()
        return True

    def add_log(self, line: str):
        with self.lock:
            self.log.append(line)

    def event(self, e: dict):
        with self.lock:
            if e["type"] == "start":
                self.progress = {"total": e["total"], "index": 0, "stats": {}}
            elif e["type"] == "rom":
                self.progress.update(index=e["index"], current=f'{SYSTEM_NAMES.get(e["system"], e["system"])}: {e["file"]}')
            elif e["type"] == "done" and not e.get("skipped"):
                marks = ", ".join(x for x, ok in (("erkannt", e.get("recognized")), ("Cover", e.get("cover")),
                                                   ("Text", e.get("text"))) if ok) or "nichts gefunden"
                self.log.append(f'{e["system"]} · {e.get("title") or e["file"]} – {marks}')
            elif e["type"] in ("finished", "cancelled"):
                self.progress.update(index=self.progress.get("total", 0), done=True, stats=e["stats"],
                                     cancelled=e["type"] == "cancelled")


JOB = Job()
STATE = {"target": None}


def do_sync(root: pathlib.Path, opts: dict):
    core.log = JOB.add_log if opts.get("verbose") else (lambda m: None)
    core.sync(root, None, bool(opts.get("force")), bool(opts.get("covers", True)), bool(opts.get("texts", True)),
              on_event=JOB.event, stop=JOB.stop)


def do_install(root: pathlib.Path):
    if not (DIST / "EBOOT.PBP").exists():
        JOB.add_log("Kein fertiges Lumora-Paket gefunden (build/dist). Bitte zuerst bauen.")
        return
    dest = root / "PSP" / "GAME" / "LUMORA"
    files = [p for p in DIST.rglob("*") if p.is_file()]
    JOB.progress = {"total": len(files), "index": 0}
    for i, src in enumerate(files):
        out = dest / src.relative_to(DIST)
        out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(src, out)
        JOB.progress.update(index=i + 1, current=str(src.relative_to(DIST)))
    JOB.progress["done"] = True
    JOB.add_log(f"Lumora installiert: {len(files)} Dateien nach PSP/GAME/LUMORA")


def do_backup(root: pathlib.Path):
    BACKUP_DIR.mkdir(parents=True, exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M")
    out = BACKUP_DIR / f"Lumora-Spielstaende_{stamp}.zip"
    sources = [root / "LUMORA" / "SAVES", root / "PSP" / "SAVEDATA"]
    files = [p for s in sources if s.is_dir() for p in s.rglob("*") if p.is_file()]
    JOB.progress = {"total": len(files), "index": 0}
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as z:
        for i, p in enumerate(files):
            z.write(p, p.relative_to(root))
            JOB.progress.update(index=i + 1, current=p.name)
    JOB.progress["done"] = True
    JOB.add_log(f"{len(files)} Dateien gesichert in {out}")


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
            return {"file": name, "status": "Duplikat", "system": "PSP-Spiel", "detail": "schon vorhanden"}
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
            return {"file": name, "status": "Fehler", "detail": "Übertragung abgebrochen"}
        tmp.rename(dest)
        return {"file": name, "status": "Neu", "system": "PSP-Spiel", "detail": str(dest.relative_to(root))}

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
            path = (ROOT / "assets" / rel).resolve()
            if not str(path).startswith(str((ROOT / "assets").resolve())):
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
            return self._json({"targets": targets, "target": STATE["target"],
                               "summary": summary(root) if root else None, "job": JOB.snapshot()})
        if url.path == "/api/job":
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
            return self._json({"error": "Datei zu groß"}, 413)
        body = self.rfile.read(length) if length else b""

        if url.path == "/api/target":
            path = json.loads(body or b"{}").get("path")
            if any(t["path"] == path for t in find_targets()):
                STATE["target"] = path
                return self._json({"ok": True})
            return self._json({"error": "Ziel nicht gefunden"}, 400)
        if root is None:
            return self._json({"error": "Keine PSP gefunden"}, 400)
        if url.path == "/api/upload":
            name = parse_qs(url.query).get("name", ["datei"])[0]
            return self._json({"results": import_file(root, name, body)})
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
