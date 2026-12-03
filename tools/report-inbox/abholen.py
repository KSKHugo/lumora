#!/usr/bin/env python3
"""Holt neue Fehlerberichte vom Lumora-Worker ab (siehe LIESMICH.md). MIT-Lizenz.

  python3 abholen.py https://lumora-berichte.<konto>.workers.dev               einmal abholen
  python3 abholen.py https://lumora-berichte.<konto>.workers.dev --einrichten  alle 30 Minuten im
                                                                               Hintergrund, mit Mitteilung
  python3 abholen.py --entfernen                                                Hintergrund-Abholung beenden

Den Zugangsschlüssel (ADMIN_KEY) liest das Skript aus der Umgebungsvariable LUMORA_ADMIN_KEY, aus dem
Schlüsselbund (Eintrag „lumora-berichte“) oder fragt danach. Berichte landen als einzelne Textdateien
in ~/Documents/Lumora-Berichte/Eingang/<Datum>/<Uhrzeit>_<Nummer>/; schon abgeholte werden übersprungen.
Auf dem Server löschen sie sich nach 90 Tagen von selbst.

Sicherheit: Jeder Bericht wird hier noch einmal unabhängig vom Server geprüft (check_zip). Auf dem Mac
landen nur die erlaubten Dateien als reiner Text mit festen Namen – nie die ZIP selbst, nie ausführbar.
Was die Prüfung nicht besteht, wird verworfen und nur im Protokoll vermerkt.
"""
from __future__ import annotations

import argparse
import getpass
import json
import re
import shutil
import struct
import zlib
import os
import pathlib
import plistlib
import subprocess
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

INBOX = pathlib.Path.home() / "Documents" / "Lumora-Berichte" / "Eingang"
KEYCHAIN = ("lumora-berichte", "ADMIN_KEY")          # Dienst, Account im Schlüsselbund
LABEL = "io.github.kskhugo.lumora-berichte"
PLIST = pathlib.Path.home() / "Library" / "LaunchAgents" / f"{LABEL}.plist"
LOG = pathlib.Path.home() / "Library" / "Logs" / "lumora-berichte.log"
EVERY = 30 * 60                                      # Sekunden zwischen zwei Abholungen
REJECTED = ".abgewiesen.txt"                         # im Eingang: verworfene Berichte, nicht erneut laden
MAX_DOWNLOAD = 3 * 1024 * 1024

# Wie ALLOWED in worker.js: erlaubte Dateien in der ZIP → Name auf dem Mac, Höchstgröße in Bytes
ALLOWED = {
    "LUMORA/lumora.log": ("lumora.log", 512 * 1024),
    "LUMORA/boot.log": ("boot.log", 512 * 1024),
    "LUMORA/settings.txt": ("settings.txt", 64 * 1024),
    "info.json": ("info.json", 64 * 1024),
    "note.txt": ("note.txt", 16 * 1024),
}
CONTROL_RE = re.compile(r"[\x00-\x08\x0b\x0c\x0e-\x1f\x7f]")
KEY_RE = re.compile(r"berichte/(\d{4}-\d{2}-\d{2})/(\d{2}-\d{2}-\d{2}_[0-9A-F]{6})\.zip")


class Rejected(Exception):
    pass


