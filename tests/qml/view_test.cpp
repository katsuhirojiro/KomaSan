// Koma-San — QML runtime interaction tests (real Qt Quick, offscreen).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Loads the real XSheetView.qml in a QQuickView, injects the real bridge, sends
// real mouse events, scrolls and paints. This is runtime verification with the
// offscreen platform: it proves the QML and bridge run together, not that the
// tablet feels good (that stays Phase 6).
#include "controller.h"

#include <QMouseEvent>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickView>

#include <algorithm>
#include <QtTest>

using koma::ui::SheetController;

namespace {
constexpr int kHeaderWidth = 56;
//! Touch metrics: a 32 px row and a 170 px column are the sizes a finger can
//! actually hit (docs/design/02). The view defaults must match these.
constexpr int kRowHeight = 32;
constexpr int kLevelWidth = 170;
//! The main toolbar (44) plus the drawing bar under it (40): the cells start
//! below both, so every click in this file is offset by their summed height.
constexpr int kToolbar = 44 + 40;
constexpr int kLevelHeader = 28;  // column-header strip above the sheet

QPoint cellCentre(int row, int level) {
    return QPoint(kHeaderWidth + level * kLevelWidth + kLevelWidth / 2,
                  kToolbar + kLevelHeader + row * kRowHeight + kRowHeight / 2);
}

void pump(QQuickView& view, int ms = 50) {
    QTest::qWait(ms);
    QCoreApplication::processEvents();
}
}  // namespace

class ViewTest : public QObject {
    Q_OBJECT

private slots:
    void loadsAndPaints();
    void clickSelectsCell();
    void dragMovesExposure();
    void playheadScrollsViewport();
    void rejectedEditIsReportedInTheUi();
    void ctrlDragInsertsInsteadOfOverwriting();
    void destroyingTheViewLeavesTheControllerIntact();
    void largeDocumentKeepsItemCountSmall();
    void columnManagementIsReachableAndUndoable();

private:
    void createView(SheetController& controller, QQuickView& view);
};

void ViewTest::createView(SheetController& controller, QQuickView& view) {
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    // The click arithmetic in this file is stated in the metrics below, so the sheet
    // is created at those metrics. The product default moved to a taller row when
    // the approved design gave every exposed cell a paper preview; a test that
    // silently inherited it would click the wrong cell and blame the sheet.
    view.setInitialProperties({{QStringLiteral("sheet"),
                                QVariant::fromValue<QObject*>(&controller)},
                               {QStringLiteral("rowHeight"), kRowHeight},
                               {QStringLiteral("levelWidth"), kLevelWidth},
                               {QStringLiteral("headerWidth"), kHeaderWidth}});
    view.setSource(QUrl(QStringLiteral("qrc:/XSheetView.qml")));
    QCOMPARE(view.status(), QQuickView::Ready);
    view.resize(1024, 720);
    view.show();
    QTRY_VERIFY_WITH_TIMEOUT(view.rootObject() != nullptr, 5000);
    pump(view, 100);
}

void ViewTest::loadsAndPaints() {
    SheetController controller;
    QVERIFY(controller.newDocument(3, 40, 2));
    QQuickView view;
    createView(controller, view);

    QCOMPARE(controller.levelCount(), 3);
    QCOMPARE(controller.rowCount(), 80);

    // The window actually renders: a non-empty image of the right size.
    const QImage frame = view.grabWindow();
    QVERIFY(!frame.isNull());
    QCOMPARE(frame.size(), view.size());

    // The view must have told the controller its viewport.
    const QVariantMap geometry = controller.geometry();
    QCOMPARE(geometry.value(QStringLiteral("headerWidth")).toInt(), kHeaderWidth);
    QCOMPARE(geometry.value(QStringLiteral("rowHeight")).toInt(), kRowHeight);
    QVERIFY(geometry.value(QStringLiteral("rowCount")).toInt() > 0);
}

