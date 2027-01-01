<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/brand/lumora-logo-dark.svg">
    <img src="assets/brand/lumora-logo-light.svg" alt="Lumora" width="420">
  </picture>
</p>

<p align="center"><b>One menu for everything on your PSP.</b><br>
GBA, Game Boy, SNES, NES, Mega Drive, PC Engine & more – plus the PSP and PS1 games on your Memory Stick. With box art, descriptions and the same controls everywhere.</p>

<p align="center"><a href="https://kskhugo.github.io/lumora/"><b>→ Project page</b></a></p>

<p align="center"><b>English</b> · <a href="README.de.md">Deutsch</a></p>

<p align="center">
  <img alt="Version" src="https://img.shields.io/github/v/release/KSKHugo/lumora?label=version&color=8B5CF6">
  <img alt="Platform" src="https://img.shields.io/badge/platform-PSP%20homebrew-38E1FF">
  <img alt="CFW" src="https://img.shields.io/badge/requires-ARK--5%20CFW-F472B6">
</p>

![Lumora home screen in PPSSPP](site/img/en/start-1200.jpg)

## Idea

The PSP has a good emulator for almost every classic console – but each one comes on its own, with its own menu, its own folder structure and no box art. **Lumora** brings them together under one interface in the style of the PSP's XMB:

- **One home screen** for all systems, with recently played games across all consoles
- **The best PSP emulators** for each system (gpSP, Gambatte, Snes9x 2005, PicoDrive, RACE, Beetle …)
- **One pause menu** with save states – the same for every system
- **PSP and PS1 games from the Memory Stick** with icon and background straight from the game files
- **Lumora Sync** for Mac/PC: drag in your ROMs, done – detection, sorting, box art and descriptions happen automatically

## Supported systems

| | | | |
|---|---|---|---|
| Game Boy Advance | Game Boy / Color | NES | Super Nintendo |
| Mega Drive / Genesis | Master System | Game Gear | Neo Geo Pocket |
| PC Engine | WonderSwan | Atari Lynx | Atari 2600 (planned) |
| PSP (ISO/CSO/PSN) | PlayStation 1 (POPS) | | |

## Screenshots

Real captures from PPSSPP with made-up demo games.

| Game list | Game details |
|---|---|
| ![Game list](site/img/en/list-1200.jpg) | ![Details](site/img/en/detail-1200.jpg) |
| **Blade view** | **Search across all systems** |
| ![Blades](site/img/en/blades-1200.jpg) | ![Search](site/img/en/search-1200.jpg) |
| **PSP games from the Memory Stick** | **Pause menu** |
| ![Memory Stick](site/img/en/psp-1200.jpg) | ![Pause](site/img/en/pause-1200.jpg) |

The original interactive mockup of the interface (480 × 272, in German) is in [`mockup/index.html`](mockup/index.html). Use the arrow keys, Enter (✕), Esc (◯) and the space bar (START).

## Status

**Version 0.9.3** ([Releases](https://github.com/KSKHugo/lumora/releases)). Lumora is its own shell around libretro emulators, with one EBOOT per system.

Done:
- **Home screen** in the XMB style: systems with logos, game counts, recently played games, ROM lists
- **Lumora Sync** (Mac/PC) with a graphical interface: sort in games via drag & drop, install Lumora, back up saves
- **Box art, game info & descriptions** via Lumora Sync: detection by checksum, box art, year, genre, developer, number of players, description from Wikipedia; details view on the PSP
- **PSP games from the Memory Stick**: ISO, CSO and EBOOTs (PSP, PS1, homebrew) with title, game ID, icon and background image straight from the files; launched via ARK-5
- **9 emulator cores** in Lumora's own shell: GBA (gpSP), Game Boy/Color (Gambatte), NES (FCEUmm), SNES (Snes9x 2005), Mega Drive/Master System/Game Gear (PicoDrive), Neo Geo Pocket (RACE), PC Engine (Beetle PCE Fast), WonderSwan (Beetle WonderSwan), Atari Lynx (Handy)
- Pause menu with 10 save state slots, aspect ratio and filter; return to the home screen
- Tested on a real PSP and in PPSSPP 1.20.4: home screen → core → game → back; saving/loading in GBA, GB, NES and Master System
- Own font (Inter, with Noto Sans JP for Japanese, embedded) – independent of the PSP system fonts
- Interface in English, German, Spanish, French and Japanese (follows the system language)
- Favorites list across all systems, optional autostart when the PSP turns on (ARK-5)
- Search across all systems with an on-screen keyboard (SELECT, in all views), with matches as you type – also in titles, genres, studios and descriptions (search file from Lumora Sync)
- Second view "Blades": every system gets its own sheet with a game list and box art, L/R switches with a swoosh (can be turned off under "Sounds")
- Speed on the PSP: the graphics chip draws in parallel with the core, 50 Hz games run at the correct speed, audio follows the screen's 59.94 Hz refresh rate, Neo Geo Pocket (RACE, custom patch) is about a third faster, SNES (custom patch) has faster drawing and more accurate sound
- Lumora Sync: fast copying even for large collections (checksum cache instead of reading back), box art in parallel, descriptions in batches; "Report a problem" packs the PSP logs into an anonymized ZIP

![Lumora Sync](docs/screenshots/en/sync.jpg)

Next:
- Tests on more PSP models (1000/Go/Street) before version 1.0
- Atari 2600; Neo Geo in a later version at the earliest (see docs/RESEARCH.md)
- Save state previews, per-game settings, core options
- Test the ScreenScraper connection with a real account

Building and installing: **[docs/BUILD.md](docs/BUILD.md)** · Research: **[docs/RESEARCH.md](docs/RESEARCH.md)** (both in German)

## Requirements

- PSP (all models; PSP-1000 with 32 MB RAM has limitations) with **ARK-5** custom firmware
- For building: the [pspdev](https://github.com/pspdev/pspdev) toolchain with PSPSDK and psp-cfw-sdk

## Project structure

```
assets/brand/        Logo, wordmark, app icon (SVG)
assets/consoles/     Illustrations of the PSP models (SVG, own work)
assets/third-party/  System logos (Wikimedia Commons) with source and trademark notes
docs/                Research, screenshots
mockup/              Interactive HTML mockup
src/                 Lumora (C): launcher/ (home screen), core/ (libretro shell), platform/, ui/
third_party/cores/   Emulator cores as Git submodules (9 cores)
assets/eboot/        ICON0/PIC1 for the PSP menu
tools/               Lumora Sync, release script, generators for logo and graphics
```

## Legal

- Lumora shell: [MIT](LICENSE). Every emulator core in `third_party/cores/` keeps its own license; a finished EBOOT is covered by the license of its core.
- Own graphics (`assets/brand`, `assets/consoles`): [CC BY-SA 4.0](assets/LICENSE.md).
- All console names and logos are trademarks of their respective owners (Sony, Nintendo, SEGA, SNK, NEC/Konami, Bandai, Atari). They are used for description only. Lumora is not affiliated with any of these companies.
- Lumora contains no games, no BIOS files and no firmware.
