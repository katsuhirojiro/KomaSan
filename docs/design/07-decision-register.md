# Decision register — the eight open decisions, closed

**Status:** closed. This supersedes §8 of `06-report.md` as the record of what was open; the
report keeps the history of *why* each question existed.

Every entry has the same five parts, as the review requires: the problem, the selected
behaviour, why it suits Koma-San, what it costs to implement, and how it is accepted.

Three decisions (D-1, D-3, D-7) were given by the product owner and are recorded here as
binding. D-2, D-4, D-5, D-6 and D-8 were resolved from the established philosophy:
*the canvas is the centre; a drawing exists because a stroke happened; one document, one
history; nothing is silently overwritten; anything an artist can do by gesture can also be
done by a button.*

---

## D-1 — Does a finger draw?

**Problem.** On a tablet the stylus is the pen and the finger is the hand. But on a phone
there is no stylus at all, and a drawing app that refuses a finger is unusable there. The
first design draft resolved this by "finger draws only if no stylus has been seen this
session", which would permanently disable finger drawing once a pen was detected.

**Selected behaviour (binding).** Finger drawing is supported whenever no stylus is active.
A stylus in proximity switches the finger channel to navigation and UI for the duration of
its presence (plus the existing 500 ms tail); when the stylus leaves, the finger channel
returns to drawing without any user action. Recognised multi-touch gestures (two-finger
pan, pinch, undo/redo taps) take precedence over drawing at all times. A preference —
`Preference → Touch drawing: automatic / never / always` — lets the artist pin the
behaviour; `automatic` is the default and is the rule above.

**Why.** It keeps the phone usable, keeps the pen authoritative while it is in the hand,
and never puts the app in a state the artist cannot get out of without a settings visit.

**Consequences.** `CanvasInputArea` already knows `stylusInProximity` and the 500 ms tail;
the change is to expose the *mode* (drawing vs navigating) as a property the controller
reads per sample, instead of the current blunt "cancels strokes on a second point". The
setting is per user (`QSettings`), never in the document. The diagnostics panel shows the
resolved mode so a reviewer can see which rule was in force.

**Acceptance.** (a) With a stylus never seen, a finger stroke draws and the document gains
one stroke. (b) A tablet event sets the mode to navigation and a finger drag then pans
without leaving a stroke. (c) 600 ms after the last stylus event a finger stroke draws
again. (d) `Touch drawing: never` refuses finger ink and counts the refusal; `always`
allows it even in proximity. (e) Two-finger gestures never draw, in every mode.

---

## D-2 — Stepping past the last drawing

**Problem.** `drawing ▶` at the last drawing: wrap to the first, or stop?

**Selected behaviour.** **Stop and say so.** The control disables at the ends of the play
range, and the bar reads `last drawing`. Wrapping is offered as an explicit control
(`⋯ → Loop drawings` toggle, default off) that changes the *behaviour of the same buttons*
only while it is on, and the buttons then read `drawing 3 ▶ (loops)`.

**Why.** Animation review is cyclic and editing is not. A silent wrap during an edit means
"next drawing" quietly becomes "first drawing", which is how a frame gets drawn in the
wrong place. Off by default; available when the artist is genuinely flipping.

**Consequences.** Two extra states in the bar; the play range comes from the sheet
(`setPlayRange` already exists). No document change.

**Acceptance.** At the last drawing with loop off, the control is disabled and the frame
does not move; with loop on it wraps to the first drawing of the range and the notice names
the wrap.

---

## D-3 — Extending an exposure into occupied frames

**Problem.** Dragging a hold's edge past frames that already hold other drawings. Refusing
is safe but rigid; rippling is what animators expect from a level extender but rewrites
timing nobody asked to change.

**Selected behaviour (binding).** **Refuse by default, never overwrite silently.** The
extension is validated *before* anything is written; the refusal names the first occupied
frame and its drawing (`Frame 14 holds drawing 6 — nothing was changed`), and offers
`Cancel` or `Insert 2 frames instead`. The second option is the explicit, separate,
undoable insert — the ripple is never automatic, and a ripple that does happen is a second
edit with its own label.

