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

Ergebnis – eine EBOOT pro Kern:

| Ordner | System | ROM-Ordner auf der PSP | Kern (Lizenz) |
|---|---|---|---|
| `build/LUMORA_GBA` | Game Boy Advance | `ROMS/GBA` | gpSP (GPL-2.0) |
| `build/LUMORA_GB` | Game Boy / Color | `ROMS/GB` | Gambatte (GPL-2.0) |
| `build/LUMORA_NES` | NES / Famicom | `ROMS/NES` | FCEUmm (GPL-2.0) |
| `build/LUMORA_SNES` | Super Nintendo | `ROMS/SNES` | Snes9x 2005 (nicht-kommerziell) |
| `build/LUMORA_SEGA` | Mega Drive, Master System, Game Gear | `ROMS/MD`, `ROMS/SMS`, `ROMS/GG` | PicoDrive (nicht-kommerziell) |
| `build/LUMORA_NGP` | Neo Geo Pocket (Color) | `ROMS/NGP` | RACE (GPL-2.0) |
| `build/LUMORA_PCE` | PC Engine / TurboGrafx-16 | `ROMS/PCE` | Beetle PCE Fast (GPL-2.0) |
| `build/LUMORA_WS` | WonderSwan / Color | `ROMS/WS` | Beetle WonderSwan (GPL-2.0) |
| `build/LUMORA_LYNX` | Atari Lynx | `ROMS/LYNX` | Handy (zlib) |

Hinweis: EBOOTs mit Snes9x 2005 oder PicoDrive dürfen wegen der Kern-Lizenz nur nicht-kommerziell weitergegeben werden.

Die Kerne liegen als Git-Submodule unter `third_party/cores/` und werden beim ersten Build automatisch mit ihrem eigenen Makefile (`platform=psp1`) übersetzt.

## Auf die PSP kopieren

Memory Stick am Computer anschließen (USB-Modus der PSP) und:

```
ms0:/PSP/GAME/LUMORA_<SYSTEM>/EBOOT.PBP  ← build/LUMORA_<SYSTEM>/EBOOT.PBP
ms0:/LUMORA/ROMS/<ORDNER>/               ← Spiele des Systems (siehe Tabelle)
ms0:/LUMORA/BIOS/                        ← optionale BIOS-Dateien (z. B. gba_bios.bin, lynxboot.img)
```

Die Ordner unter `ms0:/LUMORA/` legt Lumora beim ersten Start selbst an. Benötigt wird eine Custom Firmware (z. B. ARK-5).

## Bedienung

| Taste | Funktion |
|---|---|
| ✕ / ◯ / □ / △ | B / A / Y / X des emulierten Systems |
| SELECT + START gleichzeitig | Pause-Menü: Spielstand speichern/laden (10 Slots), Bildformat, Filter, Neustart, Beenden |
| HOME | Lumora beenden (Batteriespeicher wird vorher gesichert) |

Spielstände und Batteriespeicher liegen in `ms0:/LUMORA/SAVES/<SYSTEM>/`, ein Protokoll in `ms0:/LUMORA/lumora.log`.

## Testen in PPSSPP (macOS)

```bash
brew install --cask ppsspp-emulator
```

```bash
tools/run-ppsspp.sh GB selftest
```

`tools/run-ppsspp.sh <SYSTEM> [autostart|selftest]` erzeugt die eigenen Test-ROMs (`tests/roms/`: GBA, GB/GBC, NES, Master System – Farbwechsel, Ton, Taste A/1 ändert die Farbe), legt sie auf den PPSSPP-Memory-Stick (`~/.config/ppsspp`) und startet die EBOOT. Für SNES, NGP, PCE, WS und LYNX gibt es noch keine Test-ROM; dort öffnet sich die ROM-Auswahl.

- `autostart`: startet die Test-ROM direkt.
- `selftest`: drückt simuliert SELECT + START, speichert in Slot 0 und lädt wieder. Ergebnis in `~/.config/ppsspp/LUMORA/lumora.log`.

Steuerung in PPSSPP (Standard): Pfeiltasten, **Y** = ✕, **X** = ◯, **A** = □, **S** = △, Leertaste = START, Enter = SELECT, Q/W = L/R.

Hinweis: Lumora bringt eine eigene Schrift mit (Inter, eingebettet), weil PPSSPP die PSP-Systemschriften aus `flash0:` nicht bereitstellt.
