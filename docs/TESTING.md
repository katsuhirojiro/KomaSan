# Testing and Qualification (Charter H.2, H.3)

## Current status: four suites executed, everything else unqualified

The repository contains the Qt-free X-sheet core
(`src/core/animation/xsheet/`), the shared document + drawing pipeline
(`src/core/doc/`, `src/core/paint/`) and the canvas foundation
(`src/core/canvas/`), with three executable unit suites built and run on the
development host on 2026-12-08: `xsheet_engine_test` (**15 474** assertions),
`paint_test` (**487**) and `canvas_test` (**1 073**), **0 failures** together,
also clean under ASan+UBSan (`canvas_test` 1073/0, `paint_test` 486/0 with no
leaks; the X-sheet suite includes a 1 500-operation adversarial sequence with
save/reopen checkpoints). Details:
[`architecture/16`](./architecture/16-verification.md) §10,
[`architecture/18`](./architecture/18-drawing-pipeline.md) §10 and
[`architecture/19`](./architecture/19-canvas-foundation.md) §3–§6.

The canvas gets two kinds of evidence, on purpose. `canvas_test` (core) proves
the document, the compositor, the cache and the history; `tests/qml/canvas_test.cpp`
(**`canvas_ui_test`**, run in CI) proves the interface: it loads the real
illustration window, sends real mouse events and reads the rendered pixels back.
Neither is accepted as proof of the other.

**The Qt Quick interface is built and run in CI**, not on this host: the agent
sandbox has no Qt development installation (no headers, no CMake packages, no
`moc`; the PySide6 wheel ships runtime libraries only). `.github/workflows/xsheet-ci.yml`
installs Qt 6.12.1, builds the core, the application and two Qt test
executables, runs `ctest` with `QT_QPA_PLATFORM=offscreen`, lints the QML with
the SDK's `qmllint` and starts the application with `--smoke-test`. Last green
run: 3/3 suites, including the bridge integration tests and the QML runtime
tests (rendering, click, drag-move, playhead scroll, error banner,
576 000-cell virtualisation). Details:
[`architecture/17`](./architecture/17-xsheet-interface.md) §6–§8.

The `.koma` container now exists and round-trips in tests (24-page storyboard
included, `docs/architecture/18` §4) — but it is not yet written by the
application, so "save/reopen a real project end to end" is still open.

Still unqualified: no device or Android run, no parity run against a real
OpenToonz build, and no GPU/display frame times. The gates below remain
**not started**; the drawing *feel* in particular requires the reference tablet,
so no smoothness or latency claim is made here.

Any claim of Android drawing quality, latency or stability remains
**unqualified** until the device gates below are executed and recorded with
evidence (device, build id, date, logs).

---

## Test layers (architecture)

| Layer | Framework | Runs on | Covers |
|---|---|---|---|
| Core unit | in-house assertions (no Qt linked) | host | model invariants, stroke reconstruction, stabilisation, spacing, exposure semantics, undo/redo, format round-trip, migration |
| Render golden-image | in-house harness, headless QRhi | host CI | tile indexing, dirty regions, blending, eraser, onion-skin tints, determinism between CPU raster and GPU preview |
| Canvas unit | in-house assertions (no Qt linked) | host | camera round-trips, cache LRU/eviction/revisions, compositing rules, per-stroke rebuilt-tile bound, every layer and page operation with its undo entry, 120-step fuzz with per-step comparison, save/reopen hashes |
| Integration | Qt Test + real `QQuickView` (offscreen) | CI runner with Qt 6.12.1 | X-sheet: window queries, selection sync, change spans, undo/redo, clipboard, drag-move, frame insert/remove, playback, save → reopen → continue, error banner, 576 000-cell virtualisation |
| Canvas interaction | Qt Test + real `QQuickView` (offscreen), `grabWindow()` pixels | CI runner with Qt 6.12.1 | illustration window: drag paints and shows ink, panel follows the document, layer buttons, hide removes ink, undo restores pixels *and* canvas, zoom/rotation land ink where the camera predicts, pages independent, save → reopen |
| Performance | `tools/bench` stroke replay | reference device + host sanity | G2 budgets (latency, frame rate, uploads, memory, page switch, playback) |
| Fault injection | harness + adb | device | kill mid-save, truncated entry, read-only/full storage, corrupt preview |
| Device qualification | scripted adb runs | real tablets | G1 stylus fidelity, G3 packaging, G4 recovery |
| X-sheet parity (OpenToonz port) | core unit tests + property tests | host | reverse/swing/reframe/step/each/rollup/duplicate semantics, hold-not-copy invariant, insert/remove/clear distinctions |

