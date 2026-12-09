// Koma-San — X-sheet workspace entry point.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The application shell is deliberately thin: the controller owns the engine and
// the QML file is the workspace. Nothing here holds document state.
#include "brush_preview.h"
#include "canvas_controller.h"
#include "canvas_input_area.h"
#include "canvas_item.h"
#include "controller.h"
#include "thumbnail_provider.h"
#include "workspace_binding.h"
#include "workspace_bridge.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickView>
#include <QTimer>
#include <QVariant>
#include <qqml.h>

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);

    // `--illustration` opens the drawing workspace; the X-sheet stays the default
    // so the existing smoke test keeps its meaning.
    const QStringList arguments = app.arguments();
    // `--storyboard N`: the same drawing workspace, opened on an N-page board, so
    // storyboard pages and illustration pages are the *same* document and the same
    // canvas rather than two features that look alike.
    const int storyboardIndex = arguments.indexOf(QStringLiteral("--storyboard"));
    const int storyboardPages = storyboardIndex >= 0 && storyboardIndex + 1 < arguments.size()
                                    ? arguments.at(storyboardIndex + 1).toInt()
                                    : 0;
    const bool illustration =
        arguments.contains(QStringLiteral("--illustration")) || storyboardPages > 1;

    qmlRegisterType<koma::ui::CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");

    koma::ui::SheetController controller;
    koma::ui::CanvasController canvasController;
    // The image provider is owned by the engine once registered (below), so it is
    // created before the engine exists but registered before the first QML load.
    auto* thumbnails = new koma::ui::ThumbnailProvider();
    app.setApplicationName(illustration ? QStringLiteral("Koma-San Illustration")
                                       : QStringLiteral("Koma-San X-sheet"));

    if (!illustration && !controller.newDocument(4, 24, 2)) {
        qWarning("could not create the sample document");
        return 1;
    }

    koma::ui::GuardedQuickView view;
    view.guard = &canvasController;  // no close without a decision about unsaved work
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    if (illustration) {
        const bool created = storyboardPages > 1
                                 ? canvasController.newStoryboard(storyboardPages, 1600, 1200)
                                 : canvasController.newIllustration(1600, 1200);
        if (!created) {
            qWarning("could not create the sample page");
            return 1;
        }
        // One document, two views of it: the sheet controller follows whichever
        // page the canvas is on, and holds no document of its own (docs 21).
        koma::ui::followCanvasPage(controller, canvasController);
        // Previews: the sheet asks the canvas when a drawing's artwork changed and
        // hands the rendered pixels to the provider. Neither controller learns
        // about the other's internals; the wiring is here, once.
        controller.setArtworkRevisionFn([&canvasController](std::uint32_t pageId) {
            return canvasController.pageArtworkRevision(pageId);
        });
        controller.setThumbnailSink([thumbnails](const QString& key, int width, int height,
                                                 const std::vector<std::uint8_t>& rgba) {
            thumbnails->publish(key, width, height, rgba);
        });
        static koma::ui::WorkspaceBridge bridge(canvasController, controller);
        view.engine()->addImageProvider(QStringLiteral("koma-thumb"), thumbnails);
        view.setInitialProperties({{QStringLiteral("controller"),
                                    QVariant::fromValue<QObject*>(&canvasController)},
                                   {QStringLiteral("sheet"),
                                    QVariant::fromValue<QObject*>(&controller)},
                                   {QStringLiteral("bridge"),
                                    QVariant::fromValue<QObject*>(&bridge)}});
        view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    } else {
        view.setInitialProperties({{QStringLiteral("sheet"),
                                    QVariant::fromValue<QObject*>(&controller)}});
        view.setSource(QUrl(QStringLiteral("qrc:/XSheetView.qml")));
    }
    if (view.status() != QQuickView::Ready) {
        for (const QQmlError& error : view.errors())
            qWarning("%s", qPrintable(error.toString()));
        return 2;
    }
    if (illustration && view.rootObject() != nullptr)
        // The workspace may only ask; the window decides. Closing is the shell's
        // job, which is why the dialog has no `Qt.quit()` of its own.
        QObject::connect(view.rootObject(), SIGNAL(closeAccepted()), &view, SLOT(close()));
    view.resize(illustration ? 1400 : 1280, illustration ? 900 : 800);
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
