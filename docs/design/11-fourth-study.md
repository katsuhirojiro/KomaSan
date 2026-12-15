# Fourth study — the canvas, the sheet, and the end of the themed mockup

The third study was rejected twice for the same two reasons, and both were right:

1. The illustration workspace was **art-directed rather than built**. A large charcoal field,
   a page floating in the middle of it with a margin all round, a rail of icons at the far
   right with a gap in front of it, small letterspaced capitals (`SIZE`, `OPACITY`,
   `6 LAYERS`), a big white readout card over the drawing, and an orange that appeared in
   six places per screen. Every one of those is a presentation cue. None of them is what a
   drawing application looks like while you are drawing in it.
2. The X-sheet was **not an exposure sheet**. Uneven frame rows, merged card-like cells, a
   BG column that ate a third of the width, durations written as small text inside cells.
   The traditional sheet's whole value is that its structure carries the timing; if the
   structure is decorative, there is nothing left.

This pass starts from the three references named in review, and from what each is actually
for. They do not become one language:

| reference | what is taken | what is refused |
| --- | --- | --- |
| Procreate | the canvas owns the screen and is cropped by it; two vertical sliders at the edge of the canvas; the value is the feedback; the tip is shown at its real size on the page | its brush library, its gestures, its rounded everything |
| Clip Studio Paint, mobile | tools at the edge of the working area, settings that arrive with their subject and leave with it, a big instrument summoned over the canvas instead of docked | studio mode: tab bars, docked palettes, a miniature desktop |
| OpenToonz | the X-sheet's actual structure: frames as rows, levels as columns, one cell per exposure, a column header per level, frame numbers, holds read as runs | its desktop chrome and its 11 px rows |

## 1. Illustration — the canvas is the screen

`01-illustration`, `02-brush-panel`.

The page is no longer a picture on a wall. It begins at the top bar and runs off the left and
bottom edges of the screen; only its right edge is visible, fourteen pixels of dark before
the instrument column. The drawing is cropped by the viewport because that is what a page
looks like when you are working on it at 74 %. There is no mount, no margin, no shadow, no
frame.

**The instrument column** (112 px, right edge) is one surface divided by hairlines, not a row
of floating icons:

- six tools in slots, the current one lit and marked by a 2.6 px rule on the canvas edge;
- then a darker well holding **opacity above size** — the arrangement from the original
  reference, kept;
- then the page: the current brush and its hair, the layer count, the ink.

**The gauges, after Procreate's interaction model rather than its skin.** Procreate's sliders
work because the target is large, the travel is absolute, and the number is the feedback. So:

- the whole width of the column is the touch target, not a 24 px track;
- travel is absolute along the track — press anywhere and the value follows the finger, so
  the hand never has to find a knob before it can change anything;
- the numeral (28 px) sits at the top of the gauge, immediately above the finger, and never
  leaves the screen;
- while held, the knob turns to paper, the track below it goes bright, a rule appears under
  the numeral, and the size is drawn **on the page** as the tip's actual footprint
  (120 px at 74 % = 89 px);
- size is exponential (as in the mandated `ToolRail` behaviour: a fixed distance doubles the
  value); opacity is linear over the whole travel.

The two controls are 216 px apart, in one well, with different units — they cannot be
confused, and neither is ever horizontal or inside a panel.

**The accent is now an inventory, not an atmosphere.** In screen 01 clay appears exactly
twice: the 2.6 px rule beside the selected tool, and the 89 px outline of the tip on the
page. Everything else that is "active" is done with paper, brightness or a rule.

**Typography.** No letterspaced capitals anywhere in the interface. Menus at 12.5 px regular;
labels at 12–12.5 px sentence case in three greys; numerals in the gauges at 28 px; the
document's own name at 12.5 px next to the menus. Type size and position do the work that
uppercase and tracking were doing badly before.

**The panel** (screen 02) is 316 px, flush against the column, and 670 px tall — it ends
where its content ends, and the canvas is visible beneath it. It holds only what a brush
owns: flow, wet edge, grain, texture, the pressure response drawn as a curve, and a strip of
the page's own paper with the stroke on it. Size and opacity are deliberately absent: they
are two inches to the right and they never move.

