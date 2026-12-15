// Koma-San — application entry point.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One application: the window loads `AppShell.qml`, which owns the menu bar, the
// project browser and the drawing window that hosts Illustration, Storyboard and
// Animate. Nothing here holds document state — the controllers own the engine and
// the QML owns the screens.
//
// Command line (used by the tests and the smoke job, never by an artist):
//   --illustration           start with a 1600x1200 illustration project open
//   --storyboard N           start with an N-page storyboard project open
//   --animation F            start with an F-frame animation project at 24 fps
//   --open PATH              start with the project at PATH open
//   --sheet                  start the standalone X-sheet window (sheet work only)
//   --smoke-test MS          render, then quit after MS milliseconds with code 0
#include "brush_preview.h"
#include "canvas_controller.h"
#include "canvas_input_area.h"
#include "canvas_item.h"
#include "controller.h"
#include "thumbnail_provider.h"
#include "workspace_binding.h"
#include "workspace_bridge.h"
#include "session_log.h"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickView>
#include <QTimer>
#include <QVariant>
#include <qqml.h>

int main(int argc, char** argv) {
    // No `QSG_RENDER_LOOP` override any more. One was added after a tablet died while
    // painting, on the theory that the render thread's access to the document was the
    // cause; the next build did not change the sentence, so the theory was wrong and a
    // global environment override is a variable nobody needs. The reason it can go is
    // that the painting no longer touches the document at all: `CanvasItem` draws an
    // immutable frame built on the GUI thread (see canvas_item.h), which is correct on
    // either render loop and gives the platform back its own default.
    QGuiApplication app(argc, argv);

    const QStringList arguments = app.arguments();
    const auto intAfter = [&arguments](const QString& flag, int fallback) {
        const int index = arguments.indexOf(flag);
        if (index < 0 || index + 1 >= arguments.size()) return fallback;
        bool ok = false;
        const int value = arguments.at(index + 1).toInt(&ok);
        return ok ? value : fallback;
    };
    const auto stringAfter = [&arguments](const QString& flag) {
        const int index = arguments.indexOf(flag);
        return index >= 0 && index + 1 < arguments.size() ? arguments.at(index + 1) : QString();
    };

    const bool sheetOnly = arguments.contains(QStringLiteral("--sheet"));
    const bool illustration = arguments.contains(QStringLiteral("--illustration"));
    const int storyboardPages = intAfter(QStringLiteral("--storyboard"), 0);
    const int animationFrames = intAfter(QStringLiteral("--animation"), 0);
    const QString openPath = stringAfter(QStringLiteral("--open"));

    // The interface is set in Inter, shipped inside the package: the same metrics
    // on the emulator, on the tablet and on the desktop. The fallback is the
    // platform's own sans only if the resource is ever missing.
    for (const char* face : {":/fonts/Inter-Regular.ttf", ":/fonts/Inter-Medium.ttf",
                             ":/fonts/Inter-SemiBold.ttf", ":/fonts/Inter-Bold.ttf"})
        QFontDatabase::addApplicationFont(QString::fromLatin1(face));

    qmlRegisterType<koma::ui::CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");

    koma::ui::SheetController controller;
    koma::ui::CanvasController canvasController;
    // The session log outlives every object below it: its last line has to say the
    // application quit, or the next launch reports the previous one as a stall.
    static koma::ui::SessionLog sessionLog;
    qInfo("session log: %s", qPrintable(sessionLog.path()));
    // Before anything can crash: a signal or a terminated C++ exception now writes the
    // reason and a backtrace into the log, and Qt's own warnings are copied there too.
    // A report that says "it ended while painting" is a phase; a report that says
    // "SIGSEGV in koma::ui::CanvasItem::paint" is a defect with a name.
    koma::ui::SessionLog::installCrashHandler(sessionLog.path());
    qInfo("build: %s", qPrintable(sessionLog.buildId()));
    auto* thumbnails = new koma::ui::ThumbnailProvider();
    app.setApplicationName(QStringLiteral("Koma-San"));
    app.setApplicationVersion(QStringLiteral("0.1"));
    app.setOrganizationName(QStringLiteral("Koma-San"));

    // --- one project, if the command line asked for one ---------------------
    bool documentCreated = false;
    if (storyboardPages > 0) {
        documentCreated = canvasController.newStoryboard(storyboardPages, 1600, 1200);
    } else if (animationFrames > 0) {
        documentCreated = canvasController.newAnimationProject(1600, 1200, 24, animationFrames);
    } else if (illustration) {
        documentCreated = canvasController.newIllustration(1600, 1200);
    } else if (!openPath.isEmpty()) {
        documentCreated = canvasController.load(openPath);
    }
    if ((illustration || storyboardPages > 0 || animationFrames > 0 || !openPath.isEmpty()) &&
        !documentCreated) {
        qWarning("could not create the project asked for on the command line");
        return 1;
    }

    koma::ui::GuardedQuickView view;
    view.guard = &canvasController;  // no close without a decision about unsaved work
    view.setResizeMode(QQuickView::SizeRootObjectToView);

    if (sheetOnly) {
        if (!controller.newDocument(4, 24, 2)) {
            qWarning("could not create the sample document");
            return 1;
        }
        view.setInitialProperties({{QStringLiteral("sheet"),
                                    QVariant::fromValue<QObject*>(&controller)},
                                   {QStringLiteral("diag"),
                                    QVariant::fromValue<QObject*>(&sessionLog)}});
        view.setSource(QUrl(QStringLiteral("qrc:/XSheetView.qml")));
    } else {
        // The sheet follows whichever page the canvas is on, including after a new
        // project replaces the document (docs 21).
        koma::ui::followCanvasPage(controller, canvasController);
        // The preview pipeline, wired where both ends exist: the sheet renders the
        // drawing of an exposure, the canvas renders a page, and both hand the
        // pixels to the one image provider. Without these two lines the X-sheet's
        // cells have URLs that resolve to nothing — which is what they did until
        // this was installed here rather than only in the test rig.
        controller.setArtworkRevisionFn([&canvasController](std::uint32_t pageId) {
            return canvasController.pageArtworkRevision(pageId);
        });
        const auto publish = [thumbnails](const QString& key, int width, int height,
                                          const std::vector<std::uint8_t>& rgba) {
            thumbnails->publish(key, width, height, rgba);
        };
        controller.setThumbnailSink(publish);
        canvasController.setThumbnailSink(publish);
        static koma::ui::WorkspaceBridge bridge(canvasController, controller);
        // The last thing that happened, so a freeze on a tablet can name itself: the
        // next launch reads the file this session writes.
        view.engine()->addImageProvider(QStringLiteral("koma-thumb"), thumbnails);
        view.setInitialProperties(
            {{QStringLiteral("controller"), QVariant::fromValue<QObject*>(&canvasController)},
             {QStringLiteral("sheet"), QVariant::fromValue<QObject*>(&controller)},
             {QStringLiteral("bridge"), QVariant::fromValue<QObject*>(&bridge)},
             {QStringLiteral("diag"), QVariant::fromValue<QObject*>(&sessionLog)},
             {QStringLiteral("openEditorOnStart"), documentCreated}});
        view.setSource(QUrl(QStringLiteral("qrc:/AppShell.qml")));
    }
    if (view.status() != QQuickView::Ready) {
        for (const QQmlError& error : view.errors())
            qWarning("%s", qPrintable(error.toString()));
        return 2;
    }
    // The editor may only ask; the window decides. Closing is the shell's job, so
    // the dialog itself never quits the application.
    if (!sheetOnly && view.rootObject() != nullptr)
        QObject::connect(view.rootObject(), SIGNAL(windowCloseAccepted()), &view,
                         SLOT(close()));
    view.resize(1400, 900);
    sessionLog.note(QStringLiteral("window shown"));
    view.show();

    // `--smoke-test N`: render, then quit after N ms with a success code. Used by
    // the CI job to prove the window, the QML and the bridge actually run.
    const int smoke = arguments.indexOf(QStringLiteral("--smoke-test"));
    if (smoke >= 0) {
        const int ms = (smoke + 1 < arguments.size()) ? arguments.at(smoke + 1).toInt() : 1500;
        QTimer::singleShot(ms > 0 ? ms : 1500, &app, &QGuiApplication::quit);
    }
    return app.exec();
}
