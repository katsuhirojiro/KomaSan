# 11 — OpenToonz X-Sheet Source Investigation

**Status:** investigation only. **No OpenToonz code has been copied into
Koma-San.** This document records what exists upstream, what it depends on,
what its licence position actually is, and therefore what is realistically
reusable.

**Upstream inspected**

| | |
|---|---|
| Repository | <https://github.com/opentoonz/opentoonz> |
| Commit | `9392ed5b81b4af2c389f24a93bf15246f6644e2c` |
| Commit date | 2026-12-07 |
| Method | shallow, blob-filtered clone; `toonz/sources/{toonz,toonzlib,include,toonzqt}` + `stuff/doc` materialised |
| Files analysed in detail | **39 files, 38,503 lines** (dependency/behaviour audit) |
| Wider X-sheet file set (incl. sound/FX/mesh/PDF) | 89 files, 53,973 lines — measured, not analysed line by line |

Line numbers and function names below refer to that commit. If upstream moves,
this document is re-verified rather than assumed.

---

## 1. Where the X-sheet actually lives

OpenToonz does not have one "X-sheet module". It has three layers, and only
one of them contains logic worth porting.

| Layer | Location | Nature | Portable? |
|---|---|---|---|
| **A. Exposure model** | `toonz/sources/toonzlib/txsheet.cpp`, `txshcell.cpp`, `txshcolumn.cpp`, `txshlevelcolumn.cpp`, `onionskinmask.cpp` + headers in `include/toonz/` | `TXsheet` cell/column operations, exposure maths, onion-skin mask | **Logic yes, types no** (§6) |
| **B. Editor / views** | `toonz/sources/toonz/xsheetviewer.*`, `xshcellviewer.*`, `xshcolumnviewer.*`, `xshrowviewer.*`, `xshnoteviewer.*`, `xsheetdragtool.*`, `xshcellmover.*`, `xshtoolbar.*`, `xshbreadcrumbs.*`, `frameheadgadget.*` | Qt **Widgets** widgets, `QPainter` cells, mouse/drag tools, context menus | **No — behaviour only** |
| **C. Commands / undo / app wiring** | `xsheetcmd.cpp`, `cellselectioncommand.cpp`, `columncommand.cpp`, `celldata.*`, `reframepopup.*`, `duplicatepopup.*`, `timestretchpopup.*`, `onionskinmaskgui.*` | `TUndo` subclasses, `TApp` singleton, menu command handlers, clipboard mime data | **No — strategy only** |

### 1.1 File inventory with responsibilities

