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
#include "workspace_binding.h"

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
    app.setApplicationName(illustration ? QStringLiteral("Koma-San Illustration")
                                       : QStringLiteral("Koma-San X-sheet"));

    if (!illustration && !controller.newDocument(4, 24, 2)) {
        qWarning("could not create the sample document");
        return 1;
    }

    QQuickView view;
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
        view.setInitialProperties({{QStringLiteral("controller"),
                                    QVariant::fromValue<QObject*>(&canvasController)},
                                   {QStringLiteral("sheet"),
                                    QVariant::fromValue<QObject*>(&controller)}});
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
