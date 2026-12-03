#!/usr/bin/env python3
"""Holt neue Fehlerberichte vom Lumora-Worker ab (siehe LIESMICH.md). MIT-Lizenz.

  python3 abholen.py https://lumora-berichte.<konto>.workers.dev               einmal abholen
  python3 abholen.py https://lumora-berichte.<konto>.workers.dev --einrichten  alle 30 Minuten im
                                                                               Hintergrund, mit Mitteilung
  python3 abholen.py --entfernen                                                Hintergrund-Abholung beenden

Den Zugangsschlüssel (ADMIN_KEY) liest das Skript aus der Umgebungsvariable LUMORA_ADMIN_KEY, aus dem
Schlüsselbund (Eintrag „lumora-berichte“) oder fragt danach. Berichte landen in
~/Documents/Lumora-Berichte/Eingang/<Datum>/; schon abgeholte werden übersprungen. Auf dem Server
löschen sie sich nach 90 Tagen von selbst.
"""
from __future__ import annotations

import argparse
import getpass
import json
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


def get(url: str, key: str) -> bytes:
    req = urllib.request.Request(url, headers={"Authorization": f"Bearer {key}", "User-Agent": "LumoraAbholen"})
    with urllib.request.urlopen(req, timeout=30) as r:
        return r.read()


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
    """Lädt neue Berichte; gibt (Anzahl auf dem Server, neu abgeholte) zurück."""
    reports = json.loads(get(f"{base}/berichte", key))["reports"]
    new = []
    for r in sorted(reports, key=lambda x: x["key"]):
        out = target / r["key"].removeprefix("berichte/")
        if out.exists():
            continue
        out.parent.mkdir(parents=True, exist_ok=True)
        tmp = out.with_suffix(".part")
        tmp.write_bytes(get(f"{base}/{urllib.parse.quote(r['key'])}", key))
        tmp.replace(out)                             # erst fertig geladene Berichte gelten als abgeholt
        note = r.get("note", "")
        say(f"neu: {out.relative_to(target)}" + (f"  – {note[:80]}" if note else ""))
        new.append(r)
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
    except (OSError, ValueError, KeyError) as e:      # offline o. Ä.: beim nächsten Mal wieder versuchen
        say(f"nicht erreichbar: {e}")
        return 0
    if new:
        n = len(new)
        notes = [r.get("note", "").strip() for r in new if r.get("note", "").strip()]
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
    print(f"{total} Berichte auf dem Server, {len(new)} neu abgeholt → {target}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
