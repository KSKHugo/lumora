LUMORA @VERSION@ – All-in-one emulator for the PSP
=====================================================

Lumora is a start menu for the PSP: it plays games for GBA, Game Boy (Color),
NES, SNES, Mega Drive, Master System, Game Gear, Neo Geo Pocket, PC Engine,
WonderSwan and Atari Lynx – and lists your PSP and PS1 games on the Memory Stick.
Project page: https://github.com/KSKHugo/lumora

Lumora contains NO games, no BIOS and no PSP firmware.
Please only use your own backup copies.


REQUIREMENTS
------------
- PSP with custom firmware, ARK-5 recommended. Without custom firmware the PSP
  does not run homebrew, and therefore not Lumora either. Lumora also launches
  PSP ISOs and PS1 games through the custom firmware.
- All models (PSP-1000/2000/3000/Go/Street). On the PSP-1000 (32 MB), memory can
  get tight with large GBA games.


INSTALLATION
------------
1. Connect the PSP via USB (Settings → USB Connection).
2. Copy the folders "PSP" and "LUMORA" from this package to the top level of
   the Memory Stick. Existing folders are only added to.
3. Put your games into the matching folders (see below) – or, more
   conveniently, use Lumora Sync (see below).
4. On the PSP: Game → Memory Stick → "Lumora".


WHERE DO THE GAMES GO?
----------------------
  LUMORA/ROMS/GBA     Game Boy Advance        .gba
  LUMORA/ROMS/GB      Game Boy / Color        .gb .gbc
  LUMORA/ROMS/NES     NES / Famicom           .nes .fds
  LUMORA/ROMS/SNES    Super Nintendo          .sfc .smc
  LUMORA/ROMS/MD      Mega Drive / Genesis    .md .bin .gen .smd
  LUMORA/ROMS/SMS     Master System           .sms
  LUMORA/ROMS/GG      Game Gear               .gg
  LUMORA/ROMS/NGP     Neo Geo Pocket (Color)  .ngp .ngc
  LUMORA/ROMS/PCE     PC Engine               .pce
  LUMORA/ROMS/WS      WonderSwan (Color)      .ws .wsc
  LUMORA/ROMS/LYNX    Atari Lynx              .lnx
  ISO/                PSP games               .iso .cso
  PSP/GAME/…          PSN, PS1 and homebrew EBOOTs

  LUMORA/BIOS         optional BIOS files (e.g. gba_bios.bin, lynxboot.img).
                      Without a BIOS the GBA emulator uses a free substitute BIOS.


CONTROLS
--------
Home screen:
  ←/→            choose a system; the "Favorites" tile is at the far left
  ✕              open / start game
  △              in the game list: details with cover and description
  □              in any game list: add / remove favorite
  ↓              "Recently played"
  L/R            page through; for PSP games: category PSP / PS1 / Homebrew
  START          Lumora settings (see below)
  SELECT         search all systems (also in game lists and the blade view)
  ◯              back / quit

Search:
  ✕ types the selected letter, □ deletes, △ adds a space, SELECT clears
  the field. Matches appear while you type; START (or "Show results")
  opens the list with covers, ✕ starts, △ details, ◯ back. Lumora searches
  file names and PSP titles and – once Lumora Sync has run – also titles,
  genres, studios and descriptions, ignoring case and accents. Every word
  you type has to match; name matches come first.

Blade view (Settings → View → Blades):
  L/R            switch system (with a swoosh)
  ↑/↓            choose a game; ←/→ page by page
  ✕ △ □          start / details / favorite, as in the game list
  ↑ at the top of the list or ↓ at the end
                 "Recently played" row (←/→ choose, ✕ start)
  SELECT         search;  START: settings;  ◯: quit

Settings (START on the home screen):
  Language       System / Deutsch / English / Español / Français / 日本語.
                 "System" follows the PSP's system language (German, English,
                 Spanish, French, Japanese; other languages → English).
  View           Classic (carousel) or Blades (see above).
  Sounds         swoosh when switching systems on/off.
  Start when PSP turns on
                 Lumora starts automatically when you switch on the PSP
                 (autostart, requires ARK-5). For this, Lumora itself adds its
                 small plugin PSP/GAME/LUMORA/LUMOBOOT.PRX to the file
                 ms0:/SEPLUGINS/PLUGINS.TXT and removes it again when you turn
                 the option off – there is nothing to edit by hand.
                 With autostart on: quitting Lumora takes you to the XMB; after
                 a PSP or PS1 game that was started from Lumora, the PSP returns
                 to Lumora. Hold L while the XMB is starting to skip the
                 autostart once.

In game:
  ✕ ◯ □ △        B A Y X of the emulated system
  SELECT + START pause menu: save/load state (10 slots), aspect ratio,
                 filter, restart, back to Lumora
  HOME           quit Lumora (battery save is written)

Saves: LUMORA/SAVES/<SYSTEM>/   Log: LUMORA/lumora.log


LUMORA SYNC (Mac / Windows / Linux)
-----------------------------------
Folder "Lumora Sync": downloads covers, game info and descriptions to the Memory
Stick, sorts games in via drag & drop, installs Lumora and backs up your saves.
It also writes the search file that lets the PSP search descriptions.
Requires Python 3 (https://www.python.org) – on a Mac, Lumora Sync downloads it
itself on first launch if needed (about 22 MB).
"Report a problem" sends, only if you want, nothing but Lumora's logs and
settings, with user and drive names removed – no pictures, no games.

  macOS:   double-click "Lumora Sync.app" in the "Lumora Sync" folder
           (notarized by Apple; quit it from its icon in the Dock)
  Windows: double-click "Lumora Sync.bat" in the "Lumora Sync" folder
           (if Python is missing, the python.org download page opens;
           if Windows says "Windows protected your PC": More info →
           Run anyway)
  Linux:   python3 "Lumora Sync/lumora_sync_gui.py"

The interface opens in your browser and can only be reached from this computer.
Languages: German, English, Spanish, French, Japanese (top left).


LICENSES
--------
Folder "LIZENZEN" (licenses). The Lumora shell is MIT-licensed; each emulator
core is under its own license (GPL-2.0, zlib or non-commercial).

IMPORTANT: The SNES core (Snes9x 2005) and the Sega core (PicoDrive) may only be
redistributed non-commercially. This package must therefore not be sold.

The complete source code (including all emulator cores in exactly the versions
used here) is available as lumora-@VERSION@-source.tar.gz on the project page.

PlayStation, PSP, Nintendo, Game Boy, SNES, SEGA, Mega Drive, Neo Geo, PC Engine,
WonderSwan and Atari Lynx are trademarks of their respective owners. Lumora is
not affiliated with any of these companies.
