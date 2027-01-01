# Lumora bauen und auf die PSP kopieren

## Voraussetzungen

- macOS oder Linux mit der [pspdev](https://github.com/pspdev/pspdev)-Toolchain (`PSPDEV` gesetzt, `$PSPDEV/bin` im `PATH`)
- CMake ≥ 3.16
- Quellcode mit Kernen auschecken:

```bash
git clone --recurse-submodules https://github.com/KSKHugo/lumora.git
```

## Bauen

```bash
psp-cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
```

Ergebnis ist ein fertiges Paket unter `build/dist/PSP/GAME/LUMORA/`:

```
LUMORA/EBOOT.PBP                ← Lumora-Startbildschirm (erscheint im PSP-Menü)
LUMORA/CORES/<SYSTEM>/EBOOT.PBP ← Emulator-Kerne (werden vom Startbildschirm gestartet)
```

| Kern-Ordner `CORES/…` | System | ROM-Ordner auf der PSP | Kern (Lizenz) |
|---|---|---|---|
| `GBA` | Game Boy Advance | `ROMS/GBA` | gpSP (GPL-2.0) |
| `GB` | Game Boy / Color | `ROMS/GB` | Gambatte (GPL-2.0) |
| `NES` | NES / Famicom | `ROMS/NES` | FCEUmm (GPL-2.0) |
| `SNES` | Super Nintendo | `ROMS/SNES` | Snes9x 2005 (nicht-kommerziell) |
| `SEGA` | Mega Drive, Master System, Game Gear | `ROMS/MD`, `ROMS/SMS`, `ROMS/GG` | PicoDrive (nicht-kommerziell) |
| `NGP` | Neo Geo Pocket (Color) | `ROMS/NGP` | RACE (GPL-2.0) |
| `PCE` | PC Engine / TurboGrafx-16 | `ROMS/PCE` | Beetle PCE Fast (GPL-2.0) |
| `WS` | WonderSwan / Color | `ROMS/WS` | Beetle WonderSwan (GPL-2.0) |
| `LYNX` | Atari Lynx | `ROMS/LYNX` | Handy (zlib) |

Hinweis: EBOOTs mit Snes9x 2005 oder PicoDrive dürfen wegen der Kern-Lizenz nur nicht-kommerziell weitergegeben werden.

Die Kerne liegen als Git-Submodule unter `third_party/cores/` und werden beim ersten Build automatisch mit ihrem eigenen Makefile (`platform=psp1`) übersetzt.

## Auf die PSP kopieren

Memory Stick am Computer anschließen (USB-Modus der PSP) und:

```
ms0:/PSP/GAME/LUMORA/        ← kompletter Ordner build/dist/PSP/GAME/LUMORA
ms0:/LUMORA/ROMS/<ORDNER>/   ← Spiele der Systeme (siehe Tabelle)
ms0:/LUMORA/BIOS/            ← optionale BIOS-Dateien (z. B. gba_bios.bin, lynxboot.img)
ms0:/ISO/                    ← PSP-Spiele als ISO oder CSO (auch in Unterordnern)
ms0:/PSP/GAME/…/EBOOT.PBP    ← PSN-, PS1- und Homebrew-Spiele
```

Die Ordner unter `ms0:/LUMORA/` legt Lumora beim ersten Start selbst an. Benötigt wird eine Custom Firmware (z. B. ARK-5).

## Lumora Sync – Spiele, Cover und Infos vom Computer auf die PSP

Lumora Sync läuft auf dem Mac oder PC. PSP per USB anschließen (USB-Modus) und die Oberfläche starten:

- **macOS:** Doppelklick auf `tools/lumora-sync/Lumora Sync.command` (im Release-Paket liegt stattdessen die signierte und notarisierte `Lumora Sync.app`, gebaut von `tools/lumora-sync/macos/build_app.sh`)
- **Windows:** Doppelklick auf `tools/lumora-sync/Lumora Sync.bat` (sucht `py`/`python`, öffnet sonst python.org)
- **Alle Systeme:**

```bash
python3 tools/lumora-sync/lumora_sync_gui.py
```

Die Oberfläche öffnet sich im Browser (nur lokal auf `127.0.0.1`, nicht im Netzwerk erreichbar). Sie erkennt angeschlossene PSPs und den Memory Stick von PPSSPP und bietet:

| Bereich | Funktion |
|---|---|
| **Spiele hineinziehen** | Dateien, ganze Ordner oder ZIPs ablegen. Lumora erkennt das System an der Endung bzw. bei `.bin` am Inhalt (GBA oder Mega Drive), sortiert nach `LUMORA/ROMS/<SYSTEM>`, PSP-ISOs/CSOs nach `ISO/` und BIOS-Dateien nach `LUMORA/BIOS`. Duplikate (gleiche Prüfsumme) werden übersprungen. 7z/RAR bitte vorher entpacken. |
| **Systeme** | Spiele je System und wie viele schon Infos, Cover und Texte haben |
| **Jetzt synchronisieren** | Cover, Spielinfos und Beschreibungen laden (siehe unten), mit Fortschritt und Abbrechen |
| **Lumora installieren/aktualisieren** | kopiert das gebaute Paket `build/dist/PSP/GAME/LUMORA` auf die PSP |
| **Spielstände sichern** | `LUMORA/SAVES` und `PSP/SAVEDATA` als ZIP nach `Dokumente/Lumora-Backups` |

Ohne Oberfläche (z. B. für Skripte) geht dasselbe Synchronisieren auch so:

```bash
python3 tools/lumora-sync/lumora_sync.py /Volumes/<Name des Memory Sticks>
```

### Was beim Synchronisieren passiert

Was passiert:

1. Jedes Spiel in `LUMORA/ROMS/<SYSTEM>/` wird per Prüfsumme (CRC32) in der No-Intro-Liste der [libretro-Datenbank](https://github.com/libretro/libretro-database) gesucht – der Dateiname ist egal. Klappt das nicht, hilft ein exakter No-Intro-Dateiname.
2. Titel, Jahr, Genre (auf Deutsch), Entwickler, Publisher und Spielerzahl landen in `LUMORA/META/<SYSTEM>/<Spiel>.txt`.
3. Das Box-Cover kommt aus [libretro-thumbnails](https://github.com/libretro-thumbnails) und wird auf 160 px verkleinert: `LUMORA/COVERS/<SYSTEM>/<Spiel>.png`.
4. Die **Beschreibung** kommt aus der Wikipedia – zuerst der deutsche Artikel, sonst der englische. Übernommen wird nur ein Artikel, dessen Titel genau passt und der als Spiel (nicht als Spielreihe) kategorisiert ist. Lizenz und Quelle (CC BY-SA 4.0, Link zum Artikel) werden mitgespeichert und auf der PSP angezeigt. Zeichen, die die PSP-Schrift nicht kennt (z. B. japanische Schrift), werden entfernt bzw. vereinfacht.

Optionen: `--systems GBA,SNES` (nur diese Systeme), `--force` (alles neu laden), `--no-covers` (keine Cover), `--no-texts` (keine Beschreibungen).

**ScreenScraper (optional, ungetestet):** Wer dort ein Konto hat, kann deutsche Beschreibungen von ScreenScraper bevorzugen. Dazu die Umgebungsvariablen `SS_USER` und `SS_PASSWORD` (Benutzerkonto) sowie `SS_DEVID` und `SS_DEVPASSWORD` (App-Zugang, bei ScreenScraper zu beantragen) setzen. Ohne diese Angaben wird ScreenScraper nicht abgefragt. Bereits vorhandene Daten werden übersprungen. Die Datenbanken werden eine Woche lang in `~/.cache/lumora-sync` zwischengespeichert. Benötigt nur Python 3; zum Verkleinern `sips` (macOS) oder ImageMagick.

PSP- und PS1-Spiele brauchen keinen Sync: Symbol, Hintergrund und Titel liest Lumora direkt aus den Spieldateien.

## Bedienung

**Startbildschirm**

| Taste | Funktion |
|---|---|
| ← / → | System wählen |
| ✕ | System öffnen bzw. Spiel starten |
| ↓ | „Zuletzt gespielt“ – mit ← / → wählen, ✕ startet |
| △ | in der Spieleliste: Details mit Cover, Infos und Beschreibung (↑/↓ blättert den Text) |
| L / R | in Listen seitenweise blättern; bei PSP-Spielen Kategorie PSP / PS1 / Homebrew |
| ◯ | zurück bzw. Lumora beenden |

PSP-, PS1- und Homebrew-Spiele startet Lumora über die Custom Firmware (ARK-5); ohne CFW werden sie nur angezeigt.

**Im Spiel**

| Taste | Funktion |
|---|---|
| ✕ / ◯ / □ / △ | B / A / Y / X des emulierten Systems |
| SELECT + START gleichzeitig | Pause-Menü: Spielstand speichern/laden (10 Slots), Bildformat, Filter, Neustart, zurück zu Lumora |
| HOME | Lumora beenden (Batteriespeicher wird vorher gesichert) |

Spielstände und Batteriespeicher liegen in `ms0:/LUMORA/SAVES/<KERN>/`, ein Protokoll in `ms0:/LUMORA/lumora.log`.

## Testen in PPSSPP (macOS)

```bash
brew install --cask ppsspp-emulator
```

```bash
tools/install-ppsspp.sh --reset
```

Das installiert das Paket samt eigenen Testinhalten auf den PPSSPP-Memory-Stick (`~/.config/ppsspp`) und startet Lumora:

- Test-ROMs (`tests/roms/`): GBA, GB/GBC, NES, Master System – Farbwechsel, Ton, Taste A/1 ändert die Farbe
- PSP-Testinhalte (`tests/psp/`, erzeugt mit `tools/testcontent/make_testcontent.sh`): ein ISO, ein CSO, ein PS1-artiges und ein Homebrew-EBOOT – nur zum Auflisten, nicht spielbar

Selbsttests (Dateien auf dem Memory Stick, werden nach dem Lesen gelöscht):

- `ms0:/LUMORA/launcher-selftest` – Startbildschirm: PSP-Ansicht, Kategorien, GBA-Liste, Spiel starten; mit Inhalt `detail` stattdessen Details der aktuellen Liste öffnen und Text blättern
- `ms0:/LUMORA/core-quit-after` mit einer Zahl – Kern beendet das Spiel nach so vielen Frames und kehrt zurück
- `tools/run-ppsspp.sh <SYSTEM> selftest` – Pause-Menü, Speichern und Laden in einem Kern

Steuerung in PPSSPP (Standard): Pfeiltasten, **Y** = ✕, **X** = ◯, **A** = □, **S** = △, Leertaste = START, Enter = SELECT, Q/W = L/R.

Hinweis: Lumora bringt eine eigene Schrift mit (Inter, eingebettet), weil PPSSPP die PSP-Systemschriften aus `flash0:` nicht bereitstellt.

## Release-Paket bauen

```bash
tools/release/make_release.sh
```

Baut alles neu und legt in `build/release/` ab:

| Datei | Inhalt |
|---|---|
| `lumora-<version>-psp.zip` | Ordner `PSP/` und `LUMORA/` zum Kopieren auf den Memory Stick, `Lumora Sync/` (mit Grafiken, läuft eigenständig), `LIESMICH.txt`, `LIZENZEN/` (MIT, Lizenz jedes Kerns, Schrift, Logos, Quellcode-Hinweis mit Commit jedes Kerns) |
| `lumora-<version>-source.tar.gz` | vollständiger Quellcode inklusive aller Kerne (Submodule) in genau dieser Version – erfüllt die GPL-Pflicht zur Quellcode-Bereitstellung |
| `SHA256SUMS.txt` | Prüfsummen |

Die Versionsnummer steht in `CMakeLists.txt` (`project(lumora VERSION …)`) und erscheint im PSP-Menü (PARAM.SFO), auf dem Startbildschirm und im Protokoll. Außerdem in `README.md` (Englisch), `README.de.md` (Deutsch) und `site/` anpassen.

Release-Beschreibungen liegen in `docs/releases/<version>.md`: oben Englisch, darunter dieselbe Fassung auf Deutsch, eingeklappt in `<details>`. Keine Namen echter Spiele nennen.
