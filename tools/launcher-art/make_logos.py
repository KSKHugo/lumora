#!/usr/bin/env python3
"""Erzeugt src/launcher/logo_data.h: System-Logos als RGBA-Bilder (192×48) für den Startbildschirm.
Die Logos stammen von Wikimedia Commons (gemeinfrei, Marken der jeweiligen Hersteller),
siehe assets/third-party/*/README.md."""
import base64, html, json, pathlib, re, subprocess, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
EDGE = "/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge"
profile = sys.argv[1] if len(sys.argv) > 1 else "/tmp/lumora-edge-profile"
page = (ROOT / "tools/launcher-art/logos.html").as_uri()
dom = subprocess.run([EDGE, "--headless=new", "--disable-gpu", f"--user-data-dir={profile}", "--allow-file-access-from-files",
                      "--virtual-time-budget=8000", "--dump-dom", page], capture_output=True, text=True, timeout=120).stdout
m = re.search(r'<pre id="out">(.*?)</pre>', dom, re.S)
raw = html.unescape(m.group(1)) if m else ""
if not raw.startswith("["):
    sys.exit("Fehler beim Rastern: " + raw[:200])
logos = json.loads(raw)
lines = ["/* Automatisch erzeugt von tools/launcher-art/make_logos.py – nicht von Hand ändern.",
         " * Logos: Wikimedia Commons (gemeinfrei); Marken der jeweiligen Hersteller. */",
         "#ifndef LUMORA_LOGO_DATA_H", "#define LUMORA_LOGO_DATA_H", "#include <stdint.h>", ""]
entries = []
for lg in logos:
    data = base64.b64decode(lg["rgba"])
    name = "logo_" + lg["id"].lower()
    lines.append(f"static const uint8_t __attribute__((aligned(64))) {name}[{len(data)}] = {{")
    for i in range(0, len(data), 48):
        lines.append("  " + ",".join(str(b) for b in data[i:i + 48]) + ",")
    lines.append("};")
    entries.append(f'  {{ "{lg["id"]}", {lg["w"]}, {lg["h"]}, {name} }},')
lines += ["typedef struct { const char *id; int w, h; const uint8_t *rgba; } LogoImage;",
          f"#define LOGO_COUNT {len(entries)}", "static const LogoImage logo_images[LOGO_COUNT] = {", *entries, "};", "", "#endif", ""]
(ROOT / "src/launcher/logo_data.h").write_text("\n".join(lines))
print("logo_data.h:", len(entries), "Logos")
