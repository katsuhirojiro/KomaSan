# ADR-0001: Technology Strategy

**Status:** SUPERSEDED by ADR-0004 (2026-12-08) — kept for history only
**Superseded by:** [0004-qt6-cpp20-stack.md](./0004-qt6-cpp20-stack.md)
**Date:** 2026-12-08
**Owner:** Architecture (Charter G.5, J.3–J.4)

## Context

Charter G.5 requires the stack to be chosen after evaluating Android
performance, stylus/touch input, rendering latency, document persistence,
animation playback, memory consumption, future desktop support, and
maintenance complexity — not by familiarity, and not on the assumption that
an agent can compensate for an unsuitable architecture.

No Android SDK is available in the development sandbox, and Charter J
requires complete creative workflows (J.5) before integration/qualification
(J.6). The foundation therefore needs a runnable, testable implementation
now, plus a credible path to the Android target.

## Decision

1. **Foundation prototype in web technologies** (HTML/CSS/ES modules,
   Canvas 2D, Pointer Events, localStorage JSON). Purpose: validate the
   document model, drawing pipeline, page manager and X-sheet as complete
   workflows (J.5) with automated tests, before native commitment.
2. **Android target: native Kotlin** with the same document schema
   (`formatVersion: 1` JSON manifest + file assets), stroke-record source of
   truth, and pipeline stage boundaries. The prototype's pure modules
   (`models`, `storyboard`, `animation`, `engine` math) are the porting
   specification.
3. **No framework lock-in in the model layer.** Pure modules have no DOM or
   platform imports, so they can be re-implemented 1:1 in Kotlin.

## Alternatives considered

- **Android-native first (Kotlin/Compose):** correct end target, but not
  buildable or testable in this environment; would leave J.5 unvalidated.
  Rejected for the foundation commit, retained as the target.
- **Cross-platform UI framework (Flutter/React Native/KMP):** reduces
  duplication but adds framework constraints on canvas/input latency — the
  single most important quality (Charter B.2). Rejected until latency
  requirements are measured on the reference device.
- **Desktop-first (Electron/Tauri):** contradicts the Android-tablet primary
  platform. Rejected.

## Consequences

- The prototype must not accumulate web-only hacks in the model layer.
- Android port starts from the tested pure functions, not from the UI.
- Device qualification (Charter H.3) remains outstanding and is tracked in
  `ROADMAP.md` — prototype results are never reported as device results.
