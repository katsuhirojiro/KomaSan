# Testing and Qualification (Charter H.2, H.3)

## Current status: nothing has been executed

There is no application code in this repository. No test has been written,
run or passed. This file describes the required testing architecture and the
qualification gates, and it will record results only when results exist.

Any claim of Android drawing quality, latency or stability remains
**unqualified** until the device gates below are executed and recorded with
evidence (device, build id, date, logs).

---

## Test layers (architecture)

| Layer | Framework | Runs on | Covers |
|---|---|---|---|
| Core unit | Catch2 (no Qt linked) | host | model invariants, stroke reconstruction, stabilisation, spacing, exposure semantics, undo/redo, format round-trip, migration |
| Render golden-image | in-house harness, headless QRhi | host CI | tile indexing, dirty regions, blending, eraser, onion-skin tints, determinism between CPU raster and GPU preview |
| Integration | Qt Test + QML harness | host headless | new project → pages → draw → save → reopen → recover; page manager operations; X-sheet edits; playback evaluation through controllers |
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
| G5 | Format v1 round-trips all fixtures and migrates cleanly | format test log | **not started** |
| G6 | Ported X-sheet ops verified against a real OpenToonz build | signed S8 checklist (`architecture/12` §5) | **not started** — parity is derived from source reading only |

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
