# 32 — The zoom failure: what is proven, what was changed, what is still unknown

This page replaces the audit reports. It records one thing: the state of the
defect that ends a session when the view is zoomed or rotated.

## 1. The build under test, frozen

| | |
|---|---|
| APK | https://github.com/katsuhirojiro/KomaSan/releases/download/qualification-latest/koma-san-qualification.apk |
| commit | `ba1d3d38f7ad793a7e2bf363b6721df8ccd4898d` |
| bytes | 20 551 273 |
| sha256 | `61cf9243546679b4d87ad4e29f1c50f740e1b33318809a8986b723a857a90387` |
| run | [49629873104](https://github.com/katsuhirojiro/KomaSan/actions/runs/49629873104) |
| published | 2026-12-15T19:42:01Z |
| package | `org.komasan.app`, `versionCode=1`, `versionName=0.1`, minSdk 28, targetSdk 34, `arm64-v8a` only |
| signing | the committed qualification key, APK Signature Scheme v3 |

`versionCode` has never been bumped, so it cannot be used to tell builds apart.
The commit and the sha256 above are the only identity this build has. Verify with
`sha256sum koma-san-qualification.apk` before testing; if it does not match, the
file is a different build and nothing measured here applies to it.

This build carries both the repaint changes of `3bf3b84` and the in-app report of
`53a900c`. It is the first build that can describe its own failure without a cable.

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

## 6. Getting the evidence off the tablet, with no cable

There is **no adb** available for this tablet, so the application brings its own
report to the screen.

1. Install the APK above and use it until it fails.
2. Open the application again. The start screen shows a bar: *"The last session
   ended suddenly at 19:44 while: …"*.
3. Tap **Details**. A full-screen sheet shows everything the build recorded:
   the commit, the resident memory, the module table, then the raw lines.
4. Tap **Copy** and paste it into the conversation. That text is the whole
   diagnosis: it says whether the process **died** (`fatal 11 SIGSEGV` plus a
   backtrace) or **froze** (`stall 4100 gui=… render=…`), how much memory it was
   using, and which phase each thread was in.

What the lines mean:

| line | meaning |
|---|---|
| `build <commit> <time>` | which package wrote the file |
| `map 0x7f8c1a0000 …/libGLESv2_adreno.so` | where each library was loaded; subtract it from a backtrace address to get an offset that survives the next launch |
| `note 19:44:02 moving the view (zoom 140 %, rotation 12°, 320 MB, worst frame 84 ms)` | the last thing the application did, with the numbers that decide the diagnosis |
| `beat` | the event loop turned |
| `stall 4100 gui=… render=…` | the window stopped answering for 4.1 s, and where |
| `resumed 4100` | it came back — a freeze, not a death |
| `fatal 11 SIGSEGV` + `0x…` lines | the process died in native code; the addresses resolve against the `map` lines |
| `quit` | a clean exit — the session did **not** fail |

If the application cannot be reopened (it dies instantly), the bar will still be
there on the next launch: the file is written before the window exists.

With a cable, `adb` remains the deeper route — `dumpsys dropbox --print
SYSTEM_TOMBSTONE` and `data_app_anr` carry the system's own view. Without one,
the sheet above is what decides it.
