# Canvas foundation: tiles, layers, undo, and the Qt item

**Status:** implemented and executed, 2026-12-08. The Qt-free core is measured on
this host; the Qt Quick interface is built, run and tested in CI (the sandbox has
no Qt development installation). No device numbers, no APK.

This document records what was built for the canvas foundation, how it is
verified, and the numbers that came out. It is written to be checked: every
claim below names the test or the benchmark that produced it.

---

## 1. Core implementation (Qt-free, `src/core`)

### Sparse 64×64 tiles stay

`doc::RasterImage` is unchanged in shape: `std::map<TileCoord, TileData>` over
64×64 RGBA tiles, allocated only where something was drawn. Two invariants were
added, and they matter more than they look:

1. **A tile is only allocated when a write is not fully transparent.**
2. **A tile that has become all-transparent is pruned** (`pruneBlankTiles`).

Before them, undoing a stroke left phantom blank tiles behind: the pixels were
restored, but the *tile set* differed from the recorded one, so undo, hashing,
saving and tile accounting disagreed. `canvas_test` found it, a 60-stroke probe
confirmed it (`bad=95` mismatches), and the two invariants reduced it to `bad=0`.

### Camera (`canvas/camera.h`)

Owns zoom, pan and rotation in canvas pixels. One definition of the mapping is
used by everything that has to agree with the screen:

- rotation about the viewport centre, normalised into [0, 360);
- zoom clamped to [0.02, 32];
- `visibleCanvasBounds()` and `visibleTiles()`: what is on screen, computed from
  the camera rather than from a painter's clip (a mistake made and fixed — see
  §7);
- `canvasToScreen` / `screenToCanvas` round-trip at six rotations in tests.

### Tile cache (`canvas/tile_cache.h`)

The canvas displays the *composite* of the visible layers, which is the expensive
part. `TileCache` stores composited tiles keyed by `{pageId, x, y}` with:

- an LRU list and a byte budget (48 MiB default, `kEntryOverhead` charged per
  entry so the entry count is bounded too);
- a **revision per entry**, bumped whenever a tile is recomposited, so a display
  layer can tell whether its texture is current without hashing pixels;
- **"known empty" entries**: a tile that was composited and had nothing on it is
  cached as an empty vector. Without this, a blank page is recomposited every
  frame — the exact full-canvas redraw this design exists to avoid.

### Compositor (`canvas/compositor.h`)

Composites one tile bottom-to-top over the visible layers: layer order, template
assets as their own layer, per-layer opacity, and Multiply only where the
destination already has alpha. Blend rules are covered by `canvas_test`.

### Renderer (`canvas/renderer.h`)

`Renderer::prepare` answers the only question a display layer has: *which tiles
are visible, which had to be recomposited, where do they go*. It is Qt-free, it
is what the Qt item calls, and it is what the benchmark measures — so "no
full-canvas redraw" is testable without a GUI.

### Layer operations (`doc/layer_ops.h`, `doc/ops`)

Application-level layer management, each operation validating and pushing
**exactly one** history entry: add raster, add vector, delete, duplicate, rename
reorder, visibility, lock, opacity, select. `canvas_test` asserts the ≤ 1 push
bound for every one of them. Operations address pages and layers by stable id,
so an edit recorded before a reorder still hits the right object.

### History (`doc/history.h`)

One history for pixels *and* structure. `Edit` variants cover raster tiles,
vector strokes, layer insert/remove/move/property changes and page
insert/remove/move/rename. Records are patches, never document copies: a
200-sample stroke on A4 is 66 tiles / 1056 KiB, recorded in 21 ms (§6). The
history has a byte budget and drops the oldest entries; a failed undo/redo
reports why instead of silently skipping a step.

---

## 2. Qt application integration (`src/ui/qml`)

- **`CanvasController`** — document, history, camera, tile cache, tools, live
  stroke, layers, pages, undo. `QMutex`-guarded, because the render pass reads
  the camera and the cache.
- **`LayerListModel`** — the layer panel's only source of truth. Rows are
  **top-first** (panel order), roles are prefixed (`layerName`, `layerVisible`, …)
  because a delegate declaring `required property bool visible` shadows
  `QQuickItem`'s FINAL property and QML then refuses to load the file.
- **`CanvasItem`** — a `QQuickPaintedItem` that paints the paper and then every
  visible inked tile, with the camera applied as a painter transform. It owns its
  pixels, so there is no texture lifetime to get wrong, and it behaves the same
  on the raster and GPU backends.
- **`IllustrationWindow.qml` + `LayerPanel.qml`** — toolbar (tool, size, undo,
  redo, zoom, rotate, fit), canvas with pointer capture, layer panel (name,
  visible, lock, opacity, add raster/vector, duplicate, delete, up, down), page
  bar (prev/next, add, duplicate, delete).
