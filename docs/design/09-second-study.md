# 09 — Second visual study

The first attempt was rejected for being a design system with a drawing app around it:
flat charcoal, one accent doing the work, uniform cards, arbitrary spacing. This study
starts from two products that are actually used to draw, and from the decisions they
make, not from their colour values.

Screens: `docs/design/mockups/v2/` (eight, 1920 × 1200). Open `v2/index.html`.
Generator: `tools/design/v2kit.py` (tokens, glyphs, palette/control primitives) and
`tools/design/v2.py` (the eight compositions).

## What was studied

Actual interfaces, not only the manuals: the Procreate canvas with its Actions panel
open, its Layers panel, its size/opacity slider dock; Clip Studio Paint's Simple mode on
a tablet (floating capsules over a light grey desk, a single vertical tool strip, two
full-width sliders), its Studio mode palettes (framed windows, 22 px title bars, 1 px
controls, dense swatch grids, tiny utility glyph rows).

## What was taken

**From Procreate**

* One horizontal tool row above the page: workspace cluster at the left, paint tools and
  layers/colour at the right, the document's name in the middle.
* A dedicated size and opacity dock at the left edge, present only while painting.
* Panels are opened *from their tool* and are contextual: one at a time, anchored.
* Layers are flat rows — thumbnail, name, blend letter, opacity — with a single accent
  fill marking the selected row and nothing else coloured.
* The interface can disappear; the drawable area is the whole screen.

**From Clip Studio Paint**

* Framed palettes: 1 px outline, 22 px title bar with a menu glyph, a centred 9 px title,
  fold and close glyphs. They stack in columns and share one hairline each.
* A command bar with real menus, and a tool hierarchy (tool → sub tool) instead of one
  flat toolbar.
* Dense rows: the exposure sheet, the timeline, the layer list. Information density is a
  feature, not something to hide behind whitespace.
* Simple mode and Studio mode as two named levels of the same application.
* Tablet layouts that put the canvas in the middle of a ring of palettes.

**Not copied**

* Procreate's chrome floats over the artwork. Here the page always sits on a desk with a
  margin wider than the chrome, so no control ever covers a drawing. A covered page and a
  full-bleed page are different products.
* No logos, no proprietary artwork, no screen redrawn line for line.

## The visual language

* **Two appearances, one structure.** `paper` (light) and `graphite` (dark) differ only in
  tone. The page is `#FBFAF5` / `#FDFCF7` — the brightest thing in both.
* **Tone does the work.** Four ink steps and two hairline strengths. No shadows, no
  gradients, no glass, no rounded cards. Radii are 2 px on controls and windows, 3 px on
  the project dialog.
* **One accent**, `#3F5A72`, only where a state must be unmistakable: a selected palette
  row, the current frame, focus. Every screen is meant to read as finished without it.
* **Controls** are 1 px bordered rectangles (fields, buttons, palettes) or plain text
  between hairlines. The only pill in the interface is a switch, which is a switch.
* **Type**: Inter at 8 / 9 / 10 / 11 / 12 / 15 px, 9 px uppercase letterspaced for group
  titles, tabular figures for every number that can change.
* **Glyphs**: one 20 px grid, 1.4 px stroke, open strokes only.

## The three workspaces are three compositions

| | Illustration | Storyboard | Animate |
|---|---|---|---|
| borrowed from | Procreate | Clip Studio Studio mode | Clip Studio timeline |
| chrome | 40 px bar + 46 px dock | 36 px command bar + two palette columns | 36 px bar + 52 px rail + right column |
| middle | the page, 73 % of the width | the board on paper, 4 panels | the drawing, 3 exposures |
| bottom | nothing | page strip | exposure timeline |
| accent | active tool | selected layer | current cell + playhead |

## Screens

1. **Illustration** — the page is the screen. One head, one runway, the shadow hatched.
2. **Storyboard** — palettes at both edges, board in the middle, annotations in the panel
   margins where a board artist writes them (`W · static`, `M · pan →`), page strip below.
3. **Animate** — three drawings on an arc (previous, current, next), the timeline showing
   six drawings on fours, the camera row reading `static … pan →`.
4. **Brush Studio** — set list, the stroke at six sizes on the actual page, grain and tip
   thumbnails, one pressure curve, then only the settings that exist.
5. **X-sheet** — the light appearance at full size: exposure lines with the drawing at the
   head of each, dial numbers, camera column, the current row marked, the current drawing
   beside the sheet.
6. **Project creation** — a task, not a workspace: the page at proportion with dimension
   marks, presets shown as proportions, the fields a project needs including its name.
7. **Layers and contextual palettes** — brush in context at the top of the column, layers
   with blend modes and one accent row, colour with wheel, value bar, recents and swatches.
8. **Light and dark** — the same screen twice, the tokens that differ, the rules that do
   not, and where the vocabulary came from.

## Not done

* No QML has been changed. The interface in `src/ui/qml` is still the rejected one.
* These are drawn, not rendered from QML: spacing and sizes are exact, text metrics are
  approximated, and no state is shown in motion.
* Interaction model (gesture map, panel behaviour, disappearing interface) is described
  here, not demonstrated as frames.

## Review copy

Landscape A4, one screen per page, images inserted by URL from commit `dc6dc34`:
https://docs.google.com/document/d/1k-GXLkLDXDVgFXZDV3OAwnZHjbiYSFn9Z6oYCeDBqZ8/edit

If a screen is re-rendered, the document keeps showing the old image until the URLs are
re-pointed at the new commit.
