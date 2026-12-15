# 27. The application shell, the project flow and the tool rail

Status: **implemented and verified on the host**, in CI run **48758845756** (`build-test`
and `android-build` both green; `shell_test` exit 0; the other 17 test targets unchanged
and green; APK artifact `koma-san-qualification-apk`, 16.8 MB zipped — the packaged APK's own
identity, hash included, is docs 28 §28.2). Nothing in this
document is a device result: no Android hardware is attached to the automation, and the
stylus, the glass and the frame rate on a tablet remain unqualified (docs 26).

This document records what the phase was asked for, what it now is, which decisions it
took, and — in §27.9 — the defects the runtime suite found in it, because that list is the
most useful part for anyone reading it later.

## 27.1 What this phase adds

Before it, the tree held three windows that happened to share a document: an illustration
window, a storyboard page manager and an X-sheet. There was one binary but three launch
stories, no project concept, and no way to say "I am starting a new piece of work".

After it, there is one application:

| Piece | File | What it is |
| --- | --- | --- |
| The shell | `src/ui/qml/AppShell.qml` | one window: a compact menu bar above either the project browser or the editor, plus the commands, the dialogs and the status line |
| The browser | `src/ui/qml/ProjectBrowser.qml` | the launch experience: New Project, Open Project, the recent list, and the recovery entry when a journal survived a crash |
| New Project | `src/ui/qml/NewProjectView.qml` | two screens: project type, then that type's settings |
| The tool rail | `src/ui/qml/ToolRail.qml` | the scrollable tool column and the two hold-and-drag dials |
| The brush menu | `src/ui/qml/BrushMenu.qml` | the brush list, opened from the tool in hand or from the brush name |
| The glyphs | `src/ui/qml/ToolIcon.qml` | one painted icon per tool, at any density |
| The entry point | `src/ui/qml/main.cpp` | registers the C++ types, wires the three controllers, loads `qrc:/AppShell.qml`, and parses the command line |

`IllustrationWindow.qml` is now the *editor* — the drawing interface — and is loaded into
the shell by a `Loader`, not by the application.

## 27.2 The menu bar

Five menus, opened by touch-sized buttons (a `Menu` row is 44 px, a `MenuButton` 40 px).
Every entry calls something that exists; an entry that cannot act is disabled and says so
by being disabled, not by doing nothing silently.

| Menu | Entries | What they call |
| --- | --- | --- |
| File | New Project, Open Project, Save, Save As, Close Project, the four most recent projects, Clear recent list | `createProject`/`requestNewProject`, `openProjectDialog`, `saveProject`, `saveAsDialog`, `requestCloseProject`, `openProjectPath`, `clearRecentProjects` |
| Edit | Undo, Redo, Brush menu, Add raster layer, Add vector layer | `controller.undo/redo/addRasterLayer/addVectorLayer`, `editor.openBrushMenu()` |
| View | Illustration, Storyboard, Animate, Toggle side panel, Fit, Zoom in, Zoom out, Rotate, Left-handed | `setWorkspace`, the editor's own functions, `leftHanded` |
| Project | Project info, Add page, Duplicate page, Delete page, Page manager, X-sheet | `controller.addPage/duplicatePage/deletePage`, the editor's panels, `ensureAnimationForPage` |
| Help | About, Gestures and shortcuts | two dialogs |

Two of those entries deserve their reasoning stated:

* **View → Animate** on a document with no sheet calls `controller.ensureAnimationForPage()`
  first. Animate is a workspace over a sheet; opening it on a document that has none would
  be an empty workspace, which is a broken command wearing a menu entry.
* **Project info** recomputes its text when the dialog opens. A function call inside a
  binding has no dependency to re-evaluate, so the first version of this dialog showed
  whatever it computed on an empty document and never changed (§27.9, defect 3).

The window title area shows the project's title, its kind, and a dirty marker; the status
line at the bottom reports the shell's last message (a failed save, an import error, a
recovery result) instead of a modal box for things that do not need one.

