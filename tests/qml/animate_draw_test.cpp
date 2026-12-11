// Koma-San — Animate drawing, exposure extension and playback, in a real window.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// docs/design/07-decision-register.md closes three decisions that only a runtime
// test can prove:
//   D-7  the first stroke on an empty animation frame creates the drawing, its
//        artwork page and its exposure as *one* undoable edit;
//   D-3  extending an exposure onto an occupied frame is refused and changes
//        nothing, and the "insert instead" door is a separate edit;
//   D-8  playback runs from the compact bar, advances the playhead, stops when
//        asked and stops when the workspace is left.
//
// The window, the controllers and the QML are the application's own. Nothing here
// is a device measurement: it is host evidence that the behaviour exists.
#include "brush_preview.h"
#include "canvas_controller.h"
#include "canvas_input_area.h"
#include "canvas_item.h"
#include "controller.h"
#include "sheet_rig.h"
#include "thumbnail_provider.h"
#include "workspace_bridge.h"

#include <QDir>
#include <QFile>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWindow>
#include <QtTest>
#include <qqml.h>

using koma::ui::CanvasController;
using koma::ui::SheetController;
using koma::tests::pump;

namespace {

QQuickItem* canvasItemOf(QObject* root) {
    return root ? root->findChild<QQuickItem*>(QStringLiteral("canvasItem")) : nullptr;
}

QPoint windowPointFor(QQuickView& view, CanvasController& controller, qreal canvasX,
                      qreal canvasY) {
    QQuickItem* item = canvasItemOf(view.rootObject());
    if (!item) return QPoint();
    const QPointF itemPoint = controller.mapCanvasToItem(QPointF(canvasX, canvasY));
    return (itemPoint + item->mapToScene(QPointF(0, 0))).toPoint();
}

void dragStroke(QQuickView& view, QPoint from, QPoint to, int steps = 8) {
    auto* window = static_cast<QQuickWindow*>(&view);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from);
    pump(16);
    for (int i = 1; i <= steps; ++i) {
        QTest::mouseMove(window, from + (to - from) * i / steps);
        pump(8);
    }
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, to);
    pump(80);
}

bool clickButton(QQuickView& view, const QString& objectName) {
    QObject* root = view.rootObject();
    auto* button = root ? root->findChild<QQuickItem*>(objectName) : nullptr;
    if (!button) {
        qWarning("no item named %s", qPrintable(objectName));
        return false;
    }
    if (!button->isVisible() || !button->isEnabled()) {
        qWarning("%s is not pressable (visible=%d enabled=%d)", qPrintable(objectName),
                 int(button->isVisible()), int(button->isEnabled()));
        return false;
    }
    const QPointF centre = button->mapToScene(QPointF(button->width() / 2, button->height() / 2));
    QTest::mouseClick(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier,
                      centre.toPoint());
    pump(60);
    return true;
}

//! The count of history entries a drawing creation is worth. `SheetScene` (the
//! sheet appearing on the page) is a separate, earlier edit; D-7 says the drawing,
//! its page and its exposure are *one*.
struct Creation {
    int number = 0;
    std::uint32_t artworkPage = 0;
    int pageCountAfter = 0;
    std::size_t undoAfter = 0;
    QString undoLabel;
};

}  // namespace

class AnimateDrawTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void firstStrokeCreatesOneDrawing();
    void secondStrokeStaysInTheSameDrawing();
    void undoRemovesTheDrawingAndItsPage();
    void cancelledFirstStrokeLeavesNothing();
    void extendingOntoAnOccupiedFrameIsRefused();
    void insertingInsteadOfExtendingIsASeparateEdit();
    void playbackAdvancesAndStops();
    void firstStrokeSurvivesAProcessDeath();
    void columnNavigationStaysInBounds();
    void handednessSwapsTheInspectorSide();
    void discardingRecoverableWorkChangesNothing();

private:
    struct Rig : koma::tests::SheetRig {
        //! Animate on a page with an X-sheet, drawing mode on, no sheet overlay.
        bool enterAnimate() {
            if (!clickButton(view, QStringLiteral("workspaceAnimate"))) return false;
            if (!canvas.pageHasAnimation() && !canvas.ensureAnimationForPage()) return false;
            canvas.setAnimateDrawing(true);
            pump(40);
            return true;
        }

        void stroke(qreal x1 = 180, qreal y1 = 180, qreal x2 = 620, qreal y2 = 460) {
            const QPoint from = windowPointFor(view, canvas, x1, y1);
            const QPoint to = windowPointFor(view, canvas, x2, y2);
            dragStroke(view, from, to);
        }
    };
};

