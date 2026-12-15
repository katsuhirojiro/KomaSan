#!/usr/bin/env python3
"""Build docs/design/mockups/v3/index.html: the eight third-study screens.

Images are embedded as base64 data URIs so the page opens from disk with no server.

    python3 tools/design/gallery_v3.py
"""

import base64
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SHOTS = ROOT / "docs" / "design" / "mockups" / "v3"

SCREENS = [
    ("01-illustration-1920x1200.png", "01  Illustration",
     "The instrument at work — rail and gauges at the right edge",
     "Size gauge under a finger: the number, the column, the held knob, the paper readout and the brush's actual footprint on the page. Opacity sits above size, exactly where the original reference put it."),
    ("02-brush-panel-1920x1200.png", "02  Illustration — contextual panel",
     "The brush, beside the tool that opened it",
     "One hairline edge, no frame. Size and flow here are the rail's gauges, mirrored — the panel never becomes the only place to change them."),
    ("03-brush-shelf-1920x1200.png", "03  Brush selection",
     "A shelf of paper swatches, not a library of cards",
     "The category is a word with a rule under it; the current brush is a red tick and a lit name; the row under the finger is lit, not filled."),
    ("04-brush-studio-1920x1200.png", "04  Brush Studio",
     "The test sheet on the left, the parameters on the right",
     "One stroke at three sizes on the page, a wash field, the tip ladder at real size; pressure is a curve, texture is a material, and there is one button."),
    ("05-storyboard-1920x1200.png", "05  Storyboard",
     "Six shots of one leap, on paper, with the notes where they belong",
     "Panel letters and camera notes in the margins, the worked shot framed in oxide, the scene's shot list at the side, the pages below."),
    ("06-animate-1920x1200.png", "06  Animate",
     "The drawing is the screen; the timeline is a strip",
     "Three exposures of one key with its onion skins, an eighty-pixel strip with the frame ruler, three layer rows, the playhead, and the X-sheet one tap away."),
    ("07-xsheet-1920x1200.png", "07  X-sheet, opened on demand",
     "An exposure sheet, not a timeline blown up",
     "One cell per exposure, holds as brackets, dial numbers on twos, the background held for the shot, the camera move over its four frames, the current line marked and its lower edge ready to drag."),
    ("08-project-1920x1200.png", "08  Project creation",
     "A printed form on the desk",
     "The page at its proportion with dimension lines, presets drawn as proportions, fields ruled rather than boxed, one filled button."),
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
<title>Koma-San — third study, eight screens</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
  :root {{
    --desk: #282521; --panel: #312E28; --line: #3E392F;
    --ink1: #F3EFE4; --ink3: #9C9480; --ink4: #6E6757; --accent: #C4502F;
  }}
  * {{ box-sizing: border-box; }}
  html {{ background: var(--desk); }}
  body {{
    margin: 0; background: var(--desk); color: var(--ink1);
    font: 15px/1.55 -apple-system, "Segoe UI", Inter, system-ui, sans-serif;
  }}
  header {{
    position: sticky; top: 0; z-index: 2; background: rgba(40, 37, 33, .96);
    border-bottom: 1px solid var(--line); padding: 14px 24px 12px;
  }}
  h1 {{ margin: 0; font-size: 15px; font-weight: 600; }}
  h1 em {{ font-style: normal; color: var(--ink3); font-weight: 400; }}
  nav {{ display: flex; flex-wrap: wrap; gap: 4px 16px; margin-top: 8px; }}
  nav a {{ color: var(--ink3); text-decoration: none; font-size: 12px; }}
  nav a:hover {{ color: var(--ink1); }}
  figure {{ margin: 0; padding: 30px 24px 42px; border-bottom: 1px solid var(--line); }}
  figcaption {{ display: flex; flex-wrap: wrap; align-items: baseline; gap: 4px 14px; margin-bottom: 16px; }}
  .n {{ font-size: 13px; font-weight: 600; }}
  .n::before {{ content: ""; display: inline-block; width: 10px; height: 2px;
                background: var(--accent); margin-right: 8px; vertical-align: 4px; }}
  .s {{ font-size: 12px; color: #CFC8B7; }}
  .d {{ font-size: 12px; color: var(--ink3); flex: 1 1 340px; }}
  img {{ display: block; width: 100%; max-width: 1680px; height: auto;
         border: 1px solid var(--line); background: #1E1C18; }}
  footer {{ padding: 26px 24px 40px; color: var(--ink4); font-size: 12px; line-height: 1.7; }}
  footer b {{ color: var(--ink3); font-weight: 500; }}
</style>
<header>
  <h1>Koma-San <em>— third study: eight screens, 1920 × 1200, the Redmi Pad SE in landscape</em></h1>
  <nav>{'  '.join(index)}</nav>
</header>
<main>{''.join(rows)}</main>
<footer>
  <b>What is constant:</b> the shell and its menus, three workspaces, one vertical tool rail,
  the two dedicated gauges (opacity above size) that stay on screen while you draw, brush
  selection, brush studio, layer access, and a canvas that is never covered by chrome.<br>
  <b>What is variable:</b> only what the workspace needs — a brush panel, a shelf, a board's
  shot list, a strip of timeline, a sheet, a form.<br>
  <b>What is not there:</b> cards, shadows, gradients, pills, tab bars, docked desktop palettes.
  Hierarchy is made with hairlines, spacing and type; oxide appears only where something is
  happening now.
</footer>
</html>
"""
    out = SHOTS / "index.html"
    out.write_text(html, encoding="utf-8")
    print("%s  %.1f MB" % (out.relative_to(ROOT), out.stat().st_size / 1e6))


if __name__ == "__main__":
    main()
