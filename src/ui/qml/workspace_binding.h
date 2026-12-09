// Koma-San — binding the X-sheet workspace to the canvas workspace.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The two controllers stay independent: `CanvasController` owns the document and
// its history, `SheetController` edits an X-sheet that lives inside that
// document. This header is the only place that knows about both, and it does one
// thing — whenever the canvas changes page or document, the sheet follows the
// page the artist is drawing, if that page has a sheet at all.
//
// It is a header with an inline function on purpose: `main.cpp` and the runtime
// tests must bind them the same way, and a difference between "how the app does
// it" and "how the test does it" is exactly how integration bugs hide.
#pragma once

#include "canvas_controller.h"
#include "controller.h"

#include <QObject>
#include <QQuickCloseEvent>
#include <QQuickWindow>

namespace koma::ui {

//! Re-bind `sheet` to `canvas`'s active page now and after every change.
//!
//! The page must already carry an X-sheet; the canvas gives a page one when the
//! artist enters the Animate workspace (`CanvasController::ensureAnimationForPage`,
//! one undoable step). A page without a sheet leaves the sheet controller
//! detached and showing an empty sheet, rather than quietly inventing document
//! structure behind the artist's back.
inline void followCanvasPage(SheetController& sheet, CanvasController& canvas) {
    const auto bind = [&sheet, &canvas]() {
        koma::doc::Page* page = canvas.activePage();
        if (!page) return;
        if (!page->scene) {
            sheet.detach();
            return;
        }
        // Re-attach on *every* change, not only when the page id changes: adding
        // a drawing appends a page to the document's page list, which can move the
        // scene in memory. `attach` re-binds without disturbing the frame or the
        // selection when it is the same page (docs 21 §3).
        sheet.attach(&canvas.document(), &canvas.history(), page->id, /*createIfMissing=*/false);
    };
    QObject::connect(&canvas, &CanvasController::documentChanged, &sheet, bind);
    bind();
}

//! Refuse to close the window while the document has unsaved changes.
//!
//! The guard lives here, next to the binding, because it needs both: the window
//! that is closing and the controller that knows whether anything would be lost.
//! It never *blocks* the artist: it ignores one close and asks the workspace to
//! show the Save / Discard / Cancel dialog.
inline void guardUnsavedWork(CanvasController& canvas, QQuickWindow& window) {
    QObject::connect(&window, &QQuickWindow::closing, &canvas,
                     [&canvas](QQuickCloseEvent* event) {
                         if (!canvas.dirty()) return;
                         event->ignore();
                         canvas.notifyCloseRequested();
                     });
}

}  // namespace koma::ui
