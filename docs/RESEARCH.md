# Recherche: Ein All-in-One-Emulator, der auf der PSP läuft

Stand: 27. November 2026 · Grundlage für die Architektur-Entscheidungen von Lumora

Lumora ist eine **Homebrew-App für die echte PSP**. Sie emuliert ältere Konsolen (GBA, GBC, SNES, Neo Geo, Mega Drive …) und listet zusätzlich die PSP- und PS1-Spiele, die auf dem Memory Stick liegen. Gebaut wird mit dem aktuellen **pspdev-Toolchain** (GCC 15.2, PSPSDK, psp-cfw-sdk), der unter `~/Developer/pspdev` installiert ist.

> Markierung **[U]** = Angabe aus Community-Quellen, auf echter Hardware noch zu prüfen.

---

## 1. Rahmenbedingungen der PSP

| | PSP-1000 | PSP-2000 / 3000 / Go / Street |
|---|---|---|
| CPU | MIPS Allegrex, bis 333 MHz | gleich |
| RAM | **32 MB** | 64 MB |
| Display | 480 × 272 | gleich |
| WLAN | 802.11b | b (3000/Go: b/g) |
| Media Engine | zweiter MIPS-Kern, kaum genutzt | gleich |

Folgen fürs Design: kleine, vorab verkleinerte Cover (≈ 128 × 176, PNG 8-Bit), Texturen im VRAM cachen, keine aufwendigen Animationen, Speicher sparsam und für 32 MB planen (PSP-1000).

**Benötigt:** eine Custom Firmware. Aktuell ist **ARK-5** (GPL-3.0, Release 5.2.0 vom 05.11.2026). ARK-4 ist seit Mai 2026 archiviert. Die Header für den Start von ISOs (`systemctrl.h`, `systemctrl_se.h`, `infernoctrl.h`, `kubridge.h`) sind im installierten SDK bereits vorhanden.

---

## 2. Welche Emulatoren laufen auf der PSP?

Es gibt zwei Quellen:
- **libretro-Kerne mit PSP-Build:** Der libretro-Buildbot baut täglich 71 Kerne für die PSP (zuletzt 26.11.2026). RetroArch PSP wird aktiv gepflegt (z. B. ein Audio-Fix im November 2026, getestet auf PSP Go mit ARK-4 und pspdev 2026-11).
- **Eigenständige PSP-Emulatoren** (Homebrew-Ports, oft stärker auf die PSP optimiert).

**Wichtig – Lizenzen:** Snes9x (alle Varianten), PicoDrive, Genesis Plus GX, FBA/FBNeo und MAME 2003 stehen unter **nicht-kommerziellen Lizenzen**. Die sind **nicht GPL-kompatibel**. Das beeinflusst, wie Lumora gebaut und lizenziert werden kann (siehe Abschnitt 4).

### 2.1 Übersicht je System – mit Empfehlung