void AnimateDrawTest::initTestCase() {
    qmlRegisterType<koma::ui::CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
    qRegisterMetaType<QPointF>("QPointF");
}

// --------------------------------------------------------------------- D-7

void AnimateDrawTest::firstStrokeCreatesOneDrawing() {
    Rig rig;
    QVERIFY(rig.open());
    QVERIFY(rig.enterAnimate());

    // The X-sheet owns time: moving its playhead is what the canvas follows.
    rig.sheet.setFrame(3);
    rig.canvas.setAnimateLevel(0);
    pump(60);
    QCOMPARE(rig.canvas.frame(), 3);
    QVERIFY2(!rig.canvas.frameHasDrawing(), "frame 4 must start blank");

    const int pagesBefore = rig.canvas.pageCount();
    const std::size_t undoBefore = rig.canvas.history().undoDepth();
    const std::uint32_t sheetPageId = rig.canvas.pageId();

    rig.stroke();

    const QString state =
        QStringLiteral("pages %1->%2 undo %3->%4 label=%5 number=%6 hasDrawing=%7 error=%8")
            .arg(pagesBefore)
            .arg(rig.canvas.pageCount())
            .arg(undoBefore)
            .arg(rig.canvas.history().undoDepth())
            .arg(rig.canvas.undoLabel())
            .arg(rig.canvas.currentDrawingNumber())
            .arg(int(rig.canvas.frameHasDrawing()))
            .arg(rig.canvas.lastError());

    QVERIFY2(rig.canvas.pageCount() == pagesBefore + 1, qPrintable(state));
    QVERIFY2(rig.canvas.frameHasDrawing(), qPrintable(state));
    QVERIFY2(rig.canvas.currentDrawingNumber() > 0, qPrintable(state));
    // One edit for the creation + the ink is inside it: no second "Stroke" entry.
    QVERIFY2(rig.canvas.history().undoDepth() == undoBefore + 1, qPrintable(state));
    QVERIFY2(rig.canvas.undoLabel() == QStringLiteral("New drawing"), qPrintable(state));

    // The canvas is now on the frame's artwork page, and the ink is there.
    QVERIFY2(rig.canvas.pageId() != static_cast<int>(sheetPageId), qPrintable(state));
    const koma::doc::Page* artwork = rig.canvas.activePage();
    QVERIFY(artwork != nullptr);
    QVERIFY2(artwork->layers.front().raster.tileCount() > 0,
             "the stroke's pixels must be in the artwork the edit carries");

    // The identity line names the frame, the drawing and the hold.
    const QString identity = rig.canvas.drawingIdentity();
    QVERIFY2(identity.contains(QStringLiteral("drawing")), qPrintable(identity));
    QVERIFY2(identity.startsWith(QStringLiteral("4 /")), qPrintable(identity));
}

void AnimateDrawTest::secondStrokeStaysInTheSameDrawing() {
    Rig rig;
    QVERIFY(rig.open());
    QVERIFY(rig.enterAnimate());
    rig.sheet.setFrame(2);
    pump(60);
    QCOMPARE(rig.canvas.frame(), 2);
    rig.stroke(200, 200, 640, 420);
    QVERIFY(rig.canvas.frameHasDrawing());
    const int number = rig.canvas.currentDrawingNumber();
    const int pages = rig.canvas.pageCount();
    const int artworkPage = rig.canvas.pageId();

    rig.stroke(260, 520, 700, 260);

    QCOMPARE(rig.canvas.currentDrawingNumber(), number);
    QCOMPARE(rig.canvas.pageCount(), pages);
    QCOMPARE(rig.canvas.pageId(), artworkPage);
    QCOMPARE(rig.canvas.undoLabel(), QStringLiteral("Stroke"));
    QVERIFY(rig.canvas.frameHasDrawing());
}

