# 02 — Rendering Architecture and Approach Comparison

**Decision:** one bespoke 2D compositor built on **QRhi**, hosted in Qt Quick
through a **`QQuickRhiItem`**, operating on **sparse 256×256 tiles per layer**
with **dirty-tile uploads**, and a **CPU brush-tip rasteriser** as the first
implementation. `QQuickPaintedItem`, `QGraphicsView`+`QPainter`, Qt Canvas
Painter and QML `Canvas` are rejected for the live canvas. Gate **G2** must
prove the budgets in §7 on the reference device before this is frozen.

See ADR [`0005-tile-renderer.md`](../adr/0005-tile-renderer.md).

---

## 1. What the canvas has to do (from the Charter)

- Live stroke feedback that feels immediate with finger and stylus, pressure
  and tilt, at 60 Hz sustained on a 6 GB tablet (B.2, D.1, G.4).
- Layer compositing with per-layer opacity and visibility; eraser semantics;
  template layers rendered beneath artwork (D.2).
- Onion skinning with distinguishable previous/next drawings (D.3).
- Frame-accurate playback of exposures at scene FPS (D.3).
- Efficient updates: no full-canvas work for a local edit (G.4 "avoid
  unnecessary full-canvas operations").
- The same renderer on Android now, Windows/macOS later (this brief §1).
- The renderer must be replaceable without touching brush engine, document
  model or animation system (this brief §2B).

Non-goals for v1: blend modes beyond normal/erase, filters, layer effects,
colour management beyond sRGB, GPU simulation of wet media.

## 2. The candidate approaches

Facts in this table come from current Qt documentation (see
[`01`](./01-technology-evaluation.md) references); the judgement column is
ours.

| # | Approach | How it draws | Documented facts | Judgement for a drawing canvas |
|---|---|---|---|---|
| A | `QQuickPaintedItem` + `QPainter` | QPainter rasterises into a `QImage`, then the image is uploaded as a texture and drawn | Render target is always a `QImage` in Qt 6; "the image's content needs to be uploaded to graphics memory afterward, this operation can potentially be slow if the item is large"; documented as "an indirect 2D surface… a two-step operation"; scene-graph API "always significantly faster" | **Rejected as the live path.** Full-surface upload per update is exactly the "unnecessary full-canvas operation" we must avoid; resizing is expensive; no region uploads. Acceptable only for *thumbnails* and *PNG export*, where it is genuinely convenient and runs off the hot path. |
| B | `QQuickItem` + `QSGRenderNode` (inline QRhi) | Custom node records draw calls inside Qt Quick's own render pass | No extra render target; documented as "great for performance"; requires `Qt::GuiPrivate`/`<rhi/qrhi.h>`; "advanced, low-level functionality… limited compatibility guarantee"; must handle render-target changes (e.g. when `layer.enabled` is toggled) | **Viable, not chosen first.** Best possible overhead, but private API in the one subsystem we least want to churn, and the item becomes hard to compose with QML effects. Keep as an optimisation if G2 misses. |
| C | `QQuickRhiItem` (texture item) | Renderer owns a QRhi render pass into an offscreen texture; Qt Quick then draws a textured quad | Public Qt API; enforces GUI/render-thread split via `synchronize()`; manages colour buffer, MSAA resolve, resize; "allows complete blending and composition of the resulting 2D image with the rest of the Qt Quick scene"; costs one extra render pass and target; QRhi types carry limited compatibility guarantees | **Chosen.** One predictable texture per canvas view, clean threading contract, stable QML embedding, region uploads into *our* tile textures are unaffected by the extra full-screen pass. On mobile tile-based GPUs an extra full-target blit is cheap relative to per-stroke path work. |
| D | `QSGGeometryNode` + custom `QSGMaterial` | We submit our own geometry and shader through public scene-graph classes | Public API, no QRhi-private headers; shader/material plumbing is ours | **Runner-up.** Attractive because it avoids private QRhi headers, but we would hand-roll batching, texture atlases and blend state, and per-tile quad submission for many tiles is more fragmented than one composited canvas texture. Reconsider only if QRhi churn bites. |
| E | Qt Canvas Painter (`QCanvasPainterItem`) | NanoVG-derived GPU 2D API on QRhi, canvas-2d-like | Qt 6.12 module; hardware-accelerated only (no CPU backend); **GPL-3.0-only** for open source (commercial or GPL otherwise) | **Excluded** for a closed-source LGPL build. It is also path/fill oriented, not a brush-stamping engine. Revisit only if a commercial licence makes it free of obligation — and even then it is a rendering convenience, not a brush engine. |
| F | `QGraphicsView` + `QPainter` widget canvas | Classic retained scene, CPU painting | Mature, easy | **Rejected.** Widgets on Android are second-class for touch/gestures/high-DPI; CPU raster of every dirty rect on the UI thread; no GPU compositing; would need replacing for desktop parity anyway. |
| G | QML `Canvas` (HTML-canvas-like) | JavaScript-recorded 2D commands, GPU-ish | Convenient, JS-driven | **Rejected.** Per-dab JS call overhead and GC are unacceptable in a stroke loop; no control over uploads; logic in QML. |
| H | Qt Quick `Shape`/`ShapePath` | Vector path tessellation per item | Declarative, good for icons/diagrams | **Rejected for canvas.** A live stroke becomes a constantly re-tessellated path; thousands of committed strokes as items is the wrong data structure. Useful for UI chrome only. |
| I | Render to texture with *our own* GL/Vulkan calls (bypass QRhi) | Direct API | — | **Rejected.** Loses portability the moment desktop arrives, and duplicates what QRhi already abstracts. |

### Why not "two backends"

The brief says: do not prematurely build several rendering backends; select
one and validate it. We commit to **one** (`QQuickRhiItem` + our compositor).
The CPU/GPU split below is *inside* that one renderer (tip rasterisation
strategy), not a second backend, and it sits behind the same interface.

## 3. The chosen renderer

### 3.1 Layers of the subsystem

```
ICanvasRenderer                 // stable interface (see §3.6)
└── RhiCanvasRenderer           // QRhi pipelines, tiles, compositing
    ├── TileStore               // sparse per-layer tile cache + LRU budget
    ├── TileRasteriser          // stroke records -> tile pixels (CPU, workers)
    ├── StrokePreview           // live, uncommitted stroke geometry
    ├── Compositor              // layer stack -> canvas texture (1 pass)
    └── PendingUploads          // dirty tiles queued for the render thread
```

`RhiCanvasRenderer` is *the only* place that touches QRhi. The QML-facing
`KomaCanvasItem : QQuickRhiItem` owns thread hand-off (`synchronize()`), the
view transform (pan/zoom/rotate), and input forwarding to the core.

### 3.2 Document space, tiles, sparseness

- Document space is fixed by the page/scene size (e.g. 2480×3508 for A4-ish
  at 300 dpi, or anything the user picks). Multi-page documents may mix sizes;
  the canvas view is per page/drawing.
- Each layer is covered by a sparse map of **256×256 px RGBA8
  premultiplied** tiles. A tile exists only if something was drawn in it.
  Empty pages therefore cost almost nothing; a full A4 layer costs ~34 MB
  worst case, typically far less.
- **Why 256:** one upload must fit comfortably in a frame (256²×4 = 262 144 B,
  so a 50-tile burst is ~13 MB); large enough to amortise per-tile overhead,
  small enough that a long diagonal stroke dirties a bounded set.
- Worst-case texture budget is *bounded*, not unbounded: the `TileStore` has
  a hard cap (default 160 MB, configurable, tuned at G2) and evicts LRU
  tiles. Evicted tiles are **not lost data** — tiles are a cache; the source
  of truth is the stroke record (ADR-0002). Eviction costs re-rasterisation,
  never fidelity.

### 3.3 Stroke path: live vs committed

This is the part that decides perceived latency.

1. **Live.** On each accepted input sample the core appends to the active
   stroke and emits a *preview span*. The renderer keeps the in-progress
   stroke as GPU geometry (instanced quads per dab, or a triangle strip along
   the smoothed curve) drawn **above** the layer's tiles for that layer only.
   No upload, no rasterisation, no re-composite of committed content.
2. **Commit.** On stroke end (or chunk boundary for very long strokes) the
   stroke is rasterised into the tiles it covers by worker threads, dirty
   tiles are queued, preview geometry is cleared. The compositor re-runs only
   if a visible tile changed.
3. **Instant feedback rule.** A sample must produce visible pixels **before**
   its commit finishes. That is why preview is geometry, not tiles.

For the eraser the preview uses the same geometry with a subtractive shader
against the canvas texture; the committed tiles apply destination-out within
the layer (so erasing never punches through layers below).

### 3.4 Composition

Per frame the compositor draws, back to front: template layer(s) → art layers
→ onion skin overlays → live preview. Layers above/below are separate passes
only when needed (opacity < 1). Each layer is a set of tile quads sampled
from one tile atlas texture per layer (atlas keeps draw calls low; a layer
with few tiles may sample individual textures). Output is one RGBA8 texture
(sRGB) that `QQuickRhiItem` presents.

- **Template layer** is an asset-backed texture, drawn beneath art, never
  writable by drawing operations (core refuses; the renderer has no code path
  that writes to a template).
- **Onion skin** draws previous/next exposure composites as tinted overlays
  (previous = warm, next = cool) with configurable count and opacity. Onion
  frames are rendered from the *same* tile data, cached separately at reduced
  resolution, and refreshed only when the neighbour drawing changes.
- **Playback** evaluates the exposure sheet (core) into a list of
  `(level, drawing)` and draws each drawing's composite. Playback frames are
  pre-warmed into a small ring buffer of composite textures (default 8) to
  avoid a hitch exactly at the loop point. Nothing is re-rasterised during
  playback.

### 3.5 Zoom, pan, rotation, and detail

- View transform is a single `QMatrix4x4` applied in the vertex shader; tiles
  are sampled with nearest/bilinear depending on scale and with a mip chain
  for zoom-out (built lazily, evicted with the tile).
- Zoomed out below ~25 %, draw from a 1/4-scale pyramid only — this is what
  keeps a many-page document's thumbnails and a zoomed-out storyboard sheet
  cheap.
- Rotation is free (same matrix); no re-rasterisation on rotate.
- Device pixel ratio is applied once; nothing anywhere assumes 1.0.

### 3.6 The stable interface (why this survives a renderer rewrite)

```cpp
// Illustrative shape, not final code.
struct CanvasFrameRequest {
    const PageRenderState& state;     // layers, visibility, opacity, view
    std::span<const DirtyRegion> dirty;
    std::span<const PreviewSpan> preview;
};

class ICanvasRenderer {
public:
    virtual ~ICanvasRenderer() = default;
    virtual void setDocumentView(const DocumentView&) = 0;
    virtual void invalidate(std::span<const DirtyRegion>) = 0;
    virtual void beginStroke(const StrokeBegin&) = 0;
    virtual void appendStroke(std::span<const InputSample>) = 0;
    virtual void commitStroke(const StrokeRecord&) = 0;   // core rasterises
    virtual void cancelStroke() = 0;
    virtual void setOnionSkin(const OnionSkinState&) = 0;
    virtual void presentFrame(std::uint64_t frameIndex) = 0;  // playback
    virtual RenderStats stats() const = 0;
};
```

The brush engine, document model and animation system know nothing about
tiles, QRhi or Qt Quick. A `QSGRenderNode` variant, a Skia variant or a
future Vulkan-only variant implements the same interface.

### 3.7 Threading and ownership

- **GUI thread:** core document, input handling, QML models.
- **Worker pool (core-owned, bounded, 1–2 threads on tablets):** tile
  rasterisation, thumbnail generation, save serialisation.
- **Render thread:** QRhi resources, uploads, composition. It never calls
  into the document; it consumes immutable snapshots and tile blobs handed
  over at `synchronize()`.
- No unbounded queues: the upload ring has a byte budget; beyond it, commits
  are delayed rather than memory growing (and `RenderStats` reports it so the
  harness can fail a build on it).

## 4. Brush-tip rasterisation: CPU first, GPU only if measured

- **v1: CPU.** Spacing-based dab stamping into tile bitmaps, with a
  precomputed tip mask per (brush, size bucket, hardness), rotated/scaled per
  dab, run on workers over dirty tiles only. This is how mature painting apps
  achieve consistent quality; it gives us exact control over pressure curves
  and grain, and it is deterministic — which makes golden-image tests possible.
- **Preview path: GPU geometry** (already described) so live feedback does not
  wait for CPU rasterisation.
- **Escalation trigger:** if G2 shows rasterisation is the bottleneck at
  representative stroke profiles, add a GPU tip shader that reproduces the
  same mask math behind the same interface. The *document* does not change.
- **Explicitly not doing:** full wet-media/pigment simulation (Charter I),
  per-dab CPU work on the UI thread, or "smoothing" that hides dropped input
  (Charter D.1 forbids hiding poor stroke quality behind smoothing).

## 5. What happens on structural changes

| Event | Renderer response | Cost |
|---|---|---|
| Draw a dab | preview geometry append; dirty tiles when span exceeds threshold | O(dab) |
| Commit stroke | rasterise covered tiles (workers), upload dirty tiles | O(area touched) |
| Undo/redo | mark tiles of affected stroke dirty; re-rasterise from records | O(area touched) |
| Toggle layer visibility | re-composite only | O(visible pixels) |
| Reorder layer | re-composite only | O(visible pixels) |
| Change layer opacity | re-composite only (no re-raster) | O(visible pixels) |
| Switch page/drawing | bind that page's tile set; composite | O(visible pixels) |
| Step animation frame | bind new drawings' composites; onion refresh if neighbours changed | O(visible pixels) |
| Pan/zoom | re-composite with new matrix (or scissor-copy scroll) | O(visible pixels), no raster |
| Load template asset | decode once, create texture | once per asset |

The rule: **rasterisation happens only where pixels changed; composition
happens where the view changed.** Nothing in the table triggers a full-document
operation.

## 6. Memory model

| Item | Budget (reference tablet) |
|---|---|
| Tile cache (`TileStore` cap) | 160 MB default, hard-capped, LRU |
| Tile atlas overhead | ≤ 10 % |
| Onion skin cache | ≤ 24 MB per scene |
| Playback ring buffer | ≤ 8 composites at view resolution |
| Template textures | one per visible asset, mip-mapped, capped |
| Thumbnails | 160 px longest side, JPEG-free (raw), bounded LRU |

Anything that would exceed a budget is deferred, downscaled, or evicted —
never silently allocated. `RenderStats` exposes every counter so the
performance harness (and later the in-app diagnostics screen) reports truth.

## 7. Acceptance budgets (Gate G2) — pass/fail, measured, not claimed

Measured on the reference device (Redmi Pad SE, 6 GB, Adreno-class GPU) with
a synthetic stroke harness that replays recorded real strokes at real sample
rates, using input timestamps vs. present timestamps, plus a 240 fps camera
check for the headline number.

| Metric | Budget |
|---|---|
| Stroke-to-photon, stabilisation 0, 60 Hz | median ≤ 45 ms, p95 ≤ 70 ms |
| Stroke-to-photon, stabilisation 50 | median ≤ 60 ms (smoothing is an explicit, user-chosen cost) |
| Sustained draw frame rate, 3000×2000 page, 4 layers, 1 visible dirty tile | ≥ 58 fps for 60 s |
| Dropped input samples | 0 (all accepted samples appear in the committed stroke) |
| Upload bandwidth per frame, typical stroke | ≤ 2 MB |
| Full-canvas re-composite | ≤ 4 ms at view resolution 1600×2560 |
| Page switch, thumbnails warm | ≤ 150 ms |
| Frame step during playback (24 fps, 4 levels, 2 onion skins) | ≤ 8 ms per step, no dropped frame |
| Peak RSS, 40-page doc + 3 scenes, cap enforced | ≤ 400 MB |
| Tile-cache eviction correctness | 0 visual artefacts over a 10-minute scripted session |

A miss is a gate failure with a written decision (optimise, escalate to
`QSGRenderNode`, or revisit the renderer) — not a footnote.

## 8. Testing the renderer (see also `07`, `TESTING.md`)

- **Unit:** tile indexing, dirty-rect maths, spacing, tip mask generation,
  atlas packing, LRU eviction invariants — no GPU needed.
- **Golden image:** headless QRhi offscreen renders of fixed documents to PNG,
  compared against approved images with a small perceptual tolerance. This is
  how we catch "the brush got subtly worse" regressions that unit tests miss.
- **Determinism:** same stroke records must produce identical images on CPU
  raster and on the GPU preview path within tolerance, or the two paths have
  diverged.
- **Device:** scripted sessions on real tablets, counters exported by
  `RenderStats`.

## 9. Open questions this document deliberately leaves open

1. Exact atlas strategy per layer (single atlas vs. per-tile textures) —
   decide from G2 upload measurements.
2. Whether the preview path should anti-alias analytically or via MSAA on the
   `QQuickRhiItem` colour buffer — MSAA costs bandwidth; decide by measurement.
3. Colour management beyond sRGB (P3 displays) — neglected in v1 on purpose;
   the renderer's texture format choice keeps it possible.
