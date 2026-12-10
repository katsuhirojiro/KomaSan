# 25. Crash recovery: the journal and what it refuses

Status: **implemented and tested** (host). Device behaviour is the same code, but no
device has been killed mid-stroke yet: that stays unqualified.

## 25.1 The problem, precisely

An artist draws for two hours on a tablet, the OS kills the process for memory, and the
work is gone because nothing was ever saved. Undo does not help: a history stack lives
in memory. The fix has to be something that survives a `SIGKILL` — no destructor, no
`aboutToQuit`, no flush at exit.

## 25.2 What was built

`koma::doc::RecoveryStore` (`src/core/doc/recovery.{h,cpp}`), a Qt-free journal:

```
"KMRC" | u16 version | u32 bodyLength | u32 crc32(body)
body = u64 sequence | i64 takenAtMs | u32 pathLength | path | .koma bytes
```

* **The document is the unit of consistency.** A snapshot is a whole `.koma` payload, so
  the container's own validation and CRC-32 do the checking. There is no incremental log
  to get out of step with the document, and no second history.
* **Atomic.** It is written to `<target>.recover.tmp` and renamed. A reader sees the old
  snapshot or the new one, never half of either; a leftover `.tmp` from an interrupted
  write is ignored by the start-up scan.
* **A bad document is never captured.** `capture()` encodes first; a state that fails
  validation is refused, so a broken in-memory edit cannot flatten the last good
  snapshot. This is asserted directly (the guard case in `recovery_test`).
* **A snapshot that cannot be read is never deleted.** A corrupt, truncated or
  foreign file stays on disk and is reported, because deleting the only copy of
  something you just failed to read is how work is lost twice.
* **Cheap enough to do while drawing:** one capture of a 43-drawing animation document
  measures **p50 1.01 ms, p95 1.07 ms** on the host. The controller throttles to one
  capture per 4 s and skips clean documents entirely, so a stroke never waits on it.

## 25.3 Where it hangs in the application

* `CanvasController` owns a store targeting
  `<AppDataLocation>/koma-session.koma`; every committed edit already emits
  `historyChanged`, which is the single place the journal hooks — including the atomic
  first-stroke transaction (D-7).
* `save()` discards the snapshot **after** the file was written; `load()` discards the
  journal of the document it replaced.
* `History::markDirty()` exists for one reason: recovered work is the artist's work and
  it is *not* in a `.koma` file, so the window must read it as unsaved and ask where to
  put it.
* The offer is a **bar**, not a dialog (`recoveryBar` with Recover/Discard): an artist
  who opened the app to start something new must not be blocked by a previous session.

## 25.4 Tests

`tests/unit/recovery_test.cpp` (Qt-free, 170 checks, run under ASan/UBSan locally with
zero reports): round trip by **byte identity** (`encodeDocument` of the restored document
equals the original), truncation refused, payload corruption refused, wrong magic
refused, discard, throttle behaviour, the invalid-document guard, an empty target, the
start-up scan ignoring `.tmp` leftovers, the full process-death round trip (ink, links,
hold identity, then save and reload the recovered document), the capture cost, a page
duplicate and an exposure edit surviving death, a save that fails leaving the snapshot
untouched, recovery attempted twice (the file is not consumed, which is what makes a crash
during recovery survivable), and an older snapshot in the same directory still restoring
while the newer is offered first.

`tests/qml/animate_draw_test.cpp` kills the *application*: the first stroke creates a
drawing through the D-7 transaction, the snapshot is taken, every object holding the
document is destroyed, and a fresh controller reads only what is on disk. The bar is
visible, Recover is clicked (through the real button), and the drawing number, the
exposure on frame 4, the artwork page name and its ink are all checked — then Save
removes the snapshot.

## 25.5 Limits, stated rather than implied

* Recovery is per-session: one journal file per application, not one per project. A
  second document replaces the first session's snapshot when it commits its own edit.
* The 4 s throttle means at most four seconds of work can be lost, not zero.
* Power loss on a device whose file system does not honour `rename` atomically could
  still produce a torn snapshot; the CRC turns that into a refusal rather than a
  corrupt document, which is the correct failure but is not the same as not losing it.
* No device has been killed mid-stroke: the process-death test destroys the objects in
  one process, which is the same code path but not the same kernel.
