# Projektseite

Onepager unter https://kskhugo.github.io/lumora/ – reines HTML/CSS/JS ohne Build-Schritt und ohne externe Dateien.
Wird bei jedem Push auf `main` (Änderungen in `site/`) per `.github/workflows/pages.yml` veröffentlicht.

- `index.html` – Inhalt (Deutsch), `main.js` – Texte auf Englisch, Spanisch, Französisch, Japanisch (`I18N.en/es/fr/ja`, gleiche Schlüssel wie `data-i18n`) und Scroll-Effekte, `style.css`
- Scroll-Effekte: Szenen `[data-scene]` mit Sticky-Bühne; der Fortschritt (0…1) steuert Transform/Opacity.
  Einblenden über CSS `animation-timeline: view()` mit IntersectionObserver als Rückfall; `prefers-reduced-motion` wird beachtet.
- Sprache: `?lang=de|en|es|fr|ja`, sonst gemerkte Wahl, sonst Browsersprache, sonst Englisch; die Wahl wird lokal gemerkt.
  Japanisch nutzt nur Systemschriften (Hiragino, Noto Sans JP, Yu Gothic) – keine Webfonts.
- Screenshots in `img/`: echte PPSSPP-Aufnahmen bei 6-facher Auflösung (2880×1632) mit fiktiven Demo-Spielen
  aus `tools/site/make_demo_content.py` (eigene Cover über `tools/site/cover.html`).
  Ansichten ansteuern: `ms0:/LUMORA/launcher-selftest` mit `shots` (klassisch: Liste, Details, PSP-Spiele,
  Suche mit „RENN“) oder `shots2` (Blades: Zuletzt gespielt, SNES-Blade, Einstellungen); PPSSPP mit
  `InternalResolution = 6` und Fenster 1440×816, Aufnahme per `screencapture -l`, Titelleiste abschneiden.
  Jede Aufnahme in voller Breite und als `-1200`-Fassung (`sips -Z 1200`).
  Aufnahmen je Sprache: Deutsch in `img/`, sonst in `img/<sprache>/` (gleiche Dateinamen); `main.js` tauscht
  die Bilder mit `data-shot` beim Sprachwechsel. Für EN/ES/FR/JA englischer Demo-Inhalt
  (`make_demo_content.py … en`, Suchwort `shots RACING`), weil Lumora Sync Beschreibungen nur auf Deutsch
  oder Englisch holt. Pause-Menü über `LUMORA/autostart.txt` (ROM-Pfad + Zeile `selftest`) im Kern-EBOOT.
- `impressum/` – Impressum (Deutsch, Pflichtangaben nach § 5 DDG); `datenschutz/` – Datenschutzerklärung (GitHub Pages, Sprachwahl im localStorage, PayPal-Link, Downloads, „Problem melden“ in Lumora Sync). Bei neuen Diensten oder Datenflüssen mit anpassen.
- Spenden-Knopf: PayPal-Spendenlink (`paypal.com/donate/?business=…`), kein Skript von PayPal eingebunden.
- Vorschau lokal: `python3 -m http.server -d site 8000`
