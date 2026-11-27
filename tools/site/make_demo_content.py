#!/usr/bin/env python3
"""Fiktive Demo-Spiele für Screenshots (eigene Inhalte, keine echten Spiele):
Kopien der eigenen Test-ROMs mit erfundenen Namen, selbst gerenderten Covern und Texten.
Aufruf: python3 tools/site/make_demo_content.py <memory-stick> <edge-profil>"""
import pathlib, shutil, subprocess, sys, urllib.parse

ROOT = pathlib.Path(__file__).resolve().parents[2]
MS = pathlib.Path(sys.argv[1]).expanduser()
PROFILE = sys.argv[2] if len(sys.argv) > 2 else "/tmp/lumora-edge-profile"
EDGE = "/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge"

GAMES = [  # System, Ordner, Test-ROM, Name, Farben, Motiv, Jahr, Genre, Entwickler, Spieler, Beschreibung
 ("GAME BOY ADVANCE", "GBA", "lumora-test.gba", "Neon Drift", "#3b0764", "#ec4899", 1, "2026", "Rennspiel", "Lumora Demo Studio", "2",
  "Neon Drift schickt dich mit leuchtenden Gleitern durch eine Stadt aus Licht. Jede Kurve lädt deinen Boost auf, jede Abkürzung spart Sekunden. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("GAME BOY ADVANCE", "GBA", "lumora-test.gba", "Pixel Tempel", "#0f766e", "#fde68a", 3, "2026", "Abenteuer", "Lumora Demo Studio", "1",
  "Ein verlassener Tempel, sieben Rätselkammern und ein Kristall, der die Zeit anhält. Pixel Tempel ist ein fiktives Demo-Spiel – es zeigt, wie Lumora Cover, Infos und Beschreibungen darstellt."),
 ("GAME BOY ADVANCE", "GBA", "lumora-test.gba", "Sternenfänger", "#0b1e4a", "#38e1ff", 0, "2026", "Action", "Lumora Demo Studio", "1",
  "Fange fallende Sterne, bevor sie den Ozean erreichen. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("GAME BOY ADVANCE", "GBA", "lumora-test.gba", "Turbo Taube", "#7c2d12", "#fb923c", 2, "2026", "Plattformer", "Lumora Demo Studio", "2",
  "Die schnellste Taube der Stadt rettet den Wochenmarkt. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("GAME BOY ADVANCE", "GBA", "lumora-test.gba", "Wellenreiter", "#1e3a8a", "#8b5cf6", 1, "2026", "Sport", "Lumora Demo Studio", "1–2",
  "Surfe auf den Wellen des PSP-Menüs. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("GAME BOY ADVANCE", "GBA", "lumora-test.gba", "Kristallhöhle", "#14532d", "#a3e635", 4, "2026", "Puzzle", "Lumora Demo Studio", "1",
  "Verschiebe Kristalle, bis das Licht den Ausgang findet. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("SUPER NINTENDO", "SNES", None, "", "", "", 0, "", "", "", "", ""),
]

def render(game, sysname, c1, c2, motif, out):
    q = urllib.parse.urlencode({"t": game, "c1": c1, "c2": c2, "m": motif, "s": sysname})
    url = (ROOT / "tools/site/cover.html").as_uri() + "?" + q
    subprocess.run([EDGE, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
                    "--window-size=300,300", "--virtual-time-budget=1500", f"--user-data-dir={PROFILE}",
                    f"--screenshot={out}", url], capture_output=True, timeout=60)
    subprocess.run(["sips", "-Z", "160", str(out)], capture_output=True)

history = []
for sysname, sid, rom, name, c1, c2, motif, year, genre, dev, players, desc in GAMES:
    if not rom:
        continue
    rdir, mdir, cdir = (MS / "LUMORA" / d / sid for d in ("ROMS", "META", "COVERS"))
    for d in (rdir, mdir, cdir):
        d.mkdir(parents=True, exist_ok=True)
    dst = rdir / f"{name}{pathlib.Path(rom).suffix}"
    shutil.copy(ROOT / "tests/roms" / rom, dst)
    render(name, sysname, c1, c2, motif, cdir / f"{name}.png")
    (mdir / f"{name}.txt").write_text(
        f"title={name}\nyear={year}\ngenre={genre}\ndeveloper={dev}\npublisher=Lumora-Projekt\nplayers={players}\n"
        f"description={desc}\ndescription_source=Lumora-Projekt (Demo)\ndescription_license=CC BY-SA 4.0\n", encoding="utf-8")
    history.append(f"{sid}\tms0:/LUMORA/ROMS/{sid}/{dst.name}")
(MS / "LUMORA" / "history.txt").write_text("\n".join(history[:4]) + "\n", encoding="utf-8")
print("Demo-Inhalte:", len(history))
