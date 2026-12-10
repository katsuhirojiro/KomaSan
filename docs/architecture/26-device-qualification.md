# 26. Physical-device qualification: protocol, not results

Status: **pending**. No Android device is attached to this project's automation, so no
physical-device result exists and none is claimed. This document is the protocol an
operator runs, and the form their result goes into.

## 26.1 What is already proven, and what is not

| Claim | Evidence | Status |
| --- | --- | --- |
| The same C++/QML source configures and packages for Android | CI job `android-build`: `cmake --build --target apk` succeeds, `koma-san-qualification.apk`, 19,790,220 bytes, 66 native libraries | **Verified (build)** |
| The application runs, draws and navigates | desktop/offscreen runtime suites (17 targets) | **Verified (host)** |
| It runs on Android | nothing | **Not verified** |
| Pressure, tilt, palm rejection on a stylus | core + pipeline tests with synthetic samples | **Implemented, not physically qualified** |
| Frame timing on a tablet | nothing | **Not verified** |
| Battery/thermal behaviour over a session | nothing | **Not verified** |

## 26.2 The artifact

CI artifact `koma-san-qualification-apk` (30-day retention on the workflow run) contains
`koma-san-qualification.apk`:

* package `org.komasan.app`, debug-signed, `arm64-v8a`, minSdk 28, targetSdk 34;
* build it from a commit you want to test: the artifact is per-run, so record the run id.

Install:

```
adb install -r koma-san-qualification.apk
adb shell pm list packages | grep komasan        # expect: package:org.komasan.app
```

## 26.3 Target device

Redmi Pad SE, 6 GB RAM (Android 13/14 depending on the unit). Record:

* device model and `adb shell getprop ro.product.model`
* `adb shell getprop ro.build.version.release` and `ro.build.fingerprint`
* the CI run id and commit the APK came from
* whether a stylus is in use and which one

## 26.4 The protocol

Run each step and write the observed result beside it. "Pass" means *observed*, not
*expected*.

### A. Launch and shell (must all pass before anything else)

1. Cold start from the launcher. Time to a drawable canvas, twice (second start).
2. No crash in `adb logcat` (`adb logcat -d | grep -i -E "fatal|koma"`).
3. Rotate to landscape and back: the layout reflows, the canvas is not clipped, no crash.
4. Switch to each of the three workspaces (Illustration / Storyboard / Animate) and back.

### B. Stylus drawing

5. Draw ten strokes with the pencil. Observe: line follows the stylus, no perceptible lag,
   pressure changes width (thin at the start of a stroke, thicker with pressure).
6. Tilt the stylus to ~50° while drawing with the sketch pencil: the mark gets *narrower
   across the lean and longer along it* while its weight stays comparable.
7. Same with the technical pen: the line must not change at all with tilt.
8. Marker and shading: broad, multiply-darkening; shading is visibly the lightest.
9. Ink pen: hard, dark, constant width regardless of pressure.
10. Eraser: removes existing ink, adds none.

### C. Palm rejection and finger input

11. Rest the palm on the screen and draw with the stylus: no stray strokes.
12. Lift the stylus (no contact) and draw with a finger: the stroke appears (D-1: finger
    drawing is always available when no stylus is active).
13. With the stylus *hovering*, a finger touch must not draw (stylus active).
14. Two-finger pinch/pan on the canvas: zoom and pan, no accidental stroke.

### D. Illustration workspace

15. Add, duplicate, rename, reorder, hide, lock a layer: the canvas changes accordingly.
16. Change layer opacity and confirm it visually.
17. Undo and redo a stroke, a layer change and a transform: each undoes as one step.
18. Vector: add a vector layer, draw with the vector pen, select the stroke, move/scale/
    rotate it with the vector bar, delete it. All undoable.
19. Zoom to fit, pan, rotate; the drawing stays crisp (raster tiles) and vectors stay smooth.
20. Left-handed switch: the inspector and transport move sides; the canvas keeps its size.

### E. Storyboard

21. Import a template image, generate 12 pages: every page shows the template, locked.
22. Draw differently on three pages; switch between them: each keeps its own artwork.
23. Reorder, duplicate and delete pages; undo once and confirm the order returns.
24. Save, close, reopen: template, artwork and page order intact.

### F. Animation

25. Enter Animate on a page with no sheet: a sheet appears (one undoable step).
26. Select an empty frame and draw one stroke: the drawing, its artwork page and the
    exposure are created together; the identity line names frame and drawing.
27. Extend the exposure from the menu *and* by dragging the cell edge in the X-sheet:
    both produce the same hold, no duplicated artwork.
28. Try to extend onto an occupied frame: refused with a message naming the frame; the
    sheet is unchanged.
29. Play: the playhead advances at the sheet's fps and holds are respected; Pause stops;
    leaving the workspace stops playback.
30. Open the X-sheet over the canvas: scroll vertically and horizontally, select a cell,
    drag an exposure, undo, close: the canvas is where you left it.

### G. Safety

31. Draw, let four seconds pass, force-stop the app (`adb shell am force-stop
    org.komasan.app`), relaunch: the recovery bar appears; Recover restores the artwork.
32. Save to a file, force-stop, relaunch: no recovery bar (the save cleared it).
33. Fill the storage or deny write access, then save: the save fails, the document stays
    dirty, the recovery snapshot is still there.

### H. Endurance

34. Draw and switch workspaces for 20 minutes. Record: `adb shell dumpsys meminfo
    org.komasan.app` at 1, 5, 15 and 20 minutes; no unbounded growth.
35. Open a 1,200-row sheet and scroll for a minute: no jank spike that makes the sheet
    unusable, and memory stays flat.

## 26.5 Where the result goes

Append a section to this file:

```
## Result — <date>, Redmi Pad SE (6 GB), Android <version>, build <fingerprint>
APK: run <id>, commit <sha>
A1..A4: pass/fail + observation
B5..B10: ...
```

with the raw numbers. A failure writes down what was seen, not what was intended: this
file is the only place device claims are allowed to live, and only with a run behind them.
