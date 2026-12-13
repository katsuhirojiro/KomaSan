#!/usr/bin/env python3
"""Build docs/design/mockups/v7/index.html: the colour panel, three screens.

Images are embedded as base64 data URIs so the page opens from disk with no server.

    python3 tools/design/gallery_v7.py
"""

import base64
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SHOTS = ROOT / "docs" / "design" / "mockups" / "v7"

SCREENS = [
    ("01-colour-panel-1920x1200.png", "01  Colour — the wheel, opened from the ink swatch",
     "Clip Studio's ring and square, at the right edge, one hand away",
     "The ring is hue and nothing else; the square inside it is saturation across and "
     "value down, at the hue the ring is showing. Two knots: one on the ring at the hue, "
     "one in the square at the saturation and value. Under them the colour said three "
     "ways — hex, HSV, RGB — then the last colours, then the two things you do with one: "
     "add it to the palette, or take it off the canvas."),
    ("02-colour-hue-1920x1200.png", "02  Colour — the ring under a finger",
     "Hue is the only thing that moves, and both knots say where it landed",
     "The knot on the ring grows while it is held and the square re-fills at the new hue, "
     "so the square is always the honest interior of the ring. The number changes as the "
     "finger moves; the drawing does not."),
    ("03-colour-in-scene-1920x1200.png", "03  Colour — the same panel in a scene",
     "One panel, at the same distance, whatever the project is",
     "Over the animate screen: the level row, the frames, flip and onion stay in place and "
     "the wheel opens where the ink swatch is. Colour is not a workspace and not a mode — "
     "it is the same panel, in the same corner, at every stage."),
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
<title>Koma-San — colour: three screens</title>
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
  <h1>Koma-San <em>— colour: three screens, 1920 × 1200, the Redmi Pad SE in landscape</em></h1>
  <nav>{'  '.join(index)}</nav>
</header>
<main>{''.join(rows)}</main>
<footer>
  <b>What this adds:</b> a colour panel, borrowed from Clip Studio Paint's wheel and drawn
  in this shell's hand — a hue ring, a saturation/value square inside it, two knots, and one
  line that says the colour in hex, HSV and RGB. It opens from the ink swatch in the right
  strip, so colour has one door and one place, in every mode.<br>
  <b>Not approved:</b> this is a proposal added to the design, not a change to the app. No
  QML has been written for it.
</footer>
</html>
"""
    out = SHOTS / "index.html"
    out.write_text(html, encoding="utf-8")
    print("%s  %.1f MB" % (out.relative_to(ROOT), out.stat().st_size / 1e6))


if __name__ == "__main__":
    main()