## 27.3 The project browser and the launch experience

The application opens on the browser, not on a blank canvas and not on a file dialog.
It offers:

* **New Project** — the two-screen assistant (§27.4);
* **Open Project…** — a path field with the recent list beside it, because a tablet
  without a keyboard should not depend on typing;
* **the recent list** — up to 8 entries, kept in `QSettings` under `shell/recentProjects`
  (key `path`, `title`, `kind`, opened-at), refreshed by every save and load;
* **Recover last session** — only when a recovery journal exists, and it says whose work it
  is: the journal is the one docs 25 describes, unchanged.

Recents survive a restart because they are in `QSettings`, not in the document. The list is
cleared by File → Clear recent list, which touches the setting and nothing else.

## 27.4 New Project: two screens, and only the settings that apply

Screen one is the project type: Illustration, Storyboard, Animation, each a large card with
one line of description. Screen two is that type's configuration, and it contains nothing
from the other two types:

| Type | Settings | Result |
| --- | --- | --- |
| Illustration | width, height, resolution (dpi) | one drawing page; opens in the Illustration workspace |
| Storyboard | width, height, pages, resolution, optional template image | N independent pages of that size, every page showing the same stored template asset; opens in the Storyboard workspace |
| Animation | width, height, resolution, frame rate, initial frame range | one page with a scene and a level whose rows are blank exposures; opens in the Animate workspace |

Validation is in the assistant, not in the controller's error path, so the artist sees the
reason next to the field: width and height 1–16384 px, resolution 24–2400 dpi, pages 1–64,
frame rate 1–60, frame range 2–2000. The assistant also shows the printed size the
resolution implies (mm), because a resolution nobody can see is a number with no meaning.

Two decisions:

* **Resolution is real document metadata.** `Page` gained `int dpi` and the `.koma`
  container went to format **v4**, with `u16 dpi` in the page header read only when
  `version >= 4`. A file written before this phase reads as 72 dpi, which is what it
  effectively was. Older builds cannot read a v4 file; that loss of forward compatibility
  was accepted rather than shipping a dpi that only exists in the dialog.
* **The template is one asset, many pages.** `importStoryboardTemplate` stores the image
  once and points every page's template layer at it — the same rule docs 21 established
  (never N copies of the same bitmap).

Values are clamped where they enter the document (1–2400 dpi on every new page), so a
controller call from a test or the command line cannot produce a page whose dpi is zero.

## 27.5 The tool rail

The rail follows the supplied reference rather than a desktop toolbar:

* a **vertical, scrollable strip** on the canvas's leading edge, 120 px wide, holding the
  eight brushes the pipeline has and then the six tool modes, 52 × 52 px targets with 4 px
  between them;
* a **narrower, shorter panel to its right**, vertically centred, holding two round
  controls — opacity above size — as the reference shows;
* the **selection is visible twice**: the button's own fill and a 3 px accent bar at the
  rail's inner edge.

Behaviour, and why:

| Rule | Reason |
| --- | --- |
| The rail is its own surface: every button and dial is a `MouseArea` with `preventStealing` | a press on the rail must never become a stroke that starts at the canvas edge |
| Pressing the tool already in hand opens the brush menu; pressing another one selects it | two gestures, no mode: the obvious press does the obvious thing, and the menu is one tap away |
| Choosing a vector brush also sets `toolMode = 3`; choosing a raster brush leaves the vector mode | the selected tool and the produced mark must not be able to disagree |
| The buttons are created from the catalogue the renderer uses (`brushCatalog()`), and each names itself when it arrives | a tool list that is written twice drifts; this one cannot |
| `View → Tool rail` hides the column and brings it back; the page takes the width while it is away | the rail is a tool, not a fixture: an artist who wants the whole width for the page should not have to leave the workspace |
| The column scrolls, and the sizes are pushed to the repeaters explicitly | the rail is built before its window has finished wiring the controller in, so its catalogue is empty at construction and arrives a moment later |