| File | Lines | Provides |
|---|---:|---|
| `toonzlib/txsheet.cpp` | 1 860 | **The real exposure engine**: `setCell/setCells`, `insertCells`, `removeCells`, `clearCells`, `getCellRange`, `getMaxFrame`, `reverseCells`, `swingCells`, `incrementCells`, `duplicateCells`, `stepCells`, `eachCells`, `resetStepCells`, `rollupCells`, `rolldownCells`, `timeStretch`, `reframeCells`, `exposeLevel`; plus stage-object/FX/sound coupling |
| `include/toonz/txsheet.h` | 606 | Public API of the above (documented in-file: columns = layers, rows = frames) |
| `include/toonz/txshcell.h` + `toonzlib/txshcell.cpp` | 128 + 61 | `TXshCell` = `(TXshLevelP level, TFrameId frameId)`; `isEmpty()`; image fetch |
| `include/toonz/txshcolumn.h` + `toonzlib/txshcolumn.cpp` | 403 + 704 | Column base: visibility, lock, opacity, **sound column** support, FX hookup |
| `toonzlib/txshlevelcolumn.cpp` | 375 | Drawing column: `setCell`, `insertCell`, `removeCell`, `getCells`, `searchCell` |
| `include/toonz/txshlevel.h` + `txshlevelcolumn.h` | 158 + 98 | Level identity (`QObject`), frame list (`getFids`), drawing numbering |
| `include/tfilepath.h` (`TFrameId`) | 340 | Drawing number + optional letter (`1a`), zero padding, `<`, `++` — the drawing-identity type |
| `include/cellposition.h` | 57 | **Qt-free** `CellPosition`/`CellRange` (frame, layer) — the only file in the set with no Qt dependency |
| `toonzlib/onionskinmask.cpp` + `include/toonz/onionskinmask.h` | 332 + 192 | Onion-skin offsets, fade curve (`MINFADE 0.35`…`MAXFADE 0.95` by paper thickness 0–100), shift/trace, per-frame toggles |
| `toonz/cellselection.cpp` | 4 006 | Selection model + **clipboard/copy/paste/insert/delete/cut semantics**, blank-image creation, duplicate frames, drawing rename, `dRenumberCells`, and 15+ undo classes |
| `toonz/cellselection.h` | 138 | The operation list users actually invoke (reverse, swing, increment, random, step, each, rollup, rolldown, reframe, duplicate, insert, delete, rename, time-stretch…) |
| `toonz/cellselectioncommand.cpp` | 1 813 | One undo class + handler per operation; calls into `TXsheet` |
| `toonz/celldata.cpp/.h` | 226 + 66 | Cell clipboard (`DvMimeData`): `setCells`, `getCells(insert)`, `getNumbers`, type compatibility checks |
| `toonz/xsheetcmd.cpp` | 2 347 | Misc X-sheet commands (cell marks, sound-text, level cloning, PDF-ish helpers) |
| `toonz/columncommand.cpp` | 1 933 | Column insert/remove/move, **merge columns**, column visibility/lock, reframe-in-column |
| `toonz/xsheetviewer.cpp/.h` | 2 056 + 1 459 | `XsheetViewer : QFrame`; layout metrics, orientation (vertical/horizontal), frame/column areas, scroll area |
| `toonz/xshcellviewer.cpp/.h` | 4 371 + 195 | `CellArea : QWidget` — cell painting, in-place rename, context menu, note widget |
| `toonz/xshcolumnviewer.cpp/.h` | 3 229 + 411 | `ColumnArea : QWidget` — column headers, eye/lock toggles, column menu, drag |
| `toonz/xshrowviewer.cpp/.h` | 1 832 + 142 | `RowArea : QWidget` — frame numbers, play range, onion-skin popups, frame tags |
| `toonz/xsheetdragtool.cpp/.h` | 2 300 + 84 | Drag tools: selection, level mover, level extender (hold drag), keyframe mover, play-range, onion-skin mask, column move, drag&drop |
| `toonz/xshcellmover.cpp/.h` | 791 + 130 | `CellsMover` — moves cells/levels with drawing renumbering and undo |
| `toonz/reframepopup.cpp`, `duplicatepopup.cpp`, `timestretchpopup.cpp` | 109 / 251 / 316 | Dialog parameters for reframe, duplicate, time-stretch |
| `toonz/exportxsheetpdf.cpp` | 2 912 | X-sheet **PDF export** via `QPainter` — out of scope (§8) |
| sound/zerary/mesh columns (`txshsound*.cpp`, `txshzeraryfx*.cpp`, `txshmeshcolumn.cpp`, `xshnoteviewer.cpp`) | ~2 400 | Audio tracks, FX columns, mesh columns, notes | out of scope (§8) |

---

## 2. Licence position (audited file by file)

### 2.1 Repository-level licence

`LICENSE.txt` at the inspected commit is **BSD 3-Clause "New" or "Revised"**,
with these notices:

- `Copyright (c) 2016 - 2026, DWANGO Co., Ltd.` — all DWANGO contributions.
- `Copyright (c) 2016 - 2026, the respective contributors` — all other
  contributions, authorship recorded in Git.
- Explicit carve-outs: `thirdparty/` (consult each README), mypaint brushes,
  and **portions adapted from Tahoma2D** (`stuff/doc/Tahoma2D-LICENSE.txt`).

