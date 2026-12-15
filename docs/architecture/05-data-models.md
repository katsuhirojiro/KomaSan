# 05 — Document and Animation Data-Model Boundaries

**Purpose:** fix the boundaries *before* substantial creative functionality
exists, so the file format, undo system, X-sheet and canvas cannot disagree
about what an object is.

ADRs: [`0007-document-container.md`](../adr/0007-document-container.md) ·
[`0002-stroke-records-as-source-of-truth.md`](../adr/0002-stroke-records-as-source-of-truth.md)

---

## 1. The seven identities (Charter E) — and the boundary rule for each

| Identity | Is | Is **not** | Boundary rule |
|---|---|---|---|
| **Project** | the creative container the user opens, shares and backs up | a page, a scene, or a file folder | exactly one project per `.koma` container |
| **Document** | the *presentation* of project content in a workspace (a page open in Draw, a scene open in Animate) | a second copy of data | a document view holds ids, never owns pixels |
| **Page** | an independently editable sheet with its own layer stack, size and template | an animation drawing | has a fixed canvas size; is never time-indexed |
| **Scene** | a time-indexed animation environment (fps, duration, levels) | a page with frames bolted on | owns `Level`s; owns no page order |
| **Drawing** | one piece of artwork that can be exposed many times | one frame; one exposure | has stable identity; its strokes exist exactly once |
| **Exposure** | a (level, frame) → drawing **reference**, or blank | a drawing copy | editing exposure never copies artwork |
| **Asset** | an imported, preserved source image (template, reference) | a rendered thumbnail or a flattened export | immutable once imported; replacement = new id + reference swap |

Rendering state (zoom, pan, onion-skin settings, selection, active tool) is
**session state**. It is not part of the document and must not be serialised
into it, with one deliberate exception: per-page and per-scene *view hints*
(last used zoom) may be stored in a sidecar `workspace` section that is
explicitly disposable.

## 2. Core model (sketch, not final code)

```cpp
namespace koma::doc {

struct Stroke {
    BrushId        brush;
    Rgba8          colour;
    float          size;          // document units
    float          opacity;       // 0..1
    float          flow;          // per-dab alpha
    float          stabilisation; // as recorded at stroke time (documented)
    std::vector<Sample> points;   // x, y (float, document units), pressure, tilt, timestamp
    Rect           bounds;        // cached, recomputed on load if stale
};

struct Layer {
    LayerId        id;
    std::string    name;
    LayerKind      kind;          // Art | Template
    bool           visible;
    bool           locked;        // templates are always locked
    float          opacity;
    AssetId        templateAsset; // only for Template
    std::vector<Stroke> strokes;  // only for Art
};

struct Page {
    PageId         id;
    std::string    name;
    int            width, height; // pixels at 1.0 document scale
    std::vector<Layer> layers;    // back -> front
};

struct Drawing {
    DrawingId      id;
    std::string    name;
    std::vector<Layer> layers;    // same Layer type as Page
};

} // namespace koma::doc
```

Note what is shared and what is not: `Layer` is *the same type* for pages and
drawings (shared drawing infrastructure), but `Page` and `Drawing` are
distinct types with distinct ids, because a storyboard sheet and an animation
drawing have different organisational responsibilities (Charter E).

## 3. Animation model

```cpp
namespace koma::anim {

using FrameIndex = std::uint32_t;

enum class ExposureKind : std::uint8_t { Drawn, Blank };  // Blank is explicit data

struct Exposure {
    ExposureKind kind = ExposureKind::Blank;
    DrawingId    drawing{};       // meaningful only when kind == Drawn
};

struct Level {
    LevelId                 id;
    std::string             name;
    bool                    visible = true;
    std::vector<Drawing>    drawings;    // identity + artwork, once each
    std::vector<Exposure>   sheet;       // index == frame; size == scene length
};

struct Scene {
    SceneId               id;
    std::string           name;
    int                   width, height;
    Rational              fps;          // e.g. 24/1, 25/1, 30000/1001
    FrameIndex            length;       // authoritative duration in frames
    std::vector<Level>    levels;       // composite order, back -> front
};

} // namespace koma::anim
```

### 3.1 Operations, and what they must never do

