# The approved interface, implemented

Status: **implemented and building**; the host test suites and the Android package are
the evidence. Physical-tablet verification is still outstanding and is listed at the end
— nothing here claims otherwise.

This document is the report the approval asked for: what was implemented, what proves
it, what is deliberately not there, and what still needs a real Redmi Pad SE in
someone's hands.

---

## 1. What was approved, and what "implemented" means here

The approved direction is docs/design/14–17: a graphite shell with one clay accent and
warm paper, a left rail whose two most-used values are vertical scales, three workspaces
on one document (Illustration, **Multi page**, Animate), a **Pages** screen, a
**New project** sheet with the depth of settings a professional tool exposes, and — the
part that was specified most precisely — an **X-sheet that keeps its traditional
structure while showing the actual drawings on paper**.

The instruction with the approval was explicit: *this is not a mockup implementation;
every visible control must perform its actual operation*. Two consequences ran through
every change below:

* a control that could not act was either given the operation or removed — not left
  looking functional;
* where the foundation already knew how to do something (the document, its history, the
  drawing engine, the exposure model), the interface was connected to it rather than a
  second implementation being written beside it.

Nothing in `src/core` was duplicated and no second document or history was introduced.
The core is unchanged except for the preview plumbing described in §2.4, which was
already there and simply had no caller.

---

## 2. X-sheet: traditional structure, with the drawings on it

### 2.1 The grid is still the grid

Frames run vertically in the frame column on the left, one column per animation level
across, rows of one consistent height, frame numbers in their own strip that scrolls with
the cells and never overlaps them, column headers above each level, the playhead row
tinted, onion-skin rows tinted by direction, selection, editing, drag-to-move,
Ctrl-drag-to-insert, hold-edge dragging, scrolling in both axes, and the end-of-column
behaviour the engine already had. None of that was replaced.

The rows are still a virtualised `ListView`: one delegate per *visible* row, cells asked
for by (row, level-window) and cached, so the object count is bounded by the window and
not by the sheet (576 000 cells render as ~1 400 items; `view_test` asserts this).

### 2.2 The paper preview

Every cell that exposes a drawing is a piece of paper in the grid:

| cell state | what the cell shows |
|---|---|
| **drawn** | paper card with the drawing's real preview, the drawing number at full ink, a soft edge |
| **held** | *the same* paper and *the same* preview, quieter (tone and contrast down), joined to the run by a braid down the number column with a tick where the run begins |
| **blank** | no paper at all — a dark well, no number, no image item |
| **missing** | paper tinted as a warning, number in the warning ink (the artwork is gone but the exposure exists) |
| **undrawn** | the drawing exists in the column but has no artwork page yet |

The preview is not a placeholder and not a separate rendering path: it is the page's
composite produced by `koma::canvas::renderThumbnail` through the same `Compositor` the
canvas draws with, cached per page and revision in `ThumbnailCache`, and handed to Qt
Quick as an image through `ThumbnailProvider` under a URL that carries the page and its
revision (`image://koma-thumb/<page>/<revision>`). A new stroke bumps the revision, so
the URL changes and the cell re-reads exactly once.

Identity rules the cells keep:

* repeated exposures of one drawing resolve to **one** artwork page and therefore one
  preview — a hold is visibly one drawing occupying several frames, not several drawings
  that look alike;
* different drawings have different artwork pages, so their previews differ;
* the number is the drawing's identity in the column, and it is shown on the exposure's
  first frame at full ink and on the hold's later frames at reduced ink.

### 2.3 The selection and the artwork

Selecting a drawn cell makes the relationship explicit three ways: the cell is ringed in
clay, **every other frame exposing that same drawing is outlined too**, and the sheet's
`identityDrawing` names the drawing the selection stands for (the artwork panel and
"Open artwork" read the same value). Blank cells select as blank; there is no invented
drawing behind a selection.

### 2.4 Three densities