### 2.2 Per-file licence headers: **there are none**

I checked every candidate file for `Copyright` or `SPDX`:

```
0  toonz/xshcellviewer.cpp          0  toonzlib/txsheet.cpp
0  toonz/xsheetviewer.cpp           0  toonzlib/txshcell.cpp
0  toonz/xsheetdragtool.cpp         0  toonzlib/txshcolumn.cpp
0  toonz/xsheetcmd.cpp              0  toonzlib/txshlevelcolumn.cpp
0  toonz/xshcolumnviewer.cpp        0  toonzlib/onionskinmask.cpp
0  toonz/xshrowviewer.cpp           0  include/toonz/txsheet.h
0  toonz/xshcellmover.cpp           0  include/toonz/txshcell.h
0  toonz/xshnoteviewer.cpp          0  include/toonz/txshcolumn.h
0  toonz/xshtoolbar.cpp             0  include/toonz/onionskinmask.h
0  toonz/xshbreadcrumbs.cpp         0  include/cellposition.h
0  toonz/exportxsheetpdf.cpp        0  toonz/cellselection.cpp
0  toonz/celldata.cpp               0  toonz/cellselectioncommand.cpp
0  toonz/cellselection.h
```

**Consequence:** licence information is *project-level only*. Attribution must
be constructed by us: reproduce the upstream `LICENSE.txt` verbatim, name the
upstream paths and commit per adapted file, and state our modifications. We
cannot rely on per-file headers because none exist.

### 2.3 Tahoma2D notice

`stuff/doc/Tahoma2D-LICENSE.txt` (also BSD-3) covers **vector alignment
commands** (`Copyright (c) 2016-2023, John Dancel (manongjohn)`) and **raster
default palette support**. Neither is X-sheet logic, so no extra notice is
currently required for our candidate set — but the file is copied into
`LICENSES/` so the position is documented, and any future reuse in those areas
must add it.

### 2.4 Third-party code

`thirdparty/` was **not** inspected for reuse and **must not be copied** from
without an individual licence review (Task 4 requirement). The X-sheet
candidate files include nothing from `thirdparty/`; they include TnzCore,
TnzBase, TnzQt and Qt.

### 2.5 Compatibility with Koma-San licensing

BSD-3 is permissive and **compatible with keeping Koma-San's own code under a
different licence** (closed-source or otherwise). Obligations are attribution
only: retain the copyright notice, the three conditions and the disclaimer in
source and binary distributions, and do not use the copyright holders' names
to endorse Koma-San. No copyleft, no source-disclosure of our code, no
licence propagation to Koma-San as a whole. This is consistent with the
licence route decision at gate G0; it does **not** force a GPL-style open
release.

---

## 3. Dependency audit

Counts are `#include` occurrences per file group, classified by origin
(automated over the 39 candidate files):

| Source group | Includes | Comment |
|---|---:|---|
| TnzLib (`toonz/...`) | 338 | Level/column/fx/scene headers |
| Qt (`Q*`) | 131 | Widgets, GUI, containers |
| Tnz6/TnzQt app headers (`tapp.h`, `menubarcommandids.h`, `cellselection.h`, …) | 98 | Application singletons and command IDs |
| TnzCore/TnzBase (`tcommon`, `tgeometry`, `tfx`, `tparam`, `traster`, …) | 84 | Maths, images, FX, persistence |
| TnzQt (`toonzqt/*`) | 55 | Selection framework, popups, widgets |
| TnzTools (`tools/*`) | 16 | Tool handles in drag tools |
| std / other | 93 | — |

### 3.1 The decisive finding: the model is Qt-typed

Even the *lowest-level* types we would want are bound to Qt:

| Type | Bind |
|---|---|
| `TXshLevel` | `#include <QObject>` — level identity is a `QObject` |
| `TFrameId` | holds `QString m_letter`, uses `QString::localeAwareCompare` |
| `TXshColumn` | includes `<QPair> <QString> <QMap>` |
| `TFrameHandle` | `QObject`, `Q_OBJECT`, `QElapsedTimer` |
| `OnionSkinMask` | `QList` |
| `TXsheet` implementations | `QVector<TXshCell>`, `QString` in undo strings |
| `TXsheet` itself | includes `traster.h`, `tpersist.h`, `tsound.h`; owns `TStageObjectTree`, `FxDag`, `TSoundTrack`, notes, expression references |

And `TXsheet` is not a standalone sheet: it is **the centre of the OpenToonz
scene graph**. Pulling it in means pulling in stage objects, camera
placement, FX DAG, expression references, sound tracks, observers, and
`ToonzScene`. That is the entire application, which the brief explicitly
rules out ("not to recreate the entire OpenToonz application inside
Koma-San").

**Therefore:** direct compilation of `TXsheet`/`TXshCell`/`TFrameId`, or
vendoring the viewer widgets, is **not viable** and would break
[ADR-0006](../adr/0006-qt-free-core.md) (core has no Qt). The reusable asset
is the **algorithmic content and its semantics**, ported with provenance, plus
the one genuinely Qt-free type (`cellposition.h`).

---

## 4. Capability trace (what the brief asks for, and where it lives)

| Required capability | Upstream implementation | Reusability |
|---|---|---|
| **Exposure management** | `TXsheet::setCell/setCells/insertCells/removeCells/clearCells` (`txsheet.cpp` 243–460); `TCellSelection::{insertCells,deleteCells,pasteCells,overWritePasteCells}` | Adapt — logic is small and clear |
| **Drawing references** | `TXshCell{m_level, m_frameId}` + `TXshSimpleLevel::getFrame`; `TXsheet::exposeLevel` (1030–1145) | Adapt — maps to `Exposure{DrawingId}` |
| **Timing** | `TXsheet::{stepCells, eachCells, timeStretch, reframeCells, resetStepCells}` (735–1029) | Adapt — pure row maths |
| **Frame holds** | holds are **repeated cells** (`duplicateCells`, `stepCells`, drag "level extender"); `getCellRange` collapses equal runs | Adapt — matches our exposure-reference model exactly |
| **Column management** | `insertColumn/removeColumn/moveColumn` (`txsheet.cpp`); `columncommand.cpp` incl. merge columns | Partly — merge is level-aware, needs rework |
| **Selection** | `TCellSelection::Range` (r0,c0,r1,c1) + `selectCells` | Adapt — trivial, and already mirrored in our plan |
| **Editing** | copy/paste/cut (`cellselection.cpp` 1726–2730), `TCellData` clipboard (`celldata.cpp`), rename/dRenumber, blank drawing, duplicate frames | Adapt — clipboard semantics are the valuable part |
| **Playback integration** | `TFrameHandle` (`setFrame`, `m_fps`, frame range) + `XsheetViewer` frame switch + `TApp` current-frame sync | **Do not reuse** — our `PlaybackController` is cleaner and testable |
| **Onion skin** | `OnionSkinMask` (offsets, fade 0.35–0.95 by thickness, per-frame toggles) + `RowArea` popups | Adapt the *fade/offset semantics*, not the widgets |
| **Undo** | 15 `TUndo` subclasses in `cellselection.cpp`; each records ranges/undo cells | Strategy only — our history uses transactions |
| **X-sheet UI** | `XsheetViewer`/`CellArea`/`ColumnArea`/`RowArea` (Qt Widgets, `QPainter`, ~12 000 lines) | **Rejected** — QML-native UI required |

### 4.1 The four algorithms worth porting first

Verified by reading the bodies, these are self-contained row/column
manipulations with no FX or stage-object coupling:

1. **`reverseCells`** (629) — per-column in-place swap; 18 lines.
2. **`swingCells`** (646) — insert mirrored block below selection; 15 lines.
3. **`reframeCells`** (856) — collapse equal runs, re-expose at `step` with
   optional blank spacing; 40 lines; returns new row count.
4. **`stepCells` / `eachCells` / `rollupCells` / `rolldownCells`**
   (735/825/949/971) — hold insertion/compression patterns.

`incrementCells` (auto-expose, 662) is the one that touches drawing numbers
(`TFrameId::getNumber()`), so it needs our `DrawingNumber` type rather than a
direct copy.

---

## 5. Key semantics we must preserve (and one we must narrow)

**Preserve**

- A *hold* is the same drawing referenced by consecutive frames — never a
  copy. (`TXshCell` equality is what `reframeCells` uses to collapse runs.)
- A *blank* cell is absence of a level/frame, distinct from "no data".
- Exposure edits are *range* operations (r0,c0)–(r1,c1), symmetric in corner
  order (`TCellSelection::selectCells` normalises).
- `insert` shifts existing cells down; `remove` shifts up; `clear` leaves
  holes. Three distinct verbs, not one.
- Reframe collapses repeats first, then re-exposes at the requested step —
  this is why reframing a 12-frame hold at step 2 does not become 24 frames
  of the same drawing.
- Onion-skin fade is a fixed curve by "paper thickness" (0–100 → 0.35…0.95),
  not an arbitrary alpha.

**Narrow (documented divergences)**

- OpenToonz cells may reference *another* level (`TXshCell` carries its own
  `TXshLevelP`), enabling sub-x-sheets and mixed column types. Koma-San's
  exposure is `(level) → DrawingId` within that level. Sub-x-sheets are out of
  scope; the divergence is recorded so nobody "fixes" it accidentally.
- OpenToonz columns can be drawing, sound, zerary FX, mesh, palette or child
  levels. Koma-San levels are drawing levels only.
- OpenToonz ties exposure to stage-object/camera data per column. Koma-San
  has no stage objects in v1.

---

## 6. Reuse classification

### 6.1 Direct reuse (copy, keep header, minimal change)

| Item | Why |
|---|---|
| `include/cellposition.h` (`CellPosition`, `CellRange`) | 57 lines, zero Qt, exactly the value type our `koma-animation` needs. Copy with provenance header; may extend `ensureValid`. |

That is the complete direct-reuse list. Anything more requires adaptation,
because of §3.1.

### 6.2 Adapt (copy logic, retype, integrate with our model)

| Upstream | Koma-San target | Work |
|---|---|---|
| `TXsheet` cell ops (set/insert/remove/clear/getCellRange) | `koma::anim::xsheet` free functions over `ExposureSheet` | mechanical: `TXshCell`→`Exposure`, `CellPosition`→ours |
| reverse / swing / step / each / rollup / rolldown | same | copy bodies; property tests |
| reframe / timeStretch / resetStep | same | copy bodies; `TFrameId` arithmetic → `DrawingNumber` |
| increment (auto-expose) | same | needs our drawing-number ordering |
| `exposeLevel(row,col,level,fids,step,inc,count)` | `exposeDrawings(...)` | map level frame list → drawing id list |
| `TCellSelection::Range` + normalisation | `CellRange` | trivial |
| `TCellData` clipboard semantics (`insert` vs overwrite, numbers-only paste, type checks) | `CellClipboard` value type | strip `DvMimeData`, keep rules |
| `OnionSkinMask` fade/offset model | `OnionSkinState` | keep curve constants; drop `QList`, traces |
| Undo *strategies* (what each op must record to be reversible) | `koma::history` transactions | reimplement against our stack |
| `dRenumberCells` (drawing renumbering incl. letters) | optional later | larger; defer |

Estimated adapted volume: **900–1 300 lines**, mostly mechanical, plus tests.
No new creative behaviour is invented.

### 6.3 Keep Koma-San-native (do not reuse)

| Area | Why |
|---|---|
| Entire X-sheet **UI** (`XsheetViewer`, `CellArea`, `ColumnArea`, `RowArea`, drag tools, popups) | Qt Widgets/`QPainter`; our interface is Qt Quick/QML and tablet-first; importing would also import `TApp` and the widget layout model |
| Command/menu layer (`MenuItemHandler`, `MI_*` ids, `TApp` singleton) | Our QML controllers own invocation |
| Undo manager (`TUndo`, `TUndoManager`) | Our `koma-history` transactions; different identity model |
| Playback (`TFrameHandle` + viewer clock) | Our `PlaybackController` with `visibleAt()`; testable and frame-accurate |
| Persistence (`.tnz`/`.tpl` stream operators) | Our `.koma` container (ADR-0007) |
| Sound, zerary FX, mesh, palette, child levels, expressions, stage objects | Out of scope (Charter I) |
| PDF X-sheet export | Out of scope for v1; revisit later as a native feature |

---

## 7. Risks specific to this reuse

| Risk | Detail | Response |
|---|---|---|
| **No per-file headers** | Attribution cannot be copied from the files; it must be constructed | Project-level `LICENSE.txt` reproduced verbatim + per-file provenance block + register |
| **Hunk provenance** | Some upstream hunks may be Tahoma2D-derived | Tahoma2D notice retained in `LICENSES/`; if a specific hunk is ever identified as Tahoma2D, add the notice to that file |
| **Silent behaviour drift** | Porting by hand can alter edge cases (empty ranges, inverted corners, locked columns) | Copy bodies with minimal edits; property tests per operation; explicit divergence list |
| **Unverified parity** | We cannot execute upstream here; our expected values come from reading code and documentation | Parity fixtures marked "derived, not executed"; a human verification pass against a real OpenToonz build is required before claiming parity |
| **Version drift** | Upstream moves; line numbers rot | Provenance records the commit; re-verify on each reuse |
| **Scope creep** | `TXsheet` drags in the scene graph; temptation to import "just a bit more" | Hard rule: no OpenToonz types cross into Koma-San; only logic, retyped |
| **Licence misassumption** | Assuming all files are BSD because the project is | Only BSD-3 candidates inspected; `thirdparty/` untouched and prohibited without review |

---

## 8. Explicitly out of scope

Sub-x-sheets and child levels; sound columns and scrubbing; zerary FX columns;
mesh columns; palette columns; expressions and their reference monitor;
`TStageObject`/camera/pegbar; column FX DAG; the PDF exporter; the Qt Widgets
viewer and every widget class in it; `.tnz` persistence; the `TApp` singleton.

---

## 9. Answers to the eight required questions

1. **Exact files** — §1.1 (39 files, three layers, one model file
   `toonzlib/txsheet.cpp` that matters most).
2. **Functionality per file** — §1.1 and §4.
3. **Dependency and licence audit** — §2, §3. Model is Qt-typed and coupled to
   the scene graph; licence is project-level BSD-3; no per-file headers.
4. **Directly reusable** — `include/cellposition.h` (§6.1). Everything else
   needs retyping.
5. **Requires adaptation** — the exposure algorithms, clipboard rules, onion
   fade model, undo strategies (§6.2), ≈900–1 300 lines.
6. **Stay native** — X-sheet UI, commands, undo, playback, persistence, and
   all out-of-scope column/FX/sound systems (§6.3).
7. **Integration** — [`12-opentoonz-integration-plan.md`](./12-opentoonz-integration-plan.md).
8. **Attribution files** — [`../third-party/OPENTOONZ-ATTRIBUTION.md`](../third-party/OPENTOONZ-ATTRIBUTION.md),
   `LICENSES/OpenToonz-LICENSE.txt` (verbatim), `LICENSES/Tahoma2D-NOTICE.txt`.

**Implementation has not started, per instruction.** The next step is review
of this document and the integration plan, not code.