void AnimateDrawTest::undoRemovesTheDrawingAndItsPage() {
    Rig rig;
    QVERIFY(rig.open());
    QVERIFY(rig.enterAnimate());
    const int pagesBefore = rig.canvas.pageCount();
    const std::uint32_t sheetPageId = static_cast<std::uint32_t>(rig.canvas.pageId());
    rig.sheet.setFrame(1);
    pump(60);
    QCOMPARE(rig.canvas.frame(), 1);
    rig.stroke();
    QVERIFY(rig.canvas.frameHasDrawing());
    QVERIFY(rig.canvas.pageCount() == pagesBefore + 1);
    // The canvas is on the new artwork page; the sheet page is the one behind it.
    QVERIFY(rig.canvas.pageIndex() > 0);

    // Undo the creation: the exposure goes, the drawing is unregistered and the
    // artwork page is gone. Nothing half-created survives (D-7).
    QVERIFY(rig.canvas.undo());
    pump(40);
    QVERIFY2(!rig.canvas.frameHasDrawing(), "undo must clear the exposure");
    QCOMPARE(rig.canvas.pageCount(), pagesBefore);
    QVERIFY(rig.canvas.pageIndex() < rig.canvas.pageCount());

    // Redo puts all three back, and the ink with them (it was inside the edit).
    QVERIFY(rig.canvas.redo());
    pump(40);
    const koma::doc::Page* sheetPage = rig.canvas.document().pageById(sheetPageId);
    QVERIFY2(rig.canvas.frameHasDrawing(),
             qPrintable(QStringLiteral("after redo: frame=%1 pages=%2 scene=%3 cell=%4 "
                                       "level=%5 rows=%6")
                            .arg(rig.canvas.frame())
                            .arg(rig.canvas.pageCount())
                            .arg(sheetPage && sheetPage->scene ? 1 : 0)
                            .arg(sheetPage && sheetPage->scene
                                     ? int(!sheetPage->scene->levelAt(rig.canvas.animateLevel())
                                                ->cell(rig.canvas.frame()).empty())
                                     : -1)
                            .arg(rig.canvas.animateLevel())
                            .arg(sheetPage && sheetPage->scene ? sheetPage->scene->rowCount()
                                                               : -1)));
    QCOMPARE(rig.canvas.pageCount(), pagesBefore + 1);
}

void AnimateDrawTest::cancelledFirstStrokeLeavesNothing() {
    Rig rig;
    QVERIFY(rig.open());
    QVERIFY(rig.enterAnimate());
    rig.sheet.setFrame(1);
    pump(60);
    const int pagesBefore = rig.canvas.pageCount();
    const std::size_t undoBefore = rig.canvas.history().undoDepth();

    // Press (a drawing is created pending), then cancel: the pointer left the
    // surface, or the system took the gesture away.
    const QPoint from = windowPointFor(rig.view, rig.canvas, 220, 220);
    QTest::mousePress(static_cast<QQuickWindow*>(&rig.view), Qt::LeftButton, Qt::NoModifier, from);
    pump(40);
    rig.canvas.cancelStroke();
    QTest::mouseRelease(static_cast<QQuickWindow*>(&rig.view), Qt::LeftButton, Qt::NoModifier,
                        windowPointFor(rig.view, rig.canvas, 640, 480));
    pump(80);

    const QString state = QStringLiteral("pages=%1 undo=%2 hasDrawing=%3 error=%4")
                              .arg(rig.canvas.pageCount())
                              .arg(rig.canvas.history().undoDepth())
                              .arg(int(rig.canvas.frameHasDrawing()))
                              .arg(rig.canvas.lastError());
    QVERIFY2(rig.canvas.pageCount() == pagesBefore, qPrintable(state));
    QVERIFY2(rig.canvas.history().undoDepth() == undoBefore, qPrintable(state));
    QVERIFY2(!rig.canvas.frameHasDrawing(), qPrintable(state));
}

// --------------------------------------------------------------------- D-3