The old compact/expanded toggle became three densities, cycled from the sheet's own
button and named for what they show:

| density | row | column | what it is for |
|---|---|---|---|
| **Compact** | 32 px | 170 px | timing; a small print of the drawing beside the number |
| **Preview** | 56 px (default) | 190 px | the paper previews; reading timing and drawings together |
| **Large** | 96 px | 240 px | checking a drawing from the sheet |

The density is derived from the row height (one source of truth): the button changes the
height and everything else follows.

### 2.5 A defect this exposed

The preview pipeline **had never been wired in the application**. `ThumbnailProvider` and
the sink existed, but only the test rig installed them; in the shipped app every cell's
`image://koma-thumb/…` URL resolved to a transparent pixel. `main.cpp` now installs the
revision function and the sink for both controllers, exactly as the rig does — the app and
the tests reach the pixels the same way.

A second defect: the cell query gated the preview on "not held", so every frame of a hold
came back with an empty preview while the braid claimed one drawing. The state still
distinguishes drawn from held; the artwork does not care which frame is asking.

---

## 3. Illustration workspace

* **Tool rail, left edge only.** Tools in a scrollable column; pressing the tool in hand
  opens its menu, pressing another selects it. No tool or gauge has moved to the right.
* **Two vertical scales beside it** — size above opacity, as approved. The number is
  first (21 px, the value the hand is setting), the label under it, then the track with a
  filled part and a thumb. Press and drag adjusts continuously (a 60 px drag doubles the
  size, which is what makes a 1 px line placeable); a tap without a drag seeks to the
  point touched; a double-tap returns the tool's own default, read from the brush
  catalogue; a floating readout repeats the value while it moves.
* **They do not collapse.** The scales are not rows, not a menu and not conditional on the
  brush panel: `approved_ui_test` opens the side panel and asserts both scales and both
  readouts are still visible and still sized.
* **Brush Studio** in the side panel, contextual to the selected tool (size, opacity,
  hardness, pressure→width/alpha, spacing, stabilise, prediction, taper), plus the input
  inspector. Values live on the tool, not the document, so switching tools does not carry
  an ink pen's opacity onto a shading tool.
* **Layers**: the layers sheet, the side-panel panel, add/delete/duplicate/rename/
  reorder/visibility/lock/opacity — all through the document's own operations and its one
  undo stack.
* **Canvas**: large, fitted, zoom/rotate/fit, palm-rejecting input item, stylus pressure,
  latencies recorded separately from processing time.
* **Panels** behave as panels: they overlay the canvas, they never steal a stroke, and the
  rail is its own surface so a size adjustment cannot leave a mark on the drawing.

---

## 4. Multi page workspace (was "Storyboard")

The word is now **Multi page** everywhere the artist reads it; the document kind and the
C++ entry points are unchanged, because renaming a symbol would have been churn without a
behaviour behind it.

* **Pages**, the approved screen: one grid of every page, each cell the page's **actual
  artwork on paper** (same thumbnail cache as the X-sheet), the open page edged in clay,
  the selected page ringed, page numbers under the cards, and a header that states the
  project, the page count, the layout and whether one template is in use, with the save
  state and the folder on the right.
* **Action bar in clay and graphite**: *Open page N*, *Add page*, *Duplicate*, *Delete*,
  *Move left*, *Move right*, a rename field, and *Template…*. They act on the page you
  selected, and the selection follows the document — open, add, move, undo, page change
  from a menu: the bar can never act on a page nobody chose.
* **Movement and reordering** go through the document's page operations, so undo covers
  them.
* **The template image**: one image (PNG, JPG, TIFF, …) decoded once, stored once in the
  document's assets, linked from a locked `Template` layer on **every** page. The pages
  carry the same asset id and zero copied pixels — `approved_ui_test` asserts one asset,
  four pages, four references, no pixels copied, and the layer template step leaves the
  template layer's name and link alone.
* **Page area**: the page strip stays available while drawing, with previous/next and the
  Layers/Pages buttons; the big drawing area is the canvas.

