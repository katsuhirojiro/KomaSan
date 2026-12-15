# Research → Architectural Decisions (Charter J.2)

Research was conducted to produce **architectural decisions**, not feature
lists. Each section names what was studied, what was taken, what was
deliberately not taken, and the resulting decision. Licences and IP of the
studied applications are respected; nothing here reproduces their code,
assets or branding.

---

## 1. Clip Studio Paint — multipage documents & page manager

**Studied for:** multipage document management, page manager, drawing
experience, brush behaviour, document organisation.

**Taken:**

- **One document, many pages, browsed without reopening files.** The page
  manager is a first-class surface (thumbnails, selection, reorder,
  duplicate, delete, rename), not a file dialog. → `Project.pages[]` +
  page-manager strip in Storyboard mode.
- **Template as a separate locked layer.** A template image lives in its own
  layer so drawing operations cannot accidentally modify it. → `Layer.kind:
  "template"` + `locked: true` + `assetId` reference; model-level rejection
  of drawing on locked layers.
- **Independent page artwork.** Pages share a template but never share art
  strokes. → Deep-copy on duplicate; per-page `layers[]`.

**Deliberately not taken:**

- Manga-specific page types, panel frames, reading direction, speech-bubble
  tooling, print/export pipelines. Charter D.2 forbids imposing these.
  Koma-San pages are generic sheets; comic tools may arrive later as
  optional tools, never as document requirements.

**Decision:** Page = generic sheet with ordered layers; template = locked
asset-reference layer; page manager operates on the model, not on files.

---

## 2. Krita — brush evaluation, stroke behaviour, input handling

**Studied for:** brush evaluation, stroke behaviour, input handling, brush
dynamics, rendering and compositing.

**Taken:**

- **Separated pipeline stages.** Input capture, sampling, smoothing,
  brush evaluation and compositing are distinct stages with distinct
  responsibilities. → Pipeline in `ARCHITECTURE.md §3`; each stage is a
  pure, testable function.
- **Brush as parameter record.** Dynamics (size/opacity vs pressure, spacing,
  hardness) are data, so a small dependable collection beats a large
  mediocre one. → `brushes.js` parameter records; no per-brush simulation
  paths for ordinary pens.
- **Spacing-based dab stamping.** Consistent spacing along the reconstructed
  curve, independent of input event rate. → Dab placement by arc-length
  spacing, not by event count.
- **Stabiliser as explicit trade-off.** Smoothing strength is user-controlled
  and can be zero for immediate response. → EMA stabiliser, 0–100.

**Deliberately not taken:**

- The full brush-engine feature set (smudge, pigment, wet media, dynamics
  graphs). Outside initial scope (Charter I). The parameter-record design
  leaves room to add dynamics later without restructuring.

**Decision:** Ten-brush collection as data; arc-length dab spacing; EMA
stabilisation; incremental live stamping with commit-time re-render from
stroke records.

---

## 3. OpenToonz — X-sheet, levels, exposure management

**Studied for:** X-sheet, animation levels, exposure management, traditional
animation workflow.

**Taken:**

- **Drawing vs exposure distinction as the core data model.** A drawing is
  artwork; an exposure is a (level, frame) → drawing reference. Holds are
  repeated references, not copies. → `Level.drawings[]` + `Level.exposures[]`.
- **X-sheet as the source of truth for timing.** The grid edits exposures;
  playback, onion skin and canvas all evaluate the same exposure data.
  → Pure `visibleDrawingsAt(scene, frame)` function consumed everywhere.
- **Levels as independent exposure columns.** Each level has its own
  drawings and exposures; compositing stacks levels back→front.
  → `Scene.levels[]`, per-level X-sheet columns.
- **Blanks are data, not absence.** A blank frame is an explicit `null`
  exposure, so playback and onion skin handle it uniformly.

**Deliberately not taken:**

- OpenToonz's full interface, node/compositing system, camera stack and
  production pipeline. Charter D.3 asks for meaningful traditional animation
  in a simpler environment, not a reproduction.

**Decision:** Exposure-first animation model; X-sheet edits references only;
playback/onion/canvas share one pure evaluation function.

---

## 4. Cross-cutting conclusions

1. All three applications confirm that **organisation is a creative feature**:
   page management and exposure management are not admin overhead.
2. All three confirm that **input latency decides drawing quality** more
   than feature count — hence the pipeline separation and the ten-brush
   philosophy.
3. None of the three is copied at the interface level. Koma-San's UI is
   designed tablet-first for its own workflows (Charter F).
4. Where the studied applications diverge (manga production vs painting vs
   animation production), Koma-San follows Charter B.3: provide
   organisation, not artistic restrictions.

---

## 5. Framework and platform research (Qt 6 for Android)

Research into the stack itself is recorded separately in
[`architecture/01-technology-evaluation.md`](./architecture/01-technology-evaluation.md)
because it produced decisions, not feature ideas:

- **Qt 6.12 LTS** supports Android 9–17, arm64-v8a/x86_64, NDK r30, JDK 21 and
  packages APK/AAB/AAR from CMake — a supported deployment path.
- **Qt Quick's scene graph is QRhi-based**; custom rendering is possible via
  `QQuickRhiItem` (public) or `QSGRenderNode` (private headers).
- **`QQuickPaintedItem` is a two-step render** (rasterise to `QImage`, then
  upload) and is rejected as the live canvas path.
- **Qt Canvas Painter is GPL-only** for open-source users, so it cannot be a
  dependency of a closed-source build.
- **Qt's Android stylus translation is historically lossy** (Krita patches,
  QTBUG-38379 on historical samples), so input acquisition sits behind an
  interface with a native fallback.

The consequence for the architecture is an explicit set of gates (G0–G5) and
escape routes rather than an assumption that the framework will behave.
