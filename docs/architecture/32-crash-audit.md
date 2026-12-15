# 32 — Crash audit: the canvas, the camera and the render thread

Status: applied. Supersedes the single-defect fixes that preceded it
(`0c9c700`, `8682565`). Evidence: the three tables below, the new suites in
`tests/qml/crash_audit_test.cpp`, and the report format in §7.

This document exists because the application kept dying on one tablet — a Redmi Pad
SE, 1920×1200 — at the same phase, and each fix changed the theory without changing
the sentence. Two of those fixes were wrong on their own terms:

| Build | Theory | Result on the device |
| --- | --- | --- |
| `0c9c700` | `emit painted()` from the render thread runs QML handlers off the GUI thread | sentence identical |
| `8682565` | the render thread sharing the document mutex with `QPainter` is the fault | sentence identical |

A fix that leaves the report identical has not been tested; it has been guessed at.
So this round does the opposite: it walks **every** path the application executes
between launch and a pinch, compares each against how the same problem is solved in
Qt itself and in the drawing applications that have solved it, fixes everything that
is wrong, and — because a report that cannot name a fault is not evidence — makes the
application **report the fault by name** the next time it dies (§7).

---

## 1. What the application does, in the order it does it

Launch → `main()` → `QQuickView` → `AppShell.qml` → project browser → *create
project* → `IllustrationWindow.qml` → `CanvasItem` + `CanvasInputArea` →
`CanvasController` → `Renderer` / `TileCache` / `Compositor` → `Camera`.

The death happens after "the canvas painted its first frame", and the artist's
report is "it always does it when I try to zoom". Zoom is the only gesture that
(a) repaints the whole item, (b) changes the camera on every touch sample
(≈120 Hz), and (c) rebuilds the visible tile set. Everything below is on one of
those three paths.

## 2. The defect that explains the whole class: painting read the document