void ViewTest::clickSelectsCell() {
    SheetController controller;
    QVERIFY(controller.newDocument(3, 40, 2));
    QQuickView view;
    createView(controller, view);

    QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, cellCentre(5, 1));
    QTRY_COMPARE_WITH_TIMEOUT(controller.selection().value(QStringLiteral("row")).toInt(), 5, 2000);
    QCOMPARE(controller.selection().value(QStringLiteral("level")).toInt(), 1);

    // Shift-click extends the range instead of moving the anchor.
    QTest::mouseClick(&view, Qt::LeftButton, Qt::ShiftModifier, cellCentre(9, 2));
    QCoreApplication::processEvents();
    qInfo("shift-click state: h=%d w=%d r=%d l=%d mods=%d shift=%d",
          controller.selection().value(QStringLiteral("height")).toInt(),
          controller.selection().value(QStringLiteral("width")).toInt(),
          controller.selection().value(QStringLiteral("row")).toInt(),
          controller.selection().value(QStringLiteral("level")).toInt(),
          view.rootObject()->property("lastPressModifiers").toInt(),
          int(Qt::ShiftModifier));
    QTRY_VERIFY2_WITH_TIMEOUT(
        controller.selection().value(QStringLiteral("height")).toInt() == 5,
        qPrintable(QStringLiteral("h=%1 w=%2 r=%3 l=%4 mods=%5 shift=%6")
                       .arg(controller.selection().value(QStringLiteral("height")).toInt())
                       .arg(controller.selection().value(QStringLiteral("width")).toInt())
                       .arg(controller.selection().value(QStringLiteral("row")).toInt())
                       .arg(controller.selection().value(QStringLiteral("level")).toInt())
                       .arg(view.rootObject()->property("lastPressModifiers").toInt())
                       .arg(int(Qt::ShiftModifier))),
        2000);
    QCOMPARE(controller.selection().value(QStringLiteral("width")).toInt(), 2);
}

void ViewTest::dragMovesExposure() {
    SheetController controller;
    QVERIFY(controller.newDocument(2, 20, 1));
    QQuickView view;
    createView(controller, view);

    // Drag row 0 onto row 4 (plain drag = overwrite).
    const QPoint from = cellCentre(0, 0);
    const QPoint to = cellCentre(4, 0);
    QTest::mousePress(&view, Qt::LeftButton, Qt::NoModifier, from);
    pump(view, 40);
    QTest::mouseMove(&view, to, 60);
    pump(view, 60);
    const QString dragState =
        QStringLiteral("press=%1 move=%2 release=%3 dragActive=%4 selection=%5x%6@%7,%8")
            .arg(view.rootObject()->property("pressCount").toInt())
            .arg(view.rootObject()->property("moveCount").toInt())
            .arg(view.rootObject()->property("releaseCount").toInt())
            .arg(view.rootObject()->property("dragActive").toBool() ? 1 : 0)
            .arg(controller.selection().value(QStringLiteral("width")).toInt())
            .arg(controller.selection().value(QStringLiteral("height")).toInt())
            .arg(controller.selection().value(QStringLiteral("row")).toInt())
            .arg(controller.selection().value(QStringLiteral("level")).toInt());
    qInfo("drag before release: %s", qPrintable(dragState));
    QTest::mouseRelease(&view, Qt::LeftButton, Qt::NoModifier, to);
    pump(view, 120);

    // Overwrite drag keeps the row count and clears the source cell.
    QCOMPARE(controller.rowCount(), 20);
    const QVariantList source = controller.cells(0, 1, 0, 1, 0, 0);
    QVERIFY(!source.isEmpty());
    QVERIFY2(source.first().toMap().value(QStringLiteral("visual")).toInt() == 0,
             qPrintable(QStringLiteral("source cell still exposed; ") + dragState));
    const QVariantList target = controller.cells(4, 1, 0, 1, 0, 0);
    QCOMPARE(target.first().toMap().value(QStringLiteral("number")).toString(),
             QStringLiteral("1"));

    QVERIFY(controller.undo());
    QCOMPARE(controller.cells(0, 1, 0, 1, 0, 0).first().toMap()
                 .value(QStringLiteral("number")).toString(),
             QStringLiteral("1"));
}

