// Koma-San — the shared runtime rig: one real Qt Quick window, offscreen.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Two runtime suites load the same application and need the same wiring: the
// canvas controller, the sheet controller bound to the canvas's document, the
// workflow bridge, the preview provider, and the guard that lets a close ask
// about unsaved work. The wiring lives here once so a change to it cannot make
// one suite pass and the other fail silently (docs 22, docs 23).
#pragma once

#include "canvas_controller.h"
#include "controller.h"
#include "thumbnail_provider.h"
#include "workspace_binding.h"
#include "workspace_bridge.h"

#include <QCoreApplication>
#include <QQuickItem>
#include <QQuickView>
#include <QString>
#include <QVariant>
#include <QtTest>

namespace koma::tests {

//! Wait `ms` and deliver everything the event loop has queued. Offscreen Qt
//! still needs the loop: layout, the scene graph and the QML bindings all run
//! through it.
inline void pump(int ms = 40) {
    QTest::qWait(ms);
    QCoreApplication::processEvents();
}

inline QQuickItem* itemNamed(QObject* root, const QString& name) {
    return root ? root->findChild<QQuickItem*>(name) : nullptr;
}

//! Switch workspace the way the approved interface does: the three views of one
//! document are chosen in the View menu, so there is no strip of tabs to click. The
//! *state* is the contract; the menu item is one of the doors to it.
inline bool showWorkspace(QObject* root, int index) {
    if (!root) return false;
    root->setProperty("workspace", index);
    if (index == 2 && root->property("controller").isValid()) {
        QObject* controller = root->property("controller").value<QObject*>();
        if (controller && !controller->property("pageHasAnimation").toBool()) {
            QMetaObject::invokeMethod(controller, "ensureAnimationForPage");
        }
    }
    QTest::qWait(120);
    return root->property("workspace").toInt() == index;
}

//! Open the side panel — the Layers door is in the Layer menu now, and the state it
//! sets is what the panel reads.
inline bool showSidePanel(QObject* root, bool open) {
    if (!root) return false;
    root->setProperty("sidePanelOpen", open);
    QTest::qWait(120);
    return root->property("sidePanelOpen").toBool() == open;
}

//! The application in one window, wired exactly as `src/ui/qml/main.cpp` wires
//! it, minus the command line.
struct SheetRig {
    koma::ui::CanvasController canvas;
    koma::ui::SheetController sheet;
    koma::ui::WorkspaceBridge bridge{canvas, sheet};
    koma::ui::ThumbnailProvider* provider = nullptr;
    //! Why the last load failed, if it did.
    QString lastError;
    koma::ui::GuardedQuickView view;

    bool open(int width = 1200, int height = 900) {
        if (!canvas.newIllustration(width, height)) return false;
        return attach();
    }

    //! Wire the window to the document the controller already holds. A benchmark
    //! builds its sheet *before* the window exists: the cost of filling the sheet
    //! is not the cost of scrolling it.
    //! `source` is what the window loads. The default is the drawing window; the
    //! shell test passes `qrc:/AppShell.qml` and gets the same wiring inside it.
    bool attach(const QUrl& source = QUrl(QStringLiteral("qrc:/IllustrationWindow.qml"))) {
        view.guard = &canvas;
        koma::ui::followCanvasPage(sheet, canvas);
        // Previews: the sheet asks the canvas for a drawing's revision and hands
        // the rendered pixels to the provider (docs 22 §3).
        sheet.setArtworkRevisionFn(
            [this](std::uint32_t pageId) { return canvas.pageArtworkRevision(pageId); });
        sheet.setThumbnailSink([this](const QString& key, int w, int h,
                                      const std::vector<std::uint8_t>& rgba) {
            if (provider) provider->publish(key, w, h, rgba);
        });
        provider = new koma::ui::ThumbnailProvider();  // the engine owns it from here on
        view.setResizeMode(QQuickView::SizeRootObjectToView);
        view.engine()->addImageProvider(QStringLiteral("koma-thumb"), provider);
        view.setInitialProperties(
            {{QStringLiteral("controller"), QVariant::fromValue<QObject*>(&canvas)},
             {QStringLiteral("sheet"), QVariant::fromValue<QObject*>(&sheet)},
             {QStringLiteral("bridge"), QVariant::fromValue<QObject*>(&bridge)}});
        view.setSource(source);
        if (view.status() != QQuickView::Ready) {
            // The reason, kept as text: a suite that only knew "the window did not
            // load" could not report why, and CI logs are not readable from here.
            for (const QQmlError& error : view.errors()) {
                lastError += error.toString() + QLatin1Char('\n');
                qWarning("%s", qPrintable(error.toString()));
            }
            return false;
        }
        view.resize(1200, 860);
        view.show();
        pump(150);
        return true;
    }

    QObject* root() { return view.rootObject(); }
    koma::ui::GuardedQuickView& window() { return view; }

    //! Put the window in the Animate workspace. The X-sheet is laid out only when
    //! it is visible: a hidden sheet has no height, no visible rows and therefore
    //! nothing to query — a benchmark that scrolls before this measures nothing.
    //! Put the window in Animate *and open the X-sheet*, which is now a session
    //! over the canvas (design D.8) rather than a permanent workspace column.
    bool showSheet() {
        QObject* r = root();
        if (r == nullptr) return false;
        if (r->property("workspace").toInt() != 2) {
            r->setProperty("workspace", 2);
            pump(180);
        }
        if (!r->property("sheetOpen").toBool()) {
            r->setProperty("sheetOpen", true);
            pump(240);
        }
        return true;
    }
};

}  // namespace koma::tests
