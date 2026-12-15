# 10 — Third study: the side controls come back, the components go

Pass two was rejected for a reason I had to take literally: it was a *system* of well-made
components arranged around a canvas. The side controls — the thing the product actually
needs while drawing — had been diluted into a dock of sliders, and then into a panel. That
was a regression against the original reference, not a refinement of it.

This pass starts from the interface that was asked for, and from what CSP's *mobile*
interface does well, not from its desktop studio mode.

Screens: `docs/design/mockups/v3/` — open `v3/index.html`.
Generator: `tools/design/v3kit.py` (the language) and `tools/design/v3.py` (the eight
compositions). No QML has been touched.

## 1. The side interface, restored and specified

The original reference: a narrow tool rail at the edge of the drawing surface and, beside
it, **two dedicated controls, opacity above size**, which you press and drag up or down to
change a value, with the number showing while it moves. That is what is drawn here, on the
**right edge**, and it is present in Illustration, Brush Studio and Animate.

What each gauge is:

| | Size | Opacity |
| --- | --- | --- |
| travel | 1 – 256 px, exponential (60 px of finger travel doubles it) | 0 – 100 %, linear |
| on the track | the value's numeral above, `px` beside it, the name under it | the numeral above, `%` beside it, the name under it |
| the mark | a column of ink from the knob to the zero end, a solid knob | the same |
| under the finger | knob turns oxide, column turns oxide, the readout chip appears on the board beside the knob with a leader to it | the same, one gauge up |
| on the page | the brush's footprint at actual size, with four ticks and a centre point | a second tap on the opacity gauge samples nothing — it only changes mass, so no footprint |

Rules the drawing keeps:

* They are **never inside a panel**, never horizontal, never collapsed into a settings row.
  They occupy the rail's own column, between the tools and the layer cluster.
* They are **two separate controls**, divided by a hairline, each with its own name and its
  own number — not one slider with a toggle.
* The finger can leave the control while dragging: the value follows the *movement*, so the
  hand never has to stay inside a 40 px track.
* Values are also readable at rest — the numbers are permanently on the gauge, not only in
  the chip.
* Mirroring the rail for the left hand mirrors the gauges with it; nothing else moves.

## 2. What was taken from CSP's mobile interface — and what was refused

Taken:

* **Tool → sub-tool as a shelf, not a screen.** The rail chooses a family (pencil, wash,
  marker, eraser, lasso, transform) and the shelf opens with that family's brushes, each
  drawn with its own mark on a strip of paper. Switching costs one tap and never hides the
  drawing.
* **Contextual settings beside the thing they belong to.** The brush panel opens from the
  rail's brush, on the rail's side, one hairline from it, and closes with `Done`.
* **Big functionality summoned on demand.** The X-sheet is a sheet over the canvas opened
  from the timeline's end, not a permanent pane: one cell per exposure, holds as brackets,
  dial numbers on twos, the current line marked, its lower edge ready to drag.
* **Density is a feature.** The exposure sheet, the layer rows and the shot list are dense,
  because that is what the work is. Density lives in the sheet, never in the chrome.
* **A canvas that is never covered.** No floating chrome over the page. Panels take space
  from the canvas, they do not lie on top of it.

Refused, though CSP has them: desktop studio mode, rows of docked palettes, a command bar
full of glyphs, a tab per palette, workspace switching as a mode, and a miniaturised desktop
laid on a tablet. The three workspaces here are *one* shell with one variable region.

## 3. Art direction: the rules that replaced the component library

* **No cards.** Nothing is a rounded rectangle on a panel. The only filled shapes are the
  page, the paper swatch strips, the knob, the colour well, the `Done`/`Create page` button
  and the current exposure.
* **One hairline is a border.** Panels are an edge, not a box; fields are a rule under the
  value, not a rectangle around it; the sheet is paper, not a window.
* **Type carries hierarchy.** 7–8 px letterspaced small caps name things; 11–13 px text is
  what you read; a serif at 23–36 px is the document, the brush, the sheet — the voice of
  the work rather than the voice of the UI. Numbers are tabular and right-aligned in
  columns.
* **One accent, meaning "now".** Oxide `#C4502F` marks a gauge under a finger, the
  playhead, the current exposure, the chosen workspace's rule, the selected row's tick,
  the footprint and a field's caret. It is never decoration and never a background.
* **Icons are objects.** A nib, a sharpened pencil, a chisel marker, a rubber with its cut,
  a stack of sheets. Solid silhouettes with one knockout line, on a 20-unit grid, drawn —
  not a line-icon family.
* **Spacing is measured.** 6 / 12 / 18 / 30 px rhythm, an 8 px rail pitch, 46 px top bar,
  26 px status line. Nothing is eyeballed per screen; the same rail appears in three
  workspaces at the same coordinates.

## 4. The screens, and what each one is showing

1. **Illustration** — the whole instrument: rail, gauges in use (size held), readout chip,
   footprint, a drawing whose sky is being washed in from the corner with a wet edge.
2. **Illustration, brush panel** — the contextual pane; its `Size` and `Flow` are the
   gauges mirrored, and it says so in one line rather than teaching it twice.
3. **Brush selection** — the shelf: category words, one paper swatch column, the current
   brush as a red tick, the pressed row lit rather than filled.
4. **Brush Studio** — the test sheet (three sizes, a wash field, the tip ladder) with the
   parameters as ruled sliders, a pressure curve, and texture as three materials.
5. **Storyboard** — six shots of the leap, letters and camera notes in the margins, the
   worked shot framed, the shot list with timings, three pages below.
6. **Animate** — drawing first: an 860 × 630 page with three exposures and their onion
   skins, then an 80 px strip: transport, frame ruler, three layer rows, playhead, X-sheet.
7. **X-sheet** — the sheet, page-tinted, one cell per exposure, the current line marked,
   the hold's edge ready to drag, its own command row.
8. **Project creation** — a printed form: dimension lines on the page, presets as
   proportions, ruled fields, one filled button.

## 5. What is still not true

* No QML has been changed; `src/ui/qml` still holds the earlier interface.
* These are drawn at exact sizes but with approximate text metrics, and nothing is shown
  in motion — the drag, the ink, and the panel's arrival are described, not animated.
* The drawings inside the pages are placeholders standing in for an artist's work; they
  are not part of the interface.
* No performance or latency claim is made anywhere in this document.

## Review copy

Landscape A4, one screen per page, images inserted by URL from commit `98a3445`:

https://docs.google.com/document/d/1kn9EoFtShH3Rpql3q702cE7ZArdH5u7xj1VM2iLc-B8/edit
