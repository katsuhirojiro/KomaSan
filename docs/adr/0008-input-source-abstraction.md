# ADR-0008: Input source abstraction (Qt first, native Android fallback)

**Status:** Accepted, subject to gate G1
**Date:** 2026-12-08
**Owner:** Input architecture (Charter D.1, G.1)

## Context

Qt 6 exposes pressure, tilt and device type through `QEventPoint` and
`QInputDevice`, but on Android those events are produced by Qt's platform
plugin from `MotionEvent`s. Historically this translation has been lossy:
pressure/tilt required patches (Krita carried such patches), and batched
historical samples were mishandled (QTBUG-38379). Drawing quality is decided
precisely by whether those samples survive.

## Decision

Put input acquisition behind `IInputSource`, producing a normalised
`InputSample` stream (position, pressure, tilt, timestamp, sequence) consumed
by `koma-paint`:

1. **Implementation A (default):** Qt Pointer Events, using the full
   `QEventPoint` list and `QInputDevice` capabilities; mouse-emulation events
   rejected by device type.
2. **Implementation B (fallback):** native Android `MotionEvent` collector
   (including historical samples, tool type, tilt/orientation, button state),
   batched over JNI per frame, feeding the same stream.
3. Exactly **one source is active at a time**, selected by a capability probe
   or a setting, and shown in diagnostics.
4. **Palm rejection is a policy layer in the input source**, never inside the
   brush engine; stylus strokes win over simultaneous touches; `ACTION_CANCEL`
   discards the stroke without committing.
5. **No pre-core downsampling**, timestamps preserved, discarded samples
   counted (silent loss is untestable loss).
6. Stabilisation is applied *after* sampling and never interpolates over
   missing input.

## Consequences

- The core and brush engine are identical across Android, desktop pens and
  synthetic test streams.
- A fallback exists that does not require forking Qt, which is what makes the
  Qt stack survivable if G1 fails on input.
- One extra native seam to maintain in `koma-platform-android`, with a
  per-frame JNI hop (batched, not per sample).
- Gate G1 defines the pass rule: Qt-only is acceptable only if sample
  retention and pressure/tilt fidelity match native ground truth on ≥2 of 3
  devices with zero false strokes under palm load.
