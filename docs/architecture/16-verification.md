# 16 — X-Sheet Verification Strategy

**Status:** strategy defined before implementation, as required. The first
executable suite now exists (`tests/unit/xsheet_engine_test.cpp`, Qt-free) and
was run on the development host; see §10 for the executed record and the
remaining gaps. Device/host benchmark numbers are **not** claimed anywhere.

---

## 1. What is being verified

1. **Operation correctness** — each X-sheet operation produces the documented
   result, including boundaries and empty inputs.
2. **Sequence correctness** — operation *sequences* leave a valid document
   (this is where real bugs live).
3. **Invariants** — holds, no drawing duplication, undo symmetry, cache
   agreement.
4. **Fidelity** — behaviour matches OpenToonz for every row marked **E** in
   [`13-xsheet-fidelity-matrix.md`](./13-xsheet-fidelity-matrix.md).
5. **Performance** — budgets in [`14-xsheet-optimisation.md`](./14-xsheet-optimisation.md) §9.
6. **Persistence** — edited sheets save and reopen byte-identically.

## 2. Test taxonomy

| Layer | What | Where | Runs |
|---|---|---|---|
| Unit / operation | one op, all boundaries | `tests/unit/xsheet_ops_*` | host, <1 s |
| Property | invariants over seeded random op sequences | `tests/unit/xsheet_property` | host, <5 s |
| Sequence / integration | scripted multi-op workflows ending in save→reopen | `tests/integration/xsheet_sequence` | host |
| Parity fixture | table of (initial sheet, op, expected sheet) derived from upstream | `tests/unit/xsheet_parity` | host |
| Performance | benchmarks from §9 of `14` | `tools/bench` | host + device (manual) |
| Device | touch/stylus interaction, scroll frame time | device scripts | real hardware |

The core tests link **no Qt**, which is also the proof that the engine has no
GUI dependency.

## 3. Required coverage (directive §5)

| Requirement | Test |
|---|---|
| Empty cells | `empty_cell_semantics`: blank ≠ absent; ops on blank rows |
| Single-cell operations | `single_cell_ops` for set/clear/insert/remove/reverse/reframe |
| Long exposure holds | `long_hold_1000`: 1 000-frame hold, ops preserve one drawing |
| Repeated references | `repeated_reference_identity`: drawing count unchanged |
| Overlapping selections | `overlapping_ranges`: ops clamp, never double-apply |
| Insertions / deletions | `insert_remove_inverse`, `insert_at_bounds`, `remove_beyond_end` |
| Reverse / swing | `reverse_swing_fixtures` + property `reverse_twice_identity` |
| Reframe / step | `reframe_step_fixtures` (incl. holds collapsing first) |
| Copy / paste | `clipboard_insert_vs_overwrite`, `paste_numbers_only`, `paste_beyond_end` |
| Undo / redo sequences | `undo_all_redo_all_fuzz` (random ops, then full unwind) |
| Boundary conditions | `bounds_*`: row 0, last row, empty level, zero-length range |
| Large sheets | `large_sheet_10k` (10 000 rows × 96 levels, smoke + timing) |
| Save & reopen edited sheet | `roundtrip_after_edit` (serialise → parse → compare) |
| Two exposures, one drawing | `no_drawing_duplication` + engine-level assertion |

## 4. How sequence tests work

A sequence test is a small scripted state machine:

```text
sheet = fixture("a_b_c")
do: select(0..2, level 0), swing()
do: reframe(range, step=2)
do: undo(); undo()
assert: cell(0,0) == A && drawingCount(level0) == 3
assert: validate(sheet).ok
```

Rules:

- every sequence ends with `validate(sheet).ok == true`;
- every undo sequence ends with a **full document equality check** against the
  pre-sequence snapshot (not just spot checks);
- fixtures are data, not code, so a failing sequence makes a readable diff.

## 5. Property tests

Seeded, reproducible (seed printed on failure):

1. `reverse_twice_identity` — reverse(reverse(x)) == x.
2. `insert_remove_inverse` — insert(n) then remove(n) at the same row == x.
3. `clear_is_not_remove` — clearing never changes row count.
4. `undo_redo_fuzz` — for random op sequences: undo all → original; redo all →
   post-sequence; 200 seeds in CI, 10 000 on demand.
5. `cache_consistency` — cached `maxRows`/`lastNonEmptyRow` equal recomputed
   values after every op.
6. `no_drawing_duplication` — for every op except the drawing-creating ones,
   `drawingCount` is invariant.
7. `selection_normalisation` — range with inverted corners behaves identically.
8. `idempotent_reframe_step1` — `reframe(step=1)` changes nothing.

