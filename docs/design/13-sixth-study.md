# The sixth study

Five corrections, all of them about the same thing: the fifth study had the right
composition and not enough instrument.

1. **The palette was too high.** Brush, eraser, everything, and both gauges, now start
   62 pt below the menu bar instead of touching it. The corner is the one place a thumb
   cannot reach without regripping a tablet held at its edges.
2. **There was no way to switch columns.**
3. **There was no onion skin button.**
4. **Animate needed more, not less** — professional features, given room instead of
   crammed.

## Ergonomics

The left column runs from y = 104 to y = 370; the gauges run from 104 to 540. The
palette's plate starts with the first tool and the corner above it is shell, so the
column reads as something you reach for rather than something that fills a margin. The
quick strip at the right came down to the same latitude (undo at 96, sheet at 400).

## Animate

Drawn after Clip Studio's Timeline and Animation cels palettes, and after Toon Boom's
Timeline, Xsheet and Drawing Substitutions views:

- **The level row.** Every level of the sheet, in the sheet's order, with the sheet's
  tints, immediately above the frames: `A Sky B Roof C Koma D Dial E Shadow F Hands
  G FX H Light I Eyes` and a way to add one. Tapping a level makes it the column the
  next stroke lands in — the same act as clicking a header in the X-sheet. The one in
  hand is edged and carries a clay strip.
- **Onion skin, on.** Two cels back in the previous colour, one ahead in the next, each
  step at the next opacity down, drawn over the page and under the current drawing.
  The button carries the count it is showing (`Onion 2·1`) so the state is readable
  without opening anything.
- **Onion skin, adjustable** (screen 04): cels before and after counted separately, the
  colour mode — mono, half or full — the previous and next colours, and the opacity
  those skins start at and fall off by. The last line registers the same cels as a
  light table, which is the professional distinction CSP makes: a ghost you look at
  versus a copy you can move.
- **Flip.** Hold it and the level runs under the thumb; release and you are back on your
  drawing. This is CSP's cel switching and Toon Boom's previous/next drawing, made a
  gesture instead of a keystroke.
- **The drawings strip.** One thumbnail per drawing of the level, in order, the exposed
  one edged and underlined, with `+ new drawing` at the end. Toon Boom calls this
  Drawing Substitutions; here it is the same act, one tap.
- **The frame counter** says `17 / 24`, `12 fps`, `on twos`, and `scene 04 · 24 frames ·
  C Koma` — the numbering an animator actually reads.

## The sheet

The X-sheet keeps the fifth study's literal OpenToonz structure and gains one thing: the
**active column's header is edged in paper and underlined in clay**, so "which column am
I drawing in" is answered on the sheet itself, next to the four navigation arrows that
already step frames and columns.

## What is constant

One shell, one accent, size and opacity vertical and always on screen, a canvas chrome
does not cover, and no rounding of everything.

## What is not there

No QML. `src/ui/qml/` is untouched and the control API is unchanged. No measurement of
latency, frame rate or finger travel — those need the device.

## The screens

| # | Screen | File |
| --- | --- | --- |
| 01 | Illustration | `docs/design/mockups/v6/01-illustration-1920x1200.png` |
| 02 | Illustration — the brush's panel | `docs/design/mockups/v6/02-brush-panel-1920x1200.png` |
| 03 | Animate | `docs/design/mockups/v6/03-animate-1920x1200.png` |
| 04 | Animate — onion skin settings | `docs/design/mockups/v6/04-onion-skin-1920x1200.png` |
| 05 | X-sheet | `docs/design/mockups/v6/05-xsheet-1920x1200.png` |
| 06 | X-sheet — an exposure selected and held | `docs/design/mockups/v6/06-xsheet-selection-1920x1200.png` |
| 07 | X-sheet — the rest of the operations | `docs/design/mockups/v6/07-xsheet-more-1920x1200.png` |

Built by `tools/design/v6kit.py` and `tools/design/v6.py`; the gallery is
`docs/design/mockups/v6/index.html`.

## References

- Clip Studio Paint, onion skin — `help.clip-studio.com/en-us/manual_en/600_animation/Onion_skin.htm`
- Clip Studio Paint, light table layers — `help.clip-studio.com/en-us/manual_en/600_animation/Using_light_table_layers.htm`
- Toon Boom Harmony, interface overview (Timeline, Xsheet, Drawing Substitutions) — `docs.toonboom.com/help/harmony-21/premium/getting-started/interface.html`
- Toon Boom Harmony, onion skin across layers — `docs.toonboom.com/help/harmony-22/essentials/paperless-animation/display-onion-skin-other-layer.html`
- OpenToonz, working in the X-sheet — `opentoonz.readthedocs.io/en/latest/working_in_xsheet.html`

## Review copy

https://docs.google.com/document/d/1HXNDVw3hx4FzhoNDe54iob8kS5vyByuHoMSc_RTrEYM/edit

Seven pages, one per screen, at full size. The fifth and fourth studies' documents are
untouched.
