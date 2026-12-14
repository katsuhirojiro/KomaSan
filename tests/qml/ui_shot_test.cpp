// Koma-San — interface shots.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// What this does: it opens the *real* window at the tablet's size, puts the real
// controllers behind it, makes a couple of marks so the canvas is not empty, and
// writes a PNG of each screen.
//
// Why it exists: a design that is only described is not a design that was built.
// These images are the evidence the interface can be compared with the approved
// mockups, and they are produced by the same code the APK runs — not by a drawing
// script that imitates it.
#include "canvas_controller.h"
#include "controller.h"
#include "sheet_rig.h"
#include "thumbnail_provider.h"

#include "brush_preview.h"
#include "canvas_input_area.h"
#include "canvas_item.h"

#include <QDir>
#include <QImage>
#include <QTemporaryDir>
#include <QtTest>
#include <qqml.h>

using koma::tests::SheetRig;
using koma::tests::itemNamed;
using koma::tests::pump;

namespace {

//! Where the shots go: `KOMA_SHOT_DIR` when it is set, else docs/design/shots, so a
//! run in the repository leaves the evidence where the design documents point at it.
QString shotsDirectory() {
    const QByteArray override = qgetenv("KOMA_SHOT_DIR");
    const QString path = override.isEmpty()
                             ? QDir::currentPath() + QStringLiteral("/docs/design/shots")
                             : QString::fromLocal8Bit(override);
    QDir dir(path);
    dir.mkpath(QStringLiteral("."));
    return dir.absolutePath();
}

void save(SheetRig& rig, const QString& path) {
    // The tablet, not the desktop default: the window is 1920 x 1200 so the shot can
    // be put beside the approved mockups without a mental scale factor.
    rig.view.resize(1920, 1200);
    pump(160);
    // Two frames: one to lay out, one to draw. A QML window that has never
    // rendered has never polished its delegates.
    (void)rig.view.grabWindow();
    pump(120);
    const QImage image = rig.view.grabWindow();
    QVERIFY(!image.isNull());
    QVERIFY(image.save(path));
    qInfo().noquote() << "shot:" << path << image.width() << image.height();
}

}  // namespace

class UiShotTest : public QObject {
    Q_OBJECT

private slots:
    void illustration();
    void animate();
    void xsheet();
    void pages();
};

//! The shell's own create path, so the shots show the application and not a view
//! of one component.
bool createProject(QObject* shell, int type, int width, int height, int dpi = 150,
                   int pages = 1, int fps = 24, int frames = 24, int levels = 1) {
    QVariantMap params;
    params.insert(QStringLiteral("type"), type);
    params.insert(QStringLiteral("width"), width);
    params.insert(QStringLiteral("height"), height);
    params.insert(QStringLiteral("dpi"), dpi);
    params.insert(QStringLiteral("pages"), pages);
    params.insert(QStringLiteral("fps"), fps);
    params.insert(QStringLiteral("frames"), frames);
    params.insert(QStringLiteral("levels"), levels);
    params.insert(QStringLiteral("template"), QString());
    return QMetaObject::invokeMethod(shell, "createProject", Q_ARG(QVariant, params));
}

//! Open the real application at the tablet's size, with a project in it.
bool openShell(SheetRig& rig) {
    // A private recovery journal per window: each case is a fresh application, and a
    // journal left by the *previous case* is exactly what the bar is for — it must not
    // appear in a shot of an application that has just been opened.
    static QList<QTemporaryDir*> journals;
    auto* journal = new QTemporaryDir();
    journals.append(journal);
    rig.canvas.setRecoveryDirectory(journal->filePath(QStringLiteral("recovery")));
    if (!rig.attach(QUrl(QStringLiteral("qrc:/AppShell.qml")))) return false;
    rig.view.resize(1920, 1200);
    pump(240);
    return true;
}

//! The editor inside the shell: the window that hosts the three workspaces.
QObject* editorOf(QObject* shell) {
    if (!shell) return nullptr;
    QObject* loader = shell->findChild<QObject*>(QStringLiteral("editorLoader"));
    if (!loader) return nullptr;
    return loader->property("item").value<QObject*>();
}

