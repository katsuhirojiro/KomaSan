# 28. Redmi Pad SE qualification: the package, the protocol, and an empty result table

Status: **package prepared; no device evidence**. The package below exists, is hashed and is
downloadable from the named run. Not one row of the matrix in §28.6 has been run on hardware:
no Redmi Pad SE is attached to this project's automation, so every result cell reads
*not tested* and this document makes no device claim. It may say "qualified" only under the
rule in §28.10.

Companion documents: the protocol is [`26-device-qualification.md`](./26-device-qualification.md);
what the application is and which defects the runtime suites found is
[`27-application-shell-and-tool-rail.md`](./27-application-shell-and-tool-rail.md); what the
host suites already prove is [`../design/06-report.md`](../design/06-report.md) Part III.

## 28.1 What this phase is, and what it is not

This phase is a *physical* pass: the installed application, on the tablet, driven by a finger
and a stylus. It is not another host suite, and it is not a place to change behaviour. If the
device shows a defect, the defect is recorded here with its reproduction and fixed in a later
phase — with its own tests — not patched quietly to make a row turn green.

## 28.2 The package under test

Everything in this table was read from CI, not from memory.

| | |
| --- | --- |
| Package | `koma-san-qualification.apk` |
| Commit | `0ce42428026bccc32200dc86ffdf85098f0465bb` (branch `arena/ecc71acc-komasan`) |
| CI run | `48775720672` — `build-test` **success**, `android-build` **success** |
| Artifact | `koma-san-qualification-apk`, per-run, 30-day retention (this run: 16 832 042 bytes zipped) |
| APK size | **19 819 024 bytes** |
| APK SHA-256 | `dc35fa56770405e3601781abca68811164f658940823c87db5a6ffa421944f04` |
| Native libraries | 66 (`lib/arm64-v8a/*.so`) |
| ABI / SDK | `arm64-v8a`, minSdk 28, targetSdk 34, `org.komasan.app` |
| Signing | the committed qualification key, v1+v2+v3 (docs 29 §29.3) |
| Qt | 6.7.3 for Android (`android_arm64_v8a`), host 6.7.3 gcc_64 |

The hash is computed by the job that built the package, published beside the APK as a
`sha256sum -c` file, in `QUALIFY.txt`, and as a notice on the run — three independent places to
compare against, none of them this document. The numbers above describe the build the direct
download serves **as this section was written**; the release body and the `.sha256` file beside
the download are authoritative, because each green build replaces them. GitHub's own copy of
the asset hashed to `sha256:dc35fa56…4f04`, which is the third check that the link serves this
build.

**Which commit the application inside it is.** `git diff --stat dfb78ad 0ce4242` lists
`.github/workflows/xsheet-ci.yml`, `tools/qualify-device.sh` and documentation only — no file
under `src/`, `android/` or `CMakeLists.txt`. So the running code in this APK is commit
`dfb78ad`'s application (the commit that closed the shell phase), and the qualification and
documentation commits after it cannot change what runs. The hash identifies the build; the
commit identifies the code.

**Direct download on the tablet — no computer, no `adb`, no `gh`:**

```
https://github.com/katsuhirojiro/KomaSan/releases/download/qualification-latest/koma-san-qualification.apk
```

The short form
`https://github.com/katsuhirojiro/KomaSan/releases/latest/download/koma-san-qualification.apk`
resolves to the same file.

1. Open the link in the tablet's browser. The page is the release; the file is under *Assets*.
2. Tap **koma-san-qualification.apk**. If the browser warns that this type of file can harm
   the device, choose **Download anyway** — it is our own build, signed with the project's qualification key.
3. Open it from the download notification, or from **Files → Downloads**.
4. Android will ask to allow installing unknown apps for the browser (or Files). Allow it for
   that app, then tap **Install**. On HyperOS/Play Protect, choose **More details → Install
   anyway**.
5. Open **Koma-San** from the launcher. The project browser with *New project* should appear.

The release tag `qualification-latest` is replaced by each green build, so the page always
serves the newest green package; its body names that build's commit, run id, byte count and
sha256, and `koma-san-qualification.apk.sha256` sits beside the APK. The table above pins the
build this document was written against (run `48768769188`); a download whose hash differs is a
newer build of the same application code.

**Optional: over a cable.** A computer with `gh` and `adb` can do the same and verify first:

```
gh run download <run-id> -n koma-san-qualification-apk -D qualify
cd qualify
sha256sum -c koma-san-qualification.apk.sha256      # expect: OK
adb install -r koma-san-qualification.apk
```

