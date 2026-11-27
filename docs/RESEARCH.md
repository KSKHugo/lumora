# Recherche: PSP-Emulation, ROM-Handhabung & Metadaten

Stand: 27. November 2026 · Grundlage für die Architektur-Entscheidung von Lumora

---

## 1. Welche Open-Source-PSP-Emulatoren gibt es?

| Emulator | Sprache | Lizenz | Status 2026 | Einschätzung |
|---|---|---|---|---|
| **PPSSPP** | C++ | GPL-2.0-or-later | Sehr aktiv. Aktuell **v1.20.4** (16.05.2026), 1.20.5-Beta im Oktober, 1.21 für Ende 2026 angekündigt. ~15 000 GitHub-Sterne. | De-facto-Standard. Hohe Kompatibilität, Vulkan/Metal/OpenGL/D3D, Android, iOS, Windows, macOS, Linux. Kein BIOS nötig (HLE). Eingebaute RetroAchievements- und Ad-hoc-Unterstützung. Hat einen offiziellen **libretro-Kern**. |
| **JPCSP** | Java | GPL-3.0 | Sporadische Commits (letzter Push Sept. 2026), kein reguläres Release-Tempo. | Historisch wichtig, unabhängige Implementierung. Hat einen LLE-Modus, der aber echte Firmware-Dumps braucht. Deutlich langsamer, Java-Laufzeit nötig, kein libretro-Kern. |
| PSPE4ALL, PCSP, Potemkin | C++ | diverse | Eingestellt bzw. experimentell | Für ein Produkt nicht geeignet. |
| PSP.js / Web-Ports | JS/WASM | diverse | Nischenprojekte | Meist PPSSPP-basiert (Emscripten). |

**Frontends, die PPSSPP einbetten** (keine eigenen Emulatoren): RetroArch, OpenEmu (macOS), Lemuroid (Android), ES-DE/EmulationStation (startet PPSSPP), Playnite, LaunchBox.

### Ehrliches Fazit

Es gibt praktisch **einen** führenden PSP-Emulator: PPSSPP. „Die besten Emulatoren vereinen“ heißt für Lumora deshalb realistisch:

1. **PPSSPP als Emulationskern** – die beste Emulation,
2. **plus die besten Frontend-Ideen** aus LaunchBox, Playnite, ES-DE und dem Original-XMB der PSP – die beste Bedienung,
3. **optional JPCSP** als Zweitkern für einzelne Problemfälle.

---

## 2. Architektur-Optionen (Entscheidung offen)

### Option A – PPSSPP als libretro-Kern in eigenem Frontend ⭐ Empfehlung

Lumora ist eine eigene App und lädt `ppsspp_libretro` als Bibliothek über die stabile libretro-API (MIT-lizenzierter Header).

| Vorteile | Nachteile |
|---|---|
| Eine einheitliche Oberfläche ohne Bruch zwischen „Launcher“ und „Emulator“ | Der libretro-Kern hat nicht jede PPSSPP-Funktion (z. B. eigene UI-Overlays, einige Debug-Tools) |
| PPSSPP-Updates lassen sich einfach übernehmen (Kern neu bauen) | Eigener Code für Video/Audio/Input-Ausgabe nötig (libretro-Frontend-Teil) |
| Bewährter Weg (RetroArch, OpenEmu) | Etwas Mehraufwand bei plattformspezifischen Grafik-Backends |
| Später erweiterbar um weitere libretro-Kerne | |

### Option B – Fork von PPSSPP mit neuer Oberfläche

Lumora ist ein PPSSPP-Fork, dessen UI-Schicht ersetzt wird.

| Vorteile | Nachteile |
|---|---|
| Alle PPSSPP-Funktionen und Optimierungen | PPSSPP entwickelt sich schnell – ständige Merge-Konflikte |
| Beste Leistung, besonders auf Android/iOS | UI und Emulator sind im Code eng verwoben |
| Ein einziges Binary | Hohe Einstiegshürde für Mitwirkende |

### Option C – Frontend, das PPSSPP-Standalone startet

Lumora verwaltet nur Bibliothek und Metadaten und startet zum Spielen das installierte PPSSPP.

| Vorteile | Nachteile |
|---|---|
| Schnellster Weg zum ersten Release | Zwei Oberflächen – das Spiel läuft in PPSSPPs eigenem Fenster |
| Kein Emulations-Code im Projekt | Speicherstände, Einstellungen, Erfolge nur begrenzt integrierbar |
| Sehr geringe Wartung | Auf iOS/Android kaum umsetzbar |