The catalogue, in the pipeline's own order (it comes from `koma::paint::kToolOrder`):
Pencil, Sketch pencil, Ink pen, Technical pen, Marker, Shading, Eraser, Vector pen. The
six modes are Brush, Line, Curve, Vector pen, Select, Vector erase.

## 27.6 The two dials: hold, then drag

One gesture, described in the reference image and implemented exactly:

| Control | Mapping | Clamp | Reading |
| --- | --- | --- | --- |
| Size | `start × 2^(dy / 60)` — 60 px of upward travel doubles the radius | 0.5–128 px | `Size 12.5 px` |
| Opacity | `start + dy / 180` — 180 px of travel is the full range | 0–1 | `Opacity 64%` |

Up is more, for both. The value changes continuously while the finger moves; the number
stays visible for 1.4 s after the release and fades; the size dial's ring and the opacity
dial's fill show the value while the finger is down. There is no plus, no minus, no
settings dialog, and `adjustingADialNeverDraws` proves a full drag over a dial leaves the
artwork revision untouched.

## 27.7 The brush menu and the brush name

The name of the brush in hand stands at the top-left of the drawing interface, next to the
workspace name: a real button, so pressing it opens the brush menu. It reads from
`controller.toolName`, which reads the pipeline's `BrushSpec` — there is no second table of
names that could describe a brush that does not exist.

The menu is a popup with one row per brush: name, category, live size and opacity, a tick
on the selected one, and an eraser/vector hint. Choosing a row selects the brush
immediately (`brushIndex`), closes the menu, renames the top bar, and — for a vector
brush — puts the canvas in vector mode.

## 27.8 Handedness

`View → Left-handed` mirrors the *row* that holds (rail, canvas, side panel); it does not
mirror the rail's contents, does not mirror the menus, and does not resize the canvas. The
case that proves it measures the canvas's width and height across the switch and the rail's
scene position before and after: the rail moves to the other side, the canvas keeps its
size, and the canvas's origin may move because the rail no longer stands in front of it.

## 27.9 What the runtime suite found

`tests/qml/shell_test.cpp` loads the real `AppShell.qml` in a real Qt Quick window and
presses real controls. It found eight defects in the application; every one is fixed, and
each is recorded here because it is the kind of thing a screenshot review would not catch.

| # | Symptom | Cause | Fix |
| --- | --- | --- | --- |
| 1 | The suite died after `initTestCase`, with no failing assertion | the editor imports the `Koma` module and this suite never registered `CanvasItem`, `CanvasInputArea`, `BrushPreviewItem`, so every file loaded except the one the shell opens into, and the first case dereferenced a null editor | the types are registered in `initTestCase`, and the target links `Qt6::Qml` |
| 2 | The dial's readout never faded | `rail.readoutTimer` — a timer is an id, not a property of an Item | `readoutTimer.stop()/restart()` |
| 3 | Project info showed the values of an empty document | a function call in a binding has no dependency, so it was evaluated once | the dialog computes its text in `onOpened` |
| 4 | The rail's readout appeared at the wrong time and the rail was not the item the shell named | the instance renamed itself `toolRailHost` over the file's `toolRail` | one name, `toolRail` |
| 5 | Four of the eight brush icons were pencils | the icon table used invented spellings ("Ink Pen") while the pipeline says "Ink pen" | the table matches `tools.cpp` |
| 6 | Two of the six tool modes had no glyph | `ToolIcon` stopped at kind 11; the modes now reach 13 | vector pen and vector erase were drawn |
| 7 | The rail's buttons could not be found by walking QObjects | a repeater's delegates are *visual* children of the column, not QObject children of the repeater | the test walks `childItems()`; the app is unchanged |
| 8 | Modes below the fold were unreachable in a short window | the test clicked where they would be if the column did not scroll | the case scrolls the column first, which is the behaviour the rail exists for |