The build job reads its own published release asset back after uploading and fails if the
downloadable bytes do not hash to the build's sha256 — so the link and the hash in this table
describe the same file, not two files that were supposed to be the same.

## 28.3 The device under test

Fill this in by copying what the device reports. With a computer,
`tools/qualify-device.sh identify` prints exactly these props (that is the optional path);
without one, **Settings → About tablet** gives the model, Android version and build number, and
**Settings → Storage** gives free space. Either way the values are copied, never typed from
memory.

| Field | `adb` | Value |
| --- | --- | --- |
| Model | `getprop ro.product.model` | *to be recorded* |
| Manufacturer | `getprop ro.product.manufacturer` | *to be recorded* |
| Android release | `getprop ro.build.version.release` | *to be recorded* |
| SDK level | `getprop ro.build.version.sdk` | *to be recorded* |
| Build fingerprint | `getprop ro.build.fingerprint` | *to be recorded* |
| RAM | `cat /proc/meminfo` | *expected class: 6 GB (`MemTotal` ≈ 5.6–5.9 GB)* |
| Display | `wm size`, `wm density` | *to be recorded* |
| Stylus | `dumpsys input` device names | *to be recorded (model, or "finger only")* |
| Free storage | `df /data` | *to be recorded* |

A qualification without this table filled is not a qualification: the same APK can behave
differently on another ROM build.

## 28.4 Rules of evidence

* **Pass means observed.** "It should work" is not a pass. A row is `pass` only after the
  steps were performed on the tablet and the observed behaviour is written down.
* **Three states only**: `pass`, `fail`, `not tested`. There is no "probably", no "looks fine
  from the code" and no `pass*`.
* **Measured and subjective are different columns.** Frame rate, memory, input latency and
  palm rejection *counts* are measured (numbers with the command that produced them).
  "Feels smooth", "the line follows well" is a subjective note and is labelled as one; it never
  substitutes for a measurement and never contradicts one.
* **Nothing is estimated.** No invented latency in milliseconds, no invented pressure curves,
  no invented frame numbers. If a thing cannot be measured with the tools at hand, it is
  recorded as observed-but-unmeasured and the row is honestly weaker for it.
* **Every failure gets a reproduction** (§28.9): numbered steps from a cold start, what
  appeared, what was expected, and the log excerpt. A failure without a reproduction is a
  complaint.
* **Logs and screenshots are evidence, not decoration.** Name each file after the row it
  belongs to (`A3-new-project-storyboard.png`, `E4-drag-exposure-hold.mp4`).

Collect while testing. A computer is optional: screenshots and screen recordings can be taken
on the tablet itself (power + volume down; the screen recorder in the quick settings), and those
are the evidence a browser-only tester needs. With a computer, the helper collects the rest:

```
tools/qualify-device.sh watch   qualify/<date>     # terminal 1: logcat, timestamped file
tools/qualify-device.sh memory  qualify/<date> 5   # terminal 2: meminfo every 5 min
tools/qualify-device.sh shot    qualify/<date> A3  # after each visual check
```

Rows whose third column expects logcat (`F5`, and the log excerpt in a failure block) are only
as good as the logs that exist: without a computer they may have to be marked `not tested` with
that reason, which is honest, rather than filled with a guess.

Keep the folder out of Git if it holds recordings; record its name in the report instead.

## 28.5 What the host already proves

These are not device results, and this phase does not re-derive them; they are what a device
result is compared against.

| Claim | Where it is proven |
| --- | --- |
| The shell, the menus and the project flow behave as specified, in a real window | `shell_test`, sixteen cases (docs 27 §27.10) |
| The three workspaces, the tool rail, the dials, the brush menu | same, plus docs 27 §27.5–§27.7 |
| Drawing, vector editing, the X-sheet window, recovery, workflow | the other 17 CTest targets, green in the same run |
| The package builds, is signed, is `arm64-v8a`, carries 66 native libraries | `android-build` in run 48768769188 |
| **It runs on Android at all** | **nothing — this is what the pass must establish first** |

## 28.6 The matrix

Every row starts `not tested`. `Actual` and `Evidence` are filled by the person holding the
tablet; `Steps` and `Expected` are fixed by this document and are not to be softened after a
failure. Steps assume the package is installed and the app was launched once.

### A. Application shell

