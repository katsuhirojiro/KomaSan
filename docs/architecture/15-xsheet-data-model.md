# 15 — Future-Compatible X-Sheet Data Model

**Purpose:** make the exposure model extensible **now**, so that later support
for other level kinds or nested sheets is a *populated* field rather than a
format migration that touches every exposure.

ADR: [`0010-extensible-level-reference.md`](../adr/0010-extensible-level-reference.md)

---

## 1. The reference problem

OpenToonz cells are `(TXshLevel*, TFrameId)`: a cell can reference a drawing in
*any* level, which is what makes sub-x-sheets and mixed columns possible. Our
v1 needs only "drawing in this column", but hard-coding that in the stored
format would make a later sub-x-sheet feature a breaking change to every
serialised cell and every operation.

## 2. The abstraction

```cpp
enum class LevelKind : std::uint8_t {
    Drawing = 0,   // implemented in v1
    Sound,         // reserved
    Fx,            // reserved
    ChildSheet,    // reserved (sub-x-sheet)
    Palette,       // reserved
    Mesh,          // reserved
    KindCount
};

struct LevelRef {
    LevelKind      kind  = LevelKind::Drawing;
    std::uint16_t  index = 0;        // index within the scene's levels of that kind
    constexpr bool operator==(const LevelRef&) const = default;
};

struct Exposure {                    // 8 bytes, see ADR-0010
    std::uint32_t drawing   = 0;     // DrawingId (0 = none)
    std::uint16_t level     = 0;     // LevelRef::index
    std::uint8_t  levelKind = 0;     // LevelRef::kind
    std::uint8_t  flags     = 0;     // Empty | Referenced
};
```

Notes on the encoding:

- `flags` carries the empty/referenced bit so `Exposure{}` is a valid blank —
  no sentinel drawing id, no magic level values.
- `levelKind` is stored **per exposure**, not inferred from the column that
  contains it. That is what makes a future cross-level reference a data change,
  not a schema change.
- Reserved kinds have no implementation and are rejected by validation in v1
  (`validate()` fails if `levelKind != Drawing`), so the field is future-proof
  but not speculative functionality.

## 3. Identity rules (unchanged, now explicit in types)

| Thing | Identity | Lifetime |
|---|---|---|
| Level (column) | `LevelId` (stable), position = `LevelRef::index` | project |
| Drawing | `DrawingId` (per level, stable), `DrawingNumber` for display/autoexpose | project |
| Exposure | a slot `(level, row)` → `{DrawingId}` or Empty | edited freely |
| Selection | value state, not stored | session |
| Undo | primitives over exposures/drawings | session |

Renaming, reordering or renumbering never changes `DrawingId`, so exposures
survive. Conversely, `index` is positional: moving a column rewrites the
`level` field of affected exposures — but only when a cross-level reference
exists, which v1 forbids. Documented so the v2 implementation has to handle it
deliberately.

## 4. Validation and invariants (enforced, not documented-only)

```cpp
struct ValidationResult { bool ok; std::vector<std::string> problems; };
ValidationResult validate(const Scene&);
```

Checks:

1. every non-empty exposure's `level` is a valid index for its `levelKind`;
2. `drawing` exists in that level's registry;
3. no exposure references a removed drawing;
4. per-level `sheet.size()` matches the level's row count;
5. drawing numbers are unique per level;
6. `flags` contains no reserved bits.

`validate()` is called in debug builds after every operation and in the
round-trip tests. It is cheap enough (one pass over cells) for a stress
document in tests; it is not on the interactive path in release builds.

## 5. Migration path (if/when a new kind arrives)

Because `levelKind` and `level` already exist:

1. add the kind's data (e.g. a child-sheet pointer table) to the scene;
2. populate exposures that need it, starting from none;
3. bump the *document* `formatVersion` only if the new data is required to
   interpret old files — old sheets remain valid as-is (no cell rewrite).

This is the whole point: **the format does not need a per-cell migration**.

## 6. What we deliberately do not implement

- no sub-x-sheet evaluation, no camera/stage graph, no sound playback, no FX
  columns, no expressions;
- no generic variant cell payload. Adding a `void*` or `std::variant` to the
  cell would destroy the 8-byte layout for benefits nobody has asked for yet.
- no per-kind class hierarchy mirroring `TXshColumn`. One `Level` with a
  `kind` tag is enough until a kind actually has different behaviour.

## 7. API surface (core, Qt-free)

```cpp
namespace koma::anim {

struct Scene;                       // fps, levels, frameCount()
struct Level;                       // id, name, kind, flags, sheet, drawings

// reading
Exposure cell(const Scene&, int row, int level);
bool     isBlank(const Exposure&);
std::uint32_t drawingCount(const Level&);

// editing (all transactional, all return ChangeSet)
namespace ops {
ChangeSet setCell(Scene&, int row, int level, Exposure);
ChangeSet insertFrames(Scene&, int row, int level, int count);
ChangeSet removeFrames(Scene&, int row, int level, int count);
ChangeSet clearFrames(Scene&, int row, int level, int count);
ChangeSet reverse(Scene&, CellRange);
ChangeSet swing(Scene&, CellRange);
ChangeSet step(Scene&, CellRange, int n);
ChangeSet each(Scene&, CellRange, int n);
ChangeSet rollUp(Scene&, CellRange);
ChangeSet rollDown(Scene&, CellRange);
ChangeSet reframe(Scene&, CellRange, int step, int blank = -1);
ChangeSet timeStretch(Scene&, CellRange, int newRows);
ChangeSet resetStep(Scene&, CellRange);
ChangeSet exposeDrawings(Scene&, int row, int level, std::span<const DrawingId>, ExposeParams);
ChangeSet autoExpose(Scene&, CellRange);
ChangeSet duplicateTo(Scene&, CellRange, int upToRow);
ChangeSet extendHold(Scene&, int level, int rowBegin, int rowOldEnd, int rowNewEnd);
ChangeSet moveCells(Scene&, CellRange, int dRow, int dLevel);
ChangeSet insertLevel(Scene&, int index, Level);
ChangeSet removeLevel(Scene&, int index);
ChangeSet moveLevel(Scene&, int from, int to);
ChangeSet paste(Scene&, int row, int level, const CellClipboard&, PasteMode);
}  // namespace ops

}  // namespace koma::anim
```

Operations that create drawings are named as such
(`createBlankDrawing`, `duplicateDrawings`, `paste(mode=Duplicate)`). Exposure
logic in `setCell`, `insertFrames`, `reverse`, … **cannot** create a drawing,
which is how invariant "two exposures never become two drawings" is guaranteed
structurally rather than by review.

## 8. Serialisation of this model (implemented)

`src/core/animation/xsheet/serialise.{h,cpp}` writes the sheet section of a
document: magic `KXSH`, version 1, the `Scene` frame rate and id counters, then
per level its metadata, its `Exposure` array (bulk 8-byte cells) and its
drawing registry (id, number, suffix, name). It rebuilds `drawingIndex` on load
and refuses any document that fails `validate()`. The on-disk cell layout is
therefore the 8-byte commitment of §2 — changing `Exposure` needs a version
bump and a migration, which is exactly what the reserved `LevelKind` values were
for.

The section is now transported verbatim in the `.koma` container
(`src/core/doc/koma_file.cpp`): a page's `XSHT` section is exactly this byte
stream, so the exposure model on disk is still the X-sheet's own and there is no
second exposure format to keep in sync. The container adds the envelope
(magic/version, section table, CRC-32 per section, id counters, page and layer
records) and leaves this section opaque; see doc 18 §4.
