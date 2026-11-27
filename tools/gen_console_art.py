#!/usr/bin/env python3
"""Generate stylised, trademark-free SVG illustrations of the PSP hardware models.

The drawings are original artwork for the Lumora project (CC BY-SA 4.0). They are
deliberately abstract: no Sony logos, no face-button symbols, no product photos.

Usage:  python3 tools/gen_console_art.py  -> writes assets/consoles/*.svg
"""
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "assets" / "consoles"

MODELS = {
    "psp-1000": dict(label="PSP-1000", top="#2a2e38", bot="#07080b", trim="#8b93a3",
                     ctrl="#2b2f38", ctrl_hi="#4a5060", gloss=0.22, slim=False),
    "psp-2000": dict(label="PSP-2000", top="#ffffff", bot="#d5d9e1", trim="#b9bfcb",
                     ctrl="#e3e6ec", ctrl_hi="#ffffff", gloss=0.55, slim=True),
    "psp-3000": dict(label="PSP-3000", top="#e2344a", bot="#7d0d1d", trim="#f18a97",
                     ctrl="#9e1528", ctrl_hi="#d7384c", gloss=0.30, slim=True),
    "psp-e1000": dict(label="PSP Street (E1000)", top="#45484f", bot="#2b2d32", trim="#55585f",
                      ctrl="#33353b", ctrl_hi="#4a4d55", gloss=0.0, slim=True),
}


def defs(uid, top, bot, gloss):
    return f"""
  <defs>
    <linearGradient id="{uid}-body" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="{top}"/>
      <stop offset="1" stop-color="{bot}"/>
    </linearGradient>
    <linearGradient id="{uid}-gloss" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#fff" stop-opacity="{gloss}"/>
      <stop offset="0.45" stop-color="#fff" stop-opacity="0"/>
    </linearGradient>
    <linearGradient id="{uid}-screen" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#141c4a"/>
      <stop offset="0.55" stop-color="#2b1a63"/>
      <stop offset="1" stop-color="#4a1550"/>
    </linearGradient>
    <linearGradient id="{uid}-wave" x1="0" y1="0" x2="1" y2="0">
      <stop offset="0" stop-color="#38e1ff"/>
      <stop offset="0.5" stop-color="#8b5cf6"/>
      <stop offset="1" stop-color="#f472b6"/>
    </linearGradient>
    <linearGradient id="{uid}-glare" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#fff" stop-opacity="0.16"/>
      <stop offset="0.4" stop-color="#fff" stop-opacity="0.03"/>
      <stop offset="0.41" stop-color="#fff" stop-opacity="0"/>
    </linearGradient>
    <filter id="{uid}-shadow" x="-20%" y="-20%" width="140%" height="160%">
      <feGaussianBlur stdDeviation="10"/>
    </filter>
  </defs>"""


def screen(uid, cx, cy, h):
    w = h * 16 / 9
    x, y = cx - w / 2, cy - h / 2
    # XMB-style waves drawn in screen space
    def wave(dy, amp, op, sw):
        y0 = y + h * dy
        return (f'<path d="M{x:.1f} {y0:.1f} C{x + w*.3:.1f} {y0 - amp:.1f} {x + w*.5:.1f} {y0 + amp:.1f} '
                f'{x + w*.75:.1f} {y0 - amp*.4:.1f} S{x + w:.1f} {y0 - amp*.6:.1f} {x + w:.1f} {y0 - amp*.6:.1f}" '
                f'fill="none" stroke="url(#{uid}-wave)" stroke-width="{sw}" stroke-linecap="round" opacity="{op}"/>')
    return f"""
  <clipPath id="{uid}-clip"><rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="3"/></clipPath>
  <g clip-path="url(#{uid}-clip)">
    <rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" fill="url(#{uid}-screen)"/>
    {wave(.62, h*.16, .9, 3)}
    {wave(.70, h*.10, .45, 2)}
    {wave(.56, h*.20, .25, 6)}
    <rect x="{x + 14:.1f}" y="{y + 14:.1f}" width="{w*.22:.1f}" height="5" rx="2.5" fill="#fff" opacity=".75"/>
    <rect x="{x + 14:.1f}" y="{y + 25:.1f}" width="{w*.14:.1f}" height="4" rx="2" fill="#fff" opacity=".35"/>
    <rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" fill="url(#{uid}-glare)"/>
  </g>"""


def dpad(cx, cy, s, fill, hi):
    a, t = s, s * 0.42
    return (f'<g><circle cx="{cx}" cy="{cy}" r="{a*1.55:.1f}" fill="#000" opacity=".12"/>'
            f'<path d="M{cx-t} {cy-a} h{2*t} v{a-t} h{a-t} v{2*t} h{-(a-t)} v{a-t} h{-2*t} v{-(a-t)} '
            f'h{-(a-t)} v{-2*t} h{a-t} z" fill="{fill}" stroke="{hi}" stroke-width="1.2" stroke-linejoin="round"/></g>')