def check_zip(buf: bytes) -> dict[str, str]:
    """Prüft eine Bericht-ZIP so streng wie der Worker und gibt {Name auf dem Mac: Text} zurück.
    Wirft Rejected, wenn irgendetwas anderes als die erlaubten Textdateien darin steckt: weitere
    Dateien, Binärdaten (Programme, Bilder), Daten vor/zwischen/hinter den Einträgen, Kommentare,
    Zusatzfelder, Verschlüsselung oder gefälschte Größen."""
    n = len(buf)
    if n < 22 or n > MAX_DOWNLOAD:
        raise Rejected("Größe")
    eocd = n - 22
    sig, d1, d2, cnt_disk, count, cd_size, cd_off, clen = struct.unpack_from("<IHHHHIIH", buf, eocd)
    if sig != 0x06054B50 or d1 or d2 or clen or cnt_disk != count or cd_off + cd_size != eocd:
        raise Rejected("kein sauberes ZIP")
    if not 1 <= count <= len(ALLOWED):
        raise Rejected("Anzahl Dateien")
    entries, seen, p = [], set(), cd_off
    for _ in range(count):
        if p + 46 > eocd or buf[p:p + 4] != b"PK\x01\x02":
            raise Rejected("Verzeichnis")
        flags, method = struct.unpack_from("<HH", buf, p + 8)
        csize, usize, nlen, elen, xlen, disk = struct.unpack_from("<IIHHHH", buf, p + 20)
        off = struct.unpack_from("<I", buf, p + 42)[0]
        name = buf[p + 46:p + 46 + nlen].decode("utf-8", "replace")
        if elen or xlen or disk or p + 46 + nlen > eocd:
            raise Rejected("Zusatzfelder")
        if name not in ALLOWED:
            raise Rejected(f"nicht erlaubte Datei {name!r}")
        if name in seen:
            raise Rejected(f"Datei {name!r} doppelt")
        if flags & 0x0049 or method not in (0, 8) or (method == 0 and csize != usize):
            raise Rejected("Verschlüsselung/Packverfahren")
        if usize > ALLOWED[name][1]:
            raise Rejected(f"{name} zu groß")
        seen.add(name)
        entries.append((off, name, flags, method, csize, usize))
        p += 46 + nlen
    if p != eocd:
        raise Rejected("Verzeichnis")
    out, expect = {}, 0
    for off, name, flags, method, csize, usize in sorted(entries):
        if off != expect or off + 30 > cd_off or buf[off:off + 4] != b"PK\x03\x04":
            raise Rejected("Lücke oder Daten vor einem Eintrag")
        lflags, lmethod = struct.unpack_from("<HH", buf, off + 6)
        lcsize, lusize, lnlen, lelen = struct.unpack_from("<IIHH", buf, off + 18)
        start = off + 30 + lnlen
        if (lflags, lmethod, lcsize, lusize, lelen) != (flags, method, csize, usize, 0) or \
                buf[off + 30:start] != name.encode() or start + csize > cd_off:
            raise Rejected("Kopf passt nicht zum Verzeichnis")
        raw = buf[start:start + csize]
        if method == 8:
            d = zlib.decompressobj(-15)
            try:
                raw = d.decompress(raw, usize + 1)
            except zlib.error:
                raise Rejected("beschädigt") from None
            if not d.eof or d.unconsumed_tail or d.unused_data:
                raise Rejected("gefälschte Größe")
        if len(raw) != usize:
            raise Rejected("gefälschte Größe")
        try:
            text = raw.decode("utf-8")
        except UnicodeDecodeError:
            raise Rejected(f"{name} ist kein Text") from None
        if CONTROL_RE.search(text):
            raise Rejected(f"{name} enthält Binärdaten")
        if name == "info.json":
            try:
                if not isinstance(json.loads(text), dict):
                    raise ValueError
            except ValueError:
                raise Rejected("info.json ist kein JSON-Objekt") from None
        out[ALLOWED[name][0]] = text
        expect = start + csize
    if expect != cd_off:
        raise Rejected("Daten zwischen Inhalt und Verzeichnis")
    return out


def clean(text: str) -> str:
    """Für Terminal und Mitteilungen: keine Steuerzeichen."""
    return CONTROL_RE.sub("", text).replace("\n", " ").replace("\r", " ")


def get(url: str, key: str) -> bytes:
    req = urllib.request.Request(url, headers={"Authorization": f"Bearer {key}", "User-Agent": "LumoraAbholen"})
    with urllib.request.urlopen(req, timeout=30) as r:
        data = r.read(MAX_DOWNLOAD + 1)
    if len(data) > MAX_DOWNLOAD:
        raise Rejected("Antwort zu groß")
    return data


