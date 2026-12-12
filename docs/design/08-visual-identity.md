# Koma-San — visual identity and design system

**Status:** implemented foundation (tokens, type, components, mockups). Every value in
this document is in `src/ui/qml/Theme.js`, and every screen is rendered from those values
by `tools/design/mockups.py`.

**Scope:** the whole application — shell, menus, project browser, project creation, all
three workspaces, tool rail, brush selection, Brush Studio, layers, page management,
X-sheet, dialogs, settings, empty / loading / error states.

This document exists because the previous interface had no design system, only a set of
individually reasonable decisions that did not add up: a saturated pink accent, white
capsule buttons at three different heights, outlines around everything, two rows of
competing pills above the canvas, and panels that were permanently open. The result read
as unfinished, and — worse — the canvas paid for it.

---

## 1. What the references actually do

The two products are studied as *mechanisms*, not as appearances. Neither is reproduced;
Koma-San keeps its own composition, its own palette and its own iconography.

### 1.1 Procreate — `help.procreate.com` (Interface; Gestures; Preferences)

| Mechanism | What it is | Why it works |
| --- | --- | --- |
| Three-part interface | Painting tools top right, size/opacity sidebar at the edge, editing tools (Gallery, Actions, Adjustments, Selections, Transform) top left | Every screen region has one job, and the centre is left completely to the artwork |
| Canvas as the screen | Four-finger tap hides the interface entirely; the same tap restores it | The interface is a *layer* over the canvas, never a frame around it |
| Sidebar at the edge of the canvas | Brush size and opacity as two slim sliders beside the page, movable up and down the edge | The hand that is not drawing can reach them; they can be positioned where that hand actually is |
| Slider precision by dragging away | Grab a slider, drag sideways, then up/down for finer increments | A finger on glass cannot express 200 values across 60 mm; distance along a second axis restores precision |
| Gestures for navigation and recovery | Pinch zoom, pinch-twist rotate, quick pinch to fit; two-finger tap undo, three-finger tap redo, hold to repeat | The most frequent commands cost no chrome at all |
| Undo names what it undid | A notification says which action was reverted | Turns an invisible state change into a legible one |
| Handedness as a setting | The whole interface can move to the other side | Reach is a property of a person, not of a layout |
| Two levels of interface density | The same app, with or without its sidebar and its full tool set | A professional interface can be reduced without losing capability |
| Brush Studio is a separate room | Advanced settings live behind a deliberate entry | The canvas is never taxed by settings that are not being changed |

### 1.2 Clip Studio Paint — `help.clip-studio.com` (Tablet interface)

| Mechanism | What it is | Why it works |
| --- | --- | --- |
| Two modes, one application | *Simple Mode*: tool bar, colour icons, brush size and opacity sliders, layers palette, undo/redo, menu. *Studio Mode*: command bar, tool palette, tool-group palette, tool-settings palette, colour wheel, layer palette | The same document can be approached by a beginner or by someone who wants every control; the choice is explicit |
| Double-tap a tool for its settings | Tool settings appear *for the selected tool*, not for all tools | Contextual density: the interface grows where the work is |
| Palettes, not panels | Tool, colour, layer and settings are palettes that can be shown, hidden, moved and stacked | The artist composes the workspace once and keeps it |
| Undo / redo always present | Two dedicated, always-visible arrows | The most-used recovery action should never require a mode change |
| Layers as a first-class palette | Add, swipe for more, reorder | Layers are the primary structural tool of drawing, not an advanced feature |

### 1.3 Adopt · adapt · refuse

**Adopted (the mechanism, unchanged):**
one finger draws and nothing else; navigation is two-finger; chrome is a layer over the
canvas; the most frequent recovery command costs one tap; size and opacity are always
within reach; tool settings are contextual; handedness moves reach, not meaning; an
interface can be reduced without losing capability.

