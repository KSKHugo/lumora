#!/usr/bin/env python3
"""Generate the Lumora brand SVGs (mark, wordmark lockups). Original artwork, CC BY-SA 4.0."""
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "assets" / "brand"

GRAD = """
    <linearGradient id="lm-grad" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0" stop-color="#38E1FF"/>
      <stop offset="0.5" stop-color="#8B5CF6"/>
      <stop offset="1" stop-color="#F472B6"/>
    </linearGradient>"""

def mark_body():
    """Mark drawn on a 512x512 canvas."""
    return """
  <rect width="512" height="512" rx="116" fill="url(#lm-bg)"/>
  <rect width="512" height="512" rx="116" fill="url(#lm-glow)"/>
  <rect x="3" y="3" width="506" height="506" rx="113" fill="none" stroke="#fff" stroke-opacity=".08" stroke-width="6"/>
  <clipPath id="lm-cap"><rect x="86" y="168" width="340" height="176" rx="88"/></clipPath>
  <g clip-path="url(#lm-cap)">
    <path d="M70 300 C150 212 214 214 258 258 S360 318 444 222" fill="none" stroke="url(#lm-grad)" stroke-width="40" stroke-linecap="round" opacity=".22"/>
    <path d="M70 300 C150 212 214 214 258 258 S360 318 444 222" fill="none" stroke="url(#lm-grad)" stroke-width="14" stroke-linecap="round"/>
    <path d="M70 330 C160 262 214 276 262 296 S370 318 444 270" fill="none" stroke="url(#lm-grad)" stroke-width="6" stroke-linecap="round" opacity=".55"/>
  </g>
  <rect x="86" y="168" width="340" height="176" rx="88" fill="none" stroke="url(#lm-grad)" stroke-width="18"/>"""

MARK_DEFS = GRAD + """
    <linearGradient id="lm-bg" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0" stop-color="#1A2150"/>
      <stop offset="1" stop-color="#0A0D24"/>
    </linearGradient>
    <radialGradient id="lm-glow" cx="0.5" cy="0.55" r="0.6">
      <stop offset="0" stop-color="#8B5CF6" stop-opacity=".35"/>
      <stop offset="1" stop-color="#8B5CF6" stop-opacity="0"/>
    </radialGradient>"""

def wordmark(ink):
    return f"""
  <g fill="none" stroke="{ink}" stroke-width="9" stroke-linecap="round" stroke-linejoin="round">
    <path d="M0 20 V80 H34"/>
    <path d="M50 20 V54 A24 24 0 0 0 98 54 V20"/>
    <path d="M116 80 V20 L142 60 L168 20 V80"/>
    <path d="M262 80 V20 H284 A17 17 0 0 1 284 54 H262 M281 54 L302 80"/>
    <path d="M316 80 L342 20 L368 80 M326 58 H358"/>
  </g>
  <clipPath id="lm-o"><circle cx="214" cy="50" r="26"/></clipPath>
  <path d="M184 60 C198 40 212 44 220 52 S236 60 246 40" clip-path="url(#lm-o)" fill="none" stroke="url(#lm-grad)" stroke-width="5" stroke-linecap="round" opacity=".9"/>
  <circle cx="214" cy="50" r="30" fill="none" stroke="url(#lm-grad)" stroke-width="9"/>"""

def svg(vb, body, defs, title):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{vb}" role="img" aria-label="{title}">\n'
            f'  <title>{title}</title>\n  <defs>{defs}\n  </defs>{body}\n</svg>\n')

def lockup(ink):
    return (f'\n  <g transform="scale({120/512})">{mark_body()}\n  </g>'
            f'\n  <g transform="translate(152 10)">{wordmark(ink)}\n  </g>')

def main():
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "lumora-mark.svg").write_text(svg("0 0 512 512", mark_body(), MARK_DEFS, "Lumora"))
    (OUT / "lumora-logo-dark.svg").write_text(svg("0 0 530 120", lockup("#FFFFFF"), MARK_DEFS, "Lumora"))
    (OUT / "lumora-logo-light.svg").write_text(svg("0 0 530 120", lockup("#0B1026"), MARK_DEFS, "Lumora"))
    (OUT / "lumora-wordmark-dark.svg").write_text(svg("-6 14 380 72", wordmark("#FFFFFF"), GRAD, "Lumora"))
    (OUT / "lumora-wordmark-light.svg").write_text(svg("-6 14 380 72", wordmark("#0B1026"), GRAD, "Lumora"))
    print("wrote", sorted(p.name for p in OUT.glob("*.svg")))

if __name__ == "__main__":
    main()
