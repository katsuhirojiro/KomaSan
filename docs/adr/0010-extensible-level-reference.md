# ADR-0010: Extensible level reference in an 8-byte exposure cell

**Status:** Accepted (implemented in `src/core/animation/xsheet`)
**Date:** 2026-12-08
**Owner:** Animation architecture (Charter D.3, G.2, E)
**Supersedes nothing.** Refines ADR-0002 and `05-data-models.md` §3.

## Context

OpenToonz cells are `(TXshLevel*, TFrameId)`, so a cell may reference any
level — the mechanism behind sub-x-sheets and mixed columns. Koma-San v1 needs
only "drawing inside this column", but the brief forbids a data model that
would force an expensive migration when level kinds or nesting arrive later.

The model must also stay fast: the exposure vector is read per visible row on
every scroll and rewritten on every edit, on 6 GB tablets with sheets of
10 000+ rows.

## Decision

1. An `Exposure` is a **fixed 8-byte trivially copyable value**:
   `{drawing id, level index, level kind, flags}` with `static_assert(sizeof == 8)`.
2. `LevelKind` reserves `Drawing`, `Sound`, `Fx`, `ChildSheet`, `Palette`,
   `Mesh` **now**; only `Drawing` is implemented and everything else is
   rejected by `validate()` in v1.
3. The level kind is stored **per exposure**, not inferred from the column, so
   a future cross-level reference is a data change rather than a schema change.
4. Empty is an explicit flag, not a null pointer or a sentinel id, so blanks
   serialise cleanly and are testable.
5. No `std::variant`, `void*` or per-kind class hierarchy is introduced. One
   `Level` with a `kind` tag is sufficient until a kind genuinely differs.

## Consequences

- Sheets of 10 000 × 96 cells occupy 7.7 MB of exposure data, with no
  per-cell heap, refcounting or destructor work; `memcpy` and bulk
  serialisation are valid.
- v1 rejects reserved kinds at validation, so the reserved space cannot
  silently become speculative functionality.
- Adding a level kind later populates an existing field; old documents remain
  valid and need no per-cell rewrite.
- Moving a column must rewrite `level` indices only if cross-level references
  exist; v1 cannot create them, and this is documented so v2 handles it
  deliberately.
- The 8-byte layout is now a compatibility commitment: changing it is a
  format version bump, not a refactor.