The suite's own early versions were wrong twice in ways worth remembering: it compared
artwork revisions across two pages (that counter is document-wide by design) and it assumed
the catalogue order from memory instead of reading `kToolOrder`.

## 27.10 Evidence

CI run **48758845756**, `build-test` and `android-build` both green. `shell_test` exit 0,
sixteen cases, each in a real offscreen window:

| # | Case | Claim |
| --- | --- | --- |
| 1 | `shellStartsWithAMenuBarAndABrowser` | one window, one menu bar, five menu buttons, the browser instead of a canvas |
| 2 | `newIllustrationProjectOpensTheIllustrationWorkspace` | an illustration project opens the drawing window in workspace 0, with the size and resolution that were asked for |
| 3 | `newStoryboardProjectHasItsPages` | five pages, two distinct page ids, a stroke committed to the open page, five pages still in the document |
| 4 | `newProjectAssistantCreatesWhatItConfigures` | the flow an artist meets: New Project → Storyboard → only a storyboard's settings (no frame rate, no frame range, a template) → create → workspace 1, three pages, 1200 × 900 at 150 dpi |
| 5 | `newAnimationProjectHasItsSheet` | an animation project opens workspace 2 with a sheet of 30 frames at 12 fps, and the sheet controller is bound to it |
| 6 | `everyMenuHasRealActions` | Save As opens with a project, Edit → Undo undoes the layer that was just added, View switches workspaces and flips handedness, Project → Info reports the document, Help → About opens |
| 7 | `fileMenuSavesAndReopensAProject` | Save As writes a file, Close clears the editor, Open reads it back with the same path |
| 8 | `recentProjectsSurviveAndReopen` | the recent list survives a new window and reopens a project from it |
| 9 | `toolRailScrollsAndSelects` | eight brushes and six modes on the rail, all fingertip-sized, the column scrolls, the third brush selects the ink pen the rasteriser names, the second mode selects the line mode |
| 10 | `sizeDialAdjustsByDragging` | a 60 px upward drag more than 1.6×'s the size, a downward drag shrinks it, the readout says "Size", the value clamps at 128 |
| 11 | `opacityDialAdjustsByDragging` | the same gesture on the opacity dial, clamped to 0–1 |
| 12 | `adjustingADialNeverDraws` | dragging both dials leaves the artwork revision untouched, and a stroke drawn the moment the finger leaves the dial reaches the document with the value the dial set |
| 13 | `brushMenuSelectsAndTheNameFollows` | the brush name is at the top, pressing it opens the menu, the menu's catalogue is the pipeline's (categories included), choosing a brush renames the bar and reaches the document with an undoable stroke, a vector brush switches the tool mode |
| 14 | `closingAProjectAsksAboutUnsavedWork` | a dirty project asks before it closes, Cancel keeps it and Discard closes it and clears the dirty state |
| 15 | `theRailCanBePutAwayAndBroughtBack` | View → Tool rail hides the column, then brings it back and back at the width it had |
| 16 | `handednessMovesTheRail` | the rail crosses the canvas and the canvas keeps its size |

## 27.11 What is not claimed

* **No device result.** The APK is built and uploaded; nothing in this document was run on
  Android hardware. The device protocol is docs 26.
* **No stylus claim for the rail.** The dials and rail were driven with mouse events in an
  offscreen window, which exercises the same `MouseArea` code a finger does, but pressure,
  palm rejection and latency on glass are unqualified.
* **Two window sizes only.** 1200 × 860 and 1000 × 520 (the short window the rail scrolls
  in). The state-by-state layout audit across four breakpoints and two handednesses is
  still the outstanding item of docs 06 §II.5.
* **The X-sheet view still warns** about a binding loop on its row repeater's `model`. It is
  pre-existing in `XSheetView.qml`, not introduced here, and not fixed here; the sheet's item
  budgets pass with it. One warning that used to sit beside it is gone: the sheet named a
  `flickableDirection` this Qt no longer knows, and now takes the default, which already
  allows both axes.
