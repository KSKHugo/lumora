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

Ergebnis – eine EBOOT pro System:

| Ordner | System | Kern |
|---|---|---|
| `build/LUMORA_GBA/EBOOT.PBP` | Game Boy Advance | gpSP (GPL-2.0) |
| `build/LUMORA_GB/EBOOT.PBP` | Game Boy / Color | Gambatte (GPL-2.0) |

Die Kerne liegen als Git-Submodule unter `third_party/cores/` und werden beim ersten Build automatisch mit ihrem eigenen Makefile (`platform=psp1`) übersetzt.

## Auf die PSP kopieren

Memory Stick am Computer anschließen (USB-Modus der PSP) und:

```
ms0:/PSP/GAME/LUMORA_GBA/EBOOT.PBP     ← build/LUMORA_GBA/EBOOT.PBP
ms0:/PSP/GAME/LUMORA_GB/EBOOT.PBP      ← build/LUMORA_GB/EBOOT.PBP
ms0:/LUMORA/ROMS/GBA/                  ← GBA-Spiele (.gba)
ms0:/LUMORA/ROMS/GB/                   ← Game-Boy-Spiele (.gb, .gbc)
ms0:/LUMORA/BIOS/gba_bios.bin          ← optional; sonst nutzt gpSP sein freies Ersatz-BIOS
```

Die Ordner unter `ms0:/LUMORA/` legt Lumora beim ersten Start selbst an. Benötigt wird eine Custom Firmware (z. B. ARK-5).

## Bedienung

| Taste | Funktion |
|---|---|
| ✕ / ◯ / □ / △ | B / A / Y / X des emulierten Systems |
| SELECT + START gleichzeitig | Pause-Menü: Spielstand speichern/laden (10 Slots), Bildformat, Filter, Neustart, Beenden |
| HOME | Lumora beenden (Batteriespeicher wird vorher gesichert) |

Spielstände und Batteriespeicher liegen in `ms0:/LUMORA/SAVES/<SYSTEM>/`, ein Protokoll in `ms0:/LUMORA/lumora.log`.
