#!/usr/bin/env python3
"""Fiktive Demo-Spiele für Screenshots (eigene Inhalte, keine echten Spiele):
Kopien der eigenen Test-ROMs mit erfundenen Namen, selbst gerenderten Covern und Texten.
Aufruf: python3 tools/site/make_demo_content.py <memory-stick> <edge-profil> [de|en]
Mit "en" bekommen die Spiele englische Namen und Texte – wie bei Lumora Sync, das Beschreibungen nur
auf Deutsch oder Englisch holt (für die Aufnahmen in Englisch, Spanisch, Französisch und Japanisch)."""
import pathlib, shutil, subprocess, sys, urllib.parse

ROOT = pathlib.Path(__file__).resolve().parents[2]
MS = pathlib.Path(sys.argv[1]).expanduser()
PROFILE = sys.argv[2] if len(sys.argv) > 2 else "/tmp/lumora-edge-profile"
LANG = sys.argv[3] if len(sys.argv) > 3 else "de"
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
 ("SUPER NINTENDO", "SNES", "lumora-test.sfc", "Mondlicht Saga", "#312e81", "#c4b5fd", 3, "2026", "Rollenspiel", "Lumora Demo Studio", "1",
  "Ein Mondsplitter, vier Gefährten und eine Karte voller Geheimnisse. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("SUPER NINTENDO", "SNES", "lumora-test.sfc", "Raketen-Rallye", "#7f1d1d", "#fbbf24", 2, "2026", "Rennspiel", "Lumora Demo Studio", "1–4",
  "Rennen auf Asteroiden mit Schwerkraft-Sprüngen. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("SUPER NINTENDO", "SNES", "lumora-test.sfc", "Wolkenburg", "#0c4a6e", "#7dd3fc", 0, "2026", "Plattformer", "Lumora Demo Studio", "2",
  "Springe von Wolke zu Wolke bis zur Burg im Himmel. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("GAME BOY COLOR", "GB", "lumora-test.gbc", "Taschenzoo", "#065f46", "#fde047", 4, "2026", "Simulation", "Lumora Demo Studio", "1",
  "Kümmere dich um zwanzig kleine Tiere in deiner Hosentasche. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("GAME BOY COLOR", "GB", "lumora-test.gbc", "Blockfall", "#1e1b4b", "#f472b6", 1, "2026", "Puzzle", "Lumora Demo Studio", "1–2",
  "Fallende Blöcke, wachsende Türme und ein Rhythmus, der nicht loslässt. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("NES", "NES", "lumora-test.nes", "Ritter Rudi", "#78350f", "#fcd34d", 3, "2026", "Abenteuer", "Lumora Demo Studio", "1",
  "Ein kleiner Ritter, ein großer Drache und viel zu viele Treppen. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("NES", "NES", "lumora-test.nes", "Pixel Pilot", "#164e63", "#67e8f9", 0, "2026", "Shooter", "Lumora Demo Studio", "2",
  "Fliege durch acht Welten aus Pixeln und Sternenstaub. Fiktives Demo-Spiel für die Lumora-Projektseite."),
 ("MASTER SYSTEM", "SMS", "lumora-test.sms", "Küstenkurier", "#134e4a", "#5eead4", 2, "2026", "Action", "Lumora Demo Studio", "1",
  "Liefere Pakete entlang der Küste, bevor die Flut kommt. Fiktives Demo-Spiel für die Lumora-Projektseite."),
]

DEMO = " Fictional demo game for the Lumora project page."
EN = {  # deutscher Name → (Name, Genre, Beschreibung)
 "Neon Drift": ("Neon Drift", "Racing", "Neon Drift sends you through a city of light on glowing gliders. Every corner charges your boost, every shortcut saves seconds." + DEMO),
 "Pixel Tempel": ("Pixel Temple", "Adventure", "An abandoned temple, seven puzzle chambers and a crystal that stops time. Pixel Temple is a fictional demo game – it shows how Lumora displays covers, info and descriptions."),
 "Sternenfänger": ("Star Catcher", "Action", "Catch falling stars before they reach the ocean." + DEMO),
 "Turbo Taube": ("Turbo Pigeon", "Platformer", "The fastest pigeon in town saves the farmers' market." + DEMO),
 "Wellenreiter": ("Wave Rider", "Sports", "Surf the waves of the PSP menu." + DEMO),
 "Kristallhöhle": ("Crystal Cave", "Puzzle", "Push crystals around until the light finds the exit." + DEMO),
 "Mondlicht Saga": ("Moonlight Saga", "Role-playing", "A moon shard, four companions and a map full of secrets." + DEMO),
 "Raketen-Rallye": ("Rocket Rally", "Racing", "Races on asteroids with gravity jumps." + DEMO),
 "Wolkenburg": ("Cloud Castle", "Platformer", "Jump from cloud to cloud up to the castle in the sky." + DEMO),
 "Taschenzoo": ("Pocket Zoo", "Simulation", "Look after twenty little animals in your pocket." + DEMO),
 "Blockfall": ("Blockfall", "Puzzle", "Falling blocks, growing towers and a rhythm that won't let go." + DEMO),
 "Ritter Rudi": ("Sir Rudy", "Adventure", "A small knight, a big dragon and far too many stairs." + DEMO),
 "Pixel Pilot": ("Pixel Pilot", "Shooter", "Fly through eight worlds of pixels and stardust." + DEMO),
 "Küstenkurier": ("Coast Courier", "Action", "Deliver parcels along the coast before the tide comes in." + DEMO),
}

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
    publisher, source = "Lumora-Projekt", "Lumora-Projekt (Demo)"
    if LANG == "en":
        name, genre, desc = EN[name]
        publisher, source = "Lumora Project", "Lumora Project (demo)"
    rdir, mdir, cdir = (MS / "LUMORA" / d / sid for d in ("ROMS", "META", "COVERS"))
    for d in (rdir, mdir, cdir):
        d.mkdir(parents=True, exist_ok=True)
    dst = rdir / f"{name}{pathlib.Path(rom).suffix}"
    shutil.copy(ROOT / "tests/roms" / rom, dst)
    render(name, sysname, c1, c2, motif, cdir / f"{name}.png")
    (mdir / f"{name}.txt").write_text(
        f"title={name}\nyear={year}\ngenre={genre}\ndeveloper={dev}\npublisher={publisher}\nplayers={players}\n"
        f"description={desc}\ndescription_source={source}\ndescription_license=CC BY-SA 4.0\n", encoding="utf-8")
    history.append(f"{sid}\tms0:/LUMORA/ROMS/{sid}/{dst.name}")
recent = [h for h in history if "/GBA/" in h][:2] + [h for h in history if "/GBA/" not in h][::3][:3]
(MS / "LUMORA" / "history.txt").write_text("\n".join(recent) + "\n", encoding="utf-8")
(MS / "LUMORA" / "favorites.txt").write_text("\n".join(history[i] for i in (0, 1, 6, 9, 11)) + "\n", encoding="utf-8")
sys.path.insert(0, str(ROOT / "tools/lumora-sync"))
import lumora_sync   # noqa: E402  Suchdatei, damit die Suche auch Beschreibungen findet
lumora_sync.write_search_index(MS / "LUMORA")
print("Demo-Inhalte:", len(history))