---

## 5. Animate workspace

* Drawing-first: the canvas is the workspace, the X-sheet is a session over it, opened and
  closed from the compact bar (`X-sheet`) and closed with *Back to drawing*.
* **Compact bar**: previous frame, play/pause, next, the identity line ("frame 12 / 48 ·
  drawing 7 · level 1 · hold 2"), the playback state, previous/next drawing, **Flip**,
  **Onion**, Layers, X-sheet, column navigation (previous/next column with the level's
  name) and the per-drawing actions (extend hold, insert frames, copy drawing).
* **Flip** is real frame checking: hold it and the canvas alternates between the drawing
  you are on and the one before it, four times a second; release and you are back on the
  frame you were on. It moves the playhead because comparing two drawings is what it is.
* **Onion skin** on/off, with the before/after counts the sheet already honoured, tinted
  per direction in the grid.
* **Drawing on an empty frame creates the drawing**, its artwork page and its exposure as
  one undoable edit (D-7), and the first stroke stays in the drawing afterwards.
* **Extending a hold refuses to overwrite an occupied exposure** (D-3): the drag door and
  the menu door call the same validated operation; "insert instead of extend" is a
  separate, explicit edit.

---

## 6. New project

One call — `CanvasController::createProject(settings)` — applies the whole sheet to one
document:

| setting | what it does | persisted |
|---|---|---|
| type | Illustration / Multi page / Animation | document kind |
| name | the document's title | yes |
| width × height | the page in pixels | yes |
| dpi | print resolution; the mm line is derived from it | yes |
| presets | Screen 1920×1200, Landscape 1920×1080, A4 300 dpi, Square 2000, 1600×1200 | — |
| pages | page count for Multi page (each page independent) | yes |
| layers + layer template | the starting stack, by name: Single, Line art, Rough and ink, Colour and line | yes (layer names) |
| fps, frames | the X-sheet's rate and length | yes |
| levels | how many animation columns the sheet starts with (A, B, C, D…) | yes |
| template image | one stored asset linked from every page | yes |

What the sheet does **not** offer, and why: colour mode and bit depth are not a control
because this build is 8-bit sRGB only — the sheet states it as a fact (`RGB · 8 bit ·
sRGB`) instead of offering a dropdown that would change nothing. Bleed and crop marks are
similarly not offered: nothing in the document models them yet, and a control that only
changes its own appearance is exactly what the approval forbade. They are recorded here as
missing rather than dressed up.

---

## 7. Tests

Everything below runs in a real Qt Quick window with the real controllers and the real
core, on the host, offscreen (`QT_QPA_PLATFORM=offscreen`, software backend). They are
evidence that behaviour exists; they are not device measurements.

### New this round — `tests/qml/approved_ui_test.cpp`

| test | what it proves |
|---|---|
| `railKeepsTwoVerticalScalesThatAdjust` | both scales exist, are vertical, a drag changes the value *and* the number on screen, and the number equals the tool's size |
| `scalesStayOnScreenWhileTheBrushPanelIsOpen` | neither scale nor readout collapses or hides with the panel open |
| `exposedCellShowsThatDrawing` | a drawn cell's preview URL resolves to an image with **ink in it** (not a placeholder), larger than 40 px, the number is present, the sheet created cell items, and the window's own frame contains the grid's paper (counted pixel by pixel, so the evidence is what is on the screen rather than how a delegate's objects are parented) |
| `holdKeepsOneIdentityAcrossItsFrames` | extending to three frames yields two `held` cells with the **same preview** and the **same drawing**, `runStart` 0, `runLength` 3, and the next frame blank |
| `differentDrawingsLookDifferent` | a second stroke on frame 2 creates a second drawing with a different preview |
| `blankFramesHaveNoPaper` | an untouched row is `blank`, has no preview and no drawing |
| `selectionNamesTheArtworkItStandsFor` | the sheet's `identityDrawing` equals the selected cell's drawing, and `selectedDrawing()` agrees |
| `previewsSurviveSaveAndReopen` | save → load → the drawing's preview still has ink |
| `everyPageCarriesItsOwnPreview` | every page summary has a preview URL, a blank page's preview is paper (no ink), the Pages grid's `count` matches the document, and the screen draws its cards (paper pixels in the frame) |
| `pageActionsActOnTheSelectedPage` | Add/Duplicate/Delete/Open pressed in the UI move the document's page count and index, and the grid follows |
| `templateIsOneAssetLinkedFromEveryPage` | 4 pages, one asset, 4 template layers, all the same asset id, no copied pixels, title/dpi/pages in the summary |
| `newProjectAppliesEverySetting` | type, title, size, dpi, fps, frames, levels (3 columns, 36 rows), layer template names (Ink, Rough) all reach the document; the illustration path takes the same settings |
| `newProjectSettingsSurviveReopen` | the same settings are still there after save → load |