## 6. OpenToonz parity: fixtures, then human verification

**Fixtures** live as data in `tests/data/parity/*.parity` (not only as assertions
inside test bodies) and are executed by `testParityFixtures`, which builds the
input column, applies the operation and compares drawing numbers. Every file
carries `derived: true`, meaning it was produced by reading upstream at the
pinned commit — *not* by running OpenToonz. When a real build is used the
observed output is recorded and `derived: false` replaces it.

Twelve fixtures exist: `reverse_6`, `swing_4`, `step_3`, `each_2`, `rollup_4`,
`rolldown_4`, `resetstep`, `reframe_hold_step2`, `reframe_hold_blank`,
`timestretch_grow`, `increase_step`, `decrease_step`.

| Fixture | Initial | Operation | Expected |
|---|---|---|---|
| `reverse_6` | `A B C D E F` | reverse | `F E D C B A` |
| `swing_4` | `A B C D` | swing | `A B C D C B A` (7 rows) |
| `reframe_hold_step2` | `A A A B B` | reframe step 2 | 10 rows, 2 frames per drawing |
| `reframe_hold_blank` | `A A B` | reframe step 2, 1 blank | `A A _ _ B B _ _` pattern per algorithm |
| `step_3` | `A B` | step 3 | `A A A B B B` |
| `each_2` | `A B C D` | each 2 | `A C` (2 rows) |
| `rollup` | `A B C` | roll up | `B C A` |
| `rolldown` | `A B C` | roll down | `C A B` |
| `timeStretch_grow` | `A B C` | stretch to 5 | resampled per rounding rule |
| `resetStep` | `A A B B B` | reset | `A B` |

Each fixture is marked `derived: true` in its header. **Gate G6** requires a
human to run the same sequences in a real OpenToonz build and sign the table.
Only then do rows in `13` move from "ported, fixture-derived" to "verified".

**What G6 does not cover:** interaction (gestures, drags) and anything marked
**D**/**P**/**X** in `13`. Those are documented divergences, not parity claims.

## 7. Persistence tests

Implemented for the sheet section (`src/core/animation/xsheet/serialise.*`):

- Round-trip of an edited document (holds, reverse, swing) with byte-identical
  re-serialisation — `testRoundtripAfterEdits`, `testSerialisation`.
- A loaded document's `validate()` passes, and the loaded document accepts
  further edits and undo — `testRoundtripAfterEdits`.
- Damaged input is rejected with a message and a byte offset: every truncation
  point, wrong magic, unknown version — `testSerialisation`.
- Still missing: `roundtrip_stress` (10 000 × 96 through the container), the
  `.koma` envelope, compression and migration fixtures (G5).

## 8. Performance verification

`tools/bench` (not implemented yet) will run the `14` §8 workloads and print a
table plus a JSON artifact. Budgets in `14` §9 are pass/fail on the reference device only; host
runs are recorded as host numbers and never presented as device results.

## 9. Reporting rules (carried from Charter H.3)

1. Unexecuted tests are listed as not run.
2. No "OpenToonz parity" claim before G6.
3. Every release states: tests run, tests skipped, device matrix, budget
   status.
4. A test that cannot fail is deleted.

## 10. Execution record

**Executed (2026-12-08, host: x86_64 Linux, g++ 12.2.0, `-std=c++20 -Wall
-Wextra -Wpedantic`):**