`QQuickPaintedItem` is documented to call `paint()` **on the scene graph's render
thread**, and to be safe only because "at the moment `paint()` is called, the GUI
thread is blocked" — with the same documentation warning that creating objects,
emitting signals or starting timers there gives them render-thread affinity
([Qt 6 `QQuickPaintedItem`](https://doc.qt.io/qt-6/qquickpainteditem.html),
[QTBUG-39555](https://bugreports.qt.io/browse/QTBUG-39555) is the same
class of failure in Qt's own tracker: a painted item crashing inside the scene
graph's batch renderer).

The old `paint()` did exactly what that documentation warns about, and more:

| What it did | Why it can kill the process |
| --- | --- |
| `m_controller->forEachRenderTile(...)`, taking `QMutex` | the render thread contends with, and can outlive, an edit on the GUI thread |
| built `QImage` over `pixels.data()` (a `std::vector` inside the tile cache) | **no ownership**. A cache eviction, an invalidation or a reallocation between two `drawImage()` calls frees the bytes the painter is reading |
| `cameraCopy()`, `pageCount()`, `vectorPreview()`, `selectedVectorBounds()`, `drawingActive()` | five more reads of live, mutable document state, each with its own locking (or none: `mapCanvasToItem` took no lock at all while the GUI thread was writing the same camera) |
| `emit painted()` | a QML handler executed on the render thread |
| allocated a `std::vector` copy of the vector preview per frame | heap traffic on the render thread, every frame |

Under a pinch all of this happens while the GUI thread is rewriting the camera and
the visible tile set at 120 Hz. On a device this is a race with a wide window; on CI
it is invisible, because the offscreen test platform runs the **basic** render loop,
where `paint()` and the document are the same thread and the race cannot occur. The
suite that was supposed to cover painting had never had the two threads.

**Fix.** The painter is now handed a value, never a view:

* `CanvasController::preparePaintFrame()` builds a `PaintFrame` on the GUI thread
  with the document locked: the canvas→item transform, the page, the visible tiles
  as **owned 64×64 `QImage`s**, the vector overlay already in item pixels, and the
  selection box. Nothing in it points at the document.
* A tile's bytes are copied **only when that tile's cache revision changed**, so a
  pinch — camera only, no new ink — copies no pixels at all. Upload-ready images are
  kept per key and dropped when they leave the view, which bounds them by the
  viewport instead of by everywhere the artist has been.
* `CanvasItem::takeFrame()` rebuilds that value; `CanvasItem::paint()` draws it and
  nothing else. It no longer locks the document, reads the camera, allocates per
  frame, or touches the cache. A rebuild replacing the frame cannot disturb a paint
  in progress: the paint holds its own reference (`std::shared_ptr<const PaintFrame>`).
* Rebuilds are coalesced to one per event-loop turn, which is also what stops a
  120 Hz pinch from doing 120 rebuilds a second.

This is the architecture Qt's own guidance points at (`QQuickFramebufferObject`:
draw a snapshot, never query the model from the render thread) and the one every
tiled drawing application uses — Krita's canvas draws from a tile store
(`KisTextureTile`-backed `KisTiledExtentManager`), MyPaint from its
[`tiled surfaces`](https://github.com/mypaint/libmypaint), OpenToonz from standalone
raster frames. **None of them paints from the live model.** They all compose on one
side and present on the other.

## 3. The camera could be walked off the page — and stayed there

`Camera::setZoom/setRotation/setCentre` refused non-finite input, but two mutators
wrote the struct **directly**:

```cpp
// before
void Camera::zoomAt(Vec2 p, float z) { ...; centre = {anchor.x - u.x / zoom, ...}; }
void Camera::panByScreen(float dx, float dy) { ...; centre.x -= u.x / z; ... }
```

A pinch whose anchor came out non-finite left `centre` non-finite **for the rest of
the session**: every later frame asked `QPainter` for a NaN transform and asked the
tile list for a rectangle built from a NaN. Downstream, `visibleCanvasBounds()` did
`static_cast<int>(std::floor(minX))` on an unclamped float — out-of-range float→int
is undefined, and on arm64 the usual result is `INT_MIN`, which makes `x1 - x0`
overflow into a nonsense width, which makes `visibleTiles()` reserve a count derived
from it. That is a `std::length_error`/`bad_alloc` away from a silent kill. (This is
the same failure the `std::clamp`-is-not-a-validator note in `31-approved-interface`
records for the tool radii: NaN passes `clamp`.)

**Fix:** every mutator ends in `Camera::sanitise()`; `setCentre` clamps to
`kMaxCentre`; `visibleCanvasBounds()` clamps **before** the int cast;
`visibleTiles()` does its count in 64-bit, bounds it at `kMaxVisibleTiles = 4096`, and
stops adding. Verified locally against the real `camera.cpp` with the hostile
sequence in §6 (`/tmp/cam_probe`), not just in CI.

## 4. The rest of the audit, fixed in the same batch

| # | Where | Defect | Disposition |
| --- | --- | --- | --- |
| 1 | `CanvasController` camera setters | `m_camera` written **without** the mutex while `cameraCopy()`/`preparePaintFrame()` read it under it — a data race on a 3-field struct at 120 Hz | lock, mutate, unlock, then emit |
| 2 | `CanvasController::setZoom/zoomAt/...` | emitted `cameraChanged` **under** the lock they had just taken → a QML handler that asks for a frame re-locks a non-recursive `QMutex`: the freeze seen in Round Q | emit after the unlock |
| 3 | `CanvasInputArea::itemAtScene` | recursive `std::function` capturing itself **by reference** (reads a variable during its own assignment), one heap allocation per tablet press, no recursion limit | plain recursive function, depth-capped at 64 |
| 4 | `CanvasItem::geometryChange` | viewport updated only when the **width** changed — rotating the tablet changes the height alone, and the camera then mapped the page for a window that no longer existed | both axes |
| 5 | `CanvasItem`, `CanvasInputArea` | a raw controller pointer with no `destroyed` connection: whichever object died first left the other dereferencing freed memory in `paint()` and in every input handler | `connect(controller, &QObject::destroyed, ...)` in both |
| 6 | `main.cpp` | `qputenv("QSG_RENDER_LOOP","basic")` forced globally on the strength of a hypothesis the device disproved | removed; the painter no longer needs it, and the platform gets its own default back |
| 7 | tile → page edges | a page-edge tile is smaller than 64×64; drawing it as `drawImage(rect, image)` stretches the whole tile into the smaller rect | the frame carries `canvasRect` **and** `sourceRect`; the painter draws the right pixels |
| 8 | `android/AndroidManifest.xml` | no `largeHeap`; a drawing process holding a 48 MB tile budget plus a 1920×1200 painted surface sits close to the default per-process heap, and an allocation failure there arrives as a **silent kill** | `android:largeHeap="true"` |
| 9 | `session_log` | a crash and a clean-but-killed process were indistinguishable: the report could only say *when* | fatal-signal handler + `std::terminate` + Qt message capture (§7) |
| 10 | `session_log` | the report never named **which build** died — and three packages have gone to the same tablet | `build <commit> <time>` line, echoed in the report |

## 5. What was checked and found sound (do not re-audit)

`RasterImage::pixel/setPixel/blendPixel` (bounds-checked, sparse tiles);
`StrokeMask` coverage; `SampleBuffer`/`LiveStroke` indexing; the X-sheet model and its
serialiser; `koma_file` reader bounds; `RecoveryStore`; `m_fingers.at(0/1)` (guarded by
`size() >= 2`); `gesturePair`; all `Q_PROPERTY` setters that clamp; `ToolRail`'s
`Flickable`; `NewProjectView` validation; the absence of raw `new`/`delete` in `src`
(one `new ThumbnailProvider` at `main.cpp:87`, owned by the engine's provider list);
no threads, no `qFatal`, no `Q_ASSERT`, no `reinterpret_cast` outside the byte
serialiser.

## 6. What proves it, and where

* `tests/qml/crash_audit_test.cpp`
  * `zoomingCannotWalkTheCameraOffThePage` — every camera door hit with NaN, ±inf,
    ±1e9, ±1e15, then a pinch-out at the minimum zoom: zoom, centre, rotation finite
    and in range, the view rectangle non-negative, the tile list bounded, the frame
    still a frame.
  * `aPinchStormCannotOutgrowTheFrame` — 240 zoom/pan/rotate events around a moving
    centroid with the frame rebuilt after each: every tile an owned 64×64 image of
    exactly `kTileBytes`, every tile with a rectangle and a source rectangle, the
    frame bounded by the view, the document still undoable.
  * `theFrameOutlivesTheDocumentItCameFrom` — hold a frame, replace the whole
    document underneath it, then read the held pixels: they are still there. That is
    the property the old non-owning `QImage` did not have.
* `canvas_test`, `canvas_perf_test`, `input_test`, `touch_test` — unchanged
  behaviour: `tilesDrawn`, `lastPaintMs`, `partialRepaint`, `lastRepaintRequest`,
  the partial-repaint ink comparison, and the on-screen ink of a stroke.
* The camera invariants were also compiled and run **locally** against
  `src/core/canvas/camera.cpp` (Qt-free), hostile sequence included, before CI.

## 7. The instrument: the application now names what killed it

`SessionLog::installCrashHandler()` is installed before the first window is shown:

* `SIGSEGV`, `SIGBUS`, `SIGFPE`, `SIGILL`, `SIGABRT` → the handler writes
  `fatal <signal> <name>`, then a backtrace, using only `write()` and
  `backtrace_symbols_fd()` on a descriptor opened in advance (async-signal-safe:
  nothing allocates, nothing locks, nothing talks to Qt), then re-raises the signal
  so the process dies as it would have.
* `std::terminate` (an uncaught `bad_alloc`, a `length_error`) → `fatal 0 terminate`,
  then `abort()`, which reaches the SIGABRT handler above and gets a backtrace.
* `qInstallMessageHandler` copies `QtWarningMsg`/`QtCriticalMsg`/`QtFatalMsg` into the
  log (`msg <level> <text>`, capped at 400 lines). A Qt critical immediately before a
  death is usually the reason, and it used to go to logcat, which nobody on the tablet
  can read.

So the next report is one of:

```
The last session crashed at 15:02 (SIGSEGV) while: moving the view (zoom 140 %) [build a1b2c3d4e ...]
The last session crashed at 15:02 (0 terminate) while: painting, frame 60 [build ...]
The last session stopped responding at 15:02 while: ... [build ...]
```

and the lines after it in `session.log` name the function. That is the difference
between "it died while painting" and a defect with an address.

**If the report after this build still says `ended suddenly` with no `crashed`
prefix and the same sentence**, then no handler ran at all, and the process was killed
from outside: an out-of-memory kill, or the package that ran is not this one — which
is why the report now carries the build id. Check the brackets first.

## 8. Limits of this document

The device is not reachable from here; nothing in §2–§4 was observed on it. What is
claimed is narrower and checkable: the painting path no longer touches state another
thread owns (§2), the camera cannot be poisoned and cannot ask for an unbounded tile
list (§3), the ten defects in §4 are gone, and a death now leaves its own name in the
log (§7). The suites in §6 fail if any of that regresses.