### Existing suites, updated only where the design made the old expectation wrong

* `workflow_test::thumbnailsAppearAndInvalidate` asserted that a held frame has **no**
  preview; the approved sheet says the paper stays. It now asserts the same preview on
  the hold.
* `view_test` states the row/column metrics its click arithmetic uses instead of
  inheriting the default (the default row grew to 56 px when cells got paper), and its
  virtualisation bound is stated per visible cell rather than as a magic total.
* `workspace_test` walks the two-door template import the Pages screen actually has
  (*Template…* opens the sheet, *Make pages* imports).
* `sheet_rig.h` now reports *why* a window failed to load, so a suite cannot fail with
  "the window did not load" and no reason.

---

## 7b. The interface as built, this round

The criterion added after the first APK was rejected is that the running application
must be *recognisable* as the approved mockups: the same layout, the same density, the
same chrome. Two things were true and are now fixed.

**The evidence did not exist.** `ui_shot_test` rendered the editor component on its own,
so the shots showed a window with no menu bar, and it wrote them to a directory the
workflow never read. It now opens `AppShell` — the application — creates the project
through the shell's own Create path, sets the workspace through the shell's own door,
renders at 1920 × 1200 and writes into `docs/design/shots/`, which CI commits:

* `docs/design/shots/01-illustration.png` — the rail, the canvas, the bar.
* `docs/design/shots/02-animate.png` — the large canvas with the frame bar.
* `docs/design/shots/03-xsheet.png` — the X-sheet in the Animate workspace.
* `docs/design/shots/04-pages.png` — the Pages screen with the page grid.

**The chrome was not the design system.** The X-sheet, the layer panel and Brush Studio
were still stock Qt Controls — pale pills and white fields on a graphite shell. They now
use `UiButton`, `UiField`, `UiCombo` and the new `UiSlider`; the page-template spin box is
a dark inset. The rail was squeezed to 120 px and clipped the two scales; it is 140 px,
its own width. The top bar printed the zoom *factor* as a percentage (`1 %`); it prints
`79 %`.

Defects the shot and the audits exposed, all fixed here:

* `font.pixelSize: 11.5` — an integer property given a fraction — silently took the whole
  Project browser down, and the failure surfaced only as “Type ProjectBrowser
  unavailable”. Two inline components were also declared *after* the sheet that used
  them, which QML compiles in order.
* `component MenuRow: MenuRow` — a rename left the menu row deriving from itself, so the
  shell was “Inline components form a cycle”.
* The rail pushed its repeater sizes from change handlers, so a rail built before its
  controller was wired could keep a model of zero and show *no tools at all*; the
  catalogue is now the model by binding. An inline component is its own component and
  never sees a delegate's `index`, so the Repeater names and dresses each button in
  `onItemAdded`, and `railBrush2` is the third brush in the catalogue.
* The recovery bar offered *this* session's autosave back as “unsaved work from an
  earlier session”; it now offers only snapshots older than the moment the application
  started.