| # | Item | Steps | Expected | Actual | Evidence |
| --- | --- | --- | --- | --- | --- |
| A1 | Launch and project browser | Cold start from the launcher; wait for the window; press the list of recent projects (empty or not) | The browser appears with *New project*, the recent list and the menus; no crash; second cold start is no slower to interactive | not tested | — |
| A2 | File menu | Open File; read each entry; close without choosing | New project, Open, Save, Save As, Close and the recent list are present and enabled/disabled as the state allows; the menu closes on an outside tap | not tested | — |
| A3 | New Project → Illustration | File → New project → Illustration; width 1200, height 900, dpi 150, pages 1 → Create | The settings screen shows only illustration fields (no frame rate, no template); the project opens in the canvas workspace with a blank page; the title bar names it | not tested | — |
| A4 | New Project → Storyboard | File → New project → Storyboard; 3 pages, template chosen, dpi 150 → Create | A template field is offered and a frame-rate field is not; the storyboard workspace shows three pages, each with the template | not tested | — |
| A5 | New Project → Animation | File → New project → Animation; fps 24, frames 60 → Create | Frame rate and range are offered, template and pages are not; the animation workspace shows an empty X-sheet of the given length | not tested | — |
| A6 | Switch workspaces | View → Illustration, then Storyboard, then Animate, then back to Illustration | Each workspace opens on the same project and page; the artwork drawn before switching is still there; the menu check mark follows | not tested | — |
| A7 | Save and reopen | Draw two strokes; File → Save As to a writable path; File → Close; File → Open the same file | The file is written; reopening restores the artwork, the page count and the project's kind, size and dpi | not tested | — |
| A8 | Close with unsaved work | Draw, then File → Close | A confirmation appears; Cancel keeps the project open with its strokes; Close discards and returns to the browser | not tested | — |

### B. Drawing interface

| # | Item | Steps | Expected | Actual | Evidence |
| --- | --- | --- | --- | --- | --- |
| B1 | Tool rail scrolling | On the canvas, swipe the rail upward with a finger until the last mode is reachable | The column scrolls smoothly; all eight brushes and six modes are reachable; no tool is clipped under the edge | not tested | — |
| B2 | Rail visibility | View → Hide tool rail; observe; View → Show tool rail | The column leaves and the page takes the width; the menu text flips; showing it restores the same width | not tested | — |
| B3 | Brush selection and identification | Tap the brush name at the top of the rail; choose *Marker*; look at the top of the rail | The name at the top reads the active brush before and after; the chosen brush's button is marked; the chosen brush is what draws next | not tested | — |
| B4 | Size adjustment | Press and hold the size dial of the rail; drag up 60 px, then down 120 px, then far up | Size doubles per 60 px up, halves per 60 px down, clamps at 0.5 px and 128 px; the readout shows the value while dragging; no stroke appears | not tested | — |
| B5 | Opacity adjustment | Press and hold the opacity dial; drag up and down through its range | Opacity follows the drag continuously, clamps at 0 % and 100 %, the readout follows, and the next stroke is visibly at the new opacity | not tested | — |
| B6 | Adjust, then draw immediately | After a size drag, without touching anything else, draw a stroke | The stroke is at the new size, first try, with no lost input and no stray mark from the dial gesture | not tested | — |
| B7 | All eight tools | Draw one stroke with each of Pencil, Sketch pencil, Ink pen, Technical pen, Marker, Shading, Eraser and Vector pen | Each produces its documented character (ink hard and constant, marker broad and multiplying, shading lightest, eraser removes only); the vector pen produces an editable stroke | not tested | — |
| B8 | Handedness | View → left-handed on; draw; switch off and draw | The rail and inspector change sides; the canvas keeps its size; drawing works identically in both layouts | not tested | — |

### C. Stylus and touch

Record the stylus model first (§28.3). If no stylus is available, C1, C2, C5, C6 and C7 are
`not tested` — not `pass`.

