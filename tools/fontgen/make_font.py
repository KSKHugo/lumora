#!/usr/bin/env python3
"""Erzeugt src/ui/font_data.h aus Inter (SIL Open Font License 1.1).

Rendert über Microsoft Edge (headless) tools/fontgen/fontgen.html und schreibt die
Glyphen-Atlanten als C-Arrays (8-Bit-Alpha, für GU_PSM_T8 mit Graustufen-CLUT)."""
import base64, html, json, pathlib, re, subprocess, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
EDGE = "/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge"
page = (ROOT / "tools/fontgen/fontgen.html").as_uri()
profile = sys.argv[1] if len(sys.argv) > 1 else "/tmp/lumora-edge-profile"

dom = subprocess.run([EDGE, "--headless=new", "--disable-gpu", f"--user-data-dir={profile}",
                      "--virtual-time-budget=15000", "--dump-dom", page],
                     capture_output=True, text=True, timeout=120).stdout
m = re.search(r'<pre id="out">(.*?)</pre>', dom, re.S)
if not m:
    sys.exit("Keine Ausgabe von fontgen.html")
data = json.loads(html.unescape(m.group(1)))
if not data["ok"]:
    sys.exit("Inter wurde nicht geladen (Netzwerk?)")

chars = data["chars"]
lines = ["/* Automatisch erzeugt von tools/fontgen/make_font.py – nicht von Hand ändern.",
         " * Schrift: Inter (c) The Inter Project Authors, SIL Open Font License 1.1 (assets/fonts/OFL.txt). */",
         "#ifndef LUMORA_FONT_DATA_H", "#define LUMORA_FONT_DATA_H", "#include <stdint.h>", "",
         f"#define FONT_GLYPHS {len(chars)}",
         "static const uint16_t font_codepoints[FONT_GLYPHS] = {" + ",".join(map(str, chars)) + "};", ""]
faces = []
for i, f in enumerate(data["faces"]):
    alpha = base64.b64decode(f["alpha"])
    lines.append(f"static const uint8_t __attribute__((aligned(64))) font_atlas_{i}[{len(alpha)}] = {{")
    for j in range(0, len(alpha), 32):
        lines.append("  " + ",".join(str(b) for b in alpha[j:j + 32]) + ",")
    lines.append("};")
    g = ",".join("{%d,%d,%d,%d}" % (x, y, w, round(a * 16)) for x, y, w, a in f["glyphs"])
    lines.append(f"static const uint16_t font_glyphs_{i}[FONT_GLYPHS][4] = {{{g}}};  /* x, y, Breite, Vorschub×16 */")
    lines.append("")
    faces.append(f'  {{ {1 if f["name"] == "bold" else 0}, {f["px"]}, {f["asc"]}, {f["cellH"]}, {f["w"]}, {f["h"]}, font_atlas_{i}, font_glyphs_{i} }},')
lines += ["typedef struct { int bold, px, asc, cell_h, w, h; const uint8_t *atlas; const uint16_t (*glyphs)[4]; } FontFace;",
          f"#define FONT_FACES {len(faces)}", "static const FontFace font_faces[FONT_FACES] = {", *faces, "};", "", "#endif", ""]
(ROOT / "src/ui/font_data.h").write_text("\n".join(lines))
print("font_data.h:", len(faces), "Schnitte,", len(chars), "Zeichen")