| System | Kandidaten | Lizenz | Leistung auf PSP | Empfehlung |
|---|---|---|---|---|
| **Game Boy / Color** | **Gambatte** (LR), Gearboy (LR), TGB Dual (LR, Link-Kabel), FrogGBC (Gambatte-Port 2025) | GPL-2 / GPL-3 / GPL-2 / unklar | Vollgeschwindigkeit [U] | **Gambatte** – sehr genau, GPL |
| **Game Boy Advance** | **gpSP** (LR), FrogGBA (modernisiertes TempGBA, aktiv 2026), gpSP Kai, mGBA (LR) | GPL-2 / unklar / GPL-2 / MPL-2 | gpSP/FrogGBA nahe 60 fps bei 333 MHz [U]; mGBA zu langsam | **gpSP** – Dynarec, GPL, bringt ein **freies Ersatz-BIOS** mit |
| **NES** | **FCEUmm** (LR), QuickNES (LR), Nestopia (LR), NesterJ | GPL-2 / LGPL-2.1 / GPL-2 / unklar | alle flüssig, QuickNES am schnellsten [U] | **FCEUmm** (viele Mapper), QuickNES als Ausweich |
| **SNES** | **Snes9x 2005** (LR), Snes9x 2005 Plus (LR), Snes9xTYL, Snes9x Euphoria | **alle nicht-kommerziell** | 333 MHz + Frameskip; SuperFX/SA-1-Spiele schwach [U] | **Snes9x 2005** – es gibt keine gut laufende GPL-Alternative |
| **Mega Drive / Genesis, Mega-CD, 32X** | **PicoDrive** (irixxxx-Fork, PSP-Releases bis v2.05/2025) | nicht-kommerziell (MAME-artig) | MD flüssig, Mega-CD ok, 32X nur eingeschränkt | **PicoDrive** – einzige ernsthafte Option |
| **Master System / Game Gear** | PicoDrive, **Gearsystem** (LR), SMS Plus | NC / GPL-3 / GPL-2 | flüssig [U] | **Gearsystem** (GPL) oder PicoDrive |
| **Neo Geo MVS/AES, CPS1/CPS2** | **NJEMU** (MVSPSP, CPS1PSP, CPS2PSP, NCDZPSP), FBA4PSP, MAME 2003 Plus (LR) | NJEMU: siehe Abschnitt 2.3; FBA/MAME NC | NJEMU: fast alles flüssig bei 333 MHz [U] | **NJEMU** als eigenes Programm – manche Spiele brauchen vorab erzeugte „romcnv“-Cachedateien. Kein BIOS im Quellcode: `neogeo.zip` (bzw. UniBIOS) legt der Nutzer selbst ab |
| **Neo Geo CD** | NJEMU NCDZPSP | wie oben | [U] | NCDZPSP, Neo-Geo-CD-BIOS nötig |
| **Neo Geo Pocket (Color)** | **RACE** (LR), Beetle NGP (LR) | GPL-2 | flüssig [U], **kein BIOS nötig** | **RACE** |
| **PC Engine / TurboGrafx-16 (+CD)** | **Beetle PCE Fast** (LR), PSPHUGO | GPL-2 | wahrscheinlich ok bei 333 MHz [U] | **Beetle PCE Fast**; für CD `syscard3.pce` |
| **WonderSwan / Color** | **Beetle WonderSwan** (LR) | GPL-2 | [U], **kein BIOS nötig** | Beetle WonderSwan |
| **Atari Lynx** | **Handy** (LR), Beetle Lynx, Gearlynx | Zlib / Zlib+GPL-2 / GPL-3 | [U] | **Handy** (Boot-ROM optional) |
| **Atari 2600** | **TIA** (LR), PSP2600 (Stella-Basis, 2009) | GPL-2+ | [U] | TIA |
| **PlayStation 1** | **POPS** – der offizielle Emulator der PSP selbst | – | nativ | kein eigener Emulator nötig, Start über CFW |

### 2.3 Lizenzlage NJEMU (geprüft 27.11.2026)