| # | Item | Steps | Expected | Actual | Evidence |
| --- | --- | --- | --- | --- | --- |
| C1 | Pressure response | With a pressure-sensitive stylus, draw a stroke starting light and pressing harder | Width follows pressure along the stroke; a constant-pressure stroke keeps constant width. Record what the tool's own readout says, if any; do not convert to grams | not tested | — |
| C2 | Tilt response | Tilt the stylus to ~50° with the sketch pencil, then with the technical pen | Sketch pencil narrows across the lean and lengthens along it at comparable weight; technical pen does not change with tilt | not tested | — |
| C3 | Finger drawing | No stylus active: draw with a finger | The stroke appears and commits like a stylus stroke | not tested | — |
| C4 | Finger navigation | Two-finger pinch and pan on the canvas; then single-finger drag with the select tool | Pinch zooms about the gesture centre, pan moves the view, a second finger during a single-finger stroke does not corrupt the stroke | not tested | — |
| C5 | Palm rejection | Rest the palm on the screen and draw with the stylus | Only the stylus marks the canvas; count and record any stray palm stroke (0 is the expected count) | not tested | — |
| C6 | Stylus/mouse suppression | With the stylus hovering, touch with a finger | The finger does not draw while the stylus is detected; lifting the stylus and touching again does draw | not tested | — |
| C7 | Preview and committed result | Draw a stroke slowly, then undo it | The stroke appears while the stylus is down and does not change shape on release; undo removes exactly that stroke | not tested | — |
| C8 | Input responsiveness | Draw a fast zigzag, then a slow circle; note any lag between pen and mark | The mark stays under the stylus at both speeds; any lag is written down as observed (with a recording) and, where possible, timed | not tested | — |

### D. Storyboard

| # | Item | Steps | Expected | Actual | Evidence |
| --- | --- | --- | --- | --- | --- |
| D1 | Multiple pages | New storyboard with 12 pages; page through them | Twelve pages exist, numbered, each blank or templated as configured | not tested | — |
| D2 | Repeating template | Create a storyboard with a template image; inspect several pages | The template repeats on every page, in the same position and scale; it is locked (not selectable as artwork) | not tested | — |
| D3 | Independent artwork | Draw a different mark on pages 1, 5 and 12 | Each page keeps its own mark; nothing bleeds between pages | not tested | — |
| D4 | Navigate, reorder, duplicate | Drag page 3 to slot 1; duplicate page 2; open both copies | The order changes as shown in the browser; the duplicate carries the artwork of its source and is independent of it afterwards | not tested | — |
| D5 | Delete and undo | Delete a page, then Edit → Undo | The page disappears and undo brings it back with its artwork | not tested | — |
| D6 | Save and reopen | Save; close; reopen | Page count, order and every page's artwork are intact; the template is still the template | not tested | — |

### E. Animation

| # | Item | Steps | Expected | Actual | Evidence |
| --- | --- | --- | --- | --- | --- |
| E1 | Draw on an empty frame | New animation; select an empty frame; draw one stroke | The stroke appears immediately on the canvas; the cell shows it without a manual refresh | not tested | — |
| E2 | Automatic drawing creation | After E1, open the X-sheet | A drawing was created with the stroke, the artwork page it lives on exists, and the exposure is placed on the frame that was drawn | not tested | — |
| E3 | Extend by menu | Select the cell; press the exposure-extend control; then again | Each press extends the hold by one frame; no duplicate artwork is created for a held frame | not tested | — |
| E4 | Extend by dragging | Drag the drawn cell's edge down one row and release | The hold extends to the row released over; the cell above shows a hold marker; the artwork count is unchanged | not tested | — |
| E5 | Open and navigate the X-sheet | Project → X-sheet; drag both scroll bars; tap a cell | The sheet opens over the canvas, scrolls in both axes, and a tap selects the cell it lands on | not tested | — |
| E6 | Add a column | Press the add-column control twice | Two columns appear, named and empty, each with its own cells | not tested | — |
| E7 | Remove a column | Select a column and remove it | The column and its references leave; the remaining drawing stays on its frames; the document is not left inconsistent | not tested | — |
| E8 | Vertical and horizontal scroll | With a 200-frame, 6-column sheet, scroll to the end of both axes and back | Reachable and responsive; row numbers and column headers stay aligned with their cells | not tested | — |
| E9 | Playback | Play; watch the playhead cross a hold; press Pause; leave the workspace while playing | The playhead advances at the sheet's fps, holds are respected, Pause stops in place, and leaving the workspace stops playback | not tested | — |
| E10 | Undo and redo | Draw, extend, add a column, then undo three times; redo three times | Each is one step, in reverse order, and redo restores each exactly | not tested | — |
| E11 | Save, reopen, recover | Save; close; reopen; then draw, wait four seconds, force-stop, relaunch | The document reopens with its sheet intact; the recovery bar offers the post-save work and Recover restores it | not tested | — |

### F. Performance and stability

Measure; do not estimate. `tools/qualify-device.sh memory` writes the samples.

