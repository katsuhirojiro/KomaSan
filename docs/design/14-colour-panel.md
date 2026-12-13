# The colour panel

A proposal, added to the design and **not approved**: three screens, no QML.

The wheel is Clip Studio Paint's and the reading of it is Procreate's — a hue **ring**, a
**square** inside it for saturation and value, and two knots that are the only moving parts.

## What it is

- **The ring is hue, and only hue.** Angle from the top, clockwise: red at 0°, green near
  146°, blue near 250°. Saturation and value are constant on the ring, so it can only do one
  thing, which is why it needs no label.
- **The square is the interior of the ring.** Across is saturation, down is value, both
  filled at the hue the ring is currently showing. Change the hue and the square re-fills —
  the square is never a fixed pair of axes with a wrong colour in it.
- **Two knots.** The ring's sits in the middle of the band; the square's is a circle, because
  a crosshair would hide the pixel underneath. Both are drawn white over a dark halo so they
  read on any colour the wheel can produce.
- **One line that says the colour three ways:** hex in a field you can type into, `H ° S V`
  for the wheel, and RGB for everyone who thinks in it. Nothing is hidden behind a mode
  switch.
- **The last colours**, eight of them, with the active one edged, then `Add to palette` and
  `Sample from canvas` — the two things you actually do with a colour you just found.

## Where it lives

It opens from the ink swatch in the right strip, which is already the fifth study's "the
colour in hand". It is a panel over the canvas, not a workspace, not a mode, and not a
tab: the same size, at the same distance, in illustration and in a scene (screen 03).

Panel geometry: 380 pt wide, 502 pt tall; ring 320 pt across with a 34 pt band; square
156 pt; header 46 pt; the readout, the recents and the two verbs each on their own line
under it.

## What is not there

No eyedropper tool, no palette library or swatch sets, no blend modes, no colour profiles,
no harmony or wheel-type variants. Each of those is a real decision and none of them was
asked for.

## Screens

| # | Screen | File |
| --- | --- | --- |
| 01 | Colour — the wheel | `docs/design/mockups/v7/01-colour-panel-1920x1200.png` |
| 02 | Colour — the ring under a finger | `docs/design/mockups/v7/02-colour-hue-1920x1200.png` |
| 03 | Colour — the same panel in a scene | `docs/design/mockups/v7/03-colour-in-scene-1920x1200.png` |

Built by `tools/design/v7kit.py` and `tools/design/v7.py`; the gallery is
`docs/design/mockups/v7/index.html`. The sixth study (`13-sixth-study.md`) is unchanged and
still holds the shell, animate and the sheet.

## Reference

- Clip Studio Paint, colour wheel — hue on the ring, saturation and value in the square
  inside it, with the current and previous colours beside it.

## Review copy

https://docs.google.com/document/d/1W0GhblvMNJfB3EQAi38-6sDvXLwOrqjt8kZDldxrQG4