---

## 7c. The first on-device report: a freeze and text out of its boxes

The second APK was installed on a Redmi Pad SE and reported back with two defects, both
of which block use:

> "Texts are out of there boxes" ... "app froze after making a project, so couldn't even
> test".

**The freeze.** Two layout children — the shell's status bar and the editor's artwork
banner — bound their own `height` *and* carried `visible: height > 0`. A `ColumnLayout`
writes the height of its children, the binding writes it back, and the two spin; the
editor's own `onCompleted` never returned on the device. Both now drive both properties
from the condition (`visible: <condition>`, `Layout.preferredHeight: visible ? h : 0`).
A third, older loop was found in the same audit: the recovery bar's `visible` read
`controller.hasRecoverableWork`, which scans the journal lazily *on that read* and emitted
`recoverableChanged` synchronously, re-entering the binding that was still evaluating.
The notification is queued now. The shell also logs the phase it reaches
(`[shell] created type … — loading the editor`, `[shell] editor loaded`, `[editor]
constructed …`), so if a workspace ever stalls again the log names the last phase instead
of stopping at a blank window.

The X-sheet is no longer built into a workspace that does not show it: it is a large
scrolling grid with a fetch loop, and an illustration has no reason to wait for it.

**The text.** A test was added that the word is inside its box, because every suite
checked that a control existed and that a tap reached it, never that its label still
fitted: `ui_shot_test` walks every visible text item in the running application, compares
what the text needs (`implicitWidth`, `implicitHeight`) with what it was given, and fails
with the list. It runs at 1920 × 1200 and at 960 × 600 — about what a 1920 × 1200 tablet
gives Qt in logical pixels — on the project browser, the New Project sheet and the
illustration workspace. All 22 suites pass, which means the text fits at those two sizes
on the host; the shots at 960 × 600 are new evidence for what the artist actually meets.

The audit and those shots found three real defects that a 1920 × 1200 shot had hidden:

* **The New Project sheet did not fit a short window and could not be scrolled.** At
  960 × 600 the sheet is 510 px tall and its settings are taller: the layout squeezed the
  fields until their labels left them and drew *Create illustration* below the window
  edge. The body scrolls now, the title and the Cancel/Create row stay put, and the sheet
  opens with Illustration already chosen — it used to open with nothing chosen, which
  showed a dim Create button and no reason for it.
* **The sheet was not the approved geometry.** Frame 05 draws it 1576 × 990 with 172 px of
  margin at 1920; the built sheet was 1360 × 860 with the settings row stretched to fill
  it, leaving a band of nothing under the type cards. It is the frame's geometry now,
  with the *Settings* heading, the form at the top of its column, and the paper drawn on
  the card the frame draws it on with its two caption lines under it.
* **The rail at 600 px** keeps its caption clipped to *Sketch …* and its last tools below
  the fold. It scrolls (it always did) but nothing says so; this is on the list below.

Evidence, all rendered by the same code the APK runs (`docs/design/shots/`):

| files | size |
| --- | --- |
| `01-illustration.png`, `02-animate.png`, `03-xsheet.png`, `04-pages.png` | 1920 × 1200 |
| `13-new-project-1920x1200.png` | 1920 × 1200, beside mockup frame 05 |
| `10-illustration-960x600.png`, `11-xsheet-960x600.png`, `12-new-project-960x600.png` | 960 × 600, the tablet's own |

**Still not proven:** that the freeze is gone. The loops are real and are fixed, but the
only device that showed the freeze is the one in the artist's hands. Nothing here claims
the tablet was run: this round's evidence is the host, at two sizes.

---

## 7d. The audit: everything that could take the application down

The next report from the tablet was *"I drew, yes, then I tried to change opacity and size,
it crashed."* A crash is not a layout complaint, so this round stopped polishing and
audited the doors a finger can knock on. The finding is a class, not a line.