| # | Item | Steps | Expected | Actual | Evidence |
| --- | --- | --- | --- | --- | --- |
| F1 | Extended session | 20 minutes of drawing and workspace switching, meminfo every 5 minutes | Total PSS stays in a plausible band with no unbounded growth; numbers recorded at 1, 5, 15 and 20 minutes | not tested | — |
| F2 | Large X-sheet | Open a 1 200-row sheet and scroll both axes for a minute | The sheet stays usable and memory stays flat; any stall over ~200 ms is recorded with its row range | not tested | — |
| F3 | Stutter and frame drops | During F1 and F2, watch for visible stutter; record it as events with what was happening | Either "no stutter observed" (subjective) or a list of events; where a recording exists, the frame numbers are counted from it | not tested | — |
| F4 | Input delay | Draw a fast circle; repeat 20 times; note any stroke that trails the pen | The mark stays under the pen; any trailing is recorded as observed, and as measured only if a recording can be stepped through | not tested | — |
| F5 | Crashes | During the whole pass, collect `tools/qualify-device.sh crash-report` after each group | No native crash, no ANR; any tombstone or ANR is attached with its group | not tested | — |
| F6 | Recovery after process death | Draw; wait four seconds; `am force-stop`; relaunch | The recovery bar appears, Recover restores the strokes, and Discard leaves the saved file untouched | not tested | — |
| F7 | Battery and thermal | Note the battery percentage before and after F1; note whether the tablet becomes warm | Recorded as numbers and an observation; this is the only row where "warm to the touch" is the measurement | not tested | — |

## 28.7 The three lists, as they stand

**Verified on physical hardware:** nothing. No row has been run.

**Failed on physical hardware:** nothing observed — no hardware has been observed.

**Not tested:** all 48 rows of §28.6 (A1–A8, B1–B8, C1–C8, D1–D6, E1–E11, F1–F7), plus the
device table in §28.3.

This section becomes three lists of substance only when someone fills the `Actual` column.

## 28.8 Known limitations carried into the pass

These are known *before* the tablet is picked up; a pass does not remove them.

| Limitation | Consequence for this pass |
| --- | --- |
| Only two window sizes are covered by the host suites (1200 × 860, 1000 × 520); the four-breakpoint audit is outstanding (docs 06 §II.5) | the tablet's own size and any split-screen/resize state are unqualified until A1–A8 are run at them |
| Pressure, tilt and palm behaviour are implemented and unit-tested with synthetic samples, never on glass (docs 20, docs 26) | C1, C2 and C5 are the first real evidence; treat any discrepancy as the pipeline's, and record it |
| The X-sheet view logs one binding-loop warning on its row repeater's model (docs 27 §27.11) | noise in logcat; it is not a failure by itself, but do not let it hide a real one |
| The storyboard template cannot yet be shown or hidden per page and cannot be unlocked (docs 06 §II, rows marked `X`) | D2 tests *repeat and lock*, not visibility and unlocking |
| The APK is signed with a public qualification key, not a distribution key (docs 29 §29.3) | install with `adb` or by tapping the download; expect the "unknown sources" prompt; not a Play-Store path |
| The package targets `arm64-v8a` only | a 32-bit-only device is out of scope by construction |

## 28.9 Failure record

One block per failure, appended below the matrix row that produced it:

```
### F-<n>: <one line, observable symptom>
Row: E4        Package: run 48768769188, sha256 b2b73abf…1ea9
Device: <model>, Android <release>, build <fingerprint>, <stylus or finger only>
Severity: blocker | major | minor | cosmetic
Steps (from app launch):
  1. ...
  2. ...
Expected: ...
Actual: ...
Reproduced: <n>/<n> attempts
Evidence: <screenshot/recording file>, logcat excerpt:
  <the lines, verbatim>
Subjective note (if any): ...
```

A failure whose steps cannot be repeated is recorded as unreproducible, with the attempt count
and the log; it is not closed by silence.

## 28.10 When this document may say "qualified"

Not before all of the following are true:

1. §28.3 is filled from the device itself, and the APK hash in the run matches the installed
   build (§28.2).
2. Every row in §28.6 has `pass`, `fail` or `not tested` in `Actual` — no blanks.
3. Every `fail` has a §28.9 block with numbered steps.
4. Every `not tested` row has a reason (no stylus, no second device, out of scope) that is not
   "ran out of time".
5. The three lists in §28.7 are rewritten from the matrix, not from memory.

Until then the honest sentence is the one at the top of this document: the package is ready,
the protocol is written, and nothing has been observed on hardware.
