<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/brand/lumora-logo-dark.svg">
    <img src="assets/brand/lumora-logo-light.svg" alt="Lumora" width="420">
  </picture>
</p>

<p align="center"><b>Die PSP-Bibliothek, die sich so gut anfühlt wie die Konsole selbst.</b><br>
Open-Source-Emulator-Frontend auf Basis von PPSSPP – Spiele hineinziehen, fertig.</p>

<p align="center">
  <img alt="Status" src="https://img.shields.io/badge/status-Konzeptphase-8B5CF6">
  <img alt="Lizenz" src="https://img.shields.io/badge/lizenz-GPL--3.0--or--later-38E1FF">
  <img alt="Kern" src="https://img.shields.io/badge/kern-PPSSPP%201.20-F472B6">
</p>

![Bibliothek](docs/screenshots/library.png)

## Idee

Es gibt im Grunde einen herausragenden PSP-Emulator: [PPSSPP](https://github.com/hrydgard/ppsspp). Was fehlt, ist eine Bibliothek, die so einfach und schön ist wie das Original-XMB – ohne Ordner-Gefummel, kryptische Dateinamen oder Einstellungs-Dschungel.

**Lumora vereint**

- die **beste Emulation** (PPSSPP, optional JPCSP als Zweitkern),
- die **besten Frontend-Ideen** (LaunchBox, Playnite, ES-DE, XMB),
- und **automatische Spielinformationen** aus offenen Quellen.

## Geplante Funktionen

| | |
|---|---|
| 🎮 **Spiele hineinziehen** | ISO, CSO, CHD, PBP, ELF, ZIP, 7z – Erkennung per `PARAM.SFO` und Redump-Prüfsumme, auch bei falschen Dateinamen |
| 🖼️ **Automatische Metadaten** | Offline aus dem Spiel selbst (Symbol, Hintergrund, Musik), online aus libretro-thumbnails, ScreenScraper, IGDB, RetroAchievements |
| 💾 **Weiterspielen** | Speicherstände mit Vorschaubild direkt in der Bibliothek |
| 🏆 **Erfolge** | RetroAchievements-Integration |
| 📦 **Platz sparen** | Verlustfreie Umwandlung nach CHD |
| 🕹️ **Alle PSP-Modelle** | PSP-1000, 2000, 3000, Go und Street wählbar |

## Mockup

Interaktives UI-Mockup: [`mockup/index.html`](mockup/index.html) – einfach im Browser öffnen.

| Spieldetails | Spiele hinzufügen |
|---|---|
| ![Detail](docs/screenshots/detail.png) | ![Import](docs/screenshots/import.png) |
| **Konsole & Kern** | **Metadaten-Quellen** |
| ![Konsole](docs/screenshots/console.png) | ![Quellen](docs/screenshots/sources.png) |

## Stand & offene Entscheidungen

Das Projekt ist in der Konzeptphase. Die Recherche zu Emulatoren, ROM-Handhabung und Metadaten-Quellen steht in **[docs/RESEARCH.md](docs/RESEARCH.md)**.

Offen:

1. **Emulationskern-Architektur:** PPSSPP als libretro-Kern (empfohlen), PPSSPP-Fork oder Launcher für PPSSPP-Standalone – plus optional JPCSP.
2. **UI-Technologie:** Qt 6/QML, Tauri 2 oder Flutter.

## Projektstruktur

```
assets/brand/        Logo, Wortmarke, App-Symbol (SVG)
assets/consoles/     Illustrationen der PSP-Modelle (SVG, eigene Arbeit)
assets/third-party/  Fremdlogos mit Quellen- und Markenhinweis
docs/                Recherche, Screenshots
mockup/              Interaktives HTML-Mockup
tools/               Generatoren für Logo und Konsolen-Grafiken
```

## Lizenz & Rechtliches

- Quellcode: [GPL-3.0-or-later](LICENSE) – kompatibel mit PPSSPP (GPL-2.0-or-later) und JPCSP (GPL-3.0).
- Eigene Grafiken (`assets/brand`, `assets/consoles`): [CC BY-SA 4.0](assets/LICENSE.md).
- „PlayStation“, „PSP“ und die zugehörigen Logos sind Marken von Sony Interactive Entertainment. Lumora steht in keiner Verbindung zu Sony.
- Lumora enthält keine Spiele und keine Firmware. Bitte nur eigene Sicherungskopien verwenden.
