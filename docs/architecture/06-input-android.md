# 06 — Android Input, Stylus and Palm-Rejection Strategy

**Decision:** input acquisition is an interface with **two implementations
behind it**: a Qt Pointer Events source (default, first) and a native Android
`MotionEvent` source (fallback/upgrade). The core consumes only
`InputSample`s and knows about neither Qt nor Android. Gate **G1** decides
which implementation ships.

ADR: [`0008-input-source-abstraction.md`](../adr/0008-input-source-abstraction.md)

---

## 1. Why this is a first-class architectural concern

Qt 6 does expose what we need in the API: `QEventPoint::pressure()` (0–1),
`QInputDevice::Capability::{Pressure, XTilt, YTilt, TangentialPressure}`,
`QInputDevice::DeviceType::{Stylus, Airbrush}`, per-point `timestamp()` and
smoothed `velocity()`. The risk is not the API — it is the **Android platform
plugin** translating `MotionEvent`s into those events:

- Historically, Qt on Android did not deliver stylus pressure/tilt correctly.
  Krita carried Qt patches ("Android: Properly handle tablet events") to fix
  hover, press and pressure, and QTBUG-38379 covers batched historical
  coordinates being mishandled on stylus input.
- Android batches motion samples and exposes older ones through
  `getHistoricalX/Y/Pressure/AxisValue`. If a translation layer ignores
  historical samples, a fast stroke loses points — and fast strokes are
  exactly where drawing quality is judged.
- Android cancels palm contact by sending `ACTION_CANCEL` /
  `FLAG_CANCELED`, and only the app can decide how to treat a second touch
  while a stylus is drawing.

Any of these failing silently would poison every brush we build on top. So we
do not *assume*; we build one seam and measure.

## 2. The seam

```
Android MotionEvent ─┐
                     ├─► IInputSource ─► InputSample stream ─► koma-paint
Qt PointerEvent ─────┘      (one active)                        (stabilise,
                                                                 reconstruct,
                                                                 evaluate)
```

```cpp
namespace koma::input {

struct InputSourceInfo {
    enum class Kind { Finger, Stylus, Eraser, Unknown } kind;
    bool hasPressure, hasTilt, hasOrientation, hasHover;
    double minPressure, maxPressure;   // some panels report >1.0
    int reportedSampleRateHz;          // 0 if unknown
};

struct InputSample {
    double  x, y;            // logical document-independent view coords
    float   pressure;        // normalised 0..1 after calibration
    float   tiltX, tiltY;    // degrees, 0 if unsupported
    std::int64_t timestampNs;
    std::uint32_t sequence;  // monotonic, gaps are a bug we can detect
};

class IInputSource {
public:
    virtual ~IInputSource() = default;
    virtual InputSourceInfo info() const = 0;
    virtual void beginCapture(Listener&) = 0;   // stroke start
    virtual void endCapture() = 0;
    virtual void setPalmRejectionPolicy(PalmPolicy) = 0;  // see §4
};

} // namespace koma::input
```

Everything above the seam is testable with synthetic sample streams, including
the nasty cases (pressure spike to 1.0 then 0, duplicate timestamps,
out-of-order corrections, cancel mid-stroke).

## 3. Implementation A — Qt Pointer Events (default)

- `KomaCanvasItem` accepts `QPointerEvent`s, filters by
  `device()->type()` and capabilities, and forwards accepted points.
- Fine-grained detail comes from `QQuickItem::event()` (full `QEventPoint`
  list) rather than QML `MultiPointTouchArea`, so we keep every point and
  every timestamp.
- Mouse-emulation events are rejected when the originating device is a
  stylus/touch, using `device()->type()` rather than guessing from event type
  (the documented Qt 6 way to tell where an event really came from).
- `QEventPoint::velocity()` is available; we use it only for optional
  speed-sensitive brush response, never as a substitute for samples.
- Gains: zero native code, identical behaviour on desktop, simplest to
  maintain.
- Known gaps to verify: historical-sample delivery, tilt availability,
  pressure normalisation on panels reporting >1.0, palm cancellation
  semantics, hover.

## 4. Palm rejection policy (application-level, both implementations)

Android's system-level rejection is not sufficient for drawing. Our policy,
applied in the input source, not in the brush engine:

| Situation | Behaviour (default) | User setting |
|---|---|---|
| Stylus drawing, finger touches | finger ignored for the duration of the stylus stroke | "Stylus only" toggle |
| Finger drawing, second finger touches | second point ignored unless a two-finger gesture is recognised in the first 80 ms | "Two-finger pan/zoom always" |
| Touch arrives before stylus contact | accepted as a stroke only if no stylus contact follows within 120 ms **and** the touch has no stylus-like pressure profile | — |
| `ACTION_CANCEL` mid-stroke | stroke is discarded, undo history untouched, no partial commit | — |
| Hover (`hasHover`) | shows brush cursor, never draws | "Show cursor on hover" |

