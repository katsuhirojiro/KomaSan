#!/usr/bin/env python3
"""Build docs/design/mockups/v7/index.html: the seventh study — colour and the new project.

Images are embedded as base64 data URIs so the page opens from disk with no server.

    python3 tools/design/gallery_v7.py
"""

import base64
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SHOTS = ROOT / "docs" / "design" / "mockups" / "v7"

SCREENS = [
    ("01-colour-panel-1920x1200.png", "01  Colour",
     "CSP's ring, with the square inside it",
     "The ring is hue and nothing else; the square is saturation across and value "
     "down, filled at the hue the ring is showing. Two knots — one in the band, one "
     "in the square. Under them the colour said three ways, then the last eight "
     "colours, then the two verbs worth having."),
    ("02-colour-hue-1920x1200.png", "02  Colour — the ring under a finger",
     "One thing moves, and both knots say where it landed",
     "The knot grows while it is held and the square re-fills at the new hue, so the "
     "square is always the honest interior of the ring."),
    ("03-colour-in-scene-1920x1200.png", "03  Colour — the same panel in a scene",
     "One panel, at the same distance, whatever the project is",
     "Over animate: the level row, the frames, flip and onion stay where they are and "
     "the wheel opens from the ink swatch. Colour is not a workspace and not a mode."),

    ("04-file-menu-1920x1200.png", "04  File",
     "Where a new project comes from",
     "The menu bar is the only place a project starts: File, and New project at the "
     "top of it. No workspace tabs, no plus button in a corner, no second way in."),
    ("05-new-project-illustration-1920x1200.png", "05  New project — Illustration",
     "Every setting an illustration has, and none it has not",
     "Name, folder, canvas preset, width and height, resolution in dpi, the unit it is "
     "measured in, colour depth, background, how many layers and what they are called, "
     "and the margins — basic frame and safety — with the physical size the dpi works "
     "out to."),
    ("06-new-project-multi-page-1920x1200.png", "06  New project — Multi-page",
     "A stack of pages on one layout, with the options a stack needs",
     "Name, folder, page preset, size in px, dpi, colour, page count, the imported "
     "template, layers per page, numbering, page content, bleed, binding, facing pages "
     "and a separate cover."),
    ("07-new-project-animation-1920x1200.png", "07  New project — Animation",
     "A dpi too: film is drawn at a size, not at a guess",
     "Width and height, resolution, colour depth, frame rate, frames, the exposure "
     "everything starts on, the levels, the background and whether it loops — and the "
     "sheet it will open with, blank until it is drawn."),

    ("08-new-project-template-1920x1200.png", "08  New project — the template",
     "Any image, laid under the paper of every page",
     "PNG, JPG, TIFF, PSD or WEBP, on its own locked layer: fitted, faded if you like, "
     "hideable, drawn over. Replace it once and all twenty-four pages follow — "
     "including the pages you add afterwards."),
    ("09-pages-manager-1920x1200.png", "09  Pages — the page manager",
     "Every page at once; tap one to go to it",
     "Twenty-four pages as twenty-four files, the open one edged in clay. Open, add, "
     "duplicate, delete, move, pair into a spread, align the file names — every one of "
     "them acts on disk the moment it is pressed."),
    ("10-pages-delete-1920x1200.png", "10  Pages — a page deleted, live",
     "The file is gone and the grid has already closed the gap",
     "No confirmation dialog, no pending state, no Save afterwards: page-07.png is "
     "erased, 8–24 are renumbered 7–23, and Undo puts the file back. The only progress "
     "the app shows is which file it is writing."),
    ("11-storage-1920x1200.png", "11  Where it saves",
     "One folder you choose — a tablet's own storage, an SD card, a synced drive",
     "The project is a folder: an index and one file per page. Written on every change, "
     "erased on every delete, so the same folder opens on a PC as the same 24 pages. "
     "Nothing is buffered, so there is nothing to reconcile."),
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
<title>Koma-San — colour, the new project, and its pages</title>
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
  <h1>Koma-San <em>— colour, the new project, and a folder of pages: eleven screens, 1920 × 1200</em></h1>
  <nav>{'  '.join(index)}</nav>
</header>
<main>{''.join(rows)}</main>
<footer>
  <b>Colour:</b> Clip Studio Paint's wheel, drawn in this shell's hand — a hue ring, the
  saturation and value square inside it, two knots, and one line that says the colour in
  hex, HSV and RGB. It opens from the ink swatch, so colour has one door and one place, in
  every mode.<br>
  <b>New project:</b> the type is the first decision and the only one that changes the
  rest of the sheet. The middle type is a <b>multi-page project</b> — a stack of pages on
  one layout — because that is what a board, a comic and a picture book all are.<br>
  <b>Pages:</b> a multi-page project is a folder — an index and one file per page —
  written on every change. Add a page, delete a page, replace the template: the files
  change as you press, and the same folder is the same work on a tablet or a PC.<br>
  <b>Not approved:</b> all of it is a proposal added to the design, not a change to the app.
  No QML has been written for either.
</footer>
</html>
"""
    out = SHOTS / "index.html"
    out.write_text(html, encoding="utf-8")
    print("%s  %.1f MB" % (out.relative_to(ROOT), out.stat().st_size / 1e6))


if __name__ == "__main__":
    main()
