#!/usr/bin/env python3
"""Holt neue Fehlerberichte vom Lumora-Worker ab (siehe LIESMICH.md). MIT-Lizenz.

  python3 tools/report-inbox/abholen.py https://lumora-berichte.<konto>.workers.dev

Den Zugangsschlüssel (ADMIN_KEY) liest das Skript aus der Umgebungsvariable LUMORA_ADMIN_KEY oder
fragt danach. Berichte landen in ~/Documents/Lumora-Berichte/Eingang/<Datum>/; schon abgeholte werden
übersprungen. Auf dem Server löschen sie sich nach 90 Tagen von selbst.
"""
from __future__ import annotations

import argparse
import getpass
import json
import os
import pathlib
import sys
import urllib.error
import urllib.parse
import urllib.request

INBOX = pathlib.Path.home() / "Documents" / "Lumora-Berichte" / "Eingang"


def get(url: str, key: str) -> bytes:
    req = urllib.request.Request(url, headers={"Authorization": f"Bearer {key}", "User-Agent": "LumoraAbholen"})
    with urllib.request.urlopen(req, timeout=30) as r:
        return r.read()


def main() -> int:
    ap = argparse.ArgumentParser(description="Fehlerberichte vom Lumora-Worker abholen")
    ap.add_argument("worker", help="Adresse des Workers, z. B. https://lumora-berichte.name.workers.dev")
    ap.add_argument("--ziel", type=pathlib.Path, default=INBOX, help=f"Ordner (Standard: {INBOX})")
    a = ap.parse_args()
    base = a.worker.rstrip("/")
    key = os.environ.get("LUMORA_ADMIN_KEY") or getpass.getpass("ADMIN_KEY: ")
    try:
        reports = json.loads(get(f"{base}/berichte", key))["reports"]
    except urllib.error.HTTPError as e:
        print("Fehler:", e.code, "– Schlüssel falsch?" if e.code == 401 else "")
        return 1
    new = 0
    for r in sorted(reports, key=lambda x: x["key"]):
        out = a.ziel / r["key"].removeprefix("berichte/")
        if out.exists():
            continue
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(get(f"{base}/{urllib.parse.quote(r['key'])}", key))
        note = r.get("note", "")
        print(f"neu: {out.relative_to(a.ziel)}" + (f"  – {note[:80]}" if note else ""))
        new += 1
    print(f"{len(reports)} Berichte auf dem Server, {new} neu abgeholt → {a.ziel}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
