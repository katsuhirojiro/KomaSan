# KOMA-SAN — Mobile UX & Interaction Architecture: report

**Branch:** `arena/ecc71acc-komasan`
**Base:** `main` @ `91983c5` (`91983c5011b3507f3af8fb41f5df1e7dc2f9e4e4`)
**Code tree:** unchanged from `fafd0c7`, whose CI run `48502742221` was green (25 steps,
24 success, "Failure digest" correctly skipped). The design commits that follow touch only
`docs/design/**` and `tools/design/**`; the pipeline runs on them too and is green
(`48516344706` and its predecessors, same 25-step shape).
**Phase status:** design only. **No APK was produced. No product code was changed.**
The only additions are `docs/design/**` and `tools/design/make_wireframes.py`.

---

## 1. What this phase delivers

| §14 item | Where it is | Form |
| --- | --- | --- |
| Current UI audit | `00-current-ui-audit.md` | read from the tree at `fafd0c7`, file-and-line evidence |
| Reference analysis (ibisPaint X / Procreate) | `01-reference-analysis.md` | principles, adopt/avoid, six cited sources |
| Wireframes: Illustration, Storyboard, Animate, X-sheet | `02-wireframes.md` + `wireframes/*.png` | 9 generated PNGs, left- and right-handed, touch zones |
| Interaction diagrams (11 flows) | `03-animation-interactions.md` + 3 PNGs | state-tuple per flow, forbidden outcomes, engine mapping |
| Gesture and input specification | `04-interaction-spec.md` §E.1–E.3, E.7 | channels, vocabulary, precedence |
| Handedness | §C.3, §E.8 | what mirrors, what does not |
| Screen adaptation | §C.7, §E.9 | four breakpoints, collapse rules |
| Component architecture | `05-implementation-plan.md` §F.1 | tree of 20 components, reuse/new split |
| Implementation sequence | §F.8 | ten steps, each independently shippable |
| Acceptance criteria | §11 below | twelve criteria, each testable |
| Unresolved product decisions | §8 below | eight decisions, flagged not invented |

## 2. The audit in five sentences

The core and the input layer are ahead of the interface: `CanvasInputArea` already separates
stylus, eraser, finger and mouse, captures pressure/tilt/rotation and rejects palms with
counters. The interface around it is a desktop inspector: 154 px of stacked bars plus a
300 px permanent side panel in Illustration, a brush *combo box* with six tool-mode buttons,
modifier-based selection and every size a literal pixel. Storyboard has **no canvas at all**
— it is a page manager — and the X-sheet is a *workspace* you must enter rather than a
surface you summon. Animation begins with a `+ Drawing` button that is not undoable, while
the playhead, drawing navigation and onion skin live only inside the sheet, and onion skin is
a row tint that the canvas never composites. Playback is finished in the bridge
(`togglePlayback`, timer, `playing`) and **no QML calls it**.

## 3. The three decisions that carry the design

1. **One canvas at the centre, and chrome that is smaller than the drawing.** Persistent
   chrome is a 64 dp top bar and, in Animate, a 96 dp bottom bar. Everything else is
   summoned (drawer/sheet/session) and dismissed. This is what makes the app mobile-first
   rather than a desktop drawing program compressed onto a tablet.
2. **A drawing exists because a stroke happened.** Navigating to an empty frame writes
   nothing; the first committed stroke creates drawing, artwork page and exposure in one
   undoable step. Frames, exposures, drawings and artwork stay four distinguishable things,
   and the identity line in the bar says which of them you are looking at.
3. **Exposure has two doors and one room.** Extending a hold by compact menu and by dragging
   a cell's edge call the same engine operation (`extendHold`), push the same single undo
   step, and are tested by comparing the resulting documents. Where the two would differ is
   defined as a bug, not a preference.

## 4. What is grounded in the existing engine (and therefore cheap)

* `koma::anim::extendHold(scene, txn, level, rowBegin, rowOldEnd, rowNewEnd)` already exists
  in `src/core/animation/xsheet/ops.h` — the exposure doors need controller plumbing, not
  engine work.
* `SheetController::togglePlayback/stopPlayback` and a `QTimer` already exist — playback
  needs a button.
* `onion_skin.h` already computes neighbour *drawings* from the exposure — the canvas needs
  to render them, not to decide them.
* `rows()/cells()/hitTest/geometry` are already virtualised — the sheet needs a new view,
  not a new model.
* `ensureAnimationForPage()` is already an undoable `SheetScene` edit.
* The thumbnail provider is measured at ~0.02 ms per fresh preview (docs 23 §D.3) — nothing
  in this design requires an async thumbnail pipeline.

## 5. What is known to be wrong here, and is not fixed by this document

