# 09 — Major Technical Risks and How They Are Tested

Each risk has: what would actually go wrong, how likely, how bad, the
mitigation built into the architecture, and **the test that proves the
mitigation works**. A risk with no test is an assumption, and assumptions are
how drawing apps end up feeling bad.

Scoring: **L**ikelihood / **I**mpact — H/M/L.

---

## R1 — Qt loses stylus samples or tilt on Android · L: M–H · I: H

**What goes wrong:** pressure arrives as a constant 1.0, tilt is always zero,
or fast strokes lose 30 % of their points because historical `MotionEvent`
samples are dropped. The app still "works", so nobody notices until artists
complain.

**Mitigation:** `IInputSource` seam with a Qt implementation and a native
`MotionEvent` implementation; capability probes; counters for discarded
samples; palm policy outside the brush engine (`06`).

**Test:** G1 procedure — sample-retention vs. native ground truth, pressure
ramp monotonicity, tilt axis/sign across 3 devices, palm/cancel scripts.
**Fails if** retention < 99 % on a device where the native source sees more
samples, or pressure is non-responsive.

**Escape route:** ship native source; core unchanged.

---

## R2 — The tiled QRhi canvas misses the latency budget · L: M · I: H

**What goes wrong:** composition + uploads + preview geometry exceed 45 ms
median on a modest GPU, especially when many layers are visible or the canvas
is large. Artists feel lag; no amount of brush tuning fixes it.

**Mitigation:** preview geometry decoupled from rasterisation; sparse tiles;
dirty rects; hard memory caps; budgets expressed before code (`02` §7);
`RenderStats` instrumentation from day one.

**Test:** `tools/bench` replaying recorded strokes at real rates on the
reference device; counters for upload bytes, raster time, composite time,
dropped frames; 240 fps camera verification of the headline number.
**Fails if** median > 45 ms or p95 > 70 ms at stabilisation 0.

**Escape route:** `QSGRenderNode` inline path (no extra pass), then GPU tip
shader; core/document/format unchanged.

---

## R3 — QRhi/`QGuiApplication` private-API churn · L: M · I: M

**What goes wrong:** a Qt minor upgrade changes QRhi semantics or a `QSGRenderNode`
detail; the renderer breaks during an otherwise routine upgrade.

**Mitigation:** Qt minor pinned per release; renderer behind `ICanvasRenderer`;
golden-image suite catches behavioural drift immediately; upgrade performed as
a scheduled task with a written result.

**Test:** nightly build against the next Qt minor (non-blocking) + blocking
golden-image run on the pinned version. **Fails if** an upgrade changes any
approved image without an explained cause.

---

## R4 — Licence route unresolved at release · L: M · I: H

**What goes wrong:** a closed-source build ships with LGPLv3 Qt without the
relinking/notice programme, or a GPL-only module (Canvas Painter) is linked by
accident. Either is a legal problem, not a technical one, and it can block a
store release after the product is finished.

**Mitigation:** G0 gate before beta; module allow-list enforced in CI; register
in `08`; About screen and notice files prepared early.

**Test:** CI licence check (linked Qt modules vs. allow-list) + a release
checklist item that names the route in use. **Fails the build** if an unlisted
module is linked.

---

## R5 — Save/recovery loses work · L: M · I: H

**What goes wrong:** Android kills the process during a save, or a partial
write leaves a corrupt container; the artist loses the session. This is the
single most damaging failure mode for trust.

**Mitigation:** temp-file + fsync + atomic rename; autosave on debounce *and*
on lifecycle suspend; explicit recovery prompt; per-entry CRC and partial-open
tolerance (`05` §5.4–5.5); no absolute paths.

**Test:** fault injection on device — SIGKILL mid-save, power-loss simulation,
truncated entry, read-only storage, full storage; then verify the original file
still opens and the autosave recovers the last edit. **Fails if** any scripted
case loses a committed stroke or leaves an unopenable file.

---

## R6 — Format churn forces rewrites · L: M · I: M

**What goes wrong:** the document schema changes three times during the first
year and every change touches every subsystem.

**Mitigation:** identities fixed now (`05` §1); binary stroke blobs versioned
separately from JSON; additive-change policy; migrations as pure tested
functions; unknown-field preservation; G5 freeze gate before beta.

**Test:** round-trip over fixture documents; migration fixtures per version;
"newer major is refused with a clear message" test.

---

## R7 — Animation model degrades into a timeline of images · L: M · I: H