def keychain_key() -> str | None:
    try:
        r = subprocess.run(["/usr/bin/security", "find-generic-password", "-s", KEYCHAIN[0], "-a", KEYCHAIN[1], "-w"],
                           capture_output=True, text=True, timeout=20)
    except (OSError, subprocess.TimeoutExpired):
        return None
    return r.stdout.strip() or None if r.returncode == 0 else None


def notify(title: str, subtitle: str, text: str) -> None:
    """Mitteilung in der Mitteilungszentrale von macOS."""
    script = ['on run argv', 'display notification (item 3 of argv) with title (item 1 of argv) '
              'subtitle (item 2 of argv) sound name "Glass"', 'end run']
    args = ["/usr/bin/osascript"] + [a for line in script for a in ("-e", line)] + [title, subtitle, text]
    subprocess.run(args, capture_output=True, timeout=20)


def fetch_new(base: str, key: str, target: pathlib.Path, say=print) -> tuple[int, list[dict]]:
    """Lädt neue Berichte, prüft sie und legt sie als Textdateien ab.
    Gibt (Anzahl auf dem Server, neu abgeholte) zurück."""
    reports = json.loads(get(f"{base}/berichte", key))["reports"]
    target.mkdir(parents=True, exist_ok=True)
    rej_file = target / REJECTED
    rejected = set(rej_file.read_text().split()) if rej_file.exists() else set()
    new = []
    for r in sorted(reports, key=lambda x: str(x.get("key"))):
        k = str(r.get("key", ""))
        m = KEY_RE.fullmatch(k)
        if not m:                                    # Namen bestimmt nur dieses Muster, nie der Server
            say(f"übersprungen: ungültiger Name {clean(k)[:80]!r}")
            continue
        folder = target / m.group(1) / m.group(2)
        if folder.exists() or k in rejected:
            continue
        try:
            files = check_zip(get(f"{base}/{urllib.parse.quote(k)}", key))
        except Rejected as e:
            say(f"verworfen: {k} – {e}")
            with rej_file.open("a") as f:
                f.write(k + "\n")
            continue
        tmp = folder.with_name(folder.name + ".part")
        shutil.rmtree(tmp, ignore_errors=True)
        tmp.mkdir(parents=True)
        for name, text in files.items():             # feste Namen, reiner Text, nicht ausführbar
            (tmp / name).write_text(text, encoding="utf-8")
            os.chmod(tmp / name, 0o644)
        tmp.rename(folder)                           # erst vollständig abgelegte Berichte gelten als abgeholt
        note = clean(files.get("note.txt", ""))
        say(f"neu: {folder.relative_to(target)}" + (f"  – {note[:80]}" if note else ""))
        new.append({**r, "note": files.get("note.txt", "")})
    return len(reports), new


def automatic(base: str, target: pathlib.Path) -> int:
    """Läuft im Hintergrund: still, außer es gibt Neues oder der Schlüssel stimmt nicht."""
    def say(msg: str) -> None:
        print(time.strftime("%Y-%m-%d %H:%M:%S"), msg, flush=True)

    key = os.environ.get("LUMORA_ADMIN_KEY") or keychain_key()
    if not key:
        say(f"Kein Schlüssel im Schlüsselbund (Dienst „{KEYCHAIN[0]}“) – siehe LIESMICH.md")
        return 2
    try:
        total, new = fetch_new(base, key, target, say)
    except urllib.error.HTTPError as e:
        say(f"Server antwortet {e.code}")
        if e.code == 401:
            notify("Lumora-Berichte", "Abholen fehlgeschlagen", "Der Schlüssel im Schlüsselbund passt nicht zum Worker.")
        return 1
    except (OSError, ValueError, KeyError, Rejected) as e:   # offline o. Ä.: beim nächsten Mal wieder versuchen
        say(f"nicht erreichbar: {e}")
        return 0
    if new:
        n = len(new)
        notes = [clean(r["note"]).strip() for r in new if clean(r["note"]).strip()]
        text = notes[0][:120] if notes else "ohne Beschreibung"
        if len(notes) > 1:
            text += f" (und {len(notes) - 1} weitere)"
        notify("Lumora-Berichte", f"{n} neuer Bericht" if n == 1 else f"{n} neue Berichte", text)
        say(f"{n} neu abgeholt, {total} auf dem Server")
    return 0