**Adapted (the mechanism, in Koma-San's own form):**
*Procreate's edge sidebar* becomes three fields in the chrome — brush name, size, opacity —
because Koma-San's chrome is already the place where the document is identified, and three
fields cost 282 px of a 44 px bar rather than 60 px of canvas width.
*CSP's two modes* become the workspace segmented control plus retractable panels: there is
one interface, and it can be reduced to the canvas with one tap.
*CSP's palette system* becomes overlays docked to the canvas edge: a panel covers the
canvas and closes with the button that opened it, so the page never shrinks.

**Refused (and why):**
a permanent sidebar that takes canvas width (the page is the subject); a floating palette
system the artist must arrange (a tablet screen is not a desktop); colour wheels and
material libraries on the drawing screen (not implemented yet — not pretended);
skeuomorphic depth, gradients and gloss (they date the product and compete with artwork).

---

## 2. The Koma-San design language

Six rules. Everything else in this document follows from them.

1. **The artwork is the subject.** Chrome is 44 px at the top, 56 px at the left, 32 px at
   the bottom. Panels cover the canvas; they never take its width.
2. **One accent.** A single muted slate blue, used only for the active tool, the current
   selection, focus and confirmation. It is never used as a large surface.
3. **Separation by hairline, not by shadow.** One step of surface value plus a 1 px line.
   No drop shadows, no glows, no gradients anywhere in the interface.
4. **One icon weight.** 20 px box, 1.5 px stroke, square caps, no two-tone icons.
5. **Type does the hierarchy.** Five sizes, three weights, no decoration. Labels are quiet;
   values are semibold; nothing is oversized.
6. **Rectangles with small radii.** 4 px on controls, 6 px on panels, 8 px on sheets.
   No capsules. A capsule reads as a consumer app; a 4 px rectangle reads as a tool.

### 2.1 Palette

Graphite is the foundation: eight steps of a single neutral hue family at 220°, very low
saturation, so nothing in the interface competes with the colour in the artwork.

| Token | Value | Use | Measured |
| --- | --- | --- | --- |
| `canvas` | `#0B0D10` | the backdrop behind the page | — |
| `window` | `#101318` | tool rail, gutters | — |
| `chrome` | `#15181E` | bars, status line, filmstrip | — |
| `panel` | `#1A1E25` | docked panels, sheets | — |
| `raised` | `#20252D` | menus, dialogs, list selection | — |
| `control` | `#262C35` | field and chip rest state | — |
| `controlHover` | `#2E353F` | hover / pressed | — |
| `controlActive` | `#39414C` | pressed and held | — |
| `hairline` | `#2A313A` | every 1 px separator | — |

| Token | Value | Use | Contrast on `panel` |
| --- | --- | --- | --- |
| `ink100` | `#EDEFF3` | primary text, values | **14.52 : 1** |
| `ink300` | `#B6BDC7` | secondary text, labels | **8.83 : 1** |
| `ink500` | `#8A93A0` | tertiary text, metadata | **5.38 : 1** |
| `ink700` | `#5E6673` | disabled text, frame numbers | 3.10 : 1 |
| `accentText` | `#AAC0DA` | text on accent wash | **8.96 : 1** |
| `accent` | `#7E9AC0` | active tool, selection, focus ring | **5.79 : 1** |
| `accentWash` | `#2B394A` | selected row / active tool surface | — |
| `danger` | `#C86A5E` | destructive action | 4.52 : 1 |
| `warning` | `#C99A4E` | unsaved document | 6.54 : 1 |
| `success` | `#7FA07F` | confirmed action | 5.76 : 1 |

Rules that come out of the measurements:

* Body text never goes below `ink500` (5.4 : 1). `ink700` is for disabled state and frame
  numbers only — never for information someone needs to read.
* **An accent fill always carries dark graphite text, never white.** `#0B0D10` on
  `#7E9AC0` measures 6.74 : 1; white on the same accent measures 2.51 : 1 and is
  unreadable. There is therefore no "accent button with white label" in this system.
* The accent is never a large surface: at `#7E9AC0` over 1568 px it would dominate the
  artwork. Selection uses the `accentWash` surface plus `accentText`.
* Alert colours are muted on purpose. A drawing application is not a monitoring dashboard;
  red must mean "this destroys work", not "look here".

### 2.2 Typography

Inter (SIL OFL 1.1), shipped in `src/ui/assets/fonts/` and registered at start-up. The
interface has five sizes and three weights and uses nothing else.

| Token | Size / weight | Use |
| --- | --- | --- |
| `display` | 20 / 600 | dialog titles, empty-state headings |
| `title` | 15 / 600 | panel and section headings |
| `body` | 13 / 400 | body copy, layer names, document name |
| `label` | 12 / 500 | buttons, tabs, fields, values |
| `meta` | 11 / 500 + 0.4 px tracking | micro labels (`SIZE`, `LAYERS`), timings, frame numbers |

Numbers are semibold and right-aligned wherever they change (size, opacity, frame, zoom),
so a moving value does not shift the text around it. Uppercase is used only for `meta`
labels, never for sentences.

### 2.3 Spacing and metrics

A 4 px grid, with a 2 px half-step for icon optical alignment.

`2 · 4 · 6 · 8 · 12 · 16 · 24 · 32`

| Element | Metric |
| --- | --- |
| Top chrome | 44 px (40 px content + hairline) |
| Tool rail | 56 px wide, 40 px tool buttons, 8 px inner margin |
| Status line | 32 px |
| Docked panel | 272 px, `min(340, 45 % of canvas width)` |
| Filmstrip (Storyboard) | 104 px collapsed |
| X-sheet (Animate) | 660 px, opens on request only |
| Control height | 32 px (28 px in the chrome), radius 4 |
| Touch target | **40 px minimum**, 48 px for transport; a 32 px visual control sits inside a 40 px hit box |
| List row | 40 px, 24 px thumbnail, 2 px accent edge when selected |
| Icon | 20 px box, 1.5 px stroke; 24 px only for the primary transport |

### 2.4 Components

**Button.** Three variants and one size. *Primary*: accent fill, dark graphite label — one
per screen at most (a dialog's confirming action). *Secondary*: `raised` fill, 1 px
hairline, `ink100` label. *Ghost*: no fill, no border, `ink300` label — used for
dismissive actions. Disabled: `raised` fill at 60 % with `ink700` label, no hover.

**Icon button.** 32 × 32 visual, 40 × 40 hit box, 20 px icon. Rest `ink300`; hover
`controlHover` surface; active `accentWash` surface with `accentText` icon; pressed
`controlActive`.

**Segmented control.** 28 px tall, one `control` surface, hairline dividers between
segments, active segment one step lighter plus a 2 px accent underline. Used for the three
workspaces. Not three separate buttons: a workspace is a place, and the control says so.

**Field.** 32 px, `window` fill, hairline. Focus is a 1 px `accent` border — no glow, no
thicker stroke.

**Slider.** 4 px track, `controlHover` unfilled / `accent` filled, 14 px `ink100` knob.
A tap on the track jumps to that value; a drag continues past the control for fine
adjustment (Procreate's precision mechanism, adapted). The numeric value is always shown.

**Value chip.** Size and opacity in the chrome: `control` fill, 4 px radius, 82 px and
68 px wide, semibold value. Drag horizontally to change, tap to open a slider. These exist
so the most-adjusted values in a drawing application never require a panel.

**List row.** 40 px, 24 px thumbnail, 12 px label, eye and lock at the trailing edge.
Selected: `raised` surface and a 2 px accent edge on the leading side.

**Panel.** Docked to the canvas edge as an overlay, `panel` surface, 1 px hairline on the
inner edge, 16 px inner margin, sections separated by `meta` labels and hairlines. Closes
with the same control that opened it.

**Sheet** (X-sheet, page manager, Brush Studio). Full-height overlay, `panel` surface,
8 px radius only when floating; a docked sheet has square corners. Close is always the
top-right control, 40 px hit box.

**Dialog.** `raised` surface, 8 px radius, 1 px hairline, no shadow, centred, 420–460 px
wide. Title `display`, one line of `body`, actions right-aligned: ghost, secondary,
primary. Destructive confirmation is `danger` text on a secondary button, never a filled
red button.

**Toast / status.** A single line at the right of the status bar, `ink500`, disappearing
after four seconds. An undone action is named here (Procreate's mechanism, kept because it
makes multi-step undo legible).

**Empty, loading, error.** Empty: `ink500` sentence, one ghost action. Loading: the same
sentence with an activity indicator, never a full-screen spinner. Error: the `danger`
colour on the action that failed plus one `body` sentence explaining what to do — the
message names the file or the operation, never "an error occurred".

### 2.5 States

| State | Surface | Text | Border |
| --- | --- | --- | --- |
| Rest | per variant | `ink100` / `ink300` | hairline (secondary only) |
| Hover | `controlHover` | `ink100` | hairline |
| Pressed | `controlActive` | `ink100` | hairline |
| Focused | unchanged | unchanged | 1 px `accent` |
| Selected | `accentWash` | `accentText` | 2 px `accent` edge on the leading side |
| Disabled | `raised` 60 % | `ink700` | hairline |
| Dragging | `controlActive` | `ink100` | 1 px `accent` |

Focus is never expressed by removing the border or by colour alone: on a tablet, a focus
ring is a promise that the next tap goes somewhere predictable.

### 2.6 Iconography

One family, drawn for this application on a 20 px grid with a 1.5 px stroke and square
caps: brush, pencil, eraser, lasso, selection, shape, line, text, pan, zoom, fit, grid,
layers, frame, onion skin, swap, undo, redo, play, pause, plus, minus, menu, eye, lock,
gear, trash, copy, check, chevrons. Tool icons name the *tool*, not the tool's current
setting; state is carried by the surface, never by a second icon weight.

---

## 3. Layout and proportion

Target: **1920 × 1200** device pixels (the Redmi Pad SE landscape), drawn from a
1536 × 960 logical canvas at an interface scale of 1.25.

| Screen | Drawing surface | Page at fit | Chrome |
| --- | --- | --- | --- |
| Illustration, no panel | **88.9 %** of the window | 58.3 % | 5.6 % |
| Illustration, panel open | 88.9 % (panel overlays) | 58.3 %, of which the panel covers 16 % | 5.6 % |
| Storyboard, filmstrip collapsed | **78.6 %** | 59.1 % | 5.6 % + filmstrip 10.7 % |
| Animate, sheet closed | **88.9 %** | 58.3 % | 5.6 % |
| Animate, sheet open (a session) | 50.1 % | 31.8 % | 5.6 % + sheet 42 % |

For comparison, the interface this replaces: two header rows of 44 px pills, an inspector
that was always 300 px wide plus an input panel at 120 px, and a tool rail — the page
received roughly 36 % of the window and never more.

### 3.1 Responsive rules

| Width | Behaviour |
| --- | --- |
| ≥ 1400 | as specified: 56 px rail, 272 px panel, filmstrip 104 px |
| 1100–1400 | rail 48 px, panel `min(320, 45 %)`, filmstrip 96 px, chrome fields keep their widths |
| 900–1100 | rail 44 px with 18 px icons, panel `45 %`, filmstrip 88 px, brush name hidden first |
| < 900 | rail becomes a two-row horizontal strip above the canvas, panel full width minus 24 px |

Order of concession when width is short: brush *name*, then chrome size/opacity *values*
(they move into the panel), then the filmstrip's thumbnail size. The canvas and the tools
are never conceded.

### 3.2 Handedness

`leftHanded` mirrors the *row*: the rail moves to the right edge, the panel anchors to the
left, and the transport bar swaps ends. Tool order, icon meaning and gesture vocabulary do
not change. A left-handed artist gets the same product with the reach reversed.

---

## 4. Screens

### 4.1 Illustration — `mockups/01-illustration-1920x1200.png`

Top chrome: workspace segmented control, document name with unsaved mark and page, then
undo/redo, brush name, size, opacity, layers, menu. Left: tool rail with the active tool on
an accent wash with a 2 px edge. Right (on request): brush identity, Brush Studio entry,
layer list. Bottom: zoom, rotation, page, document facts. Centre: the page.

Nothing is permanently attached to the page except the page itself.

### 4.2 Storyboard — `mockups/02-storyboard-1920x1200.png`

The same chrome and rail; the page is a 16 : 9 board with its number and duration above it.
The page browser is a 104 px filmstrip at the bottom, current page marked by an accent
frame, with prev/next and a count; it expands on demand into the full manager. Layers open
over the canvas exactly as in Illustration.

### 4.3 Animate — `mockups/03-animate-1920x1200.png`

The same chrome, rail and page, with the frame bar above the status line: previous, play,
next, frame of total, fps, current column. The X-sheet is a *session* over the canvas —
opened when timing is being read or edited, closed to the same frame. Its visual language
is the paper exposure sheet: a frame-number gutter, one column per level, a drawing label
on the frame where the drawing starts, and a single vertical rule for the length of the
hold. The current row is `accentWash` with an accent edge. Exposure operations (extend,
insert, copy) appear contextually, under the selected cell, and nowhere else.

### 4.4 Shell, browser, project creation, dialogs

The shell keeps the menu bar that already exists, restyled: `menubar` surface, `label`
type, 40 px hit boxes, menus on `raised` with hairline separators. The project browser is
a grid of page thumbnails on `canvas` with `panel` cards, 1 px hairline, no shadows.
Project creation is a single dialog with the three project types as a 3-up choice, a size
field and two actions. Dialogs follow §2.4. Empty, loading and error states follow §2.4.

---

## 5. Implementation

| Design artefact | Implementation |
| --- | --- |
| colour, type, spacing, radii, metrics | `src/ui/qml/Theme.js` (`pragma library`), the single source of truth |
| Inter | `src/ui/assets/fonts/Inter-{Regular,Medium,SemiBold,Bold}.ttf`, registered in `main.cpp`, OFL in `LICENSES/Inter-OFL.txt` |
| components | `src/ui/qml/Koma/Controls/`: `KomaButton`, `KomaIconButton`, `KomaSegmented`, `KomaField`, `KomaSlider`, `KomaValueChip`, `KomaRow`, with a `qmldir` and `design_ui_test` | 
| screens converted | `ProjectBrowser` (start screen, recent list, open-by-path dialog) on the components and tokens |
| still to convert | `NewProjectView`, `AppShell`, `IllustrationWindow`'s remaining chrome, `ToolRail`, `LayerPanel`, `BrushStudio`, `InputInspector`, `XSheetView`, the Storyboard and Animate workspaces |
| still to build | `KomaPanel` (its content slot needs a decision made on glass, not in a blind commit) and a `KomaDialog` wrapper; dialogs today are `Popup`s with the token surfaces |
| icon set | text glyphs at 20 px inside 40 px targets for now; a drawn 20 px path set is the next icon step |
| import rule | screens take the controls with `import "Koma/Controls"` — a **relative directory import with no `qmldir`**. A `qmldir` declaring `module Koma.Controls` made the shell fail to load from the resource, and "did not load" is a symptom, not a cause: `shell_test` now reports the first `QQmlError`. |
| screens | the existing windows are restyled, not rewritten: document model, drawing engine, animation engine and history stay exactly as they are |

**Nothing in this redesign changes a functional subsystem.** The document model, the
stroke pipeline, the tiled compositor, the X-sheet model, the undo history and the file
format are untouched. What changes is the surface: colours, type, spacing, component
geometry, and which panels are visible when.

**Mockups are generated, never painted by hand:**

```sh
pip install pillow
python3 tools/design/mockups.py
```

Output, all at the device's landscape resolution (1920 × 1200, drawn at 1536 × 960
logical and scaled 1.25):

| # | Screen | File |
| --- | --- | --- |
| 01 | Illustration, panels closed | `01-illustration-1920x1200.png` |
| 02 | Storyboard, board page and page strip | `02-storyboard-1920x1200.png` |
| 03 | Animate, drawing and filmstrip | `03-animate-1920x1200.png` |
| 04 | Design system: colour, type, spacing, radii, components | `04-design-system-1920x1200.png` |
| 05 | New project: type, settings, page preview | `05-new-project-1920x1200.png` |
| 06 | Brush Studio open over the canvas | `06-brush-studio-1920x1200.png` |
| 07 | Page manager, 4 × 3 grid, selection | `07-page-manager-1920x1200.png` |
| 08 | X-sheet open beside the drawing | `08-xsheet-1920x1200.png` |
| 09 | Settings: interface, input, canvas | `09-settings-1920x1200.png` |
| 10 | Empty state: no projects | `10-empty-state-1920x1200.png` |
| 11 | Loading state: opening a project | `11-loading-state-1920x1200.png` |
| 12 | Error state: a file that cannot be opened | `12-error-state-1920x1200.png` |

These are complete screen compositions, not component sheets: chrome, rail, page,
panels, sheets, artwork and the states around them.

---

## 6. What is not claimed

* The mockups are specifications at 1920 × 1200, not photographs of a device. Interaction
  on the physical tablet is verified separately (docs 30, Part 5) and this document does
  not substitute for it.
* Typography was validated with the shipped Inter files rendered by Pillow at the same
  pixel sizes as QML; Huawei/Android font rasterisation differs slightly from FreeType in
  hinting, not in metrics.
* Two Procreate mechanisms are deliberately not implemented in this phase: the four-finger
  full-screen gesture (the chrome is already 44 px) and hover-based size adjustment (the
  stylus does not hover on this device).