void ViewTest::playheadScrollsViewport() {
    SheetController controller;
    QVERIFY(controller.newDocument(2, 200, 1));  // 400 rows
    QQuickView view;
    createView(controller, view);
    QCOMPARE(controller.geometry().value(QStringLiteral("firstRow")).toInt(), 0);

    controller.setFrame(200);
    pump(view, 150);
    QTRY_VERIFY_WITH_TIMEOUT(
        controller.geometry().value(QStringLiteral("firstRow")).toInt() > 100, 3000);

    // The window follows the playhead and stays clamped inside the document.
    controller.setFrame(controller.rowCount() - 1);
    pump(view, 300);
    const QVariantMap geometry = controller.geometry();
    const int firstRow = geometry.value(QStringLiteral("firstRow")).toInt();
    const int windowRows = geometry.value(QStringLiteral("rowCount")).toInt();
    auto* flick = view.rootObject()->findChild<QObject*>(QStringLiteral("flick"));
    QVERIFY(flick);
    qInfo("playhead follow: document %d rows, window %d rows from %d "
          "(contentY %.0f contentHeight %.0f height %.0f visibleRows %d; "
          "follows %d rowsInView %d lastFirstRow %d targetRow %d)",
          controller.rowCount(), windowRows, firstRow,
          flick->property("contentY").toDouble(), flick->property("contentHeight").toDouble(),
          flick->property("height").toDouble(),
          view.rootObject()->property("visibleRows").toInt(),
          view.rootObject()->property("followCount").toInt(),
          view.rootObject()->property("followRowsInView").toInt(),
          view.rootObject()->property("followLastFirstRow").toInt(),
          view.rootObject()->property("followTargetRow").toInt());
    const QString windowState =
        QStringLiteral("firstRow=%1 windowRows=%2 documentRows=%3 contentY=%4")
            .arg(firstRow)
            .arg(windowRows)
            .arg(controller.rowCount())
            .arg(flick->property("contentY").toDouble());
    QVERIFY2(firstRow >= 0 && firstRow > controller.rowCount() / 2,
             qPrintable(windowState));
    QVERIFY2(firstRow + windowRows <= controller.rowCount(), qPrintable(windowState));
}

void ViewTest::rejectedEditIsReportedInTheUi() {
    SheetController controller;
    QVERIFY(controller.newDocument(2, 10, 1));
    QQuickView view;
    createView(controller, view);

    auto* banner = view.rootObject()->findChild<QObject*>(QStringLiteral("errorBanner"));
    QVERIFY(banner);
    QVERIFY(!banner->property("text").toString().contains(QStringLiteral("positive")));

    // An invalid request must surface in the interface, not vanish.
    QVERIFY(!controller.insertFrames(0, 0, 0));
    pump(view, 80);
    QTRY_VERIFY_WITH_TIMEOUT(
        banner->property("text").toString().contains(QStringLiteral("positive")), 2000);
}