def install(base: str, target: pathlib.Path) -> int:
    if not keychain_key():
        if not sys.stdin.isatty():
            print(f"Bitte zuerst den Schlüssel ablegen:\n  security add-generic-password -s {KEYCHAIN[0]} -a {KEYCHAIN[1]} -w")
            return 2
        print("ADMIN_KEY für den Schlüsselbund (zweimal eingeben, wird nicht angezeigt):")
        if subprocess.run(["/usr/bin/security", "add-generic-password", "-U",
                           "-s", KEYCHAIN[0], "-a", KEYCHAIN[1], "-w"]).returncode != 0 or not keychain_key():
            print("Schlüssel wurde nicht gespeichert.")
            return 1
    python = "/opt/homebrew/bin/python3" if os.path.exists("/opt/homebrew/bin/python3") else sys.executable
    LOG.parent.mkdir(parents=True, exist_ok=True)
    PLIST.parent.mkdir(parents=True, exist_ok=True)
    uninstall(quiet=True)
    PLIST.write_bytes(plistlib.dumps({
        "Label": LABEL,
        "ProgramArguments": [python, str(pathlib.Path(__file__).resolve()), base, "--automatisch",
                             "--ziel", str(target)],
        "StartInterval": EVERY,
        "RunAtLoad": True,
        "ProcessType": "Background",
        "StandardOutPath": str(LOG),
        "StandardErrorPath": str(LOG),
    }))
    r = subprocess.run(["/bin/launchctl", "bootstrap", f"gui/{os.getuid()}", str(PLIST)], capture_output=True, text=True)
    if r.returncode != 0:
        print("launchctl:", r.stderr.strip())
        return 1
    print(f"Eingerichtet: alle {EVERY // 60} Minuten und nach jeder Anmeldung. Protokoll: {LOG}")
    return 0


def uninstall(quiet: bool = False) -> int:
    subprocess.run(["/bin/launchctl", "bootout", f"gui/{os.getuid()}/{LABEL}"], capture_output=True)
    if PLIST.exists():
        PLIST.unlink()
        if not quiet:
            print("Hintergrund-Abholung beendet. Der Schlüssel bleibt im Schlüsselbund.")
    elif not quiet:
        print("Hintergrund-Abholung war nicht eingerichtet.")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Fehlerberichte vom Lumora-Worker abholen")
    ap.add_argument("worker", nargs="?", help="Adresse des Workers, z. B. https://lumora-berichte.name.workers.dev")
    ap.add_argument("--ziel", type=pathlib.Path, default=INBOX, help=f"Ordner (Standard: {INBOX})")
    ap.add_argument("--einrichten", action="store_true", help="alle 30 Minuten im Hintergrund abholen und Bescheid geben")
    ap.add_argument("--entfernen", action="store_true", help="Hintergrund-Abholung beenden")
    ap.add_argument("--automatisch", action="store_true", help=argparse.SUPPRESS)   # so ruft launchd das Skript auf
    a = ap.parse_args()
    if a.entfernen:
        return uninstall()
    if not a.worker:
        ap.error("Adresse des Workers fehlt")
    base = a.worker.rstrip("/")
    target = a.ziel.expanduser().resolve()
    if a.einrichten:
        return install(base, target)
    if a.automatisch:
        return automatic(base, target)
    key = os.environ.get("LUMORA_ADMIN_KEY") or keychain_key() or getpass.getpass("ADMIN_KEY: ")
    try:
        total, new = fetch_new(base, key, target)
    except urllib.error.HTTPError as e:
        print("Fehler:", e.code, "– Schlüssel falsch?" if e.code == 401 else "")
        return 1
    except Rejected as e:
        print("Fehler:", e)
        return 1
    print(f"{total} Berichte auf dem Server, {len(new)} neu abgeholt → {target}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