**What goes wrong:** under schedule pressure, "just copy the drawing for that
frame" appears, drawings become frame-indexed, holds duplicate artwork,
substitution breaks onion skin.

**Mitigation:** the model has no `Drawing` per frame by construction; the only
way to put art on a frame is an exposure reference; the single `visibleAt()`
function is the only evaluator; tests assert that a 24-frame hold references
one drawing (`drawings().size() == 1`).

**Test:** exposure tests (hold, blank, substitute, hidden level, out-of-range),
plus a memory test proving a held drawing costs the same as a single-frame one.
**Fails if** extending a hold increases drawing count or stroke bytes.

---

## R8 — QML accumulates creative logic · L: H · I: M

**What goes wrong:** the X-sheet timing, page ordering or stroke smoothing
drifts into JavaScript. It then diverges from the C++ path, breaks tests, and
the two copies disagree.

**Mitigation:** hard module rule (`03` §4); models are `QAbstractItemModel`
from C++; playback clock in C++; PR review checklist; grep-based CI check for
document-mutating calls inside `src/ui/`.

**Test:** UI tests that drive the app only through controllers, plus a lint
that fails on `Qt.createQmlObject`, `XMLHttpRequest`, `Math.random` and file
APIs in QML.

---

## R9 — Memory blow-up on 6 GB devices · L: M · I: M

**What goes wrong:** tile cache + mipmaps + onion skin + playback ring +
thumbnails exceed the budget, Android kills the app or the system thrashes.

**Mitigation:** every cache has a hard cap and LRU eviction; tiles are a cache
over stroke records (eviction = re-rasterise, never data loss); budgets in
`02` §6; `RenderStats` exposes live counters.

**Test:** scripted 40-page + 3-scene session with allocation tracking; assert
peak RSS ≤ 400 MB and zero visual artefacts after eviction; run on the
reference device, not just the host.

---

## R10 — Android packaging/deployment surprises · L: M · I: M

**What goes wrong:** 16 KB page-size non-compliance, ABI/size bloat, Gradle/AGP
mismatch, missing NDK symbols from an NDK version mismatch, or a targetSdk
bump that requires new behaviour.

**Mitigation:** toolchain pinned to Qt's supported combination; NDK matched to
the Qt build; `qt_import_plugins` trimming; ABI split; G3 gate with an
internal-track upload; page-size verification script.

**Test:** signed AAB uploaded to internal testing on a clean CI runner; install
on 3 device families; `aapt`/`apkanalyzer` checks; page-size check script over
all shipped `.so` files.

---

## R11 — Desktop rewrite creeps in later · L: M · I: M

**What goes wrong:** Android-only assumptions (safe areas, back button,
single-window, touch-only input, app-private storage) leak into shared code,
and the Windows/macOS build becomes a port rather than a build.

**Mitigation:** core has no platform code; platform layer is an interface;
input seam handles stylus and mouse; QML has tablet and desktop shells from the
start (`04` §1); storage paths go through `IStorage`; no `#ifdef ANDROID` above
`src/platform`.

**Test:** a host desktop build runs the unit + render + integration suites and
launches the desktop shell in CI (headless). **Fails if** host build requires
Android code paths.

---

## R12 — Over-engineering · L: M · I: M

**What goes wrong:** plugin systems, async frameworks, ECS, job graphs,
multi-backend renderers — infrastructure with no demonstrated need, which the
brief explicitly forbids.

**Mitigation:** documented "what we are not building" list in `03` §7, `07` §9,
`02` §9; every infrastructure addition needs a Charter-I five-question answer
in the ADR.

**Test:** architecture review against the "deliberately absent" lists at each
milestone; PR template asks which complexity was added and why.

---

## Summary table

| Risk | L | I | Gate | Primary test |
|---|---|---|---|---|
| R1 stylus fidelity | M–H | H | G1 | sample retention vs native |
| R2 canvas latency | M | H | G2 | bench replay on device |
| R3 QRhi churn | M | M | — | nightly next-minor + golden images |
| R4 licence | M | H | G0 | CI module allow-list |
| R5 save/recovery | M | H | G4 | fault injection on device |
| R6 format churn | M | M | G5 | round-trip + migrations |
| R7 animation degeneration | M | H | — | exposure tests (size invariants) |
| R8 QML logic leak | H | M | — | lint + controller-only UI tests |
| R9 memory | M | M | G2 | 40-page scripted session |
| R10 packaging | M | M | G3 | signed AAB + page-size check |
| R11 desktop rewrite | M | M | — | host build in CI |
| R12 over-engineering | M | M | — | review against "absent" lists |
