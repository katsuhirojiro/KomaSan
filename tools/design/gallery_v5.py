#!/usr/bin/env python3
"""Build docs/design/mockups/v5/index.html: the six fifth-study screens.

Images are embedded as base64 data URIs so the page opens from disk with no server.

    python3 tools/design/gallery_v5.py
"""

import base64
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SHOTS = ROOT / "docs" / "design" / "mockups" / "v5"

SCREENS = [
    ("01-illustration-1920x1200.png", "01  Illustration",
     "Tools at the left edge, the two gauges beside them, the page under everything",
     "The shell is Clip Studio's tablet layout, drawn plainly: an even row of menu words, a "
     "52 px tool column at the left, size above opacity as two vertical gauges just inside "
     "it, and a 56 px strip of file verbs at the right. The size gauge is held: its number "
     "is live, the track is bright below the knob, and the tip is drawn on the page at its "
     "real 120 px."),
    ("02-brush-panel-1920x1200.png", "02  Illustration — the brush's panel",
     "The brush's own settings, with the gauges still where they were",
     "The panel opens from the tool column and stops there. Size and opacity do not move "
     "into it — they are still at the left, still under the same finger, still showing the "
     "same numerals."),
    ("03-animate-1920x1200.png", "03  Animate",
     "The drawing, the field, and one thumbnail per exposure",
     "One drawing at the size it will be seen, the exposures either side as skins, the "
     "camera field and the floor, and under it the frames themselves. The sheet is one tap "
     "away at the right rather than a tab in the bar."),
    ("04-xsheet-1920x1200.png", "04  X-sheet",
     "The sheet as OpenToonz draws it: frames down, levels across, nothing redesigned",
     "A narrow frame column with the current frame marked, one column per level with its "
     "own tint, name, eye and grip, uniform 26 px rows, a drawing's number at the top of "
     "its exposure and blanks below it. The scene ends at 24 and the end is a bar you drag; "
     "past it there is nothing yet. The four arrows at the right step frames and columns, "
     "and the three dots open the rest."),
    ("05-xsheet-selection-1920x1200.png", "05  X-sheet — an exposure selected and held",
     "D — Dial, frames 11–19, drawing 5: an edge, not a block",
     "The selection is the cell's own border in paper white with a tint you can still read "
     "the grid through, and a handle in its last corner. Scrolled sideways: the frame "
     "numbers did not move, and the columns that scrolled off simply closed up."),
    ("06-xsheet-more-1920x1200.png", "06  X-sheet — the rest of the operations",
     "Everything else, behind the three dots, about the range that is selected",
     "Insert, remove, hold more, repeat, blank, the scene's length, and the one operation "
     "that is also a gesture: extending the scene by dragging its end. The menu names the "
     "range it will act on."),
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
<title>Koma-San — fifth study, six screens</title>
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
  <h1>Koma-San <em>— fifth study: six screens, 1920 × 1200, the Redmi Pad SE in landscape</em></h1>
  <nav>{'  '.join(index)}</nav>
</header>
<main>{''.join(rows)}</main>
<footer>
  <b>What this pass changed:</b> the workspace tabs in the top bar are gone — illustration,
  storyboard and animation are what a project is, chosen when it is made, so the bar is a menu
  bar again: File, Edit, View, Brush, Layer, Frame, evenly pitched, small, tappable. Tools and
  the two gauges moved to the left edge, where a hand holding the tablet already is. The right
  edge keeps only the file's own verbs. And the X-sheet is no longer a house style: it is the
  sheet, drawn the way OpenToonz draws it, with the four arrows and the three dots added around
  it rather than into it.<br>
  <b>What is constant:</b> one shell, one clay accent, size and opacity as vertical gauges
  with live numerals that never leave the screen, and a canvas that chrome does not cover.<br>
  <b>What is not there:</b> workspace tabs, a right-hand instrument column, horizontal sliders,
  cards, pills, shadows, gradients, and any number that needs a second reading. No QML has
  been written for this pass.
</footer>
</html>
"""
    out = SHOTS / "index.html"
    out.write_text(html, encoding="utf-8")
    print("%s  %.1f MB" % (out.relative_to(ROOT), out.stat().st_size / 1e6))


if __name__ == "__main__":
    main()
