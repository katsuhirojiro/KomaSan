#!/usr/bin/env python3
"""Build docs/design/mockups/v6/index.html: the seven sixth-study screens.

Images are embedded as base64 data URIs so the page opens from disk with no server.

    python3 tools/design/gallery_v6.py
"""

import base64
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SHOTS = ROOT / "docs" / "design" / "mockups" / "v6"

SCREENS = [
    ("01-illustration-1920x1200.png", "01  Illustration",
     "The palette dropped to where a thumb already is",
     "The tool column and both gauges start 62 pt below the menu bar instead of "
     "touching it, so brush, eraser and size are all inside the arc of a hand "
     "holding the tablet at its edges. The palette's plate starts with the first "
     "tool; above it is the shell's own corner. Size is held: live numeral, filled "
     "track, and the 120 px tip drawn on the page at 74 %."),
    ("02-brush-panel-1920x1200.png", "02  Illustration — the brush's panel",
     "The panel opens beside the palette, at the same latitude",
     "It starts where the tools start and stops at the column: the gauges stay to "
     "its left, still under the same finger, still showing the numbers that matter "
     "while the brush is being adjusted."),
    ("03-animate-1920x1200.png", "03  Animate",
     "Levels you can switch, onion skin you can see, a flip you can hold",
     "A level row above the frames — every column of the sheet, in the sheet's "
     "order, tapping one makes it the column the next stroke lands in. Onion skin "
     "is on, two cels back in the previous colour and one ahead in the next, drawn "
     "at step opacity so the further away one is fainter. Flip runs the level under "
     "the thumb while it is held. Under all of it, one thumbnail per drawing of the "
     "level, the exposed one edged and underlined."),
    ("04-onion-skin-1920x1200.png", "04  Animate — the onion skin's settings",
     "What CSP puts in a dialog, given room to be read",
     "Cels before and after counted separately, the colour they are drawn in — mono, "
     "half or full — the previous and next colours, and the opacity those skins start "
     "at and fall off by. Registering them as a light table is the last line, because "
     "that is what it is for: a copy you can move, not a ghost you can only look at."),
    ("05-xsheet-1920x1200.png", "05  X-sheet",
     "The sheet as OpenToonz draws it, with the active column named",
     "Frame column, one column per level with its own tint, header, eye and width "
     "grip, uniform rows, a drawing's number at the top of its exposure and blanks "
     "under it. A — Sky is the column in hand, so its header is edged in paper and "
     "underlined in clay. Four arrows at the right step frames and columns; the three "
     "dots open the rest."),
    ("06-xsheet-selection-1920x1200.png", "06  X-sheet — an exposure selected and held",
     "D — Dial, frames 11–19, drawing 5: the cells' own edge",
     "The selection is the border of the cells in paper white over a 14-alpha tint, "
     "with a handle in its last corner. The sheet is scrolled sideways; the frame "
     "numbers stayed, and D's header says which column the selection is in."),
    ("07-xsheet-more-1920x1200.png", "07  X-sheet — the rest of the operations",
     "Insert, remove, hold, repeat, blank, length — against the range selected",
     "The menu opens from the three dots and names the range it will act on. "
     "Extending the scene is also a gesture: the bar at its end."),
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
<title>Koma-San — sixth study, seven screens</title>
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
  <h1>Koma-San <em>— sixth study: seven screens, 1920 × 1200, the Redmi Pad SE in landscape</em></h1>
  <nav>{'  '.join(index)}</nav>
</header>
<main>{''.join(rows)}</main>
<footer>
  <b>What this pass changed:</b> the left palette and both gauges came down a hand's
  width from the corner, because the corner is the one place a thumb cannot reach
  without regripping. Animate got the three things it was missing: a level row that
  switches the column you draw in, an onion skin you can see and then adjust — cels
  before and after, colour mode, start and step opacity — and a flip that runs the
  level while you hold it. The sheet says which column is in hand.<br>
  <b>What is constant:</b> one shell, one clay accent, size and opacity vertical and
  always on screen, and a canvas chrome does not cover.<br>
  <b>What is not there:</b> cards, pills, shadows, horizontal sliders, and any number
  that has to be read twice. No QML has been written for this pass.
</footer>
</html>
"""
    out = SHOTS / "index.html"
    out.write_text(html, encoding="utf-8")
    print("%s  %.1f MB" % (out.relative_to(ROOT), out.stat().st_size / 1e6))


if __name__ == "__main__":
    main()