**Why.** It protects someone else's timing, keeps every extension undoable as one step, and
still gives the artist the move they probably wanted in one tap. It also makes the two
doors (menu and drag, D-6/D-7 of the design) trivially provable as identical: both call the
same validating operation.

**Consequences.** `SheetController` gains one validating operation over
`koma::anim::extendHold` and the occupancy scan; the menu and the drag both call it. The
refusal is a transient notice plus a two-button confirm, not a modal that blocks the canvas.

**Acceptance.** Extending into a blank tail writes one hold and one undo step. Extending
into an occupied frame writes nothing, names the frame and drawing, and leaves the document
byte-identical to before. `Insert instead` produces an inserted-frames edit with a different
label.

---

## D-4 — Is two-finger rotate a gesture or a button?

**Problem.** Rotation by gesture is the one navigation gesture that fires accidentally
during a pinch, and an accidental 15° rotation mid-stroke is disorienting.

**Selected behaviour.** **Both, with rotation gated.** `Rotate 90°` and `Rotate −90°` are
buttons in the overflow. Two-finger rotation is available but **off by default**; when on,
it is continuous (not snapped), it needs a 12° dead zone before it starts, and it is
cancelled if either finger leaves. Pan and pinch are always on.

**Why.** Rotation is used constantly when drawing on a tablet and almost never by accident
*if* the dead zone exists. Snapping to 15° steps made it feel like a different app; the
button remains for the deliberate case and for accessibility.

**Consequences.** A rotation field in the gesture router with a dead zone and a cancel
path; a preference with three values (`off` / `continuous` / `buttons only`), default
`continuous`. No document change (view state only).

**Acceptance.** With rotation off, a two-finger twist pans/zooms and never rotates. With it
on, a twist below the dead zone does not rotate, a twist above it rotates continuously, and
lifting one finger during the twist restores the pre-gesture angle. The button rotates
exactly 90° and is undoable as a view action, i.e. not in the document history.

---

## D-5 — Does the stylus barrel button mean "temporary eraser"?

**Problem.** Proposed but hardware-dependent. A promise a device cannot keep looks like a
bug on that device.

**Selected behaviour.** **Yes, when the platform reports it, and the app says so.** While a
barrel button is held the current tool behaves as the eraser (same size, same opacity),
regardless of the selected tool, and the tool chip shows an `eraser` overlay. If the device
reports no barrel button (capability flag absent), nothing in the UI mentions it: the
feature is listed only in the diagnostics panel as `barrel: not reported`.

**Why.** The temporary eraser is the strongest pen convention there is, and gating it on the
capability mask means we never claim what we cannot see. This matches the existing rule for
pressure: "absence of a capability is not the absence of a value, it is the absence of a
claim".

**Consequences.** The barrel button arrives as a mouse/tablet event with a modifier; the
controller maps it to the eraser override it already has for the inverted end. Capability
string extended by one flag. No document change.

**Acceptance.** With a synthetic barrel-button event the eraser applies and the tool returns
after release; with a device that reports no barrel capability the diagnostics panel says
`not reported` and no UI hint appears.

---

## D-6 — Manga panel frames (a "frame divider") in scope?

**Problem.** A real manga workflow, but a page-level vector feature and therefore a
document-model change.

**Selected behaviour.** **Not in this phase, and named.** Panels are recorded as the next
document-model feature after the current sequence, with a sketched data shape (a page-level
`FrameSet` of vector rectangles with gutters, referenced by the template layer) so that the
UI built now does not have to be re-laid-out later: the template layer already renders
under the artwork and is already locked.

**Why.** The directive forbids restructuring the document model in this phase, and a panel
feature that guesses at the shape would be the one change that invalidates the "one
document, one history" guarantee.

**Consequences.** None now. The canvas must keep its "template layer renders beneath, and is
not the artwork" behaviour, which it already has, and the page manager keeps showing the
template per page.

**Acceptance.** No acceptance test in this phase; the deferred item is listed in the
readiness report with the dependency (`layout` work on the template layer) named.

---

## D-7 — Atomic drawing creation