void AnimateDrawTest::extendingOntoAnOccupiedFrameIsRefused() {
    Rig rig;
    QVERIFY(rig.open());
    QVERIFY(rig.enterAnimate());

    // Two drawings: A on rows 0-1, B on row 2.
    const int a = rig.canvas.newDrawingOnSheet(0);
    QVERIFY(a > 0);
    QVERIFY(rig.sheet.setCell(0, 0, a));
    QVERIFY(rig.sheet.setCell(1, 0, a));
    const int b = rig.canvas.newDrawingOnSheet(0);
    QVERIFY(b > 0 && b != a);
    QVERIFY(rig.sheet.setCell(2, 0, b));
    rig.sheet.selectCell(0, 0);
    pump(30);

    const QVariantMap hold = rig.sheet.holdAt(0, 0);
    QCOMPARE(hold.value(QStringLiteral("runStart")).toInt(), 0);
    QCOMPARE(hold.value(QStringLiteral("runLength")).toInt(), 2);
    QCOMPARE(hold.value(QStringLiteral("number")).toInt(), a);
    const std::size_t undoBefore = rig.canvas.history().undoDepth();

    // Growing A by one frame would overwrite B. Refuse, name the frame, change
    // nothing (D-3: never silently overwrite an exposure).
    QVERIFY2(!rig.sheet.extendExposure(0, 0, 1), "extending onto a drawn frame must fail");
    const QString message = rig.sheet.lastError();
    QVERIFY2(message.contains(QStringLiteral("Frame 3")), qPrintable(message));
    QVERIFY2(message.contains(QString::number(b)), qPrintable(message));
    QCOMPARE(rig.canvas.history().undoDepth(), undoBefore);
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("state")).toString(),
             QStringLiteral("drawn"));

    // The same door, dragged: extendTo must refuse identically.
    QVERIFY2(!rig.sheet.extendTo(0, 0, 2), "the drag door must refuse too");
    QCOMPARE(rig.canvas.history().undoDepth(), undoBefore);
    const QVariantList row2 = rig.sheet.cells(2, 1, 0, 1, 0, 0);
    QCOMPARE(row2.first().toMap().value(QStringLiteral("number")).toInt(), b);
}

void AnimateDrawTest::insertingInsteadOfExtendingIsASeparateEdit() {
    Rig rig;
    QVERIFY(rig.open());
    QVERIFY(rig.enterAnimate());
    const int a = rig.canvas.newDrawingOnSheet(0);
    QVERIFY(a > 0);
    QVERIFY(rig.sheet.setCell(0, 0, a));
    const int b = rig.canvas.newDrawingOnSheet(0);
    QVERIFY(rig.sheet.setCell(1, 0, b));
    const int rowsBefore = rig.sheet.rowCount();
    const std::size_t undoBefore = rig.canvas.history().undoDepth();

    QVERIFY2(rig.sheet.insertInsteadOfExtend(0, 0, 1), qPrintable(rig.sheet.lastError()));
    QCOMPARE(rig.sheet.rowCount(), rowsBefore + 1);
    QCOMPARE(rig.canvas.history().undoDepth(), undoBefore + 1);
    // A still holds one row; B moved down one.
    QCOMPARE(rig.sheet.holdAt(0, 0).value(QStringLiteral("runLength")).toInt(), 1);
    QCOMPARE(rig.sheet.cells(2, 1, 0, 1, 0, 0).first().toMap()
                 .value(QStringLiteral("number")).toInt(), b);

    QVERIFY(rig.sheet.undo());
    QCOMPARE(rig.sheet.rowCount(), rowsBefore);
    QCOMPARE(rig.sheet.cells(1, 1, 0, 1, 0, 0).first().toMap()
                 .value(QStringLiteral("number")).toInt(), b);
}

// --------------------------------------------------------------------- D-8