* The sheet's per-step repaint: one `Canvas` with `Canvas.Immediate` repainting the whole
  viewport, measured at 12–22 ms of a 16.7 ms budget (docs 23 §D.4). §F.6 is the plan; it is
  not a claim.
* Android: a package skeleton and a CI job now exist and the job proves a real Gradle
  build (see `docs/architecture/24-android-build.md` for the run and its numbers). That is
  a *build* claim. Nothing here is a device, stylus or performance claim: input and frame
  timing on hardware remain unqualified.
* Tilt now has behaviour (brush parameter `tiltWidth`, constant-area chisel footprint) and
  is covered by rendered-output tests; **rotation** is still captured and unused.
* The sheet body now scrolls in both axes with cell interaction kept (drag on a cell moves
  an exposure, drag on the gutter scrolls; the view owns the pointer surface), and a frame
  step no longer rebuilds the window.

## 6. Scope compliance (§13)

| Restriction | Status |
| --- | --- |
| no engine rebuild | none proposed; §F.4 flags the only possible core touch and refuses to take it |
| no second document / history / duplicated artwork | every flow reuses `doc::Edit` and `doc::History`; "one drawing, three cells" is spelled out in D.6/D.7 |
| no cloud, subscription, accounts, production AI | nothing in the design uses them; the absence of an account is listed as an anti-pattern (B.4) |
| no enlarged X-sheet as a desktop port | the sheet is a summoned session with two densities (§C.6) |
| no oversized timeline | the animation bar is 96 dp with a 16 dp ribbon and no cells |
| no mandatory plus button | there is no `+ Drawing` anywhere in Animate (§C.5) |
| no large permanent panels | persistent chrome = 64 dp top + 96 dp bottom in Animate; the 300 px column becomes a drawer |
| no copying ibisPaint / Procreate | principles only, cited, with an explicit avoid-list (B.4) |
| no APK in the design phase | none built; no Android performance claim made anywhere |

## 7. Gates G1–G9, mapped

The directive's nine gates, restated as the checks this report is accountable to, with the
artifact that answers each. (If the reviewer's wording differs, the mapping is by subject —
audit, reference, wireframes, diagrams, spec, handedness, adaptation, architecture,
sequence.)

| Gate | Question | Answer in this workspace |
| --- | --- | --- |
| **G1** | Is the audit of the *real tree* and not of an earlier report? | `00-current-ui-audit.md`, every claim tied to a file, a line or a grep that was run this session; three findings contradict earlier reports (Storyboard has no canvas; playback exists but is unreachable; `newDrawingOnSheet` is not undoable) |
| **G2** | Is the reference analysis principles-only? | `01-reference-analysis.md` with six sources, an adopt table and a seven-row avoid table |
| **G3** | Are there real wireframes for Illustration, Storyboard and Animate, plus an expanded X-sheet? | `wireframes/illustration-rh.png`, `illustration-lh.png`, `illustration-panels.png`, `storyboard.png`, `animate.png`, `xsheet.png` |
| **G4** | Are frame, drawing, exposure and artwork kept distinct in every animation flow? | `03-animation-interactions.md` — state tuples per flow, plus `model-identity.png` and the control-to-identity table (D.12) |
| **G5** | Is input specified per channel, with conflicts decided? | §E.1 (five channels), §E.2 (vocabulary), §E.7 (precedence and nine concrete conflicts) |
| **G6** | Is handedness a reach change and not a second app? | §C.3 table, §E.8 rules, `illustration-lh.png` |
| **G7** | Is screen adaptation progressive collapse rather than scaling? | §C.7 four breakpoints + §E.9 six rules, including "collapse, never scale" |
| **G8** | Is there a component architecture and a sequence that does not rebuild the core? | §F.1 (20 components), §F.2 (reuse), §F.8 (ten steps), §F.4 (the single core question) |
| **G9** | Are unresolved product decisions flagged rather than invented? | §8 below, eight decisions, each with what depends on it |

## 8. Unresolved product decisions

Each of these materially changes how an artist works, so none is silently chosen. The design
above is written so that any of the alternatives is a local change.

**D-1 — Does a finger draw?** The spec says: finger draws only if no stylus has been seen
this session (E.0b). Alternative: finger never draws unless a "finger drawing" setting is on.
*Why it matters:* on a phone there is no stylus, so "never" makes the app unusable; on a
tablet "always" makes palm rejection a matter of hardware alone. Needs a product answer and
a device to test it on.

**D-2 — What happens at the end of the range when stepping to the next drawing?** Wrap to the
first drawing, or disable the control? *Why it matters:* animation review is cyclic (wrap is
kind), editing is not (a wrap hides "you are at the end").