- **`--illustration`** in `main.cpp` opens the drawing workspace; the X-sheet
  remains the default so the existing smoke test keeps its meaning.

### Why a painted item and not a scene-graph node with one texture per tile

The first implementation did exactly that, and it segfaulted inside
`QSGSoftwareRenderableNode::update()`. A gdb backtrace in CI showed the software
renderer holding a material built from a `QSGTexture` that had been released
between frames. Hand-managed scene-graph texture lifetimes are a bug class that
shows up on one backend and one frame; `QQuickPaintedItem` removes the class.
The faster GPU path (one texture per tile, camera on a transform node, textures
re-uploaded only when a tile's revision changes) remains future work and is
listed in §8.

---

## 3. Runtime interaction tests (`tests/qml/canvas_test.cpp`, `canvas_ui_test`)

These load the real `IllustrationWindow.qml`, inject the real `CanvasController`,
send real mouse events through `QTest`, and read pixels back out of the rendered
window with `grabWindow()`. They are the evidence that the interface works, as
opposed to the core being correct:

| Test | What it proves |
|---|---|
| `windowLoadsWithCanvasAndPanel` | the workspace loads, canvas and panel exist, page fitted |
| `dragDrawsIntoTheDocument` | a mouse drag reaches the document *and* shows ink on the paper |
| `canvasRepaintsOnlyTouchedTiles` | a stroke on a 2048² page rebuilds a handful of tiles (8 of 1024 visible: ≤ 16, and under 1/32 of the visible tiles) |
| `layerPanelFollowsDocument` | rows follow the document; new layer on top, active, named |
| `layerButtonsChangeTheDocument` | panel buttons add/duplicate/delete layers, model agrees |
| `hiddenLayerDisappearsFromTheCanvas` | hiding a layer removes its ink from the screen |
| `undoRestoresPixelsAndCanvas` | undo restores pixels **and** the visible canvas; redo restores both |
| `redoAndLongSequence` | 12 mixed stepst (layers, strokes, opacity, renames) walk back and forward exactly, compared as a full page fingerprint at every step |
| `lockedLayerRefusesDrawing` | a locked layer refuses the stroke and says why |
| `zoomAndRotationMapThroughTheItem` | at 1×, 1.6× and rotated 90°, ink lands where the camera predicts |
| `pagesAreIndependent` | a stroke on page 2 leaves pages 1 and 3 untouched; add page is undoable |
| `saveAndReopenFromTheUi` | a stroke and a layer survive save → reopen through the controller |

---

## 4. Undo/redo correctness (`tests/unit/canvas_test.cpp`, 1073 checks)

Every operation is checked for the ≤ 1 history push bound, and the sequences are
replayed:

- strokes, erases, vector strokes, layer insert/remove/duplicate/move/visibility/
  lock/opacity/rename, page insert/remove/duplicate/move/rename;
- a 120-step adversarial fuzz with per-step state comparison, undo to empty and
  redo to the end;
- stroke cancellation (a cancelled stroke leaves no ink and no history entry);
- history budget trimming under memory pressure;
- save → reopen → identical `contentHash` per layer.

The runtime suite adds the pixel half of the same claim: undo restores the canvas,
not only the data (§3).

---

## 5. Tile rendering benchmark (`tools/bench/canvas_bench.cpp`)

Host, single core of this container — **not** the reference tablet. The bench runs
the same `Renderer::prepare` the Qt item calls. Viewport 1280×800, page fitted,
3 layers:

| page | visible tiles | first frame | warm frame | stroke (whole) | tiles rebuilt | stroke area |
|---|---|---|---|---|---|---|
| 1024×768 | 192 | 0.50 ms | 0.015 ms | 0.101 ms | 12 | 27 559 px |
| 2048×1536 | 768 | 1.88 ms | 0.060 ms | 0.265 ms | 40 | 102 546 px |
| 2480×3508 (A4 @300) | 2145 | 5.53 ms | 0.237 ms | 0.566 ms | 90 | 273 812 px |
| 4096×4096 | 4096 | 10.28 ms | 0.385 ms | 1.030 ms | 154 | 523 124 px |
| 8192×8192 | 16 384 | 41.78 ms | 1.738 ms | 3.481 ms | 520 | 2 064 622 px |

The same benchmark on the CI runner (Qt 6.12.1, run `48162966807`) reports the
same shape, faster: 1024×768 0.28/0.013/0.061 ms, 2048×1536 1.04/0.040/0.173,
A4 2.98/0.154/0.381, 4096² 5.68/0.255/0.615, 8192² 23.62/1.137/2.281
(first/warm/stroke), with the same 12/40/90/154/520 tiles rebuilt. Host and CI
differ by the usual 20–40 %; neither is a tablet.

A stroke on a page that already has ink (A4, 4 layers, 40 prior strokes):
**90–100 of 2145 visible tiles rebuilt, 0.7–1.4 ms**, worst 1.42 ms. The
recomposited count grows with the *stroke*, not with the page.

Navigation with a warm cache (A4, 3 layers, 30 strokes): **pan 0.19 ms/frame,
212 511 cache hits and 0 recompositions over 100 frames**; zoom 0.019 ms/step and
rotate 0.008 ms/step, also with 0 recompositions. Zoom and rotation are transform
changes over cached tiles, as designed.

What these numbers are not: frame times on a tablet GPU, or latency. The bench
measures compositing and display preparation in a Qt-free process.

---

## 6. Memory

| Measurement | Value |
|---|---|
| A4 page, 3 layers, 60 strokes | 2 232 inked tiles, 34.88 MiB of pixels |
| cache after the first frame of that page | 2145 tiles, 29.47 MiB of a 48 MiB budget, 0 evictions |
| 16384×16384 sparse page, 40 strokes | 9 976 inked tiles (155.88 MiB) in the document; 65 536 visible tiles; cache trimmed to **8.00 MiB of an 8 MiB budget with 58 255 evictions** — the budget holds, the page does not fit and does not try to |
| 4096×4096 fully painted | 4096 tiles, 64.00 MiB, exactly **4.00 B per pixel** (no per-tile overhead worth naming) |
| undo entry, 200-sample A4 stroke | 66 tiles, 1056 KiB, recorded in 21 ms |
| ASan + UBSan | `canvas_test` 1073/0, `paint_test` 486/0, no leaks reported |

The sparse-page line is the point of tiles: a 268-megapixel page costs what its
ink costs, and the display cache stays inside its budget by evicting.

---

## 7. Bugs this increment found (and what they say)

Four of these were invisible to document-level tests and only appeared when the
interface was exercised:

1. **Phantom blank tiles after undo** (core): transparent writes allocated tiles.
   Fixed by the two `RasterImage` invariants.
2. **Every cached tile counted as ink** (core): `Renderer::prepare` marked a cache
   hit as "has ink", so a blank page drew 130 transparent tiles and the frame
   counters lied. Fixed by reading the pixel-reporting overload.
3. **Textures released while in use** (Qt): the scene-graph item deleted
   `QSGTexture`s the software renderer still referenced — a segfault, found by a
   gdb backtrace in CI. Replaced by the painted item.
4. **Repaint rectangles smaller than the tiles that changed** (Qt): the item
   repainted the stroke's incremental dirty hint, so ink the compositor had
   already produced could never reach the screen. Repaints are now whole tiles,
   and the whole stroke area when a stroke ends.
5. **`QPainter::clipBoundingRect()` is in device pixels** (Qt): intersecting it
   with canvas rectangles gave an empty clip and the item silently drew nothing.
   Culling now uses the camera's visible bounds — the same definition the
   renderer uses.
6. **`onPositionChanged` and `mouse.buttons`** (Qt/QML): moves that do not report
   the button state produced no stroke. The input area now captures the pointer
   explicitly for the duration of a stroke.
7. **Layer delegate property names** (QML): `required property bool visible`
   collides with `QQuickItem`'s FINAL property and QML refuses the whole file.

---

## 8. Remaining limitations

- **No device numbers.** No Android run, no GPU frame times, no latency or feel
  claim. The canvas bench is a host process.
- **No APK** (per the standing instruction), so packaging is unverified.
- **Paint is item-wide.** After a canvas change the item repaints, and `paint()`
  draws every visible inked tile (a few dozen 64×64 blits). The *compositor* stays
  tile-incremental, which is where the cost is. A scene-graph node with one
  texture per tile would upload only changed tiles; that is the next GPU step.
- **Composite is CPU-side.** No GPU shader path yet; the Multiply blend is
  implemented over RGBA bytes in the compositor.
- **Strokes are raster only through the canvas UI.** Vector layers accept vector
  tools in the core, but the illustration window's toolbar exposes raster brushes
  plus layer management; a vector stroke tool for the canvas UI is not wired.
- **Pressure is 1.0 from the mouse path.** The live-stroke pipeline handles
  pressure, prediction and stabilisation (measured in `paint_bench`), but the
  window's `MouseArea` reports a constant. Tablet events need
  `QTabletEvent`/`QPointingDevice` plumbing and the device to validate.
- **Rotation of the *page border* under a rotated camera** is drawn as a
  cosmetic pen on the transformed rect, so it stays 1 px on screen; the paper
  fill is exact. No known defect.
- **The X-sheet window is unchanged** by this work; the two windows do not yet
  share one document session.
