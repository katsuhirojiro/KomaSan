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
    // The size is the caller's: 1920 x 1200 to sit beside the approved mockups, and
    // the tablet's own logical size to see what the artist actually meets.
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



//! The sheet an artist fills in before there is a project at all.
bool openNewProjectSheet(QObject* root) {
    if (!root) return false;
    QObject* browser = root->findChild<QObject*>(QStringLiteral("projectBrowser"));
    if (!browser) return false;
    if (!QMetaObject::invokeMethod(browser, "startNewProject")) return false;
    pump(240);
    return true;
}

//! Every piece of text must fit inside the box that holds it.
//!
//! The first build on the tablet was reported with labels spilling out of their
//! boxes, and no test was looking: the suites checked that a control existed and
//! that a tap reached it, never that the word inside it was still inside it. This
//! walks every visible text item in the running application and compares what the
//! text needs with what it was given.
QStringList overflowingText(QObject* root) {
    QStringList offenders;
    if (!root) return offenders;
    for (QQuickItem* item : root->findChildren<QQuickItem*>()) {
        const QVariant text = item->property("text");
        if (!text.isValid()) continue;
        const QString content = text.toString().trimmed();
        if (content.isEmpty()) continue;
        if (!item->isVisible() || item->width() <= 1.0 || item->height() <= 1.0) continue;
        const QVariant wrapValue = item->property("wrapMode");
        const QVariant elideValue = item->property("elide");
        const int wrap = wrapValue.isValid() ? wrapValue.toInt() : 0;   // Text.NoWrap
        const int elide = elideValue.isValid() ? elideValue.toInt() : 0; // ElideNone
        const double needed = item->property("implicitWidth").toDouble();
        const double neededHeight = item->property("implicitHeight").toDouble();
        const bool spillsSideways = needed > item->width() + 1.5 && wrap == 0 && elide == 0;
        const bool spillsDownwards = neededHeight > item->height() + 1.5 && wrap == 0;
        if (!spillsSideways && !spillsDownwards) continue;
        offenders << QStringLiteral("%1 \"%2\" needs %3x%4, has %5x%6")
                         .arg(item->objectName().isEmpty() ? QStringLiteral("<unnamed>")
                                                           : item->objectName(),
                              content.left(32))
                         .arg(needed, 0, 'f', 0).arg(neededHeight, 0, 'f', 0)
                         .arg(item->width(), 0, 'f', 0).arg(item->height(), 0, 'f', 0);
    }
    return offenders;
}

}  // namespace

class UiShotTest : public QObject {
    Q_OBJECT

private slots:
    void nothingOverflowsItsBox();
    void compact();
    void compactXsheet();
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
bool openShell(SheetRig& rig, int width = 1920, int height = 1200) {
    // A private recovery journal per window: each case is a fresh application, and a
    // journal left by the *previous case* is exactly what the bar is for — it must not
    // appear in a shot of an application that has just been opened.
    static QList<QTemporaryDir*> journals;
    auto* journal = new QTemporaryDir();
    journals.append(journal);
    rig.canvas.setRecoveryDirectory(journal->filePath(QStringLiteral("recovery")));
    if (!rig.attach(QUrl(QStringLiteral("qrc:/AppShell.qml")))) return false;
    rig.view.resize(width, height);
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


//! The tablet's own logical size, and the first question anyone asked of the built
//! application after the last APK: does the text still fit its boxes?
void UiShotTest::nothingOverflowsItsBox() {
    struct Size { int width; int height; };
    const QList<Size> sizes = {{1920, 1200}, {1280, 800}, {960, 600}};
    QStringList all;
    for (const Size& size : sizes) {
        SheetRig rig;
        QVERIFY2(openShell(rig, size.width, size.height), qPrintable(rig.lastError));
        // The browser, then the sheet that creates a project, then the workspace it
        // opens: the artist meets all three before drawing anything, and the report
        // was about the screens they met.
        QVERIFY(openNewProjectSheet(rig.root()));
        const QStringList before = overflowingText(rig.root());
        QVERIFY(createProject(rig.root(), 0, 1600, 1200));
        pump(320);
        QVERIFY(show(rig.root(), 0));
        const QStringList offenders = before + overflowingText(rig.root());
        for (const QString& offender : offenders) {
            const QString line = QStringLiteral("%1x%2: %3").arg(size.width).arg(size.height)
                                     .arg(offender);
            all << line;
            qWarning("[fit] %s", qPrintable(line));
        }
    }
    QVERIFY2(all.isEmpty(), qPrintable(QStringLiteral("%1 pieces of text do not fit: %2")
                                           .arg(all.size())
                                           .arg(all.first())));
}

//! The same screen at 960 x 600 — roughly what a 1920 x 1200 tablet gives Qt in
//! logical pixels — so the density can be judged where the artist meets it.
void UiShotTest::compact() {
    SheetRig rig;
    QVERIFY2(openShell(rig, 960, 600), qPrintable(rig.lastError));
    QVERIFY(openNewProjectSheet(rig.root()));
    save(rig, shotsDirectory() + QStringLiteral("/12-new-project-960x600.png"));
    QVERIFY(createProject(rig.root(), 0, 1600, 1200));
    pump(320);
    drawSomething(rig);
    QVERIFY(show(rig.root(), 0));
    save(rig, shotsDirectory() + QStringLiteral("/10-illustration-960x600.png"));
}

void UiShotTest::compactXsheet() {
    SheetRig rig;
    QVERIFY2(openShell(rig, 960, 600), qPrintable(rig.lastError));
    QVERIFY(createProject(rig.root(), 2, 1600, 1200, 150, 1, 24, 36, 3));
    pump(320);
    rig.canvas.ensureAnimationForPage();
    pump(160);
    QVERIFY(show(rig.root(), 2));
    QObject* editor = editorOf(rig.root());
    QVERIFY(editor);
    editor->setProperty("sheetOpen", true);
    pump(320);
    save(rig, shotsDirectory() + QStringLiteral("/11-xsheet-960x600.png"));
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