def face_buttons(cx, cy, d, r, fill, hi):
    out = [f'<circle cx="{cx}" cy="{cy}" r="{d + r*1.6:.1f}" fill="#000" opacity=".12"/>']
    for dx, dy in ((0, -d), (d, 0), (0, d), (-d, 0)):
        out.append(f'<circle cx="{cx+dx}" cy="{cy+dy}" r="{r}" fill="{fill}" stroke="{hi}" stroke-width="1.2"/>')
    return "".join(out)


def nub(cx, cy, r, fill, hi):
    return (f'<circle cx="{cx}" cy="{cy}" r="{r + 4}" fill="#000" opacity=".18"/>'
            f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="{fill}" stroke="{hi}" stroke-width="1.2"/>'
            f'<circle cx="{cx}" cy="{cy}" r="{r*.55:.1f}" fill="{hi}" opacity=".35"/>')


def pills(xs, y, fill, hi, w=22, h=6):
    return "".join(f'<rect x="{x - w/2}" y="{y - h/2}" width="{w}" height="{h}" rx="{h/2}" '
                   f'fill="{fill}" stroke="{hi}" stroke-width="1"/>' for x in xs)


def classic(uid, m):
    y0, h = (50, 200) if m["slim"] else (40, 220)
    rx = 92 if m["slim"] else 100
    cy = y0 + h / 2
    bez_h = 160 if m["slim"] else 168
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 600 300" role="img" aria-label="{m["label"]} – stilisierte Illustration">',
        f'<title>{m["label"]}</title>',
        defs(uid, m["top"], m["bot"], m["gloss"]),
        f'<ellipse cx="300" cy="{y0+h+8}" rx="250" ry="14" fill="#000" opacity=".45" filter="url(#{uid}-shadow)"/>',
        # shoulder buttons
        f'<rect x="62" y="{y0-6}" width="96" height="14" rx="7" fill="{m["bot"]}" stroke="{m["trim"]}" stroke-width="1"/>',
        f'<rect x="442" y="{y0-6}" width="96" height="14" rx="7" fill="{m["bot"]}" stroke="{m["trim"]}" stroke-width="1"/>',
        # body
        f'<rect x="20" y="{y0}" width="560" height="{h}" rx="{rx}" fill="url(#{uid}-body)" stroke="{m["trim"]}" stroke-width="2.5"/>',
        f'<rect x="22" y="{y0+2}" width="556" height="{h-4}" rx="{rx-2}" fill="url(#{uid}-gloss)"/>',
        # bezel
        f'<rect x="{300-172}" y="{cy-bez_h/2}" width="344" height="{bez_h}" rx="16" fill="#0a0c11"/>',
        f'<rect x="{300-172}" y="{cy-bez_h/2}" width="344" height="{bez_h}" rx="16" fill="url(#{uid}-gloss)" opacity=".6"/>',
        screen(uid, 300, cy - 2, bez_h - 28),
        dpad(78, cy - 26, 21, m["ctrl"], m["ctrl_hi"]),
        nub(78, cy + 50, 14, m["ctrl"], m["ctrl_hi"]),
        face_buttons(522, cy - 20, 21, 9.5, m["ctrl"], m["ctrl_hi"]),
        pills([160, 196, 232], y0 + h - 12, m["ctrl"], m["ctrl_hi"], w=26, h=6),
        pills([368, 404, 440], y0 + h - 12, m["ctrl"], m["ctrl_hi"], w=26, h=6),
        "</svg>",
    ]
    return "\n".join(parts)


def go(uid):
    top, bot, trim = "#2a2e38", "#06070a", "#a7afbd"
    parts = [
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 600 300" role="img" aria-label="PSP Go (N1000) – stilisierte Illustration">',
        '<title>PSP Go (N1000)</title>',
        defs(uid, top, bot, 0.25),
        f'<ellipse cx="300" cy="292" rx="215" ry="10" fill="#000" opacity=".45" filter="url(#{uid}-shadow)"/>',
        # lower slab (controls)
        f'<rect x="92" y="140" width="416" height="146" rx="62" fill="#111318" stroke="#3a3f4a" stroke-width="2"/>',
        dpad(160, 246, 18, "#22252d", "#454b58"),
        nub(222, 262, 11, "#22252d", "#454b58"),
        face_buttons(440, 246, 18, 8, "#22252d", "#454b58"),
        pills([284, 316], 270, "#22252d", "#454b58", w=20, h=5),
        # upper slab (screen)
        f'<rect x="78" y="14" width="444" height="208" rx="72" fill="url(#{uid}-body)" stroke="{trim}" stroke-width="2.5"/>',
        f'<rect x="80" y="16" width="440" height="204" rx="70" fill="url(#{uid}-gloss)"/>',
        f'<rect x="80" y="214" width="440" height="6" rx="3" fill="{trim}" opacity=".55"/>',
        f'<rect x="{300-168}" y="34" width="336" height="166" rx="14" fill="#0a0c11"/>',
        screen(uid, 300, 117, 142),
        "</svg>",
    ]
    return "\n".join(parts)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for key, m in MODELS.items():
        (OUT / f"{key}.svg").write_text(classic(key.replace("-", ""), m), encoding="utf-8")
    (OUT / "psp-n1000.svg").write_text(go("pspn1000"), encoding="utf-8")
    print("wrote", sorted(p.name for p in OUT.glob("*.svg")))


if __name__ == "__main__":
    main()