Rationale for the split: unit tests protect semantics, golden images protect
*visual* behaviour (a brush can be semantically right and look wrong), device
tests protect the only claims users can feel.

## Required coverage before v1 (Charter H.2 categories)

**Drawing** — smooth curves; fast direction changes; input preservation (no
silent sample loss); pressure handling; tilt where available; stabilisation
across the 0–100 range; stroke consistency (same stroke, same result); undo
and redo with stable identity; eraser correctness within a layer.

**Documents** — page creation; template generation across N pages; template
replacement preserving artwork; page reordering; duplication independence
(editing a copy never mutates the original); layer operations; save/reopen
round-trip; recovery after interruption; migration fixtures.

**Animation** — exposure set/hold/blank; drawing substitution; repeated
drawings without duplication (assert drawing count and stroke bytes do not
grow when a hold is extended); frame holds; onion skin selection; playback
accuracy against `visibleAt()`; hidden levels; out-of-range frames.
*Executed so far (core only):* hold/blank/identity, insert/remove/clear,
reverse/swing/step/each/roll/reframe/stretch/autoexpose, clipboard, undo
fuzz, bounds, 10k × 96 smoke, `visibleAt()` and onion-frame exclusion.

**Performance** — stroke latency; memory ceilings under scripted long
sessions; large documents; page navigation; animation playback under onion
skin.

## Qualification gates

| Gate | What must be proven | Evidence | Status |
|---|---|---|---|
| G0 | Licence route chosen; linked Qt modules match the allow-list | written decision + CI check | **not started** |
| G1 | Stylus pressure/tilt/sample retention/palm rejection on 3 devices | probe logs, retention %, false-stroke count | **not started** |
| G2 | Rendering budgets met on the reference tablet | bench report (median/p95, RSS, fps) | **not started** |
| G3 | Signed AAB installs from internal testing; 16 KB page compliance; size budget | Play console + `apkanalyzer` output | **not started** |
| G4 | Save/recovery survives process death and power loss | fault-injection report | **not started** |
| G5 | Format v1 round-trips all fixtures and migrates cleanly | format test log | **partly done** — the `.koma` container exists and round-trips (save/reopen in `canvas_ui_test`, `workflow_ui_test`, `integration_test`, including X-sheet links and vector strokes); migrations are not exercised because there is only one version (`architecture/16` §7) |
| G6 | Ported X-sheet ops verified against a real OpenToonz build | signed S8 checklist (`architecture/12` §5) | **not started** — parity is derived from source reading only; engine fixtures pass but they are derived, not observed |

**Reference device:** Redmi Pad SE, 6 GB RAM (Charter G.4). Additional
devices: one active-stylus tablet, one passive-stylus/plain-touch tablet.

## Rules that keep this honest

1. A test that cannot fail is deleted.
2. Unexecuted tests are never reported as passing (Charter H.3).
3. Prototype/host results are never presented as device results.
4. Every gate failure produces a written decision (optimise, escalate, or
   revisit the stack) — not a footnote.
5. Every significant change states: reason, owning module, behavioural effect,
   regression coverage, validation method (Charter H.4).