### Zusatz D – JPCSP als optionaler Zweitkern

Kombinierbar mit A oder C.

| Vorteile | Nachteile |
|---|---|
| Unabhängige Implementierung als Rückfallebene | Java-Laufzeit, deutlich langsamer |
| Für einzelne Spiele evtl. hilfreich | LLE-Modus braucht Firmware-Dumps einer echten PSP (rechtlich heikel, nicht automatisierbar) |
| | Geringer Nutzen bei hohem Integrationsaufwand |

### Zweite Entscheidung: UI-Technologie

| Technologie | Vorteile | Nachteile |
|---|---|---|
| **Qt 6 / QML (C++)** | Nativ, gleiche Sprache wie PPSSPP, Desktop + Mobil, sehr gute GPU-Integration | Lizenz-Feinheiten (LGPL ok), weniger Web-Designer-freundlich |
| **Tauri 2 (Rust + Web-UI)** | Mockup-Design (HTML/CSS) direkt übertragbar, kleine Binaries, Desktop + Mobil | Emulator-Video in eine WebView zu bringen ist aufwendig (natives Overlay nötig) |
| **Flutter** | Ein Code für alle Plattformen, flüssige UI | Textur-Bridge zum Emulator nötig, Dart-FFI zu C++ |

---

## 3. ROM-Handhabung – „denkbar einfach“

Ziel: Datei hineinziehen → Spiel erscheint mit Cover und ist spielbar. Kein Wissen über Formate, Dateinamen oder Ordnerstrukturen nötig.

| Baustein | Umsetzung |
|---|---|
| **Hinzufügen** | Drag & Drop von Dateien, Ordnern oder Archiven; überwachte Ordner (auch SD-Karten); Dateidialog |
| **Formate** | ISO, CSO, CHD, PBP (EBOOT), ELF/PRX (Homebrew), ZIP/7z werden automatisch entpackt bzw. gelesen – das deckt PPSSPP alles ab |
| **Erkennung** | 1. `PARAM.SFO` im Image lesen → Game-ID (z. B. `ULUS10336`), Titel, Region. 2. Prüfsumme gegen die **Redump-DAT** (`libretro-database/metadat/redump/Sony - PlayStation Portable.dat`) → „verifiziert“, falscher Dateiname egal. 3. Fallback: Dateiname-Fuzzy-Matching |
| **Probleme lösen** | Duplikate erkennen, abweichende Dumps markieren, „manuell zuordnen“ mit Suchvorschlägen |
| **Speicherplatz** | Optionale, verlustfreie Umwandlung ISO → CHD (bzw. CSO), Original bleibt bis zur Bestätigung |
| **Ordnung** | Optional einheitliche Benennung „Titel (Region) [Game-ID]“ |
| **Kein BIOS** | PPSSPP emuliert per HLE – Nutzer muss keine Firmware besorgen |

---

## 4. Hintergrundinformationen zu Spielen automatisch beziehen

### 4.1 Offline: Was jedes PSP-Spiel schon mitbringt

Jedes PSP-Image enthält im Ordner `PSP_GAME/`:

| Datei | Inhalt |
|---|---|
| `PARAM.SFO` | Titel, Game-ID (`DISC_ID`), Version, Region, Altersfreigabe |
| `ICON0.PNG` | Spielsymbol 144 × 80 |
| `ICON1.PMF` | Animiertes Symbol (optional) |
| `PIC1.PNG` | Hintergrundbild 480 × 272 (XMB-Hintergrund) |
| `SND0.AT3` | Menümusik |

→ Lumora kann sofort, **ohne Internet**, eine ansehnliche Bibliothek mit Titel, Symbol, Hintergrund und Musik zeigen – genau wie das XMB der echten PSP.

### 4.2 Online-Quellen