| Check | Result |
|---|---|
| `ctest --test-dir build` (host, Qt-free core) | 2/2 suites passed (`xsheet_engine_test`, `paint_test`) |
| Assertions executed | **15 474** (X-sheet) + **487** (document, container, storyboard, pipeline), **0 failures** |
| Both suites under `RelWithDebInfo` | same results, 0 failures |
| ASan + UBSan rebuild (`-fsanitize=address,undefined`) | clean, 0 failures (the drawing suite's host perf guard reports instead of asserting under instrumentation, so 486 of 487 checks run) |
| Compiler warnings from the core | none (`-Wall -Wextra -Wpedantic`) |

The drawing/document suites (`paint_test`, `paint_bench`) are described in
[`18-drawing-pipeline.md`](./18-drawing-pipeline.md) §9–§10: host pipeline cost
11–170 µs per 120 Hz sample by tool and speed, 487 checks covering the document
model, the `.koma` container round-trip and the input→pixels contracts. **All of
those numbers are host numbers; none is a device measurement, and no drawing-feel
claim follows from them.**

**Executed in CI (Qt 6.12.1, ubuntu-24.04, offscreen/software) — run
[48135711775](https://github.com/katsuhirojiro/KomaSan/actions/runs/48135711775):**

| Check | Result |
|---|---|
| Build: core + `koma_xsheet` + `paint_test` + `paint_bench` + `controller_test` + `view_test` | success, no warnings |
| `ctest` | **4/4 suites** pass (`xsheet_engine_test`, `paint_test`, `controller_test`, `view_test`) |
| `qmllint` (SDK 6.12.1) | clean, zero warnings |
| `koma_xsheet --smoke-test 1500` | window loads QML + bridge, renders, exits 0 |
| Virtualisation | 576 000-cell document → **65 `QQuickItem`s** |
| `paint_bench` (host VM, recorded as annotations) | pencil 16–32 µs/sample, ink 24–44, marker 108–229, eraser 84–167 at 120 Hz |

Two things this table does **not** say: that CI numbers equal the development
host's (they do not — the same code measured 20–40 % apart between the two
machines, so any single run carries that much variance and only orders of
magnitude are meaningful), and that any of it is a device measurement.

**Coverage actually implemented** (test function → requirement in §3):

| §3 requirement | Implemented test |
|---|---|
| Empty cells / blank semantics | `testEmpty`, `testClearVersusRemove`, `testSingleCell` |
| Single-cell operations | `testSingleCell`, `testClearVersusRemove` |
| Long holds | `testLongHold` (12-frame hold, 1 drawing) |
| Repeated references | `testRepeatedReferences`, `testLongHold` (identity signature) |
| Insert / delete | `testInsertRemoveInverse` (every insertion point), `testBounds` |
| Reverse / swing | `testReverse` (incl. reverse-twice identity), `testSwing` |
| Reframe / step | `testReframe` (hold at step 2; blank separation), `testStepAndEach`, `testResetStep` |
| Roll / stretch / autoexpose / hold drag | `testRoll`, `testTimeStretch`, `testAutoExpose`, `testExtendHold` |
| Copy / paste | `testClipboard` (cross-level identity, insert vs overwrite) |
| Undo / redo sequences | `testUndoRedo`, `testUndoFuzz` (200 seeds × 40 random ops, undo-all/redo-all) |
| Boundaries | `testBounds` (OOB level, negative row, past end, locked level), `testEmpty` |
| Large sheets | `testLargeSheet` (96 levels, ≥10 000 rows, mid-sheet insert/remove inverse) |
| Levels | `testLevels` (insert/remove/move with undoable move) |
| Drag-move / interface queries | `testMoveCellsSameLevel`, `testMoveCellsCrossLevel`, `testViewWindow` |
| Adversarial sequences | `testAdversarialSequence` (1 500 random ops, invariants + save/reopen every 150), `testLongUndoChain` (250 edits vs 200-command limit) |
| Save & reopen | `testSerialisation` (byte-identical re-serialisation, truncation/version/magic rejection), `testRoundtripAfterEdits` (edit → save → reopen → edit → undo) |
| Selection & navigation | `testSelection`, `testPlayback`, onion-frame exclusion of the current frame |

**Not yet implemented — stated, not hidden:**

1. `roundtrip_*` / save-and-reopen: implemented for the **sheet section**
   (`serialise.h/.cpp`, tests `testSerialisation`, `testRoundtripAfterEdits`)
   and for the **`.koma` container** (`doc/koma_file.*`, `paint_test`
   `testContainer`: 24-page storyboard with raster, template layers and sheets,
   hash-identical, plus truncation/corruption/version rejection). G5 additionally
   requires a representative project saved and reopened *by the application*,
   which does not exist yet, so G5 is started but not passed. The container has
   no compression policy and no crash-recovery journal (doc 18 §4).
2. `cache_consistency`: no caches are implemented yet (§5 item 5 is therefore
   not run; it is a condition on *adding* caches, per directive §2).
3. `tools/bench`: the harness exists (`tools/bench/xsheet_bench.cpp`) and was
   run on the development host; results are recorded in doc 14 §8a as **host**
   numbers. The device budgets in doc 14 §9 remain unmeasured. `testLargeSheet`
   is a correctness smoke test, not a benchmark.
4. Parity fixtures are data files now (`tests/data/parity/`), all `derived:
   true`; none has been reproduced against a real OpenToonz build.
5. Qt Quick interface: **built and executed in CI** (Qt 6.12.1,
   `.github/workflows/xsheet-ci.yml`): application, bridge and two Qt test
   executables compile, `ctest` is 3/3 green, `qmllint` is clean and the
   application runs under `--smoke-test`. The agent host still cannot build it
   (docs 17 §7), so the numbers and verdicts live in docs 17 §6–§8.
6. Gate **G6** (human verification against a real OpenToonz build) has not
   started; no parity claim is made.