void ViewTest::ctrlDragInsertsInsteadOfOverwriting() {
    SheetController controller;
    QVERIFY(controller.newDocument(1, 10, 1));  // rows 0..9 expose drawings 1..10
    QQuickView view;
    createView(controller, view);

    // One cell dragged down with Ctrl: insert instead of overwrite. The block
    // lands on the row above the drop row and the rows in between shift up by
    // one (docs 17 §9 records this as a semantics question pending a real
    // OpenToonz comparison).
    //
    // The cell is selected first, because a drag only moves the selection when it
    // starts inside it; a drag that starts anywhere else scrolls the sheet. That
    // rule is what keeps a scroll from silently rearranging the timing.
    QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, cellCentre(2, 0));
    pump(view, 40);
    const QPoint from = cellCentre(2, 0);
    const QPoint to = cellCentre(7, 0);
    QTest::mousePress(&view, Qt::LeftButton, Qt::ControlModifier, from);
    pump(view, 40);
    QTest::mouseMove(&view, to, 60);
    pump(view, 60);
    QTest::mouseRelease(&view, Qt::LeftButton, Qt::ControlModifier, to);
    pump(view, 120);

    QStringList numbers;
    for (int row = 0; row < controller.rowCount(); ++row)
        numbers << controller.cells(row, 1, 0, 1, 0, 0).first().toMap()
                       .value(QStringLiteral("number")).toString();
    const QString dragState = QStringLiteral("rows=[%1]").arg(numbers.join(QLatin1Char(',')));

    QVERIFY2(controller.rowCount() == 10, qPrintable(dragState));
    QVERIFY2(numbers == QStringList({"1", "2", "4", "5", "6", "7", "3", "8", "9", "10"}),
             qPrintable(dragState));

    QVERIFY(controller.undo());
    QCOMPARE(controller.cells(2, 1, 0, 1, 0, 0).first().toMap()
                 .value(QStringLiteral("number")).toString(),
             QStringLiteral("3"));
}

void ViewTest::destroyingTheViewLeavesTheControllerIntact() {
    SheetController controller;
    QVERIFY(controller.newDocument(1, 6, 1));
    {
        QQuickView view;
        createView(controller, view);
        QVERIFY(view.rootObject() != nullptr);
    }  // view (and its QML) destroyed while it points at the controller

    // The controller owns the document, not the view: it must still work, and
    // destroying the view must not have destroyed it (no double ownership).
    QCOMPARE(controller.levelCount(), 1);
    QVERIFY(controller.insertFrames(0, 0, 2));
    QCOMPARE(controller.rowCount(), 8);
    QVERIFY(controller.undo());
    QCOMPARE(controller.rowCount(), 6);
}

void ViewTest::largeDocumentKeepsItemCountSmall() {
    SheetController controller;
    QVERIFY(controller.newDocument(96, 3000, 2));  // 96 x 6000 = 576 000 cells
    QCOMPARE(controller.rowCount(), 6000);
    QQuickView view;
    createView(controller, view);

    const auto items = view.rootObject()->findChildren<QQuickItem*>();
    // Virtualised: a constant number of items per *visible* cell, never one per
    // cell of the document. The constant grew when the approved X-sheet started
    // giving every exposed cell a paper card, a preview image and a number — so the
    // bound is stated per visible cell (the window is ~15 rows by ~9 columns here)
    // instead of as a magic total. What it still forbids is the only thing it ever
    // existed to forbid: a count that follows the 576 000 cells.
    // This suite loads the sheet itself, so the root *is* the sheet view; inside
    // the application it is the Loader's item. Either way the window sizes come
    // from the view that is actually on screen.
    auto* sheetItem = view.rootObject()->findChild<QQuickItem*>(QStringLiteral("sheetView"));
    if (!sheetItem) sheetItem = qobject_cast<QQuickItem*>(view.rootObject());
    const int visibleRows = sheetItem ? sheetItem->property("visibleRows").toInt() : 0;
    const int visibleLevels = sheetItem ? sheetItem->property("visibleLevels").toInt() : 0;
    const int windowCells = std::max(1, visibleRows) * std::max(1, visibleLevels + 2);
    QVERIFY2(items.size() < 8 * windowCells + 200,
             qPrintable(QStringLiteral("created %1 items for 576000 cells (%2 in the window)")
                            .arg(items.size()).arg(windowCells)));
    QVERIFY2(items.size() < 4000,
             qPrintable(QStringLiteral("created %1 items: the sheet is not virtualised")
                            .arg(items.size())));

    QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, cellCentre(3, 2));
    QTRY_COMPARE_WITH_TIMEOUT(controller.selection().value(QStringLiteral("row")).toInt(), 3, 2000);

    const QImage frame = view.grabWindow();
    QVERIFY(!frame.isNull());
    qInfo("large view: %lld items for %d cells", static_cast<long long>(items.size()),
          controller.rowCount() * controller.levelCount());
}