| Operation | Implementation | Forbidden |
|---|---|---|
| Draw on frame f of level L | ensure an exposure points at a drawing (create one only if the cell is blank), then edit that drawing's layers | never create a drawing per frame automatically |
| Extend a hold (frames f..f+n) | write the **same** `DrawingId` into n slots | never duplicate strokes |
| Create a blank | `Exposure{Blank, {}}` | never use "absence of data" as blank |
| Substitute drawing | overwrite `drawing` in a frame range | never delete the old drawing (it may be exposed elsewhere; collect garbage only when unreferenced **and** not in undo history) |
| Change fps | update `Rational`; exposures are frame-indexed and stay valid | never rescale exposures silently |
| Change scene length | grow/shrink `sheet` per level, preserving existing frames | never truncate without an explicit user confirmation |
| Onion skin | read `visibleDrawingsAt(scene, f±k)` | never copy or cache drawings into the document |
| Playback | pure evaluation: `(level, drawing)` list per frame | never mutate on the GUI clock |

### 3.2 The single evaluation function

```cpp
struct ExposedDrawing { const Level* level; const Drawing* drawing; };

// Pure; the canvas, onion skin, X-sheet preview and future export all call it.
std::vector<ExposedDrawing> visibleAt(const Scene&, FrameIndex);
```

Because there is exactly one implementation, transport, onion skin, playback
and export cannot disagree. This is tested with holds, blanks, hidden levels
and out-of-range frames.

### 3.3 Why exposure is a dense vector, not a sparse map

A scene is frame-indexed and typically a few hundred to a few thousand
frames; a dense `vector<Exposure>` is 8–16 bytes/frame (`~64 KB` for 4000
frames × 4 levels) and makes "is this frame blank?" O(1) with no ambiguity.
Sparse maps would make X-sheet scrolling, playback and scrubbing
cache-unfriendly for no meaningful memory win at realistic lengths.

## 4. History model (undo/redo)

- Undo is a stack of **transactions**, each a list of reversible edits:
  `AddStroke(layerId, strokeIndex, stroke)`, `RemoveDrawing`, `SetExposureRange`,
  `ReorderPage`, `RenamePage`, `ReplaceTemplate`, `SetLayerOpacity`, …
- Every edit names the object by **stable id**, not index, so undo survives
  reordering.
- Stroke commits store the stroke once; undo removes it. Undo never flattens.
- History is **session-scoped** in v1 (not saved in the container). The
  format reserves a `history` section name so a future version could offer
  persistent history without breaking readers. Rationale: persisting undo
  materially increases file size and recovery complexity, and Charter E asks
  for undo/redo support, not cross-session resurrection.
- Recovery restores the *document as of the last autosave*, not the undo
  stack. The UI states this plainly after a recovery.

## 5. Container format (`.koma`)

**Why a container, not one JSON file:** a project holds embedded images,
per-drawing stroke data that must stream, and thumbnails. A ZIP container
gives us random access, partial reads, and a documented, toolable structure
that survives partial corruption better than one giant blob.

```
project.koma                 (ZIP, Zip64-capable, store-or-deflate per entry)
├── mimetype                 "application/x-koma-project" (first, stored)
├── manifest.json            format version, app version, created/modified, checksums
├── document.json            project, pages, scenes, levels, exposures, layer metadata
├── assets/<assetId>.png     original imported images (never re-encoded)
├── strokes/<drawingId>.kstb binary stroke blob per layer (see §5.2)
├── previews/<pageId>.png    derived thumbnails (disposable)
└── workspace.json           disposable view hints (optional)
```

### 5.1 `document.json` (excerpt)