void AnimateDrawTest::playbackAdvancesAndStops() {
    Rig rig;
    QVERIFY(rig.open());
    QVERIFY(rig.enterAnimate());
    const int a = rig.canvas.newDrawingOnSheet(0);
    QVERIFY(a > 0);
    for (int row = 0; row < 4; ++row) QVERIFY(rig.sheet.setCell(row, 0, a));
    rig.sheet.selectCell(0, 0);
    rig.sheet.setFrame(0);
    pump(40);

    QVERIFY2(rig.sheet.fps() >= 1, "the bar needs a frame rate to report");
    QVERIFY2(rig.sheet.rowCount() >= 4,
             qPrintable(QStringLiteral("rows=%1").arg(rig.sheet.rowCount())));
    rig.sheet.stepFrame(1);
    QVERIFY2(rig.sheet.frame() == 1,
             qPrintable(QStringLiteral("frame=%1").arg(rig.sheet.frame())));
    rig.sheet.setFrame(0);
    pump(20);
    QVERIFY(clickButton(rig.view, QStringLiteral("animatePlayButton")));
    QVERIFY2(rig.sheet.playing(), "the Play button must start playback");
    pump(400);
    const int advanced = rig.sheet.frame();
    QVERIFY2(advanced > 0,
             qPrintable(QStringLiteral("frame stayed %1 (rows=%2 fps=%3 playing=%4)")
                            .arg(advanced)
                            .arg(rig.sheet.rowCount())
                            .arg(rig.sheet.fps())
                            .arg(int(rig.sheet.playing()))));
    QVERIFY(rig.sheet.playing());

    // Pause: the playhead stays where it was.
    QVERIFY(clickButton(rig.view, QStringLiteral("animatePlayButton")));
    QVERIFY2(!rig.sheet.playing(), "the same button must pause");
    const int paused = rig.sheet.frame();
    pump(200);
    QCOMPARE(rig.sheet.frame(), paused);

    // Leaving the workspace stops playback rather than letting frames advance
    // behind another screen.
    QVERIFY(clickButton(rig.view, QStringLiteral("animatePlayButton")));
    QVERIFY(rig.sheet.playing());
    QVERIFY(clickButton(rig.view, QStringLiteral("workspaceIllustration")));
    pump(80);
    QVERIFY2(!rig.sheet.playing(), "changing workspace must stop playback");
}

// ------------------------------------------------- process death and recovery
//
// The acceptance for "undoable automatic drawing creation + process-death
// recovery": a first stroke that created a drawing, its artwork page and its
// exposure must come back after the process is gone. The death is simulated the
// way it happens: every object that holds the document is destroyed and a fresh
// controller reads only what is on disk.

namespace {
QString scratchRecoveryDir(const QString& name) {
    const QString dir = QDir::tempPath() + QStringLiteral("/koma-recovery-ui-") + name +
                        QStringLiteral("-") +
                        QString::number(QCoreApplication::applicationPid());
    QDir(dir).removeRecursively();
    QDir().mkpath(dir);
    return dir;
}
}  // namespace

