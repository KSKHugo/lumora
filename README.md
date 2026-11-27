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

## Stand

**Version 0.1 (in Entwicklung).** Architektur A ist gewählt: eine eigene Lumora-Hülle um libretro-Emulatoren, eine EBOOT pro System.

Fertig:
- Hülle für libretro-Kerne: Grafik über die PSP-GPU, Ton mit Ratenanpassung, Tasten, Batteriespeicher
- ROM-Auswahl, Pause-Menü mit 10 Spielstand-Slots, Bildformat und Filter, Standbild als Hintergrund
- **9 Kerne** als eigene EBOOTs: GBA (gpSP), Game Boy/Color (Gambatte), NES (FCEUmm), SNES (Snes9x 2005), Sega Mega Drive/Master System/Game Gear (PicoDrive), Neo Geo Pocket (RACE), PC Engine (Beetle PCE Fast), WonderSwan (Beetle WonderSwan), Atari Lynx (Handy)
- In PPSSPP 1.20.4 geprüft: alle 9 starten; GBA, GB, NES und Master System spielen eigene Test-ROMs, Speichern/Laden per Selbsttest bestätigt
- Eigene Schrift (Inter, eingebettet) – unabhängig von den PSP-Systemschriften

Als Nächstes:
- Test auf echter PSP-Hardware (Ton und Geschwindigkeit)
- Neo Geo (MVS/AES) über NJEMU, Atari 2600
- Spielstand-Vorschaubilder, Einstellungen pro Spiel, Kern-Optionen
- Lumora-Startbildschirm, der alle Systeme und die PSP-/PS1-Spiele vom Memory Stick listet
- Cover und Beschreibungen, Lumora Sync

Bauen und Installieren: **[docs/BUILD.md](docs/BUILD.md)** · Recherche: **[docs/RESEARCH.md](docs/RESEARCH.md)**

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
src/                 Lumora-Hülle (C): platform/ (GPU, Ton, Tasten, Dateien), core/ (libretro), ui/
third_party/cores/   Emulator-Kerne als Git-Submodule (9 Kerne)
assets/eboot/        ICON0/PIC1 für das PSP-Menü
tools/               Generatoren für Logo und Grafiken, Logo-Übersicht
```

## Rechtliches

- Lumora-Hülle: [MIT](LICENSE). Jeder Emulator-Kern in `third_party/cores/` behält seine eigene Lizenz; eine fertige EBOOT steht unter der Lizenz ihres Kerns.
- Eigene Grafiken (`assets/brand`, `assets/consoles`): [CC BY-SA 4.0](assets/LICENSE.md).
- Alle Konsolennamen und -logos sind Marken ihrer Inhaber (Sony, Nintendo, SEGA, SNK, NEC/Konami, Bandai, Atari). Sie werden nur beschreibend verwendet. Lumora steht mit keinem dieser Unternehmen in Verbindung.
- Lumora enthält keine Spiele, keine BIOS-Dateien und keine Firmware.
