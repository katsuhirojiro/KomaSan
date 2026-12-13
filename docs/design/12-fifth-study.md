# The fifth study

Three corrections came back from the fourth study, and all three were about borrowing
someone else's decision instead of drawing my own:

1. **The X-sheet had to be OpenToonz's, taken literally** — not re-styled.
2. **Size, opacity and the tools were on the wrong edge** — "look at ibisPaint's ergonomic
   position but in the style of Procreate."
3. **The top bar was not a workspace switcher.** Illustration, storyboard and animation are
   chosen when a project is made (`File → New project`). The bar is a menu bar, and it should
   read like Clip Studio's tablet bar: small words, even pitch, easy to hit.

So this pass is three borrowings, each kept as itself rather than blended:

| Borrowed from | What is taken | What is not taken |
| --- | --- | --- |
| Clip Studio Paint, tablet mode | the left tool column, the even menu row, the right-edge strip of file verbs | its shortcuts bar, its palette tabs, its own drawing |
| Procreate | the vertical size/opacity gauges, the live numeral, the ring at the tip, the restraint of the drawing | its palette, its brush library, its card-based menus |
| OpenToonz | the whole X-sheet: frame column, level columns, headers, cells, holds, the end of the scene | nothing — it is drawn as a sheet |

## The shell

- **Menu bar, 42 pt.** `File Edit View Brush Layer Frame`, each word in a 58 pt slot so the row
  has an even pitch and nothing is a target you have to aim at. The document's name and the
  zoom sit at the far right; nothing else does.
- **Left edge, 144 pt.** A 52 pt tool column with a 44 pt pitch, then size above opacity as two
  vertical gauges. The held gauge reads its number at 21 pt, names itself underneath, and its
  track fills below the knob; the knob goes to the page's paper while a finger is on it.
  Under both gauges, the brush that is actually in hand.
- **Right edge, 56 pt.** Undo, redo, layers, ink, and — when there is a scene — the way into
  the sheet. Nothing on this edge changes a stroke.
- **Canvas.** From the menu bar down, between the two edges: 1336 × 918 of page on a
  1920 × 1200 screen.

The ring in the sky on screen 01 is the tip at its real size, 120 px at 74 % zoom. It is the
same number the gauge is showing.

## The sheet

Screen 04 is the sheet, drawn after OpenToonz's rather than after the fourth study's:

- a narrow **frame column** at the left with the numbers, a rule every six frames, and the
  current frame in paper white with the triangle beside it;
- one **column per level** — A Sky, B Roof, C Koma, D Dial, E Shadow, F Hands, G FX, AUDIO,
  H Light, I Eyes — each with its own width and a tint you feel more than see, a header block
  carrying the letter, the name, the eye and a grip for the width, and the file's kind under it;
- **uniform 26 pt rows**, so a scene reads as a scene;
- a drawing's **number at the top of its exposure** and blank cells under it, which is how a
  hold has always been drawn: the run is the space between one number and the next. A run that
  began above the window still names itself, quietly, at the top;
- the **end of the scene** at frame 24 as a bar with a grip — drag it and the scene has more
  frames. Past it, the sheet is empty because the scene is empty;
- the **four arrows** in the right edge: frame up, frame down, column left, column right, with
  the current frame and the current column between them, and the **three dots** under them for
  everything else. Screen 06 opens those: insert, remove, hold, repeat, blank, the scene's
  length — named against the range that is selected.

Screen 05 is a selection: D — Dial, frames 11–19, drawing 5. The selection is the cells' own
border in paper white with a 14-alpha tint, and a handle in the last corner. The sheet is
scrolled sideways; the frame numbers did not move, and the columns that scrolled off closed up.

## What is constant

One shell, one accent. Clay appears on the held gauge, on the current frame's thumbnail, and
nowhere else. Size and opacity are vertical, dedicated, always on screen, and show a numeral
and a filled track the moment a finger lands. No horizontal sliders, no setting rows, no cards,
no shadows, no letterspaced capitals.

## What is not there

No QML. `src/ui/qml/` is untouched, and the Koma control API is unchanged. No measurement of
latency, frame rate or finger travel — those need the device, and the device is not here.

## The screens

| # | Screen | File |
| --- | --- | --- |
| 01 | Illustration | `docs/design/mockups/v5/01-illustration-1920x1200.png` |
| 02 | Illustration — the brush's panel | `docs/design/mockups/v5/02-brush-panel-1920x1200.png` |
| 03 | Animate | `docs/design/mockups/v5/03-animate-1920x1200.png` |
| 04 | X-sheet | `docs/design/mockups/v5/04-xsheet-1920x1200.png` |
| 05 | X-sheet — an exposure selected and held | `docs/design/mockups/v5/05-xsheet-selection-1920x1200.png` |
| 06 | X-sheet — the rest of the operations | `docs/design/mockups/v5/06-xsheet-more-1920x1200.png` |

Built by `tools/design/v5kit.py` and `tools/design/v5.py`; the gallery is
`docs/design/mockups/v5/index.html`.

## References

- Clip Studio Paint, tablet interface — `help.clip-studio.com/en-us/manual_en/090_tablet/Tablet_interface.htm`
- OpenToonz, working in the X-sheet — `opentoonz.readthedocs.io/en/latest/working_in_xsheet.html`
- OpenToonz, interface overview — `opentoonz.readthedocs.io/en/latest/interface_overview.html`
- ibisPaint X, Android tablet — ergonomics only, per the note above

## Review copy

https://docs.google.com/document/d/1yqoc9c0Nj85v1dLVDqNsSNDxKP34BtuDqgKDOMcKIRY/edit

Six pages, one per screen, at full size; the fourth study's document is untouched.