void AnimateDrawTest::firstStrokeSurvivesAProcessDeath() {
    const QString dir = scratchRecoveryDir(QStringLiteral("death"));
    int drawingNumber = 0;
    int pages = 0;
    QString artworkTitle;

    {
        Rig rig;
        rig.canvas.setRecoveryDirectory(dir);
        QVERIFY(rig.open());
        QVERIFY(rig.enterAnimate());
        rig.sheet.setFrame(3);
        pump(60);
        rig.stroke();
        QVERIFY2(rig.canvas.frameHasDrawing(), "the first stroke must create the drawing");
        drawingNumber = rig.canvas.currentDrawingNumber();
        pages = rig.canvas.pageCount();
        artworkTitle = rig.canvas.pageName();
        QVERIFY2(rig.canvas.captureRecoveryNow(), qPrintable(rig.canvas.lastError()));
        QVERIFY(QFile::exists(dir + QStringLiteral("/koma-session.koma.recover")));
    }  // the process is gone: no controller, no document, no history

    Rig second;
    second.canvas.setRecoveryDirectory(dir);
    QVERIFY2(second.canvas.hasRecoverableWork(), "the snapshot must be offered");
    QVERIFY(second.attach());
    pump(60);

    // The bar exists and is visible in the real window, with the summary filled in.
    auto* bar = koma::tests::itemNamed(second.root(), "recoveryBar");
    QVERIFY2(bar != nullptr, "the recovery bar must exist");
    QVERIFY2(bar->isVisible(), "the recovery bar must be visible while work is pending");
    auto* label = koma::tests::itemNamed(second.root(), "recoveryLabel");
    QVERIFY(label != nullptr);
    QVERIFY2(!label->property("text").toString().isEmpty(), "the bar must say what it found");

    // The offer is taken through the button, not by calling the controller.
    QVERIFY(clickButton(second.view, QStringLiteral("recoveryAcceptButton")));
    pump(120);

    QVERIFY2(second.canvas.pageCount() == pages,
             qPrintable(QStringLiteral("pages %1, expected %2")
                            .arg(second.canvas.pageCount())
                            .arg(pages)));
    QVERIFY2(second.canvas.dirty(), "recovered work is not saved work");
    QVERIFY2(second.canvas.hasRecoverableWork() == false, "the offer must be spent");
    QVERIFY2(!bar->isVisible(), "the bar must go away once the work is back");

    // Identity survived: the frame holds the same drawing number, and the artwork
    // page the stroke was drawn on is in the document with its pixels.
    second.sheet.setFrame(3);
    pump(60);
    QVERIFY2(second.canvas.frameHasDrawing(), "the exposure must be back on frame 4");
    QVERIFY2(second.canvas.currentDrawingNumber() == drawingNumber,
             qPrintable(QStringLiteral("drawing %1, expected %2")
                            .arg(second.canvas.currentDrawingNumber())
                            .arg(drawingNumber)));
    // The drawing's identity resolves to an artwork page that still holds the ink:
    // the link, the page and the pixels all came back, not just the frame number.
    const koma::doc::Page* sheetPage = second.canvas.animateSheetPage();
    QVERIFY(sheetPage != nullptr);
    QVERIFY(sheetPage->scene.has_value());
    const auto& sheet = sheetPage->scene->levels.front().sheet;
    QVERIFY(sheet.size() > 3);
    const auto drawing = sheet[3].drawingId();
    QVERIFY(drawing != 0);
    const std::uint32_t artworkId = sheetPage->artworkPageFor(drawing);
    QVERIFY(artworkId != 0);
    const koma::doc::Page* artwork = second.canvas.document().pageById(artworkId);
    QVERIFY2(artwork != nullptr, "the artwork page must exist in the recovered document");
    QVERIFY2(artwork->layers.front().raster.tileCount() > 0,
             "the recovered artwork must still hold the stroke");
    QCOMPARE(QString::fromStdString(artwork->name), artworkTitle);

    // Saving is what ends the risk, and it removes the snapshot.
    const QString savePath = dir + QStringLiteral("/saved.koma");
    QVERIFY(second.canvas.save(savePath));
    QVERIFY(!second.canvas.dirty());
    QVERIFY(!QFile::exists(dir + QStringLiteral("/koma-session.koma.recover")));
    QVERIFY(QFile::exists(savePath));
}

void AnimateDrawTest::discardingRecoverableWorkChangesNothing() {
    const QString dir = scratchRecoveryDir(QStringLiteral("discard"));
    {
        Rig rig;
        rig.canvas.setRecoveryDirectory(dir);
        QVERIFY(rig.open());
        QVERIFY(rig.canvas.captureRecoveryNow());
    }
    Rig second;
    second.canvas.setRecoveryDirectory(dir);
    QVERIFY(second.canvas.hasRecoverableWork());
    QVERIFY(second.attach());
    pump(40);
    // The window may already have put a blank document on screen; what matters is
    // that declining changes nothing at all.
    const int pagesBefore = second.canvas.pageCount();
    const std::uint32_t pageIdBefore = second.canvas.pageId();
    QVERIFY(clickButton(second.view, QStringLiteral("recoveryDiscardButton")));
    pump(60);
    QVERIFY2(!second.canvas.hasRecoverableWork(), "the offer must not return");
    QCOMPARE(second.canvas.pageCount(), pagesBefore);
    QCOMPARE(second.canvas.pageId(), pageIdBefore);
    QVERIFY(!QFile::exists(dir + QStringLiteral("/koma-session.koma.recover")));
}

// ------------------------------------------- the two axes of an animation bar
//
// The compact bar carries the sheet's second axis (which column the pen is on) and
// the handedness switch. Neither is a desktop nicety: on a tablet the drawing area
// must be reachable with one thumb, and a sheet with three levels that cannot be
// navigated without opening it is not a compact presentation.

