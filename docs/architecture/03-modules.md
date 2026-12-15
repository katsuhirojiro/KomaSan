# 03 — Module Architecture and Dependency Rules

Four layers, as required: **A. core creative engine**, **B. rendering
engine**, **C. application interface**, **D. platform integration**. The
enabling rule is that the layers only ever point one way, and the core points
at nothing.

ADR: [`0006-qt-free-core.md`](../adr/0006-qt-free-core.md).

---

## 1. Dependency diagram (compile-time, enforced)

```
                         ┌──────────────────────────────┐
                         │  C. Application interface    │
                         │  koma-ui      (QML only)     │
                         │  koma-quick   (QQuick* types)│
                         └───────────┬──────────────────┘
                                     │ depends on
                         ┌───────────▼──────────────────┐
                         │  B. Rendering engine         │
                         │  koma-render  (QRhi, tiles)  │
                         └───────────┬──────────────────┘
                                     │ depends on
   ┌─────────────────────────────────▼──────────────────────────────────┐
   │  A. Core creative engine  (pure C++20 — no Qt, no OS, no threads    │
   │     beyond an injected scheduler)                                   │
   │                                                                     │
   │  koma-geometry   koma-doc      koma-paint     koma-raster           │
   │  koma-animation  koma-history  koma-io       koma-jobs (interfaces) │
   └───────────▲──────────────────────────────▲─────────────────────────┘
               │                              │
   ┌───────────┴───────────┐      ┌───────────┴───────────────────────┐
   │ D. Platform (adapter) │      │  koma-app (composition root)      │
   │ koma-platform-api     │      │  main.cpp, DI wiring, lifecycle   │
   │ koma-platform-qt      │      │  depends on everything            │
   │ koma-platform-android │      └───────────────────────────────────┘
   │ koma-platform-win/mac │
   └───────────────────────┘
```

Rules, enforced in CI by a link/`#include` linter, not by good intentions:

1. **`koma-core` (all `koma-geometry|doc|paint|raster|animation|history|io|
   jobs`) includes no Qt header, no `<android/*>`, no `<windows.h>`, no
   platform `#ifdef`. Violation fails the build.**
2. `koma-render` may include Qt Gui/Quick and QRhi; it may **not** include
   QML-facing types, and it may not mutate the document (read snapshots only).
3. `koma-quick` maps core state to QML (models, properties, invokables). It
   holds no creative rules: no stroke maths, no exposure logic, no document
   validation.
4. `koma-ui` (QML) touches only C++ types exported by `koma-quick` and
   `koma-render`'s item. No `Qt.createQmlObject`, no file I/O, no timers that
   own document state.
5. `koma-platform-*` implement `koma-platform-api` only; they never include
   `koma-quick` or `koma-ui`.
6. No module may include another module's private headers. Each module has a
   `src/` (private) and `include/koma/<module>/` (public) split.
7. No circular dependencies, ever. `koma-app` is the only place where the
   graph is closed.

## 2. Layer A — core creative engine

| Module | Responsibility | Owns | Explicitly does not |
|---|---|---|---|
| `koma-geometry` | `Point`, `Rect`, `Affine`, path flattening, arc-length sampling | maths only | know about documents |
| `koma-doc` | Project, Page, Layer, Stroke, Asset, Drawing identities; invariants (locked layers, template protection, duplicate independence) | document state | serialise, render, undo bookkeeping |
| `koma-paint` | Brush definitions (data), stroke reconstruction, stabilisation (EMA), spacing, tip parameter generation | brush evaluation | rasterise pixels, own input devices |
| `koma-raster` | Tip mask generation, dab blending into tile bitmaps, dirty-tile computation, eraser (destination-out), thumbnail rendering | pixels of a tile | know about QRhi, Qt, display |
| `koma-animation` | Scenes, levels, drawings, exposures, holds, blanks, substitution, playback evaluation, onion-skin selection; `xsheet/` holds exposure algorithms adapted from OpenToonz under BSD-3 (ADR-0009, provenance headers mandatory) | temporal model | play audio, drive a UI clock |
| `koma-history` | Command stack: stroke commit, exposure edit, page op, layer op; undo/redo with stable identity | edit transactions | touch the document directly (uses transactions) |
| `koma-io` | Container reader/writer, manifest schema, binary stroke blobs, validation, migration, atomic save, recovery journal | the file format | decide *when* to save |
| `koma-jobs` | `IJobScheduler`, cancellation tokens, bounded queues (interfaces + simple implementations) | concurrency contracts | spawn OS threads behind the caller's back |

**Why the core is Qt-free.** Three reasons, each with a testable consequence:
it can be unit-tested with a plain framework in milliseconds; it survives a
renderer or even a shell replacement (escape routes in `01` §6); and it stops
"just one `QString`" from spreading Qt through the creative engine.

