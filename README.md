<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/brand/lumora-logo-dark.svg">
    <img src="assets/brand/lumora-logo-light.svg" alt="Lumora" width="420">
  </picture>
</p>

<p align="center"><b>Ein Menü für alles auf deiner PSP.</b><br>
GBA, Game Boy, SNES, NES, Mega Drive, PC Engine & mehr – plus deine PSP- und PS1-Spiele vom Memory Stick. Mit Covern, Beschreibungen und einheitlicher Bedienung.</p>

<p align="center"><a href="https://kskhugo.github.io/lumora/"><b>→ Projektseite</b></a></p>

<p align="center">
  <img alt="Status" src="https://img.shields.io/badge/status-Konzeptphase-8B5CF6">
  <img alt="Plattform" src="https://img.shields.io/badge/plattform-PSP%20Homebrew-38E1FF">
  <img alt="CFW" src="https://img.shields.io/badge/ben%C3%B6tigt-ARK--5%20CFW-F472B6">
</p>

![Lumora-Startbildschirm in PPSSPP](docs/screenshots/psp-start.jpg)

## Idee

Auf der PSP gibt es für fast jede klassische Konsole einen guten Emulator – aber jeden einzeln, mit eigenem Menü, eigener Ordnerstruktur und ohne Cover. **Lumora** fasst sie unter einer Oberfläche im Stil des PSP-XMB zusammen:

- **Ein Startbildschirm** für alle Systeme, mit „Weiterspielen“ über alle Konsolen hinweg
- **Die besten PSP-Emulatoren** je System (gpSP, Gambatte, Snes9x 2005, PicoDrive, RACE, Beetle …)
- **Ein Pause-Menü** mit Spielständen und Vorschaubildern – gleich für jedes System
- **PSP- und PS1-Spiele vom Memory Stick** mit Symbol, Hintergrund und Musik direkt aus den Spieldateien
- **Lumora Sync** für Mac/PC: ROMs hineinziehen, fertig – Erkennung, Sortierung, Cover und Texte passieren automatisch

## Unterstützte Systeme (geplant)

| | | | |
|---|---|---|---|
| Game Boy Advance | Game Boy / Color | NES | Super Nintendo |
| Mega Drive / Genesis | Master System | Game Gear | Neo Geo Pocket |
| PC Engine | WonderSwan | Atari Lynx | Atari 2600 (geplant) |
| PSP (ISO/CSO/PSN) | PlayStation 1 (POPS) | | |

## Screenshots

Echte Aufnahmen aus PPSSPP mit erfundenen Demo-Spielen.

| Spieleliste | Spieldetails |
|---|---|
| ![Spieleliste](docs/screenshots/list.jpg) | ![Details](docs/screenshots/detail.jpg) |
| **Blade-Ansicht** | **Suche über alle Systeme** |
| ![Blades](docs/screenshots/blades.jpg) | ![Suche](docs/screenshots/search.jpg) |
| **PSP-Spiele vom Memory Stick** | **Pause-Menü** |
| ![Memory Stick](docs/screenshots/psp.jpg) | ![Pause](docs/screenshots/pause.jpg) |

Das ursprüngliche interaktive Mockup der Oberfläche (480 × 272) liegt in [`mockup/index.html`](mockup/index.html). Bedienung mit Pfeiltasten, Enter (✕), Esc (◯) und Leertaste (START).

## Stand

