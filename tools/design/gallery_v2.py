#!/usr/bin/env python3
"""Build docs/design/mockups/v2/index.html: the eight second-study screens.

Images are embedded as base64 data URIs so the page opens from disk with no server.

    python3 tools/design/gallery_v2.py
"""

import base64
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SHOTS = ROOT / "docs" / "design" / "mockups" / "v2"

SCREENS = [
    ("01-illustration-1920x1200.png", "01  Illustration",
     "Procreate's read: the page owns the screen",
     "Tool row on top, size and opacity docked at the left edge, nothing over the page."),
    ("02-storyboard-1920x1200.png", "02  Storyboard",
     "Clip Studio's read: framed palettes in columns",
     "Command bar, tool and layer palettes at the left, scene and notes at the right, the board in the middle."),
    ("03-animate-1920x1200.png", "03  Animate",
     "Clip Studio's timeline, Procreate's quiet chrome",
     "Three drawings of one bounce on an arc; the exposure timeline carries the scene's layers."),
    ("04-brush-studio-1920x1200.png", "04  Brush Studio",
     "The brush as its own room",
     "Set list, stroke at size on the page, tip and grain, and a settings stack that shows one curve, not twelve sliders."),
    ("05-xsheet-1920x1200.png", "05  X-sheet",
     "The sheet as a document — the light appearance at full size",
     "Exposure lines with the drawing at the head of each, dial numbers, camera column, the current row marked."),
    ("06-project-creation-1920x1200.png", "06  Project creation",
     "A task, not a workspace",
     "The page at proportion with its dimensions, presets as proportions, and the fields a project actually needs."),
    ("07-layers-palettes-1920x1200.png", "07  Layers and contextual palettes",
     "How the palettes stack",
     "Brush in context, layers with blend modes and an accent selection, colour wheel with value bar and recents."),
    ("08-light-and-dark-1920x1200.png", "08  Light and dark",
     "One structure, two appearances",
     "The same screen in unbleached paper and warm graphite, then the tokens that differ and the rules that do not."),
]


def main():
    rows, index = [], []
    for i, (name, title, sub, note) in enumerate(SCREENS):
        data = base64.b64encode((SHOTS / name).read_bytes()).decode("ascii")
        anchor = "s%02d" % (i + 1)
        index.append('<a href="#%s">%s</a>' % (anchor, title.split("  ")[0]))
        rows.append(f"""
  <figure id="{anchor}">
    <figcaption>
      <span class="n">{title}</span>
      <span class="s">{sub}</span>
      <span class="d">{note}</span>
    </figcaption>
    <img src="data:image/png;base64,{data}" width="1920" height="1200" alt="{title}">
  </figure>""")

    html = f"""<!doctype html>
<html lang="en">
<meta charset="utf-8">
<title>Koma-San — second study, eight screens</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
  :root {{
    --desk: #262320; --panel: #2B2823; --line: #3B362E;
    --ink1: #EEE9DF; --ink3: #8C8577; --ink4: #635D51;
  }}
  * {{ box-sizing: border-box; }}
  html {{ background: var(--desk); }}
  body {{
    margin: 0; background: var(--desk); color: var(--ink1);
    font: 15px/1.55 -apple-system, "Segoe UI", Inter, system-ui, sans-serif;
  }}
  header {{
    position: sticky; top: 0; z-index: 2; background: rgba(38, 35, 32, .95);
    backdrop-filter: blur(12px); border-bottom: 1px solid var(--line);
    padding: 14px 24px 12px;
  }}
  h1 {{ margin: 0; font-size: 15px; font-weight: 600; }}
  h1 em {{ font-style: normal; color: var(--ink3); font-weight: 400; }}
  nav {{ display: flex; flex-wrap: wrap; gap: 4px 16px; margin-top: 8px; }}
  nav a {{ color: var(--ink3); text-decoration: none; font-size: 12px; }}
  nav a:hover {{ color: var(--ink1); }}
  figure {{ margin: 0; padding: 30px 24px 42px; border-bottom: 1px solid var(--line); }}
  figcaption {{ display: flex; flex-wrap: wrap; align-items: baseline; gap: 4px 14px; margin-bottom: 16px; }}
  .n {{ font-size: 13px; font-weight: 600; }}
  .s {{ font-size: 12px; color: #C7C0B2; }}
  .d {{ font-size: 12px; color: var(--ink3); flex: 1 1 340px; }}
  img {{ display: block; width: 100%; max-width: 1680px; height: auto;
         border: 1px solid var(--line); background: #1E1B18; }}
  footer {{ padding: 26px 24px 40px; color: var(--ink4); font-size: 12px; }}
</style>
<header>
  <h1>Koma-San <em>— second study: eight screens, 1920 × 1200, the Redmi Pad SE in landscape</em></h1>
  <nav>{'  '.join(index)}</nav>
</header>
<main>{''.join(rows)}</main>
<footer>Drawn from a 1536 × 960 logical grid at interface scale 1.25. No accent colour is
present in any screen except a selected row, the playhead and focus.</footer>
</html>
"""
    out = SHOTS / "index.html"
    out.write_text(html, encoding="utf-8")
    print("%s  %.1f MB" % (out.relative_to(ROOT), out.stat().st_size / 1e6))


if __name__ == "__main__":
    main()