**No exceptions across boundaries.** Core APIs return `std::expected`-style
results (C++23 `std::expected` if the toolchain allows, otherwise a small
`Result<T>` in `koma-geometry`). Exceptions may be used internally for
allocation failure but must not escape.

**Determinism.** Given the same input samples and brush parameters, core
produces byte-identical stroke records and tile pixels. This is a hard
requirement: it enables golden-image tests and makes bug reports reproducible.

## 3. Layer B — rendering engine

| Module | Responsibility |
|---|---|
| `koma-render-api` | `ICanvasRenderer`, frame/region request types, `RenderStats` — no QRhi headers |
| `koma-render-rhi` | `RhiCanvasRenderer`: tile store, atlases, compositor, pipelines, uploads, onion skin, playback presentation |
| `koma-render-debug` | Overlay counters, tile visualiser, latency HUD (debug builds and a hidden diagnostics screen) |

`koma-render` **reads** core state snapshots; it never edits a document. When
a stroke commits, the *core* produces the stroke record and the dirty tiles;
the renderer uploads what it is given.

## 4. Layer C — application interface

| Module | Responsibility |
|---|---|
| `koma-quick` | `KomaCanvasItem` (QQuickRhiItem), `ProjectListModel`, `PageListModel`, `LayerListModel`, `XSheetModel`, `ToolSettings`, `PlaybackController`, `DocumentController` (invokables), `SavedState` |
| `koma-ui` | QML: project browser, draw workspace, storyboard workspace, animate workspace, X-sheet grid, page manager, toolbars, panels, settings; tablet and desktop layout shells |

QML contract:

- Every mutation is an invokable on a controller that calls a core
  transaction. QML never constructs a stroke, an exposure or a document.
- Playback timing lives in C++ (`PlaybackController`), not in a QML `Timer`,
  so frame evaluation is testable and identical in export later.
- Models are `QAbstractItemModel` subclasses (no `ListModel` for document
  data): page lists can be large, and `ListModel` copies data into the engine.
- Layout adapts by *shell*: `ui/tablet/` and `ui/desktop/` compose the same
  workspace components with different chrome. No creative logic in either.

## 5. Layer D — platform integration

`koma-platform-api` declares what the app must be able to do, with no
platform types in the interface:

```text
IStorage        open/save/import paths, atomic replace, free-space query
IImageImport    pick an image, decode metadata, produce an Asset blob
IInputSource    optional raw stylus stream (see 06) + device capability query
ILifecycle      suspend/resume/quit notifications, "about to be killed" hooks
IDisplay        DPI, safe-area insets, refresh rate, colour profile
IAppInfo        version, locale, diagnostics path
```

Implementations: `koma-platform-qt` (desktop baseline), `koma-platform-android`
(SAF/`ACTION_OPEN_DOCUMENT`-based import, lifecycle, insets, stylus bridge),
later `koma-platform-win` / `koma-platform-mac`. **No `Android` symbol appears
above this layer** — the build for Windows simply does not compile the Android
directory.

## 6. Threading model (module-level contract)

| Thread | Allowed work | Modules |
|---|---|---|
| GUI/main | input, document mutations, QML, snapshots | `koma-doc`, `koma-paint`, `koma-history`, `koma-quick`, `koma-ui` |
| Worker pool (core-scheduled, bounded) | rasterise tiles, thumbs, serialise, decode | `koma-raster`, `koma-io` |
| Render | QRhi calls, uploads, composition | `koma-render-rhi` |
| Platform callbacks | post work to GUI thread; never mutate | `koma-platform-*` |

Document mutations are single-threaded by construction. Workers receive
immutable inputs (stroke records, asset bytes) and return immutable outputs
(tile blobs). There is no document lock in the codebase, because there is no
concurrent writer.

## 7. What is deliberately absent

- **No plugin system.** The brief forbids unnecessary plugin infrastructure;
  brushes are data, not code.
- **No service/network layer.** Local-first (Charter B.4).
- **No QML↔C++ duplication** of any rule. If a rule exists twice, one copy is
  a bug; review rejects it.
- **No compatibility shims** carried forward "for now" (Charter H.1).
- **No "experimental" directory promoted silently**; experiments live on
  branches or under `tools/` and never ship.

## 8. Module ownership map (who is answerable)

| Area | Owner module | Change requires |
|---|---|---|
| Document invariants | `koma-doc` | ADR amendment + model tests |
| Brush/stroke behaviour | `koma-paint` | golden-image + profile tests |
| Tip/blending | `koma-raster` | golden-image + determinism tests |
| Exposure/timing | `koma-animation` | exposure + playback tests |
| File format | `koma-io` | format tests + migration test |
| Latency/compositing | `koma-render-rhi` | G2 harness |
| UX semantics | `koma-quick` / `koma-ui` | UI tests + a Charter workflow check |
