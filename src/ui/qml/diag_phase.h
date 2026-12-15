// Koma-San — the phase meter: where each thread was when time stopped.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Why this exists: a freeze leaves no stack. There is no adb on the tablet, so a
// tombstone, an ANR trace and a `dumpsys` dump are all out of reach, and "it froze
// while I zoomed" is the entire report. What a freeze *can* leave is a name: each
// thread writes one string as it enters the part of the work it is doing, and a
// watchdog thread on a third thread writes down both strings when the window stops
// answering. "unresponsive for 4100 ms, gui=handling a camera change,
// render=blitting the tiles" is a diagnosis; "it froze" is not.
//
// Cost: one relaxed atomic store of a pointer to a string literal, at the entry to
// each phase. Nothing here allocates, locks, formats or calls into Qt, which is why
// it can be read from a signal handler as well as from the watchdog.
#ifndef KOMA_UI_DIAG_PHASE_H
#define KOMA_UI_DIAG_PHASE_H

#include <atomic>

namespace koma::ui::diag {

inline std::atomic<const char*>& guiSlot() {
    static std::atomic<const char*> slot{"waiting for input"};
    return slot;
}

inline std::atomic<const char*>& renderSlot() {
    static std::atomic<const char*> slot{"no frame on screen yet"};
    return slot;
}

inline const char* gui() { return guiSlot().load(std::memory_order_relaxed); }
inline const char* render() { return renderSlot().load(std::memory_order_relaxed); }

inline void setGui(const char* what) { guiSlot().store(what, std::memory_order_relaxed); }
inline void setRender(const char* what) { renderSlot().store(what, std::memory_order_relaxed); }

//! Marks a phase for as long as it is in scope, and puts the previous name back
//! afterwards - so a phase nested inside another one does not erase the outer name
//! when it ends. Pointers only: no allocation, no destruction of anything but an
//! enum-sized value.
struct GuiPhase {
    const char* previous;
    explicit GuiPhase(const char* what) : previous(gui()) { setGui(what); }
    ~GuiPhase() { setGui(previous); }
    GuiPhase(const GuiPhase&) = delete;
    GuiPhase& operator=(const GuiPhase&) = delete;
};

struct RenderPhase {
    const char* previous;
    explicit RenderPhase(const char* what) : previous(render()) { setRender(what); }
    ~RenderPhase() { setRender(previous); }
    RenderPhase(const RenderPhase&) = delete;
    RenderPhase& operator=(const RenderPhase&) = delete;
};

}  // namespace koma::ui::diag

#endif  // KOMA_UI_DIAG_PHASE_H