```json
{
  "formatVersion": 1,
  "project": {
    "id": "p_9f2c",
    "name": "Chapter 01 roughs",
    "created": "2026-12-08T09:31:00Z",
    "modified": "2026-12-08T11:02:41Z"
  },
  "pages": [
    { "id": "pg_01", "name": "Page 1", "w": 2480, "h": 3508,
      "layers": [
        { "id": "ly_tpl", "name": "Template", "kind": "template",
          "asset": "a_77", "locked": true, "visible": true, "opacity": 1.0 },
        { "id": "ly_art", "name": "Sketch", "kind": "art",
          "locked": false, "visible": true, "opacity": 0.85,
          "strokes": "strokes/pg_01_ly_art.kstb", "count": 214 }
      ] }
  ],
  "scenes": [
    { "id": "sc_walk", "name": "Walk cycle", "w": 1920, "h": 1080,
      "fps": "24/1", "length": 24,
      "levels": [
        { "id": "lv_char", "name": "Character", "visible": true,
          "drawings": [
            { "id": "dr_01", "name": "A", "strokes": "strokes/dr_01.kstb" },
            { "id": "dr_02", "name": "B", "strokes": "strokes/dr_02.kstb" }
          ],
          "sheet": [ ["d","dr_01"], ["d","dr_01"], ["d","dr_02"], ["b"],
                     ["d","dr_02"] /* ... */ ] } ] }
  ]
}
```

Compact `sheet` encoding (`["d", id]` / `["b"]`) keeps exposure data small and
unambiguous; a human can still read and diff it.

### 5.2 Binary stroke blob (`.kstb`)

JSON is wrong for millions of points. Each blob is:

```
magic "KSTB" | u16 major | u16 minor | u32 layerCount
per layer: u32 strokeCount, then per stroke:
  u16 brushId | u8 flags | u8 r,g,b,a | f32 size | f32 opacity | f32 flow
  u32 pointCount | per point: varint Δx, varint Δy, u8 pressure, i8 tiltX, i8 tiltY, u16 Δt
```

- Little-endian, fixed widths stated explicitly, varint deltas for positions
  (drawn strokes are locally continuous, so deltas are tiny).
- Deterministic: the same document always serialises to the same bytes. That
  makes golden-file tests and content hashing possible.
- Versioned independently (`major`/`minor`) so we can add tilt azimuth or
  velocity without touching `document.json`.
- A blob is per layer, so an edit to one layer does not rewrite a whole
  drawing.

### 5.3 Versioning and migration

- `formatVersion` is a single integer; the reader refuses to open a **newer**
  major than it knows, with a clear message ("made with a newer Koma-San"),
  and never silently drops data.
- `migrate(container)` is a chain of pure, individually tested steps
  (`v1→v2`, `v2→v3`, …). Every migration has a fixture document.
- **Unknown-field preservation:** unknown JSON keys and unknown ZIP entries
  are retained on round-trip. Forward compatibility by default, so a newer
  build's extra metadata is not destroyed by an older build.
- Additive changes (new optional fields, new brush ids) do **not** bump the
  version.

### 5.4 Save, atomicity, recovery

1. Serialise to a temporary file **in the same directory** as the target.
2. `fsync` the file, then atomically rename over the target (platform layer
   provides this; Android SAF is handled by writing to a temp + replace, or
   by an app-private working copy synced to the chosen document location).
3. Autosave writes `.<name>.koma.autosave` on a debounce (default 20 s of
   inactivity or 200 edits), plus on lifecycle suspend.
4. On open, if an autosave exists and is newer than the document, offer
   recovery explicitly; never silently overwrite the user's file.
5. A `journal` of the last N transactions (optional, v1.x) allows recovery
   between saves. Not in v1 to keep the first format small.

### 5.5 Corruption and checksums

`manifest.json` carries a CRC32 per entry. The reader:
- validates the manifest before touching the document,
- reports which entries are unreadable,
- can open a document with a damaged preview or one damaged stroke blob,
  marking that layer read-only instead of failing the whole project.

A creative tool that loses twelve pages because one thumbnail rotted is not
acceptable.

## 6. What belongs in the file, and what does not

| In the file | Not in the file |
|---|---|
| Projects, pages, layer stacks, stroke records | Zoom/pan, active tool, selection |
| Assets (original bytes) | Rendered thumbs (derived, regenerable) |
| Scenes, levels, drawings, exposures, fps, length | Undo stack (session-scoped in v1) |
| Template layer references | Flattened/composited images as source |
| Disposable workspace hints | Absolute filesystem paths |
| App + format version, timestamps | Device ids, account data (there are none) |

Absolute paths are forbidden: a project must open after being moved,
restored from backup, or copied to another device (Charter B.4, local-first
without being machine-locked).