Rejection is a *policy layer*, deliberately separate from brush behaviour, so
a rejected sample never becomes a jagged stroke segment.

## 5. Implementation B — native MotionEvent source (if G1 demands it)

- Obtain the `ANativeWindow`/Activity through Qt's public Android
  integration; attach a touch listener that forwards `MotionEvent`s (with
  historical samples) into C++ over JNI in one batch per frame.
- Decode tool type (`TOOL_TYPE_STYLUS/FINGER/ERASER`), pressure, tilt,
  orientation, button state, historical coordinates and timestamps.
- Feed the same `IInputSample` stream, so the core is unchanged.
- Enabled per-device by a capability probe, or globally if Qt proves lossy
  everywhere; the preference is stored next to other input settings.
- Cost: native code in `koma-platform-android`, an extra JNI hop per frame
  (batched, not per sample), and lifecycle care. Acceptable for the gain.

**Only one source is active at a time**, chosen at startup and stated in the
diagnostics screen. Two sources feeding the canvas would double-draw strokes
— a bug class we exclude by construction.

## 6. Sample-preservation rules (both implementations)

1. **No downsampling before the core.** Sampling is the core's decision
   (`koma-paint`), based on the stroke profile; the source delivers
   everything it received.
2. **Timestamps are preserved**, not regenerated. Stabilisation and spacing
   use real time deltas, so a 240 Hz stylus and a 120 Hz finger behave
   identically in the maths.
3. **Ordering is guaranteed, duplicates are dropped by identity** (timestamp +
   sequence), not by position equality (a stationary pen still legitimately
   produces samples).
4. **Pressure is normalised once**, at the boundary, with per-device
   calibration stored in preferences (not in the document — panels differ
   per device, documents must not).
5. **A sample may never be silently discarded** without incrementing a
   counter in `RenderStats`/`InputStats`. Silent loss is untestable loss.

## 7. Stabilisation: honest, visible, optional

- Stabilisation is an EMA over reconstructed points with a user value 0–100.
- 0 = no smoothing at all (raw path, immediate).
- The value is part of the stroke's recorded metadata, so replay and
  golden-image tests reproduce exactly what the artist saw.
- It is applied **after** sampling and **before** tip generation, and it never
  replaces dropped samples: a stabiliser that interpolates over missing input
  is hiding a bug, and the Charter forbids exactly that.

## 8. Gate G1 — how this is proven

**Hardware:** Redmi Pad SE (reference), plus at least one active-stylus tablet
(e.g. Samsung S-Pen device) and one passive-stylus/plain-touch device.

**Procedure (scripted, repeatable, recorded):**

1. **Capability probe** — enumerate devices and capabilities; log
   `QInputDevice` type/flags and whether pressure/tilt are non-zero during a
   real stroke.
2. **Sample-rate test** — draw a calibrated fast diagonal at three speeds;
   compare samples received vs. samples Android reports (via the native source
   in parallel, read-only) → percentage retained.
3. **Historical-sample test** — same strokes; count samples whose timestamps
   predate the delivery frame → are they present?
4. **Pressure fidelity** — ramp test: slow ramp 0→100 %→0; check monotonic
   response and no clipping/step artefacts on each device.
5. **Tilt fidelity** — 0°, 30°, 60°; check axis and sign consistency across
   devices.
6. **Palm test** — 30 scripted strokes with a palm resting on the screen;
   count false strokes (target: 0) and dropped real strokes (target: 0).
7. **Cancel test** — force `ACTION_CANCEL` (e.g. by a system gesture); verify
   no partial stroke is committed and undo state is clean.
8. **Latency** — sample timestamp → committed pixel timestamp; feeds G2.

**Pass rule:** pass on ≥2 of 3 devices with Qt source alone → ship Qt source
only. Fail → ship native source; Qt path kept for desktop. Fail on both →
re-open the stack decision (`01` §6).

## 9. Desktop and future platforms

The same seam covers desktop Wacom/Huion/XP-Pen tablets (Qt `QTabletEvent`
with pressure/tilt on Windows and macOS) and Windows Ink. Windows/macOS input
is Implementation A; no creative logic changes. Where a desktop driver
provides better data than Qt, a `koma-platform-win` source can be added
later without touching the core — which is the whole point of the seam.

## 10. What we are not doing

- Not relying on Android motion prediction for the committed path (it may
  reduce perceived latency, but predicted points must never enter the
  document; at most they may extend the *preview*). Treated as an experiment
  after G1, never a requirement.
- Not hiding input problems behind heavier smoothing.
- Not inventing a proprietary stylus protocol; system events only.