//! Put the application in front of one workspace, through the shell's own function —
//! the same door the View menu opens.
bool show(QObject* shell, int workspace) {
    if (!shell) return false;
    QMetaObject::invokeMethod(shell, "setWorkspace", Q_ARG(QVariant, workspace));
    pump(200);
    if (auto* controller = shell->property("controller").value<QObject*>())
        QMetaObject::invokeMethod(controller, "zoomToFit");
    pump(200);
    QObject* editor = editorOf(shell);
    return editor && editor->property("workspace").toInt() == workspace;
}

static void drawSomething(SheetRig& rig) {
    auto* root = rig.root();
    auto* canvasItem = itemNamed(root, QStringLiteral("canvasItem"));
    if (!canvasItem) return;
    const QPointF origin = canvasItem->mapToScene(QPointF(0, 0));
    const QPointF from = origin + QPointF(canvasItem->width() * 0.32, canvasItem->height() * 0.30);
    const QPointF to = origin + QPointF(canvasItem->width() * 0.66, canvasItem->height() * 0.62);
    QTest::mousePress(&rig.view, Qt::LeftButton, Qt::NoModifier, from.toPoint());
    pump(16);
    for (int i = 1; i <= 24; ++i) {
        const QPointF p = from + (to - from) * (i / 24.0)
                        + QPointF(0, qSin(i * 0.6) * 26);
        QTest::mouseMove(&rig.view, p.toPoint());
        pump(8);
    }
    QTest::mouseRelease(&rig.view, Qt::LeftButton, Qt::NoModifier, to.toPoint());
    pump(120);
}

void UiShotTest::illustration() {
    SheetRig rig;
    QVERIFY2(openShell(rig), qPrintable(rig.lastError));
    QVERIFY(createProject(rig.root(), 0, 1600, 1200));
    pump(320);
    drawSomething(rig);
    QVERIFY(show(rig.root(), 0));
    save(rig, shotsDirectory() + QStringLiteral("/01-illustration.png"));
}

void UiShotTest::animate() {
    SheetRig rig;
    QVERIFY2(openShell(rig), qPrintable(rig.lastError));
    QVERIFY(createProject(rig.root(), 2, 1600, 1200, 150, 1, 24, 36, 3));
    pump(320);
    rig.canvas.ensureAnimationForPage();
    pump(160);
    drawSomething(rig);
    QVERIFY(show(rig.root(), 2));
    QObject* editor = editorOf(rig.root());
    QVERIFY(editor);
    editor->setProperty("sheetOpen", false);
    pump(240);
    save(rig, shotsDirectory() + QStringLiteral("/02-animate.png"));
}

void UiShotTest::xsheet() {
    SheetRig rig;
    QVERIFY2(openShell(rig), qPrintable(rig.lastError));
    QVERIFY(createProject(rig.root(), 2, 1600, 1200, 150, 1, 24, 36, 3));
    pump(320);
    rig.canvas.ensureAnimationForPage();
    pump(160);
    drawSomething(rig);
    QVERIFY(show(rig.root(), 2));
    QObject* editor = editorOf(rig.root());
    QVERIFY(editor);
    editor->setProperty("sheetOpen", true);
    pump(320);
    save(rig, shotsDirectory() + QStringLiteral("/03-xsheet.png"));
}

void UiShotTest::pages() {
    SheetRig rig;
    QVERIFY2(openShell(rig), qPrintable(rig.lastError));
    QVERIFY(createProject(rig.root(), 1, 1600, 1200, 150, 4));
    pump(320);
    drawSomething(rig);
    rig.canvas.addPage();
    rig.canvas.addPage();
    QVERIFY(show(rig.root(), 1));
    QObject* editor = editorOf(rig.root());
    QVERIFY(editor);
    editor->setProperty("pageManagerOpen", true);
    pump(360);
    save(rig, shotsDirectory() + QStringLiteral("/04-pages.png"));
}

// The window is made of three C++ items; a suite that loaded it without them would
// report "module Koma is not installed" and photograph a blank rectangle.
int main(int argc, char** argv) {
    qmlRegisterType<koma::ui::CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
    QGuiApplication app(argc, argv);
    UiShotTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "ui_shot_test.moc"
