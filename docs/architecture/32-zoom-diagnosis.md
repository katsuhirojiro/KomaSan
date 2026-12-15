# 32 — The zoom failure: what is proven, what was changed, what is still unknown

This page replaces the audit reports. It records one thing: the state of the
defect that ends a session when the view is zoomed or rotated.

## 1. The build under test, frozen

| | |
|---|---|
| APK | https://github.com/katsuhirojiro/KomaSan/releases/download/qualification-latest/koma-san-qualification.apk |
| commit | `3bf3b84af6f4e4ac8932e4a47abf4de408fce23b` |
| bytes | 20 547 177 |
| sha256 | `08d77d141789e6334089a3527bc72311b78ec9aba14cbb79294d46f5118e9fb8` |
| run | [49564571540](https://github.com/katsuhirojiro/KomaSan/actions/runs/49564571540) |
| published | 2026-12-15T14:37:30Z |
| package | `org.komasan.app`, `versionCode=1`, `versionName=0.1`, minSdk 28, targetSdk 34, `arm64-v8a` only |
| signing | the committed qualification key, APK Signature Scheme v3 |

`versionCode` has never been bumped, so it cannot be used to tell builds apart.
The commit and the sha256 above are the only identity this build has. Verify with
`sha256sum koma-san-qualification.apk` before testing; if it does not match, the
file is a different build and nothing measured here applies to it.

The only commit after it, `4208d28`, changes one host test and re-renders the
screenshots; it changes no app source. The app code in the published APK is
therefore byte-for-byte the code at `4208d28`.

## 2. What is proven

Measured on this repository against the real engine — a Qt-free C++ probe driving
`Camera` → `Renderer` → `TileCache` → `Compositor` with 900 hostile gesture
events (pinch plus pan plus rotation) over artwork covering the whole page:

| | |
|---|---|
| worst frame preparation | 5.4 ms (total 6.8 ms for the run) |
| worst visible tiles in one frame | 475 |
| worst cache occupancy | 7.5 MB of a 48 MB budget |
| final camera | zoom 32.0, centre (816.2, 494.8), rotation 120.0°, viewport 960×600 |

The engine does not stall, does not exhaust the cache, and the camera does not
run away. Whatever ends the session is downstream of the compositor.

## 3. What the item then asks of the phone

`CanvasItem` is a `QQuickPaintedItem`. In Qt 6 its render target is always a
`QImage`, so `paint()` rasterises the whole item **in software** on the render
thread and the result is uploaded as one texture. At the tablet's 1920×1200 that
is 2.3 M destination pixels per frame, and the measurement above says a zoomed,
rotated frame asks `QPainter` to blit up to 475 tiles into it, each with a
rotated, smooth-sampled transform.

Two costs were avoidable and were being paid on every pinch event:

1. `onCameraChanged` called `update()` **and** `requestFrame()`, and
   `requestFrame()` calls `update()` itself after rebuilding the frame. One
   event could therefore rasterise and upload the full surface twice, the first
   time from a frame that was about to be thrown away.
2. Every one of those blits used smooth sampling, which is the most expensive
   filter `QPainter` offers, on a frame the artist sees for 16 ms while their
   fingers are moving.

Both are fixed in `3bf3b84`:

- `onCameraChanged` sets `m_viewMoving`, restarts a 180 ms single-shot settle
  timer and calls `requestFrame()`; it does not call `update()` any more.
- `requestFrame()` clears `smooth` while the view is moving.
- the settle timer fires 180 ms after the last camera change, clears the flag,
  rebuilds once and repaints once — so the sharp frame is produced when the
  fingers leave the glass, not 40 times while they are on it.
- `theViewIsDrawnCheaplyWhileItMoves` in `canvas_perf_test` holds the trade: a
  still view is smooth, a moving one is not, a settled one is sharp again.

This makes the per-event cost smaller. It is **not yet proven** that it is the
cause of the reported death; see §5.

## 4. What the next failure will say

The build now measures the failure instead of describing it.

- A **watchdog thread** (not the GUI thread) reads a heartbeat the GUI thread
  writes every half second. If the window stops answering while the process is
  still alive, it writes `stall <ms>` and later `resumed <ms>` to the session
  log. The report shown at the next launch then reads *"The last session stopped
  responding at 14:32 while: moving the view … (the window was unresponsive for
  4100 ms)"* instead of *"ended suddenly"*. **A freeze and a death are different
  defects and are no longer indistinguishable.**
- The camera note carries the numbers that decide the question: zoom, rotation,
  **resident memory** (read from `/proc/self/statm`, the number the Android
  low-memory killer looks at) and the **worst frame time** of the last 1.5 s:

  ```
  note 14:32:07 moving the view (zoom 140 %, rotation 12°, 320 MB, worst frame 84 ms)
  ```

  A 320 MB process with 84 ms frames is a different diagnosis from a 1.8 GB
  process with 900 ms frames, and a different diagnosis again from a process
  that dies with 200 MB and 8 ms frames.
- The native fault handler still writes `fatal <signal> <name>` plus a
  backtrace to `fault.log` before the process goes.

## 5. What is not known, stated plainly

**There is no Android device attached to this workspace, so the failure has not
been reproduced here.** A host test cannot clear an Android-only defect, and this
page does not claim it does. What is known is:

- the engine, the camera arithmetic and the cache are not the bottleneck (§2);
- the painting of the view is the most expensive thing the app does, by a wide
  margin, and zoom and rotation are the only gestures that trigger it at touch
  rate;
- the previous three builds all died at the same recorded phase — *"the canvas
  painted its first frame"* — which is the phase name the last `note` left
  behind, i.e. the process died **inside or immediately after a repaint.**

Whether that is a native crash in the GL driver under a large upload, an OOM
kill by the low-memory killer, or a Qt scene-graph fault cannot be decided from
here. The next build's log decides it in one run, because it now records which
of the three it was.

## 6. Capturing it on the device (60 seconds)

Connect the tablet, enable USB debugging, then:

```bash
adb logcat -c
adb logcat -v threadtime > koma-logcat.txt &     # leave it running
# reproduce: launch, open an illustration, draw, zoom, rotate
```

When it dies or freezes, stop logcat and collect the three files that decide it:

```bash
adb shell dumpsys dropbox --print data_app_crash   > koma-crash.txt
adb shell dumpsys dropbox --print data_app_anr     > koma-anr.txt
adb shell dumpsys dropbox --print SYSTEM_TOMBSTONE > koma-tombstone.txt
adb shell dumpsys meminfo org.komasan.app          > koma-meminfo.txt
```

- `data_app_crash` non-empty → the app **threw**; the Java stack names the line.
- `SYSTEM_TOMBSTONE` non-empty → **native crash**; the tombstone names the
  signal and the faulting frame. This is the one that would prove a driver or
  scene-graph fault.
- `data_app_anr` non-empty → **the app froze**; the trace shows which thread
  was where.
- none of the three, but the app disappeared → **the process was killed**;
  `koma-meminfo.txt` and the log's `lowmemorykiller` lines say whether it was
  memory.

Even without a cable, the app itself now answers "crash or freeze, and how big
was it": reopen it after the failure and read the sentence at the top of the
start screen, then send that sentence and the zoom percentage in it.
