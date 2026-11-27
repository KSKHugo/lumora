<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/brand/lumora-logo-dark.svg">
    <img src="assets/brand/lumora-logo-light.svg" alt="Lumora" width="420">
  </picture>
</p>

<p align="center"><b>Ein Menü für alles auf deiner PSP.</b><br>
GBA, Game Boy, SNES, NES, Mega Drive, Neo Geo, PC Engine & mehr – plus deine PSP- und PS1-Spiele vom Memory Stick. Mit Covern, Beschreibungen und einheitlicher Bedienung.</p>

<p align="center">
  <img alt="Status" src="https://img.shields.io/badge/status-Konzeptphase-8B5CF6">
  <img alt="Plattform" src="https://img.shields.io/badge/plattform-PSP%20Homebrew-38E1FF">
  <img alt="CFW" src="https://img.shields.io/badge/ben%C3%B6tigt-ARK--5%20CFW-F472B6">
</p>

![Startbildschirm](docs/screenshots/view1.png)

## Idee

Auf der PSP gibt es für fast jede klassische Konsole einen guten Emulator – aber jeden einzeln, mit eigenem Menü, eigener Ordnerstruktur und ohne Cover. **Lumora** fasst sie unter einer Oberfläche im Stil des PSP-XMB zusammen:

- **Ein Startbildschirm** für alle Systeme, mit „Weiterspielen“ über alle Konsolen hinweg
- **Die besten PSP-Emulatoren** je System (gpSP, Gambatte, Snes9x 2005, PicoDrive, NJEMU, RACE, Beetle …)
- **Ein Pause-Menü** mit Spielständen und Vorschaubildern – gleich für jedes System
- **PSP- und PS1-Spiele vom Memory Stick** mit Symbol, Hintergrund und Musik direkt aus den Spieldateien
- **Lumora Sync** für Mac/PC: ROMs hineinziehen, fertig – Erkennung, Sortierung, Cover und Texte passieren automatisch

## Unterstützte Systeme (geplant)

| | | | |
|---|---|---|---|
| Game Boy Advance | Game Boy / Color | NES | Super Nintendo |
| Mega Drive / Genesis | Master System | Game Gear | Neo Geo (MVS/AES/CD) |
| Neo Geo Pocket | PC Engine | WonderSwan | Atari Lynx / 2600 |
| PSP (ISO/CSO/PSN) | PlayStation 1 (POPS) | | |

## Mockup

Interaktives Mockup der PSP-Oberfläche in Originalauflösung (480 × 272): [`mockup/index.html`](mockup/index.html). Bedienung mit Pfeiltasten, Enter (✕), Esc (◯) und Leertaste (START).

| Spieleliste | Spieldetails |
|---|---|
| ![Spieleliste](docs/screenshots/view2.png) | ![Details](docs/screenshots/view3.png) |
| **PSP-Spiele vom Memory Stick** | **Pause-Menü** |
| ![Memory Stick](docs/screenshots/view4.png) | ![Pause](docs/screenshots/view5.png) |
| **Einstellungen** | **Lumora Sync (Mac/PC)** |
| ![Einstellungen](docs/screenshots/view6.png) | ![Sync](docs/screenshots/view7.png) |

## Stand & offene Entscheidungen

Konzeptphase. Die Recherche zu Emulatoren, Lizenzen, Custom Firmware und Metadaten steht in **[docs/RESEARCH.md](docs/RESEARCH.md)**.

Offen:
1. **Architektur:** eigene libretro-Hülle (empfohlen), Starter für fertige PSP-Emulatoren oder Oberfläche für RetroArch PSP
2. **Emulator je System**, wo mehrere in Frage kommen (GBA, NES, SMS/GG, Neo Geo)
3. **Lizenz der Lumora-Hülle:** MIT (nötig für Snes9x/PicoDrive) oder GPL-3.0
4. **Metadaten:** Lumora Sync, WLAN direkt auf der PSP oder beides

## Voraussetzungen

- PSP (alle Modelle; PSP-1000 mit 32 MB RAM eingeschränkt) mit Custom Firmware **ARK-5**
- Zum Bauen: [pspdev](https://github.com/pspdev/pspdev)-Toolchain mit PSPSDK und psp-cfw-sdk

## Projektstruktur

```
assets/brand/        Logo, Wortmarke, App-Symbol (SVG)
assets/consoles/     Illustrationen der PSP-Modelle (SVG, eigene Arbeit)
assets/third-party/  Logos der Systeme (Wikimedia Commons) mit Quellen- und Markenhinweis
docs/                Recherche, Screenshots
mockup/              Interaktives HTML-Mockup
tools/               Generatoren für Logo und Grafiken, Logo-Übersicht
```

## Rechtliches

- Quellcode: derzeit [GPL-3.0-or-later](LICENSE) – Lizenz der Emulator-Hülle wird noch entschieden (siehe RESEARCH.md, Abschnitt 4).
- Eigene Grafiken (`assets/brand`, `assets/consoles`): [CC BY-SA 4.0](assets/LICENSE.md).
- Alle Konsolennamen und -logos sind Marken ihrer Inhaber (Sony, Nintendo, SEGA, SNK, NEC/Konami, Bandai, Atari). Sie werden nur beschreibend verwendet. Lumora steht mit keinem dieser Unternehmen in Verbindung.
- Lumora enthält keine Spiele, keine BIOS-Dateien und keine Firmware.
