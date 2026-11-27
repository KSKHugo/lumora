# Projektseite

Onepager unter https://kskhugo.github.io/lumora/ – reines HTML/CSS/JS ohne Build-Schritt und ohne externe Dateien.
Wird bei jedem Push auf `main` (Änderungen in `site/`) per `.github/workflows/pages.yml` veröffentlicht.

- `index.html` – Inhalt (Deutsch), `main.js` – englische Texte und Scroll-Effekte, `style.css`
- Scroll-Effekte: Szenen `[data-scene]` mit Sticky-Bühne; der Fortschritt (0…1) steuert Transform/Opacity.
  Einblenden über CSS `animation-timeline: view()` mit IntersectionObserver als Rückfall; `prefers-reduced-motion` wird beachtet.
- Sprache: `?lang=de|en`, sonst Browsersprache; die Wahl wird lokal gemerkt.
- Screenshots in `img/`: echte PPSSPP-Aufnahmen bei 6-facher Auflösung (2880×1632) mit fiktiven Demo-Spielen
  aus `tools/site/make_demo_content.py` (eigene Cover über `tools/site/cover.html`).
- Vorschau lokal: `python3 -m http.server -d site 8000`