## 2. The X-sheet — the structure, restored

`05-xsheet`, `06-xsheet-selection`, `07-xsheet-controls`.

The reference is the OpenToonz X-sheet as it is actually drawn (the screenshots in
`working_in_xsheet.html`): a column of frame numbers on the left with a rule every six
frames and the current frame marked; a header per column carrying its colour, its name and
its visibility; one row per frame, all the same height; a drawing's number at the top of its
run and blank cells beneath it, which is how a hold reads.

What is now true of the sheet on screen:

- **rows are 34 px and exactly equal**, whatever is in them;
- **one column per level**, each with its own width (124–165 px), its own faint tint, its own
  header, and a grip at the header's right edge to drag that width;
- **the cell is the exposure**, and only the exposure: the drawing number at the top of the
  run, a bracket down its length with a tick at each end, blank cells where there is no
  exposure. Frame counts are never written inside cells;
- **frame numbers are always there** — the column is pinned, and it stayed put while the
  sheet was scrolled sideways in screens 06 and 07 (the leftmost column there is B, not A);
- **column headers are always there** — pinned to the top while the frames scroll (screen 05
  opens at frame 12, not frame 1);
- **the current frame** is a playhead: a marker in the frame column and a rule across the
  sheet;
- **holds are visible as holds**: a long run is a long bracket — A Sky holds one drawing for
  the whole shot, B Roof changes twice, C Koma is on twos, E Shadow on fours, G FX is single
  frames with gaps, H Light has blanks in it, I Eyes is empty. You can read the timing
  without reading a single word;
- **selection** is an edge plus a tint light enough to read the grid through, with a handle at
  the corner; **the operations** arrive in a bar attached to the sheet, naming the range at
  its left (screen 07) rather than living in a menu;
- **the audio column** is the scene's own track, drawn as amplitude, because that is what an
  X-sheet has at its right end.

Column widths, row height and the 34 px touch size are the mobile adaptation: a sheet on a
tablet is scrolled, pinned and grabbed, not shrunk. Cells stay cells.

## 3. Storyboard and Animate

`03-storyboard`, `04-animate`.

The storyboard is a board: six panels of one leap at six scales and six positions, a floor
line where there is ground, letters and camera notes under each panel, the worked shot framed
in clay, the shot list at the side, the pages below (one drawn, one blank, six counted). It
is paper, so it is read as paper.

Animate is a drawing, not a timeline: the page at the size it will be seen, the exposure
before and after drawn faintly through it, the pencil guide still visible, the field guide
showing the camera — and the frames themselves below as thumbnails, one per exposure, with
the current one outlined and marked. The X-sheet is one tap away on the strip; the sheet is
where the sheet lives.

## What is honestly still weak, and what is not here

- These are static images. The drag, the panel's arrival, the hold being pulled out of a
  selection, and the sheet's momentum are described here and drawn as a state, not shown as
  motion.
- No QML has been touched; nothing under `src/` changed in this pass. The control API from
  the earlier phase is untouched and still waiting.
- The drawings inside the pages are stand-ins (two generated ink drawings and one figure).
  The interface around them is what is being proposed.
- Not decided here: scene-frame versus level-frame numbering in the frame column, marker and
  second columns, how a multi-column selection is drawn, and whether the audio column spans
  the full sheet height.
- No measurement of latency, frame rate or touch response is claimed; that needs the device.

## Reproducing

```sh
/tmp/venv/bin/python tools/design/v4.py          # all seven, or: v4.py 01 05
python3 tools/design/gallery_v4.py               # docs/design/mockups/v4/index.html
```

Sources: `tools/design/v4kit.py` (surfaces, the column and its gauges, the sheet renderer,
wash), `tools/design/v4.py` (the seven screens, the scene's levels and exposures).

## Review copy

Landscape A4, one screen per page, images inserted by URL from commit `15c3aff`:

https://docs.google.com/document/d/1NEcASZ_kwcdmd1wVglVWN7Cx1KSuJXgUz27sVcPD0Yk/edit
