#!/usr/bin/env python3
"""Build docs/design/mockups/index.html: the twelve mockups in one page.

The images are embedded as base64 data URIs, so the page opens from disk with no
server and no network - which is how it is reviewed.

    python3 tools/design/gallery.py
"""

import base64
import os
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SHOTS = ROOT / "docs" / "design" / "mockups"

SCREENS = [
    ("01-illustration-1920x1200.png", "01  Illustration", "Canvas workspace",
     "Page 4:3, 73 % of the width, tool rail 56 px, no panel over the drawing."),
    ("02-storyboard-1920x1200.png", "02  Storyboard", "Board workspace",
     "Four panels with captions in the paper, page strip and page codes below."),
    ("03-animate-1920x1200.png", "03  Animate", "Animation workspace",
     "Five drawings of one bounce along the path of action, on twos."),
    ("04-design-system-1920x1200.png", "04  Design system", "The rules the twelve obey",
     "Colour, type, spacing, radii, components and the six control states."),
    ("05-new-project-1920x1200.png", "05  New project", "Project creation",
     "Type cards, preset page with real millimetres, primary action rightmost."),
    ("06-brush-studio-1920x1200.png", "06  Brush Studio", "Brush panel open",
     "344 px panel; the page keeps 77 % of the surface that is left."),
    ("07-page-manager-1920x1200.png", "07  Page manager", "Full-screen sheet",
     "4 × 3 grid, selection ring, page codes, the add tile in slot 12 only."),
    ("08-xsheet-1920x1200.png", "08  X-sheet", "Exposure sheet over the drawing",
     "Timing bars, hold marks, the current frame; the drawing keeps 60 %."),
    ("09-settings-1920x1200.png", "09  Settings", "Interface / Input / Canvas",
     "One scroll, switches right, values right-aligned, one accent."),
    ("10-empty-state-1920x1200.png", "10  Empty", "First run",
     "Invitation centred, recent projects present but honestly empty."),
    ("11-loading-state-1920x1200.png", "11  Loading", "Opening a project",
     "Progress card with the file, its size and what is being read."),
    ("12-error-state-1920x1200.png", "12  Error", "A file that cannot open",
     "Banner states the reason, the row is marked, nothing is lost."),
]


def main():
    rows, index = [], []
    for i, (name, title, sub, note) in enumerate(SCREENS):
        path = SHOTS / name
        data = base64.b64encode(path.read_bytes()).decode("ascii")
        anchor = "s%02d" % (i + 1)
        index.append('<a href="#%s">%s</a>' % (anchor, title.split("  ")[0]))
        rows.append(f"""
  <figure id="{anchor}">
    <figcaption>
      <span class="n">{title}</span>
      <span class="s">{sub}</span>
      <span class="d">{note}</span>
      <span class="f">{name}</span>
    </figcaption>
    <img src="data:image/png;base64,{data}" width="1920" height="1200"
         alt="{title} — {sub}">
  </figure>""")

    html = f"""<!doctype html>
<html lang="en">
<meta charset="utf-8">
<title>Koma-San — twelve mockups, 1920 × 1200</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
  :root {{
    --canvas: #0B0D10; --window: #101318; --chrome: #15181E; --panel: #1A1E25;
    --line: #2A313A; --ink100: #F2F4F7; --ink300: #B9C0CB; --ink500: #7C8592;
    --accent: #7E9AC0;
  }}
  * {{ box-sizing: border-box; }}
  html {{ background: var(--canvas); }}
  body {{
    margin: 0; background: var(--canvas); color: var(--ink100);
    font: 15px/1.55 -apple-system, "Segoe UI", Inter, system-ui, sans-serif;
    -webkit-font-smoothing: antialiased;
  }}
  header {{
    position: sticky; top: 0; z-index: 2;
    background: rgba(11, 13, 16, .94); backdrop-filter: blur(12px);
    border-bottom: 1px solid var(--line); padding: 14px 24px 12px;
  }}
  h1 {{ margin: 0; font-size: 15px; font-weight: 600; letter-spacing: .01em; }}
  h1 em {{ font-style: normal; color: var(--ink500); font-weight: 400; }}
  nav {{ display: flex; flex-wrap: wrap; gap: 4px 14px; margin-top: 8px; }}
  nav a {{
    color: var(--ink500); text-decoration: none; font-size: 12px;
    font-variant-numeric: tabular-nums; padding: 2px 0;
  }}
  nav a:hover {{ color: var(--ink100); }}
  .scroller {{ overflow-x: auto; }}
  figure {{ margin: 0; padding: 28px 24px 40px; border-bottom: 1px solid var(--line); }}
  figcaption {{ display: flex; flex-wrap: wrap; align-items: baseline; gap: 4px 14px; margin-bottom: 14px; }}
  .n {{ font-size: 13px; font-weight: 600; }}
  .s {{ font-size: 12px; color: var(--ink300); }}
  .d {{ font-size: 12px; color: var(--ink500); flex: 1 1 320px; }}
  .f {{ font-size: 11px; color: #59606B; font-family: ui-monospace, Menlo, monospace; }}
  img {{
    display: block; width: 100%; max-width: 1600px; height: auto;
    border: 1px solid var(--line); border-radius: 6px; background: var(--window);
  }}
  footer {{ padding: 24px; color: var(--ink500); font-size: 12px; }}
</style>
<header>
  <h1>Koma-San <em>— twelve screens, 1920 × 1200 px, the Redmi Pad SE's landscape size</em></h1>
  <nav>{'  '.join(index)}</nav>
</header>
<main>{''.join(rows)}
</main>
<footer>Every value is a Theme.js token at the interface scale of 1.25. Click a screen in
the index above to jump to it; the images are full resolution.</footer>
</html>
"""
    out = SHOTS / "index.html"
    out.write_text(html, encoding="utf-8")
    print("%s  %.1f MB" % (out.relative_to(ROOT), out.stat().st_size / 1e6))


if __name__ == "__main__":
    main()