| Quelle | Liefert | Zugang | Bemerkungen |
|---|---|---|---|
| **libretro-thumbnails** (`libretro-thumbnails/Sony_-_PlayStation_Portable`) | Boxart, Titelbild, Screenshot | Frei, kein Konto; HTTP über thumbnails.libretro.com oder Git | Benennung nach Redump/No-Intro-Namen → passt perfekt zur Prüfsummen-Erkennung. Repo aktiv (Push Sept. 2026) |
| **ScreenScraper.fr** | Beschreibungen in vielen Sprachen (auch DE), Cover, 3D-Boxen, Videos, Logos | Kostenloses Benutzerkonto + Entwickler-Zugang für die App (beim Betreiber beantragen) | Größte Retro-Datenbank, Suche per Prüfsumme; Rate-Limits je nach Kontostufe. Wird von Skraper, Batocera, Skyscraper als Primärquelle genutzt |
| **IGDB** (Twitch) | Genres, Release-Daten, Bewertungen, Screenshots, Beschreibungen (EN) | Twitch-Developer-App (Client-ID/Secret) – kostenlos für nicht-kommerzielle Nutzung | Sehr gute Datenqualität; Schlüssel gehört dem Projekt, nicht dem Nutzer |
| **TheGamesDB** | Beschreibungen (EN), Cover, Fanart | API-Schlüssel auf Anfrage, monatliches Kontingent | Gut als Fallback, schwächer bei Japan-exklusiven Titeln |
| **RetroAchievements** | Erfolge, Ranglisten, Spielidentifikation per Hash | Kostenloses Konto des Nutzers | PSP wird unterstützt, PPSSPP hat die Integration bereits eingebaut (rcheevos, MIT) |
| **PPSSPP Compatibility Reports** (report.ppsspp.org) | Kompatibilitätsbewertung je Spiel | Öffentlich | Zeigt „Perfekt / Spielbar / …“ direkt in der Bibliothek |
| **Wikidata / Wikipedia** | Fakten (CC0) und Texte (CC BY-SA) | Frei | Gut für deutsche Beschreibungen, Lizenzhinweis nötig |
| LaunchBox Games DB | Metadaten, Bilder | Herunterladbares Metadaten-Paket; Nutzungsbedingungen **noch zu prüfen** | Nur nach Klärung der Bedingungen einbinden |

### 4.3 Empfohlene Pipeline

```
Datei → PARAM.SFO (ID, Titel, ICON0/PIC1/SND0)          ← offline, sofort
      → Prüfsumme → Redump-DAT → kanonischer Name      ← offline (DAT mitgeliefert)
      → libretro-thumbnails (Cover/Screens)            ← ohne Konto
      → ScreenScraper (DE-Text, Videos) | IGDB (Fakten) ← mit Schlüssel
      → RetroAchievements, PPSSPP-Kompatibilität       ← optional
      → lokaler Cache (SQLite + Bilder), manuell überschreibbar
```

Nutzer kann Quellen an- und abschalten und die Reihenfolge per Drag & Drop ändern (siehe Mockup „Metadaten-Quellen“).

---

## 5. Recht & Lizenzen

- **Projektlizenz:** GPL-3.0-or-later. Kompatibel mit PPSSPP (GPL-2.0-*or-later*) und JPCSP (GPL-3.0).
- **Grafiken:** Logo und Konsolen-Illustrationen sind eigene Arbeiten (CC BY-SA 4.0), bewusst ohne Sony-Logos oder Tastensymbole.
- **Marken:** „PlayStation“, „PSP“ und die zugehörigen Logos sind Marken von Sony Interactive Entertainment. Das PSP-Logo (Wikimedia Commons, gemeinfrei als einfache Textgestaltung, markenrechtlich geschützt) wird nur beschreibend im Mockup genutzt und **nicht** als Projektlogo. Deshalb heißt das Projekt nicht „PSP-irgendwas“.
- **Spiele:** Lumora liefert keine Spiele und keine Firmware aus; Nutzer verwenden eigene Sicherungskopien.
- **Metadaten:** Bilder/Texte aus Online-Quellen werden nur lokal zwischengespeichert, nicht im Repository verteilt.

---

## Quellen

- PPSSPP: https://github.com/hrydgard/ppsspp · https://www.ppsspp.org
- PPSSPP 1.20 (Android Authority): https://www.androidauthority.com/ppsspp-1-20-update-rollout-3646793/
- JPCSP: https://github.com/jpcsp/jpcsp
- Emulation General Wiki – PSP: https://emulation.gametechwiki.com/index.php/PSP_emulators
- libretro-thumbnails PSP: https://github.com/libretro-thumbnails/Sony_-_PlayStation_Portable
- libretro-database (Redump-DAT): https://github.com/libretro/libretro-database
- libretro Thumbnails-Doku: https://docs.libretro.com/guides/roms-playlists-thumbnails
- Skyscraper Scraping-Module: https://gemba.github.io/skyscraper/SCRAPINGMODULES
- Batocera Scraper: https://www.wiki.batocera.org/_export/raw/scrape_from
- PSP-Logo: https://commons.wikimedia.org/wiki/File:PSP_Logo.svg · https://commons.wikimedia.org/wiki/File:PSP_Go_logo.svg