// The sheet's columns used to exist only in the model: there was no way to add one
// from the interface and no way to remove one (docs 23 Part B). This presses the two
// toolbar buttons a finger would press and checks the three things that matter: the
// edit happens, it is one undo step, and removing a column that still holds drawings
// is refused with a reason instead of silently unexposing artwork.
void ViewTest::columnManagementIsReachableAndUndoable() {
    SheetController controller;
    QVERIFY(controller.newDocument(2, 20, 1));
    QQuickView view;
    createView(controller, view);
    QCOMPARE(controller.levelCount(), 2);

    QQuickItem* root = view.rootObject();
    QVERIFY(root != nullptr);
    QQuickItem* add = root->findChild<QQuickItem*>(QStringLiteral("addColumnButton"));
    QQuickItem* remove = root->findChild<QQuickItem*>(QStringLiteral("removeColumnButton"));
    QVERIFY2(add != nullptr, "the sheet must offer a control that adds a column");
    QVERIFY2(remove != nullptr, "the sheet must offer a control that removes a column");

    // Touch-safe, and on-screen: a target that overflows the window cannot be hit.
    for (QQuickItem* item : {add, remove}) {
        QVERIFY2(item->width() >= 44.0 && item->height() >= 44.0,
                 qPrintable(QStringLiteral("%1 is %2x%3, smaller than a fingertip")
                                .arg(item->objectName())
                                .arg(item->width())
                                .arg(item->height())));
        const QPointF centre = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
        QVERIFY2(QRectF(0, 0, view.width(), view.height()).contains(centre),
                 qPrintable(QStringLiteral("%1 sits at %2,%3, outside the %4x%5 window")
                                .arg(item->objectName())
                                .arg(centre.x())
                                .arg(centre.y())
                                .arg(view.width())
                                .arg(view.height())));
    }

    const auto click = [&](QQuickItem* item) {
        const QPoint point =
            item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
        QTest::mouseClick(&view, Qt::LeftButton, Qt::NoModifier, point);
        pump(view, 60);
    };

    click(add);
    QTRY_COMPARE_WITH_TIMEOUT(controller.levelCount(), 3, 2000);
    QCOMPARE(controller.levelNames().last().toString(), QStringLiteral("Level 3"));

    // One undo step, not a scene rebuild plus a rename.
    QVERIFY(controller.undo());
    QTRY_COMPARE_WITH_TIMEOUT(controller.levelCount(), 2, 2000);
    QVERIFY(controller.redo());
    QTRY_COMPARE_WITH_TIMEOUT(controller.levelCount(), 3, 2000);

    // Column 0 holds drawings: removing it must be refused, and it must say why.
    controller.selectCell(0, 0);
    pump(view, 40);
    click(remove);
    QCOMPARE(controller.levelCount(), 3);
    QVERIFY2(controller.lastError().contains(QStringLiteral("drawings")),
             qPrintable(QStringLiteral("removal was refused with '%1'")
                            .arg(controller.lastError())));

    // The column the test added is empty, so it can go - and come back with undo.
    controller.selectCell(0, 2);
    pump(view, 40);
    click(remove);
    QTRY_COMPARE_WITH_TIMEOUT(controller.levelCount(), 2, 2000);
    QVERIFY(controller.lastError().isEmpty());
    QVERIFY(controller.undo());
    QTRY_COMPARE_WITH_TIMEOUT(controller.levelCount(), 3, 2000);
    // The restored column keeps its identity: it is the same third column, named.
    QCOMPARE(controller.levelNames().last().toString(), QStringLiteral("Level 3"));

    view.close();
}

QTEST_MAIN(ViewTest)
#include "view_test.moc"