- Das Repository [phoe-nix/NJEMU](https://github.com/phoe-nix/NJEMU) enthält eine `Licence.txt` mit GPL-3.0. Sie wurde vom heutigen Betreuer hinzugefügt; die Original-Readmes des Autors „NJ“ (2006–2008) nennen keine Lizenz.
- Enthalten sind fremde Teile: C68K und CZ80 (Stéphane Dallongeville, ohne Lizenzkopf; stammen aus GPL-Projekten) sowie Ton- und Treibercode aus altem MAME (Tatsuyuki Satoh, Jarek Burczynski u. a.) – damals unter der nicht-kommerziellen MAME-Lizenz. MAME hat diesen Code 2016 als BSD-3/GPL neu lizenziert; die Kopien in NJEMU sind älter.
- **Kein BIOS im Quellcode.** NJEMU lädt `neogeo.zip` (Original-BIOS oder UniBIOS) aus dem ROM-Ordner des Nutzers. Die frühere Angabe hier, MVSPSP enthalte UniBIOS, war falsch – sie betrifft höchstens fremde Fertig-Builds.
- **Folgerung für Lumora:** NJEMU nur als eigenständiges Programm mitliefern (keine Verbindung mit der MIT-Hülle), Quellcode samt Änderungen veröffentlichen, nicht kommerziell, kein BIOS und keine Spiele mitliefern.
- **Stand 27.11.2026: Neo Geo ist vorerst nicht in Lumora.** NJEMU war testweise eingebunden (Start aus Lumora, Rückkehr, eigener Speicherordner), passt als eigenständiges Programm mit eigener Oberfläche, Romset-Umwandlung und PSP-2000-Pflicht aber nicht ins Konzept einer einheitlichen Hülle. Erkenntnisse für einen späteren Versuch: NJEMU lässt sich mit dem aktuellen SDK bauen, wenn die alte Bibliotheksliste in `build.mak` durch die des aktuellen PSPSDK ersetzt wird (sonst „stubs out of order“ und falsch verknüpfte Systemaufrufe); in PPSSPP ist die NJEMU-Schrift auch beim offiziellen Build unleserlich. Der Stand liegt in der Git-Historie (Commit „NJEMU: Link-Reihenfolge korrigiert …“). Kandidat für später: Geolith (BSD-3) als libretro-Kern, falls schnell genug auf der PSP.

### 2.2 Wo du entscheiden musst (mehrere sinnvolle Optionen)

| System | Option 1 | Option 2 | Abwägung |
|---|---|---|---|
| GBA | gpSP: GPL, freies BIOS, libretro-gepflegt | FrogGBA: aktiv, verspricht 60 fps, aber Lizenz unklar | Lizenz und BIOS sprechen für gpSP |
| NES | FCEUmm: höchste Kompatibilität | QuickNES: schneller, weniger Mapper | beide einbinden, FCEUmm als Standard |
| SMS/GG | Gearsystem: GPL | PicoDrive: schon für MD dabei, sehr schnell | PicoDrive spart einen Kern, Gearsystem ist lizenzrechtlich sauberer |
| Neo Geo / CPS | NJEMU: beste Leistung | Geolith (BSD-3, libretro): lizenzrechtlich sauber, Geschwindigkeit auf PSP ungeprüft | **Vorerst nicht enthalten** (Entscheidung 27.11.2026), siehe 2.3 |

---

## 3. PSP-Spiele vom Memory Stick listen

| Quelle | Pfad | Format | Start über CFW |
|---|---|---|---|
| UMD-Abbilder | `ms0:/ISO/` (PSP Go auch `ef0:/ISO/`) | ISO, CSO, ZSO | Inferno-Treiber, `sctrlKernelLoadExecVSHWithApitype(0x123 / Go: 0x125, …)` |
| PSN-Spiele & Homebrew | `ms0:/PSP/GAME/*/EBOOT.PBP` | PBP | Apitype 0x141 (Homebrew) |
| PS1-Spiele | `ms0:/PSP/GAME/*/EBOOT.PBP` | PBP (POPS) | Apitype 0x144, Schlüssel „pops“ |

**Metadaten direkt aus den Dateien** (ohne Internet): `PARAM.SFO` (Titel, Game-ID, Region), `ICON0.PNG` (144 × 80), `PIC1.PNG` (480 × 272 Hintergrund), `SND0.AT3` (Menümusik). ARKs `arkMenu` (GPL-3.0, Quellcode in *PSP-Arkfive/Launcher-Menus*, Nov. 2026) liest diese Dateien bereits direkt aus ISO und CSO und dient als Referenz für Start-Code und Parser.

---

## 4. Architektur-Optionen (entschieden: A, 27.11.2026)

PSP-Homebrew kann keine Bibliotheken zur Laufzeit nachladen wie ein PC. Jeder Emulator wird darum als eigene EBOOT gebaut. Lumora startet sie per `LoadExec`, und nach dem Spiel geht es zurück ins Lumora-Menü. Ein Systemwechsel dauert ein bis drei Sekunden [U].

### Option A – Lumora-Menü + libretro-Kerne ⭐ Empfehlung

Lumora schreibt eine schlanke libretro-„Hülle“ (Bild, Ton, Eingabe, Pause-Menü, Spielstände) und baut sie mit jedem Kern zu einer EBOOT.

| Vorteile | Nachteile |
|---|---|
| Ein einheitliches Pause-Menü, gleiche Spielstände und Tastenbelegung für alle Systeme | Hülle muss selbst geschrieben werden (Bild/Ton/Eingabe für die PSP) |
| 71 Kerne mit PSP-Build, von libretro gepflegt | Nicht-kommerzielle Kerne dürfen **nicht** mit GPL-Code verbunden werden → Hülle braucht eine freizügige Lizenz (MIT/zlib), siehe unten |
| Kerne lassen sich einzeln aktualisieren | Für Neo Geo/CPS fehlt ein guter libretro-Kern auf PSP → NJEMU separat (Option B) |

### Option B – Lumora-Menü startet fertige PSP-Emulatoren

Lumora ist nur Bibliothek und Starter. Es ruft gpSP, PicoDrive, NJEMU usw. mit dem ROM-Pfad auf.

| Vorteile | Nachteile |
|---|---|
| Schnellster Weg zu einem ersten Release | Jeder Emulator hat ein eigenes Pause-Menü und eigene Bedienung |
| Jedes System im jeweils besten PSP-Emulator | Viele Emulatoren müssen gepatcht werden (Start mit Pfad, Rückkehr zu Lumora) |
| Lizenzen bleiben getrennt (getrennte Programme) | Spielstände und Einstellungen uneinheitlich |

### Option C – Lumora als neue Oberfläche für RetroArch PSP

| Vorteile | Nachteile |
|---|---|
| Geringster Aufwand, alle Kerne sofort | An RetroArchs Menü-Gerüst gebunden; auf der PSP träge, viel RAM (eng auf PSP-1000) |
| | Eigenes Design nur begrenzt umsetzbar |

**Mein Vorschlag:** A für alle libretro-Systeme, dazu B nur für NJEMU (Neo Geo/CPS). PS1 und PSP laufen ohnehin über die CFW.

### Lizenzfrage (hängt an A)

Weil SNES (Snes9x) und Mega Drive (PicoDrive) nur nicht-kommerziell lizenziert sind, darf die Lumora-Hülle **nicht GPL** sein, wenn sie mit diesen Kernen verbunden wird. Lösung: Hülle und Menü unter **MIT** stellen. Jede fertige EBOOT trägt dann die Lizenz ihres Kerns. Umgesetzt: Die Hülle steht seit 27.11.2026 unter MIT.

---

## 5. Metadaten und Cover

### Woher?

| Quelle | Liefert | Zugang |
|---|---|---|
| Dateien selbst (PSP/PS1) | Titel, ID, ICON0, PIC1, SND0 | offline |
| **No-Intro/Redump-DATs** (libretro-database) | eindeutige Erkennung per CRC/SHA1, korrekter Name | offline, als Datei mitgeliefert |
| **libretro-thumbnails** | Box-Cover, Titelbild, Screenshot je System | frei, kein Konto |
| **ScreenScraper** | Beschreibungen (auch Deutsch), Cover, Jahr, Genre, Spielerzahl | kostenloses Konto + App-Zugang |
| IGDB / TheGamesDB | Fakten, englische Texte | API-Schlüssel |

### Wie kommt das auf die PSP?

| Weg | Vorteile | Nachteile |
|---|---|---|
| **Lumora Sync** (App für Mac/PC) ⭐ | schnell, kein WLAN nötig; verkleinert Bilder fürs PSP-Display; sortiert ROMs, erkennt BIOS-Dateien, erzeugt NJEMU-Caches, komprimiert ISO → CSO | zusätzliche App nötig |
| **Direkt per WLAN auf der PSP** | ohne Computer | TLS 1.2 geht mit mbedTLS/curl aus dem SDK, aber langsam (2–4 s Handshake bei 333 MHz); WPA2-AES-Router machen oft Probleme; CA-Zertifikate und Zufallsquelle müssen selbst gelöst werden |

**Vorschlag:** Lumora Sync als Hauptweg, WLAN-Download auf der PSP als optionales Nachladen einzelner fehlender Cover.

---

## 6. Technik auf der PSP

| Thema | Vorschlag |
|---|---|
| Grafik | direkt über **sceGu** (GPU der PSP) + **intraFont**; SDL2 wäre bequemer, kostet aber RAM |
| Bilder | PNG über libpng, auf 8-Bit-Palette reduziert; Cache im VRAM |
| Netzwerk | libcurl 7.64.1 + mbedTLS 2.28.10 (im SDK enthalten) |
| CFW-Funktionen | psp-cfw-sdk (systemctrl, Inferno, kubridge) – im SDK enthalten |
| Media Engine | `libmecore` ist vorhanden; kein bekannter Emulator nutzt die ME bisher – Chance für Audio-Auslagerung |
| Referenzen | ARK-5 arkMenu/xMenu (GPL-3.0), psplib von 8bitpsp (Apache-2.0, gemeinsame UI vieler PSP-Emulatoren) |

---

## Quellen

- libretro PSP-Buildbot: https://buildbot.libretro.com/nightly/playstation/psp/latest/
- libretro-core-info (Lizenzen, BIOS): https://github.com/libretro/libretro-core-info
- Liste der PSP-Homebrew-Emulatoren: https://www.gamebrew.org/wiki/List_of_PSP_homebrew_emulators
- gpSP (freies BIOS): https://github.com/libretro/gpsp
- FrogGBA / FrogGBC: https://github.com/tzubertowski/FrogGBA · https://github.com/tzubertowski/FrogGBC
- PicoDrive: https://github.com/irixxxx/picodrive
- NJEMU: https://github.com/phoe-nix/NJEMU (Lizenzdatei, Readmes, Quellcode geprüft) · Geolith: https://github.com/libretro/geolith-libretro
- Snes9x Euphoria (Quellcode-Kopie): https://github.com/BASLQC/snes9x-euphoria
- 8bitpsp (SMS Plus, Handy, psplib): https://github.com/8bitpsp
- RetroArch-Commits: https://github.com/libretro/RetroArch/commits
- ARK-5: https://github.com/PSP-Arkfive/ARK-5 · Releases: https://github.com/PSP-Arkfive/FasterARK · Menüs: https://github.com/PSP-Arkfive/Launcher-Menus
- ARK-4 (archiviert): https://github.com/PSP-Archive/ARK-4
- psp-cfw-sdk: https://github.com/pspdev/psp-cfw-sdk
- pspdev-Pakete: https://pspdev.github.io/psp-packages
- TLS auf der PSP: https://github.com/bucanero/PSPHDC-24 · https://andrewaltimit.github.io/oasis-os/journal/02-tls-on-psp.html · https://bucanero.github.io/pkgi-psp
- libretro-thumbnails: https://github.com/libretro-thumbnails · libretro-database: https://github.com/libretro/libretro-database
- Logos: Wikimedia Commons (Einzelnachweise in `assets/third-party/*/README.md`)
