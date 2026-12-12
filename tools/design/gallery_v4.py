#!/usr/bin/env python3
"""Build docs/design/mockups/v4/index.html: the seven fourth-study screens.

Images are embedded as base64 data URIs so the page opens from disk with no server.

    python3 tools/design/gallery_v4.py
"""

import base64
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SHOTS = ROOT / "docs" / "design" / "mockups" / "v4"

SCREENS = [
    ("01-illustration-1920x1200.png", "01  Illustration",
     "The page fills the screen; the instrument sits at its edge",
     "The drawing is cropped by the screen rather than framed by it. Six tools, then size and "
     "opacity in one well — the size gauge under a finger, its number live, its track bright "
     "below the knob, and a 120 px tip drawn on the page at 74 % zoom. The wash is three real "
     "strokes, still wet where the brush stopped."),
    ("02-brush-panel-1920x1200.png", "02  Illustration — the brush panel",
     "The brush's own settings, and nothing that belongs to the gauges",
     "Size and opacity are not in here: they are two inches to the right, always. What is here "
     "is what a brush owns — flow, wet edge, grain, texture, the pressure response — shown on a "
     "strip of the page's own paper."),
    ("03-storyboard-1920x1200.png", "03  Storyboard",
     "A board of shots on paper, read the way boards are read",
     "Six panels of one leap at six moments and six scales, letters and camera notes under each "
     "panel, the worked shot framed, the scene's shot list and timings at the side, the pages "
     "below."),
    ("04-animate-1920x1200.png", "04  Animate",
     "The drawing, the camera field, and the frames that follow it",
     "One drawing at the size it will be seen, the two exposures before and after it as onion "
     "skins, the pencil guide still visible, the field guide showing what the camera holds — and "
     "under it the frames themselves, one thumbnail per exposure."),
    ("05-xsheet-1920x1200.png", "05  X-sheet",
     "Frames down, levels across, and the sheet's own structure kept",
     "Twenty rows of 34 px, one column per level with its own width, the frame column and the "
     "column headers pinned while the sheet is scrolled to frame 12. A drawing's number sits at "
     "the top of its run; the run's length is a bracket you can see, not a number you have to "
     "read."),
    ("06-xsheet-selection-1920x1200.png", "06  X-sheet — an exposure selected and held",
     "Nine frames of one drawing, selected, with the hold made visible",
     "D — Dial, frames 11–19, drawing 5: the number at the top, the hold's spine down the run, "
     "the selection as an edge and a tint you can still read the grid through, and a handle at "
     "the corner to extend it. The sheet is scrolled sideways here; the frame numbers did not "
     "move."),
    ("07-xsheet-controls-1920x1200.png", "07  X-sheet — the controls for the selection",
     "The operations where the selection is, not in a menu",
     "Insert, remove, hold, repeat, blank, the number of frames, copy and paste — in one bar "
     "attached to the sheet, with the selected range named at its left, and the transport below."),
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
<title>Koma-San — fourth study, seven screens</title>
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>
  :root {{
    --desk: #232323; --panel: #2B2B2B; --line: #383838;
    --ink1: #EFEDE7; --ink3: #8B8882; --ink4: #6B6862; --accent: #B0533A;
  }}
  * {{ box-sizing: border-box; }}
  html {{ background: var(--desk); }}
  body {{
    margin: 0; background: var(--desk); color: var(--ink1);
    font: 15px/1.55 -apple-system, "Segoe UI", Inter, system-ui, sans-serif;
  }}
  header {{
    position: sticky; top: 0; z-index: 2; background: rgba(35, 35, 35, .96);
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
  .s {{ font-size: 12px; color: #C9C6BF; }}
  .d {{ font-size: 12px; color: var(--ink3); flex: 1 1 340px; }}
  img {{ display: block; width: 100%; max-width: 1680px; height: auto;
         border: 1px solid var(--line); background: #1C1C1C; }}
  footer {{ padding: 26px 24px 40px; color: var(--ink4); font-size: 12px; line-height: 1.7; }}
  footer b {{ color: var(--ink3); font-weight: 500; }}
</style>
<header>
  <h1>Koma-San <em>— fourth study: seven screens, 1920 × 1200, the Redmi Pad SE in landscape</em></h1>
  <nav>{'  '.join(index)}</nav>
</header>
<main>{''.join(rows)}</main>
<footer>
  <b>What this pass changed:</b> the canvas is no longer a framed picture — it fills the screen and
  is cropped by it. The chrome stopped being a themed mockup: no letterspaced capitals, no
  orange numbers, no card anywhere. The X-sheet went back to being an exposure sheet — frames
  as rows, levels as columns, headers and frame numbers pinned, holds drawn as holds.<br>
  <b>What is constant across all seven:</b> one shell and its menus, three workspaces, one vertical
  tool column, size above opacity as dedicated vertical controls that never leave the screen,
  brush selection, layer access, and a canvas that is never covered by chrome while you draw.<br>
  <b>What is not there:</b> card grids, shadows, gradients, pills, tab bars, docked desktop
  palettes, and any accent that is not doing a job. Clay appears where a finger is, where the
  playhead is, and nowhere else.
</footer>
</html>
"""
    out = SHOTS / "index.html"
    out.write_text(html, encoding="utf-8")
    print("%s  %.1f MB" % (out.relative_to(ROOT), out.stat().st_size / 1e6))


if __name__ == "__main__":
    main()