void AnimateDrawTest::columnNavigationStaysInBounds() {
    Rig rig;
    QVERIFY(rig.open());
    QVERIFY(rig.enterAnimate());

    auto* label = koma::tests::itemNamed(rig.root(), "animateLevelLabel");
    QVERIFY(label != nullptr);
    auto* next = koma::tests::itemNamed(rig.root(), "animateLevelNextButton");
    auto* prev = koma::tests::itemNamed(rig.root(), "animateLevelPrevButton");
    QVERIFY(next != nullptr && prev != nullptr);

    // One column: the count comes from the document's sheet, the label names it, and
    // there is nowhere to navigate to.
    QCOMPARE(rig.canvas.animateLevelCount(), 1);
    QCOMPARE(rig.canvas.animateLevel(), 0);
    QVERIFY2(!label->property("text").toString().isEmpty(), "the column must be named");
    QVERIFY2(label->property("text").toString() != QStringLiteral("no column"),
             qPrintable(label->property("text").toString()));
    QVERIFY2(!next->isEnabled(), "with one column there is nothing to step to");

    // Stepping stays inside the sheet at both ends: no wrap, no negative column.
    rig.canvas.stepAnimateLevel(1);
    QCOMPARE(rig.canvas.animateLevel(), 0);
    rig.canvas.stepAnimateLevel(-1);
    QCOMPARE(rig.canvas.animateLevel(), 0);
    // A column change is not a time change.
    rig.sheet.setFrame(2);
    pump(40);
    const int frame = rig.canvas.frame();
    rig.canvas.stepAnimateLevel(1);
    pump(20);
    QCOMPARE(rig.canvas.frame(), frame);
}

void AnimateDrawTest::handednessSwapsTheInspectorSide() {
    Rig rig;
    QVERIFY(rig.open());
    QVERIFY(clickButton(rig.view, QStringLiteral("workspaceIllustration")));
    pump(60);

    auto* panel = koma::tests::itemNamed(rig.root(), "sidePanel");
    auto* area = koma::tests::itemNamed(rig.root(), "canvasArea");
    QVERIFY(panel != nullptr && area != nullptr);
    // The panel is closed by default: the canvas is the workspace, and the panel
    // covers it. The Layers button opens it - one tap, same button closes it.
    QVERIFY2(!panel->isVisible(), "the drawing surface starts with no panel on it");
    QVERIFY(clickButton(rig.view, QStringLiteral("layersButton")));
    pump(120);
    QVERIFY2(panel->isVisible(), "Layers opens the panel");

    // The panel is an overlay *inside* the canvas area, so "which side" is a
    // question about the canvas, not about the window: the panel's centre is either
    // right of the canvas centre or left of it.
    const auto panelSide = [&]() {
        const qreal centre = area->mapToScene(QPointF(area->width() / 2.0, 0)).x();
        const qreal at = panel->mapToScene(QPointF(panel->width() / 2.0, 0)).x();
        return at > centre ? 1 : -1;
    };
    QCOMPARE(panelSide(), 1);
    const qreal widthWithPanel = area->width();

    QVERIFY(clickButton(rig.view, QStringLiteral("handedButton")));
    pump(140);
    QCOMPARE(panelSide(), -1);
    // The canvas keeps its size: a panel covers the page, it never takes its width.
    QVERIFY2(qAbs(area->width() - widthWithPanel) < 1.0,
             qPrintable(QStringLiteral("canvas width %1 -> %2")
                            .arg(widthWithPanel)
                            .arg(area->width())));
    QVERIFY2(area->width() > 240.0,
             qPrintable(QStringLiteral("canvas width %1").arg(area->width())));

    // The transport moves with it too. It is only laid out in the Animate workspace,
    // so measure it there, still left-handed.
    QVERIFY(clickButton(rig.view, QStringLiteral("workspaceAnimate")));
    pump(140);
    auto* transport = koma::tests::itemNamed(rig.root(), "animatePrevButton");
    auto* play = koma::tests::itemNamed(rig.root(), "animatePlayButton");
    QVERIFY(transport != nullptr && play != nullptr);
    QVERIFY(transport->isVisible());
    const bool mirrored =
        transport->mapToScene(QPointF(0, 0)).x() > play->mapToScene(QPointF(0, 0)).x();
    QVERIFY2(mirrored, qPrintable(QStringLiteral("left-handed: prev at %1, play at %2")
                                     .arg(transport->mapToScene(QPointF(0, 0)).x())
                                     .arg(play->mapToScene(QPointF(0, 0)).x())));
}

QTEST_MAIN(AnimateDrawTest)
#include "animate_draw_test.moc"
