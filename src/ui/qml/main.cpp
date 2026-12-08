// Koma-San — X-sheet workspace entry point.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The application shell is deliberately thin: the controller owns the engine and
// the QML file is the workspace. Nothing here holds document state.
#include "controller.h"

#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickView>
#include <QTimer>
#include <QVariant>

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Koma-San X-sheet"));

    // The controller is created before the view so it outlives it.
    koma::ui::SheetController controller;
    if (!controller.newDocument(4, 24, 2)) {
        qWarning("could not create the sample document");
        return 1;
    }

    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("sheet"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/XSheetView.qml")));
    if (view.status() != QQuickView::Ready) {
        for (const QQmlError& error : view.errors())
            qWarning("%s", qPrintable(error.toString()));
        return 2;
    }
    view.resize(1280, 800);
    view.show();

    // `--smoke-test N`: render, then quit after N ms with a success code. Used by
    // the CI job to prove the window, the QML and the bridge actually run.
    QStringList args = app.arguments();
    const int smoke = args.indexOf(QStringLiteral("--smoke-test"));
    if (smoke >= 0) {
        const int ms = (smoke + 1 < args.size()) ? args.at(smoke + 1).toInt() : 1500;
        QTimer::singleShot(ms > 0 ? ms : 1500, &app, &QGuiApplication::quit);
    }
    return app.exec();
}