**A number that is not a number is accepted by `std::clamp`.** Both of its comparisons are
false for NaN, so it returns the NaN it was handed. A NaN reached `BrushSpec::radiusPx`;
`dabBounds` then computed `ceil(NaN)` and cast it to `int`, which is undefined behaviour —
on ARM it yields `INT_MIN`, and `INT_MIN * 2 + 1` overflows again. The rectangle that comes
out is arbitrary: one dab can become a page-sized loop (a freeze) or a write outside the
image (a crash). The same route existed for opacity, hardness, every other tool property,
zoom, rotation and the camera centre, because `Camera::setRotation` fed `fmod` a NaN and
kept the result.

The rule is now: **a value that is not finite is refused, not clamped** — refused at every
door, and the artist's last accepted value is left alone. Enforced in:

| where | what it now refuses |
| --- | --- |
| `CanvasController` tool setters (9) | NaN, ±inf on size, opacity, hardness, pressure width/alpha, spacing, stabilise, predict, taper |
| `CanvasController` camera | NaN, ±inf on zoom, rotation, `zoomAt`, `panBy`, `rotateBy` |
| `Camera` (`setZoom`, `setRotation`, `setCentre`, `panByScreen`) | the same, so the core is safe without the UI |
| `paint::dabBounds`, coverage loops | a dab that is not a place; radius clamped to a ceiling; NaN coverage is no coverage |
| `ToolRail` dial | non-finite values, and a `fraction` that cannot be NaN |

**Two more defects the audit produced.** `deleteActiveLayer` would remove a page's last
layer, leaving a page that draws nothing and says nothing: it now refuses, the way
`deletePage` refuses to remove the last page. And the page cards' Delete verb ran inside
the click handler of the delegate it destroys — a use after free; it is deferred with
`Qt.callLater`, with the target page taken first.

**The suite that watches those doors: `crash_audit_test`.** It hands the application what a
person cannot produce with a mouse — NaN, both infinities, zero, negatives, `1e15`, the ends
of the int range — to every tool property, every camera property and every index past both
ends of the brush, layer and page tables; it undoes and redoes a hundred times on an empty
history; it draws at every extreme of size and opacity, changing the tool between strokes
(the exact sequence the tablet died on); and in the real window it presses each dial, drags
5000 px off the track, double-clicks and draws, asserting the readouts never print NaN, the
values stay in range and the window still renders. 23 suites pass, including this one.

What this does **not** prove: that the tablet's crash was this class rather than something
only the device does. It proves that the class existed, that it is closed, and that a
regression in it now fails a test instead of an artist's session.

---

## 8. Remaining limitations

These are the things this build does **not** do. None of them is disguised as done.

1. **Colour mode and bit depth** are 8-bit sRGB only. No greyscale, no 16-bit, no CMYK.
2. **Margins, safety margin, bleed and crop marks** are not modelled in the document, so
   the New project sheet does not offer them.
3. **Custom size presets** are not savable; the five built-ins are fixed in the assistant.
4. **Faces, spreads and separate covers** for Multi page are not implemented: the pages
   are a flat, ordered list.
5. **The colour panel** (pass 7) remains design-only — no QML, as instructed.
6. **`Repeater: Binding loop detected for property "model"`** on the sheet rows is a
   long-standing warning (it predates this round) and is not a correctness failure, but it
   is noise that a future change should remove.
7. **The X-sheet's paper previews are not visible in the current shot.** The exposure
   cells and their paper are drawn (the paper is shown for every exposed cell at the two
   larger densities), but the shot's project has a single exposure on one column, so the
   grid is mostly empty cells, which is what an almost-empty document looks like. The
   preview path itself is exercised by `animate_draw_test` and the sheet suites, not by
   the photograph.
8. **The New project sheet offers five of the ten settings frame 05 draws.** *Unit*
   (pixels), *Colour* (RGB · 8 bit), *Background* (paper white), *Margin* and *Safety
   margin* are not settings the document has, and a *Change…* button would need a folder
   picker that does not exist on Android here. They are absent rather than present and
   inert: a control that cannot act is not drawn.