**Version 0.9.3** ([Releases](https://github.com/KSKHugo/lumora/releases)). Architektur A ist gewählt: eine eigene Lumora-Hülle um libretro-Emulatoren, eine EBOOT pro System.

Fertig:
- **Startbildschirm** im XMB-Stil: Systeme mit Logos, Spielezahl, „Zuletzt gespielt“, ROM-Listen
- **Lumora Sync** (Mac/PC) mit Oberfläche: Spiele per Drag & Drop einsortieren, Lumora installieren, Spielstände sichern
- **Cover, Spielinfos & Beschreibungen** über Lumora Sync: Erkennung per Prüfsumme, Box-Cover, Jahr, Genre, Entwickler, Spielerzahl, Beschreibung aus der Wikipedia (deutsch, sonst englisch); Detailansicht auf der PSP
- **PSP-Spiele vom Memory Stick**: ISO, CSO und EBOOTs (PSP, PS1, Homebrew) mit Titel, Game-ID, Symbol und Hintergrundbild direkt aus den Dateien; Start über ARK-5
- **9 Emulator-Kerne** mit eigener Lumora-Hülle: GBA (gpSP), Game Boy/Color (Gambatte), NES (FCEUmm), SNES (Snes9x 2005), Mega Drive/Master System/Game Gear (PicoDrive), Neo Geo Pocket (RACE), PC Engine (Beetle PCE Fast), WonderSwan (Beetle WonderSwan), Atari Lynx (Handy)
- Pause-Menü mit 10 Spielstand-Slots, Bildformat und Filter; Rückkehr zum Startbildschirm
- In PPSSPP 1.20.4 geprüft: Startbildschirm → Kern → Spiel → zurück; Speichern/Laden in GBA, GB, NES und Master System
- Eigene Schrift (Inter, für Japanisch Noto Sans JP, eingebettet) – unabhängig von den PSP-Systemschriften
- Oberfläche auf Deutsch, Englisch, Spanisch, Französisch und Japanisch (folgt der Systemsprache)
- Favoritenliste über alle Systeme, optionaler Autostart beim Einschalten (ARK-5)
- Suche über alle Systeme mit Bildschirmtastatur (SELECT, in allen Ansichten), Treffer schon beim Tippen – auch in Titel, Genre, Studio und Beschreibung (Suchdatei von Lumora Sync)
- Zweite Ansicht „Blades“: jedes System ein eigenes Blatt mit Spieleliste und Cover, L/R wechselt mit Wischklang (abschaltbar unter „Klänge“)
- Tempo auf der PSP: Grafikchip zeichnet parallel zum Kern, 50-Hz-Spiele im richtigen Tempo, Ton folgt dem 59,94-Hz-Bildschirmtakt, Neo Geo Pocket (RACE, eigener Patch) rund ein Drittel schneller, SNES (eigener Patch) mit schnellerem Zeichnen und genauerem Klang
- Lumora Sync: schnelles Kopieren auch großer Sammlungen (Prüfsummen-Cache statt Zurücklesen), Cover parallel, Beschreibungen gebündelt; „Problem melden“ verpackt die PSP-Protokolle anonymisiert als ZIP

| ROM-Liste | PSP-Spiele vom Memory Stick |
|---|---|
| ![ROM-Liste](docs/screenshots/psp-romliste.jpg) | ![PSP-Spiele](docs/screenshots/psp-memorystick.jpg) |

![Lumora Sync](docs/screenshots/sync.jpg)

Als Nächstes:
- Tests auf weiteren PSP-Modellen (1000/Go/Street) vor Version 1.0
- Atari 2600; Neo Geo frühestens in einer späteren Version (siehe docs/RESEARCH.md)
- Spielstand-Vorschaubilder, Einstellungen pro Spiel, Kern-Optionen
- ScreenScraper-Anbindung mit echtem Konto testen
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
src/                 Lumora (C): launcher/ (Startbildschirm), core/ (libretro-Hülle), platform/, ui/
third_party/cores/   Emulator-Kerne als Git-Submodule (9 Kerne)
assets/eboot/        ICON0/PIC1 für das PSP-Menü
tools/               Generatoren für Logo und Grafiken, Logo-Übersicht
```

## Rechtliches

- Lumora-Hülle: [MIT](LICENSE). Jeder Emulator-Kern in `third_party/cores/` behält seine eigene Lizenz; eine fertige EBOOT steht unter der Lizenz ihres Kerns.
- Eigene Grafiken (`assets/brand`, `assets/consoles`): [CC BY-SA 4.0](assets/LICENSE.md).
- Alle Konsolennamen und -logos sind Marken ihrer Inhaber (Sony, Nintendo, SEGA, SNK, NEC/Konami, Bandai, Atari). Sie werden nur beschreibend verwendet. Lumora steht mit keinem dieser Unternehmen in Verbindung.
- Lumora enthält keine Spiele, keine BIOS-Dateien und keine Firmware.