**D-3 — Extending into occupied frames: refuse, or ripple?** This report specifies *refuse
and name the frame*. The alternative — push the following exposures later — is what many
animators expect from a level extender and destroys another artist's timing without asking.
*Why it matters:* it is the difference between a safe tool and a fast one, and it changes the
undo semantics of every extension.

**D-4 — Is two-finger rotate a gesture or a button?** The spec proposes rotate-in-15°-steps by
gesture *and* a rotate button. *Why it matters:* rotation is the gesture most likely to fire
accidentally while pinching, and an accidental 15° rotation mid-stroke is disorienting.

**D-5 — Does the stylus barrel button mean "temporary eraser"?** Proposed, not required;
depends on hardware reporting it. *Why it matters:* if it is promised and a device does not
report it, the app appears broken on that device.

**D-6 — Are manga panel frames (an ibisPaint-style frame divider) in scope?** Real workflow,
but a page-level vector feature and therefore a document-model change, which this phase
forbids. *Why it matters:* if it is in scope it belongs in the plan *before* the UI is built
around a canvas that assumes one page-sized drawing.

**D-7 — Can a single edit carry stroke + exposure + new page?** F.4: if `doc::Edit` cannot do
it atomically, a composite edit is a history-contract change and must be reviewed alone.
*Why it matters:* "first stroke creates the drawing" is the directive's central rule, and it
is either one undo step or a bug.

**D-8 — Does the playhead advance after a committed stroke?** The spec does not advance it
(an artist may redraw the same frame). Alternative: advance to the next blank frame after a
short idle, which is what "animating quickly" feels like to some. *Why it matters:* auto
advance turns one mistake into two frames of wrong timing.

## 9. What a review should look at first

1. `wireframes/animate.png` — does the Animate screen answer "where am I, what am I drawing,
   how long does it hold" in one line, without a sheet?
2. `03-animation-interactions.md` D.3 and D.6/D.7 — are the two rules (creation by stroke,
   one room for exposure) the product you want?
3. §8, decisions D-1 and D-3 — the two that most change day-to-day work.
4. `05-implementation-plan.md` §F.8 — the order, and whether step 5 may modify the history
   contract at all (D-7).

## 10. How to regenerate the wireframes

```sh
pip install pillow            # once, in any environment that is not CI
python3 tools/design/make_wireframes.py
```

The script writes all nine PNGs into `docs/design/wireframes/`. It is not part of the
product build and has no dependency on Qt. Changing a metric in the script and re-running is
the intended way to argue with the design.

## 11. Acceptance criteria

Each is testable without a device unless it says otherwise, and each becomes a test in the
sequence of §F.8.

| ID | Criterion |
| --- | --- |
| AC-1 | From Illustration, entering Animate on a page without a sheet pushes exactly one undoable edit and creates no drawing. Entering again pushes none. |
| AC-2 | Navigating to an empty frame — by ribbon, by `▶`, by tapping a sheet row — changes no document state and no history (verified by comparing serialised documents). |
| AC-3 | The first committed stroke on an empty frame in Animate creates drawing + artwork page + exposure as **one** undo step; one undo returns the frame to blank and removes the page. |
| AC-4 | A cancelled stroke (second finger, palm, lost pointer) on an empty frame creates nothing. |
| AC-5 | Frame navigation and drawing navigation are separate: with drawing 7 held over frames 12–14, `drawing 8 ▶` lands on frame 15, and `▶` from 12 lands on 13 reading `drawing 7 · hold 3 (frame 2 of 3)`. |
| AC-6 | Extending a hold by the compact menu and by dragging the cell edge produce **byte-identical serialised documents** and the **same** undo label. |
| AC-7 | An extension into occupied frames writes nothing and names the occupying frame and drawing. |
| AC-8 | Opening and closing the X-sheet leaves frame, drawing, zoom and scroll unchanged; playback is stopped when it opens. |
| AC-9 | Onion skin ghosts are computed from drawings, not rows: a three-frame hold produces one ghost, not three. |
| AC-10 | At left-handed settings, no persistent target lies in the drawing hand's zone, and the top bar's control positions are identical to right-handed (positions compared programmatically). |
| AC-11 | At the small-phone breakpoint, every interactive target is ≥ 48 dp and no region is scaled: the rail becomes a bottom strip, panels become full-screen. |
| AC-12 | Persistent chrome height ≤ 64 dp (top) + 96 dp (Animate bottom), asserted by a QML test that reads the components, not by inspection. |

## 12. Closing statement

This phase produced an audit of the tree as it is, a principles-only reading of two reference
products, nine generated wireframes covering all four required screens in both handednesses,
eleven interaction flows with the four animation identities kept apart, a gesture and input
specification with decided conflicts, a component architecture that reuses the engine, a
ten-step sequence, twelve acceptance criteria — and eight decisions left explicitly open.

Nothing was built, because the next instruction is to review the design first.
