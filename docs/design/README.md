# Design — mobile UX and interaction architecture

**Status:** proposed foundation for implementation. Design only: no product code, no APK.
**Branch:** `arena/ecc71acc-komasan`, from `main` @ `91983c5`; written at `fafd0c7`.

This directory answers the directive *KOMA-SAN — Mobile UX & Interaction Architecture*.
It is a proposal to be reviewed before any QML is rewritten, and it is deliberately
front-loaded: nine wireframes, three diagrams, and five specifications, all of which can be
argued with.

## Read in this order

| Doc | Deliverable | What it settles |
| --- | --- | --- |
| [`00-current-ui-audit.md`](00-current-ui-audit.md) | A | what the tree actually is at `fafd0c7`: screens, controls, input, layout limits, what to keep, what to replace |
| [`01-reference-analysis.md`](01-reference-analysis.md) | B | ibisPaint X and Procreate as *principles*: eleven adopted, seven refused, six sources |
| [`02-wireframes.md`](02-wireframes.md) | C | Illustration, Storyboard, Animate drawing mode and the X-sheet; touch zones; left- and right-handed; four breakpoints |
| [`03-animation-interactions.md`](03-animation-interactions.md) | D | the eleven animation flows, with frame / drawing / exposure / artwork kept apart |
| [`04-interaction-spec.md`](04-interaction-spec.md) | E | input channels, gesture vocabulary, panels, selection, undo, handedness, adaptation, conflicts, error states |
| [`05-implementation-plan.md`](05-implementation-plan.md) | F | 20 components: reuse, new, re-homed; the one core question; a ten-step sequence |
| [`06-report.md`](06-report.md) | §14 | the report, gates G1–G9, acceptance criteria AC-1…AC-12, and eight decisions left open |
| [`08-visual-identity.md`](08-visual-identity.md) | visual identity | the design system: measured palette, type scale, spacing, radii, icons, components, states, responsive rules, and the layout proportion of all three workspaces |
| [`09-second-study.md`](09-second-study.md) | study 2 | eight screens built from Procreate and Clip Studio — rejected as a component library |
| [`10-third-study.md`](10-third-study.md) | study 3 | the side gauges restored, mobile-first composition — rejected |
| [`11-fourth-study.md`](11-fourth-study.md) | study 4 | **current proposal**: the canvas fills the screen, the instrument column rebuilt, the X-sheet restored to an exposure sheet |

## The current visual study

`docs/design/mockups/v4/index.html` — seven screens, 1920 × 1200:

```sh
/tmp/venv/bin/python tools/design/v4.py     # or: python3 if Pillow is installed
python3 tools/design/gallery_v4.py          # builds v4/index.html
```

The reasoning is in [`11-fourth-study.md`](11-fourth-study.md). The earlier sets remain in
`mockups/`, `mockups/v2/` and `mockups/v3/` for comparison; v2 and v3 were rejected.

## The first visual mockups

Rendered from the same tokens the QML uses (`src/ui/qml/Theme.js`), at the Redmi Pad SE's
logical size — they are specifications, not photographs of a device:

```sh
python3 tools/design/mockups.py
```

twelve screens at 1920 × 1200 — the three workspaces, the design system, new project,
Brush Studio, page manager, X-sheet, settings, and the empty, loading and error states.
See `08-visual-identity.md` §5 for the list.

## The wireframes

Generated, not drawn:

```sh
pip install pillow
python3 tools/design/make_wireframes.py
```

| File | Shows |
| --- | --- |
| `wireframes/illustration-rh.png` | Illustration, right-handed: canvas, 64 px top bar, 84 px rail, chips, drawer handle, hand zone |
| `wireframes/illustration-lh.png` | the same, left-handed: what mirrors and what does not |
| `wireframes/illustration-panels.png` | layers drawer and brush sheet as summoned surfaces over an unmoved page |
| `wireframes/storyboard.png` | a board page you can draw on, strip in the thumb arc, page manager as an overlay |
| `wireframes/animate.png` | Animate drawing mode: 96 px bar, 16 px scrub ribbon, separate drawing navigation, overflow |
| `wireframes/xsheet.png` | the X-sheet in compact (32 px) and expanded (64 px) densities, one engine |
| `wireframes/model-identity.png` | frame, exposure, drawing, artwork — four identities, where each is edited |
| `wireframes/flow-auto-drawing.png` | the first stroke creating the drawing, and five things that must not happen |
| `wireframes/flow-exposure.png` | the two doors of exposure extension converging on one operation |

## Three rules the whole design obeys

1. **The canvas is the centre.** Persistent chrome is a 64 dp top bar, plus a 96 dp
   animation bar in Animate. Everything else is summoned and dismissed.
2. **A drawing exists because a stroke happened.** No `+ Drawing`. Navigating writes nothing.
3. **One engine, one document, one history.** Nothing here adds a second of anything, and
   the only question that could touch the core is flagged as decision D-7 rather than taken.

## Relationship to the rest of `docs/`

This design sits on top of, and does not rewrite:

* `docs/architecture/23-workflow-closure-and-audit.md` — the measured state of the engine and
  the ordered gaps this plan works through (§D.6);
* `docs/architecture/11`–`17` (the OpenToonz X-sheet investigation, integration plan, fidelity
  matrix, optimisation, data model, verification and interface), and `18`–`22` (drawing
  pipeline, canvas foundation, input and tools, shared-document integration, drawing
  workflow) — the engine and the earlier workflow docs whose UI decisions are replaced here;
* `docs/TESTING.md` — the engineering gates G0–G6, which are *not* the design gates G1–G9 of
  `06-report.md` §7; the two numbering schemes are independent and both are cited by name.

Open `mockups/index.html` to see all twelve screens in one page: the PNGs are
embedded as data URIs, so it needs no server and no network. Rebuild it with
`python3 tools/design/gallery.py` after re-rendering any screen.

A Google Docs copy of the same set — one screen per landscape page, images hosted from
this repository at commit df49eb5 — is at
https://docs.google.com/document/d/1whkbfabvz4_D_9Eaj5oWJSmg7xJOgHKGkC4TPEeuGNo/edit
(keep the commit pin in the image URLs if you rebuild the document).