9. **The tool rail at 600 px of height** scrolls but does not say so, and its brush name
   is clipped to *Sketch …* even though the rail is 140 px wide. The next pass gives the
   caption the rail's width and the scroll its affordance.
10. **The crash is fixed by argument, not by observation.** The two binding loops are
    real defects and are gone, and the phase log will name any future stall, but no
    device has been run since: the tablet is the artist's.
11. **Host numbers are not device numbers.** The X-sheet budgets, paint timings and latency
   percentiles in CI are recorded on a virtual machine, offscreen, with the software
   backend.

---

## 9. Android build status

Latest green build: `build-test` **success** (22 test entries — `ui_shot_test` joined the
twenty-one — and every one of them passed) and `android-build` **success** on commit
`a60288b`. One of the two `build-test` legs of a run can fail without building anything
at all (a runner that starts and finds no workspace); the leg that builds and runs the
suites is the one this line reports, and its 22/22 is on the check run itself.

> **The shots are the evidence, and they were the missing evidence.** `docs/design/shots/`
> is written by `ui_shot_test` inside CI and committed by the workflow, so the four images
> of the built application can be compared with `docs/design/mockups/v7/` directly. Before
> this round the test photographed the editor component alone — a window with no menu bar —
> and wrote it where nothing read it.

The APK is built by CI (`.github/workflows/xsheet-ci.yml`, job `android-build`): Qt 6.7.3
for Android, arm64-v8a, NDK 26.1.10909125, Gradle through Qt's own deployment, then
`zipalign`, then signing with the committed qualification key, then an audit with the
platform's tools (`aapt2`, `apksigner`, `zipalign`). The signed package is published as a
release asset on tag `qualification-latest` and as a workflow artifact, with a sha256
alongside it.

- Package: `org.komasan.app`, `versionCode` 1, `minSdk` 28, `targetSdk` 34, ABI `arm64-v8a`
- Artifact: `koma-san-qualification.apk`, 20 526 697 bytes on the build published from
  `a60288b` (2026-12-14T14:25:52Z). The digest differs by a few
  bytes between builds (the archive carries build timestamps), so the authoritative
  checksum for whatever is published is the `koma-san-qualification.apk.sha256` asset
  beside it, not a number copied into this document.
- Download: <https://github.com/katsuhirojiro/KomaSan/releases/download/qualification-latest/koma-san-qualification.apk>
- Install: download the APK on the tablet and open it (allow installation from this source
  when Android asks), or `adb install -r koma-san-qualification.apk`
- The signing key is a public, debug-grade qualification key. It exists so successive
  builds replace each other on the same tablet. It must never sign a store release.

---

## 10. Physical-device verification still required

Nothing in this repository has been run on a Redmi Pad SE. The following are open, and CI
cannot close them:

- [ ] **Touch routing** — every header control, the rail scales, the sheet cells, the Pages
      grid: does the touch reach the control aimed at (the window-wide event filter that
      once made the interface untouchable is covered by `touch_ui_test` on the host, not on
      glass).
- [ ] **Stylus** — pressure curve, tilt, the eraser end, palm rejection while the pen is
      near the glass.
- [ ] **Latency and frame rate** — stroke latency percentiles, sheet scroll smoothness,
      canvas repaint cost, with the raster backend rather than software.
- [ ] **Layout at 1920 × 1200** — the rail, the scales, the sheet at 56 px rows, the Pages
      grid at six columns, the New project sheet with the keyboard open.
- [ ] **Memory** — page previews (320×200) and drawing previews (112×158) with a 24-page
      project and a 600-frame sheet.
- [ ] **Saving and reopening on the device filesystem** — including a project moved between
      the tablet and a PC.
- [ ] **Replacement installs** — flashing a newer qualification build over an older one
      (the reason the signing key is committed).