**Problem.** The directive: the first real stroke on an empty animation frame must create
the drawing, register it, establish its exposure, create or associate its artwork page, and
commit as one undoable transaction. The design phase suspected this needed a history
contract change.

**Investigation (done, in this phase, before writing code).** `doc::Edit` already carries
everything required: `sheetBefore`/`sheetAfter` (serialised scenes), a whole `Page` payload,
`drawing`, `linkBefore`/`linkAfter` and an insertion `index`. `EditKind::DrawingCopy` is
*already* an atomic "new artwork page + registered drawing + exposure + link" edit, applied
and undone as one unit (`src/core/doc/history.cpp`). Creation is the same shape with a
blank page that then receives the stroke.

**Selected behaviour (binding).** **No second history system and no new machinery**: a new
edit kind `DrawingCreate`, handled by the same apply/undo path as `DrawingCopy`, carrying
the new page (already containing the stroke's ink), the two scene blobs and the link. It is
built at stroke *press* (so the stroke has a page to draw into) and pushed at stroke
*commit*; a cancelled stroke discards it and rolls the document back with no history entry.

**Why.** The architecture already proves the shape; reusing it keeps one history, one
document and one undo step. Building at press and committing at end is what makes a
cancelled stroke leave nothing behind — which the input layer already supports.

**Consequences.** One enum value and one `case` in `history.cpp`; `CanvasController` gains
`frame`, `animateLevel`, `animateDrawing` and a pending-creation slot; `newDrawingOnSheet`
remains as the explicit "new drawing in this column" action for the sheet and becomes
undoable by the same edit. Strokes on an *existing* drawing are unchanged (one `RasterTiles`
edit, as today).

**Acceptance.** On an empty animated frame, one stroke: exactly one history entry labelled
`New drawing`, one drawing registered, one artwork page created, one exposure written, and
the canvas showing that page. One undo: the frame is blank again, the page is gone, the
sheet registry no longer knows the drawing, and the document's page count returns to its
previous value. A cancelled stroke (second finger) changes nothing at all and adds no
history entry. A second stroke on the same frame does not create a second drawing.

---

## D-8 — Does the playhead advance after a committed stroke?

**Problem.** Auto-advance makes "animating quickly" feel fast; it also turns one mistaken
stroke into damage on the *next* frame.

**Selected behaviour.** **It does not advance by default.** After a committed stroke the
frame and drawing stay, and the bar shows `drawing 9 · just created`. An explicit
`⋯ → Next frame after each drawing` toggle (default off) enables advance-on-commit, and when
it is on the bar says so (`auto-advance on`) so the artist is never surprised.

**Why.** Koma-San's subject is deliberate timing: holds, exposures and drawings are edited
on purpose. The reference apps do not auto-advance either. The toggle gives the fast path
to the people who want it without making it the default for everyone else.

**Consequences.** One preference; one call site at the end of a committed stroke; the
"recently created" notice is needed anyway for D-7's feedback.

**Acceptance.** With auto-advance off, the frame is unchanged after a stroke. With it on,
the frame advances by one after the *committed* stroke (not after a cancelled one) and the
new frame reads `no drawing`.

---

## Summary

| ID | Decision | Selected | State |
| --- | --- | --- | --- |
| D-1 | finger drawing | draws unless a stylus is active; preference `automatic/never/always` | binding |
| D-2 | end of drawings | stop, say `last drawing`; explicit loop toggle | resolved |
| D-3 | occupied extension | refuse and name the frame; `Insert instead` is separate | binding |
| D-4 | rotate gesture | available, 12° dead zone, off in `buttons only` | resolved |
| D-5 | barrel button | temporary eraser *if reported*, silent otherwise | resolved |
| D-6 | manga panels | deferred, shape recorded, template layer stays the seam | resolved |
| D-7 | atomic creation | `DrawingCreate` edit, same path as `DrawingCopy` | binding |
| D-8 | auto-advance | off by default, explicit toggle | resolved |

Decisions that changed a previously written design document are reflected there: the finger
rule in `04-interaction-spec.md` §E.1–E.2, the refusal rule in §E.10 and
`03-animation-interactions.md` D.7, the playback/creation rules in §C.5 and D.1/D.3.
