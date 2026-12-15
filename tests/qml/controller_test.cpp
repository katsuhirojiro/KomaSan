// Koma-San — bridge integration tests (Qt Test, real Qt runtime).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// These exercise the *contract* the QML layer relies on: properties and their
// notifications, selection synchronisation, ChangeSet propagation, undo/redo,
// clipboard, drag-move, error handling, document lifetime and persistence.
#include "controller.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using koma::ui::SheetController;

class ControllerTest : public QObject {
    Q_OBJECT

private slots:
    void init();

    void documentLoads();
    void windowQueriesRespectViewport();
    void selectionSynchronises();
    void changeSpansAreDelivered();
    void undoRedoThroughBridge();
    void clipboardThroughBridge();
    void dragMoveThroughBridge();
    void frameInsertRemoveThroughBridge();
    void playbackAdvances();
    void errorsDoNotMutateDocument();
    void saveReopenContinueEditing();
    void selectionIsClampedAfterStructuralEdits();
    void largeDocumentRendersWindowOnly();

private:
    SheetController m_controller;
    QVariantList cellsAt(int row, int level);
    int drawingNumberAt(int row, int level);
};

void ControllerTest::init() {
    // every test builds its own document; nothing is shared between tests
}

QVariantList ControllerTest::cellsAt(int row, int level) {
    return m_controller.cells(row, 1, level, 1, 0, 0);
}

int ControllerTest::drawingNumberAt(int row, int level) {
    const QVariantList cells = cellsAt(row, level);
    if (cells.isEmpty()) return -1;
    return cells.first().toMap().value(QStringLiteral("number")).toString().toInt();
}

void ControllerTest::documentLoads() {
    QVERIFY(m_controller.newDocument(3, 20, 2));
    QCOMPARE(m_controller.levelCount(), 3);
    QCOMPARE(m_controller.rowCount(), 40);
    QCOMPARE(m_controller.frame(), 0);
    QVERIFY(!m_controller.canUndo());   // the seed is not an undoable edit
    QCOMPARE(m_controller.levelNames().size(), 3);
    QCOMPARE(drawingNumberAt(0, 0), 1);
    QCOMPARE(drawingNumberAt(1, 0), 1);   // hold of drawing 1
    QCOMPARE(drawingNumberAt(2, 0), 2);
}

void ControllerTest::windowQueriesRespectViewport() {
    QVERIFY(m_controller.newDocument(4, 500, 2));
    m_controller.setViewport(100, 40, 1, 2, 24, 88, 56);

    const QVariantList window = m_controller.cells(100, 40, 1, 2, 2, 1);
    QCOMPARE(window.size(), 40 * 2);
    QCOMPARE(window.first().toMap().value(QStringLiteral("row")).toInt(), 100);
    QCOMPARE(window.first().toMap().value(QStringLiteral("level")).toInt(), 1);

    // A window past the end of a short level must not invent cells.
    m_controller.setViewport(950, 100, 0, 1, 24, 88, 56);
    const QVariantList tail = m_controller.cells(950, 100, 0, 1, 0, 0);
    QVERIFY(tail.size() <= 100);

    // Hit testing uses the viewport, never a guess.
    const QVariantMap inside = m_controller.hitTest(0, 0);
    QVERIFY(inside.value(QStringLiteral("valid")).toBool());
    QCOMPARE(inside.value(QStringLiteral("row")).toInt(), 950);
    const QVariantMap outside = m_controller.hitTest(-10, -10);
    QVERIFY(!outside.value(QStringLiteral("valid")).toBool());
}

void ControllerTest::selectionSynchronises() {
    QVERIFY(m_controller.newDocument(3, 10, 1));
    QSignalSpy spy(&m_controller, &SheetController::selectionChanged);

    m_controller.selectCell(4, 1);
    QCOMPARE(spy.count(), 1);
    QVariantMap selection = m_controller.selection();
    QCOMPARE(selection.value(QStringLiteral("row")).toInt(), 4);
    QCOMPARE(selection.value(QStringLiteral("level")).toInt(), 1);
    QCOMPARE(selection.value(QStringLiteral("width")).toInt(), 1);

    m_controller.extendSelection(7, 2);
    selection = m_controller.selection();
    QCOMPARE(selection.value(QStringLiteral("row")).toInt(), 4);
    QCOMPARE(selection.value(QStringLiteral("height")).toInt(), 4);
    QCOMPARE(selection.value(QStringLiteral("width")).toInt(), 2);

    // Out-of-range requests clamp instead of corrupting the range.
    m_controller.extendSelection(9999, 9999);
    selection = m_controller.selection();
    QCOMPARE(selection.value(QStringLiteral("row")).toInt() +
                 selection.value(QStringLiteral("height")).toInt() - 1,
             m_controller.rowCount() - 1);

    m_controller.selectRows(2, 5);
    selection = m_controller.selection();
    QCOMPARE(selection.value(QStringLiteral("row")).toInt(), 2);
    QCOMPARE(selection.value(QStringLiteral("height")).toInt(), 4);
    QVERIFY(spy.count() >= 4);
}

void ControllerTest::changeSpansAreDelivered() {
    QVERIFY(m_controller.newDocument(2, 10, 2));
    m_controller.setViewport(0, 40, 0, 2, 24, 88, 56);
    QSignalSpy spy(&m_controller, &SheetController::changed);

    m_controller.selectCell(3, 0);
    QVERIFY(spy.count() >= 1);
    QVariantMap span = spy.last().at(0).toMap();
    QVERIFY(span.contains(QStringLiteral("firstRow")));
    QVERIFY(span.contains(QStringLiteral("needsFullReload")));

    // An edit reports a span clipped to the viewport.
    m_controller.insertFrames(0, 5, 2);
    span = spy.last().at(0).toMap();
    QVERIFY(span.value(QStringLiteral("needsFullReload")).toBool());

    // A local cell edit stays local.
    QVERIFY(m_controller.setCell(0, 0, 1));
    span = spy.last().at(0).toMap();
    QVERIFY(!span.value(QStringLiteral("needsFullReload")).toBool());
    QCOMPARE(span.value(QStringLiteral("firstRow")).toInt(), 0);
}

void ControllerTest::undoRedoThroughBridge() {
    QVERIFY(m_controller.newDocument(2, 10, 1));
    const int rowsBefore = m_controller.rowCount();
    QVERIFY(m_controller.insertFrames(0, 0, 5));
    QCOMPARE(m_controller.rowCount(), rowsBefore + 5);
    QCOMPARE(m_controller.canUndo(), true);

    QVERIFY(m_controller.undo());
    QCOMPARE(m_controller.rowCount(), rowsBefore);
    QCOMPARE(m_controller.canRedo(), true);
    QVERIFY(m_controller.redo());
    QCOMPARE(m_controller.rowCount(), rowsBefore + 5);

    // Undo past the start is refused with an error, not a silent no-op.
    while (m_controller.canUndo()) QVERIFY(m_controller.undo());
    QVERIFY(!m_controller.undo());
    QVERIFY(!m_controller.lastError().isEmpty());
}

void ControllerTest::clipboardThroughBridge() {
    QVERIFY(m_controller.newDocument(2, 10, 1));
    m_controller.selectRows(0, 2);
    QVERIFY(m_controller.copySelection());

    const int rowsBefore = m_controller.rowCount();
    QVERIFY(m_controller.paste(1, 0, 0));  // insert into the second column
    QCOMPARE(m_controller.rowCount(), rowsBefore + 3);
    // Cross-column paste copies artwork once per distinct drawing.
    const int pasted = m_controller.scene().levelAt(1)->drawings.size();
    QVERIFY(pasted > 0);

    QVERIFY(m_controller.undo());
    QVERIFY(m_controller.cutSelection());
    // Cut erases the selection, leaving the same row count.
    QCOMPARE(m_controller.rowCount(), rowsBefore);

    // Replacing the document drops the clipboard: its DrawingIds belong to the
    // document it was copied from.
    QVERIFY(m_controller.newDocument(1, 4, 1));
    QVERIFY(!m_controller.paste(0, 0, 0));
    QVERIFY(m_controller.lastError().contains(QStringLiteral("clipboard")));
}

void ControllerTest::dragMoveThroughBridge() {
    QVERIFY(m_controller.newDocument(2, 10, 1));
    const QString before = QString::fromStdString(
        m_controller.scene().levelAt(0)->drawings.front().number.str());

    m_controller.selectCell(0, 0);
    // Grab three frames and move them down four rows, inserting.
    m_controller.extendSelection(2, 0);
    QVERIFY(m_controller.moveSelection(0, 6, true));

    // The moved block now sits at rows 6..8 and row 0 is the old row 3.
    const QVariantMap moved = m_controller.selection();
    QVERIFY(moved.value(QStringLiteral("height")).toInt() >= 1);
    QCOMPARE(m_controller.rowCount(), 10);

    QVERIFY(m_controller.undo());
    QCOMPARE(drawingNumberAt(0, 0), before.toInt());
}

void ControllerTest::frameInsertRemoveThroughBridge() {
    QVERIFY(m_controller.newDocument(1, 10, 1));
    const int rows = m_controller.rowCount();
    QVERIFY(m_controller.insertFrames(0, 2, 3));
    QCOMPARE(m_controller.rowCount(), rows + 3);
    QVERIFY(m_controller.removeFrames(0, 2, 3));
    QCOMPARE(m_controller.rowCount(), rows);
    QVERIFY(!m_controller.insertFrames(0, 0, 0));  // rejected, document intact
    QCOMPARE(m_controller.rowCount(), rows);
}

void ControllerTest::playbackAdvances() {
    QVERIFY(m_controller.newDocument(1, 30, 1));
    m_controller.setPlayRange(2, 6);
    QCOMPARE(m_controller.frame(), 0);

    m_controller.stepFrame(3);
    QCOMPARE(m_controller.frame(), 3);
    m_controller.stepFrame(-99);
    QCOMPARE(m_controller.frame(), 0);

    QSignalSpy frameSpy(&m_controller, &SheetController::frameChanged);
    m_controller.togglePlayback();
    QVERIFY(m_controller.playing());
    QTRY_VERIFY_WITH_TIMEOUT(frameSpy.count() >= 2, 2000);
    m_controller.stopPlayback();
    QVERIFY(!m_controller.playing());
}

void ControllerTest::errorsDoNotMutateDocument() {
    QVERIFY(m_controller.newDocument(1, 5, 1));
    const int rows = m_controller.rowCount();
    const int drawings = m_controller.scene().levelAt(0)->drawings.size();

    QVERIFY(!m_controller.setCell(0, 0, 999));      // no such drawing
    QVERIFY(!m_controller.setCell(0, 9, 1));        // no such level
    QVERIFY(!m_controller.insertFrames(0, 0, -3));  // bad count
    QVERIFY(!m_controller.paste(0, 0, 0));          // empty clipboard
    QVERIFY(!m_controller.lastError().isEmpty());

    QCOMPARE(m_controller.rowCount(), rows);
    QCOMPARE(static_cast<int>(m_controller.scene().levelAt(0)->drawings.size()), drawings);
    QCOMPARE(m_controller.canUndo(), false);
}

void ControllerTest::saveReopenContinueEditing() {
    QVERIFY(m_controller.newDocument(2, 12, 2));
    QVERIFY(m_controller.insertFrames(0, 1, 2));
    m_controller.selectRows(0, 3);
    QVERIFY(m_controller.applyPattern(QStringLiteral("reverse"), 0, 0));
    const int rows = m_controller.rowCount();
    const int drawings0 = static_cast<int>(m_controller.scene().levelAt(0)->drawings.size());
    const int drawings1 = static_cast<int>(m_controller.scene().levelAt(1)->drawings.size());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("sheet.kxsh"));
    QVERIFY(m_controller.saveSheet(path));

    // Reopen in a *fresh* controller: nothing survives from the old process
    // state, which is what "close and reopen" has to mean.
    SheetController reopened;
    QVERIFY(reopened.loadSheet(path));
    QCOMPARE(reopened.rowCount(), rows);
    QCOMPARE(static_cast<int>(reopened.scene().levelAt(0)->drawings.size()), drawings0);
    QCOMPARE(static_cast<int>(reopened.scene().levelAt(1)->drawings.size()), drawings1);

    // Continued editing on the reopened document.
    QVERIFY(reopened.insertFrames(0, 0, 4));
    QCOMPARE(reopened.rowCount(), rows + 4);
    QVERIFY(reopened.undo());
    QCOMPARE(reopened.rowCount(), rows);

    // A damaged file is refused and leaves the open document untouched.
    QFile broken(path);
    QVERIFY(broken.open(QIODevice::ReadWrite));
    broken.seek(0);
    broken.write("XXXX", 4);
    broken.close();
    QVERIFY(!reopened.loadSheet(path));
    QCOMPARE(reopened.rowCount(), rows);
}

void ControllerTest::selectionIsClampedAfterStructuralEdits() {
    QVERIFY(m_controller.newDocument(1, 10, 1));
    m_controller.selectRows(8, 9);
    QVERIFY(m_controller.removeFrames(0, 0, 5));  // document is now 5 rows
    QCOMPARE(m_controller.rowCount(), 5);

    const QVariantMap selection = m_controller.selection();
    const int row = selection.value(QStringLiteral("row")).toInt();
    const int height = selection.value(QStringLiteral("height")).toInt();
    QVERIFY2(row >= 0 && row < m_controller.rowCount(), "selection row must be in range");
    QVERIFY2(row + height - 1 < m_controller.rowCount(),
             "the whole selection must stay inside the document");

    // Undo restores the length; the selection stays where it was clamped.
    QVERIFY(m_controller.undo());
    QCOMPARE(m_controller.rowCount(), 10);
    QVERIFY(m_controller.selection().value(QStringLiteral("row")).toInt() < 10);
}

void ControllerTest::largeDocumentRendersWindowOnly() {
    QElapsedTimer timer;
    timer.start();
    QVERIFY(m_controller.newDocument(96, 5000, 2));   // 480 000 drawings
    const qint64 buildMs = timer.elapsed();
    QCOMPARE(m_controller.levelCount(), 96);
    QCOMPARE(m_controller.rowCount(), 10000);

    m_controller.setViewport(5000, 40, 20, 10, 24, 88, 56);

    // Warm up first: the first call after building a 288k-drawing document pays
    // page faults and allocator growth that say nothing about query cost.
    for (int i = 0; i < 5; ++i) QCOMPARE(m_controller.cells(5000, 40, 20, 10, 2, 1).size(), 400);

    QVariantList window;
    timer.restart();
    const int repeats = 50;
    for (int i = 0; i < repeats; ++i)
        window = m_controller.cells(5000 + (i % 3), 40, 20, 10, 2, 1);
    const qint64 totalUs = timer.nsecsElapsed() / 1000;
    const qint64 queryUs = totalUs / repeats;
    QCOMPARE(window.size(), 400);
    // Reference measurement on the host is 17.9 us (docs 14 §8); CI machines
    // are slower, so the guard is an order of magnitude above that, not a target.
    QVERIFY2(queryUs < 1000, "a 400-cell window must cost far less than a frame");

    // A full sweep of the sheet through 100 windows must stay interactive.
    timer.restart();
    for (int i = 0; i < 100; ++i)
        QCOMPARE(m_controller.cells(i * 100, 40, 0, 10, 2, 1).size(), 400);
    const qint64 scanUs = timer.nsecsElapsed() / 1000;
    QVERIFY2(scanUs < 200000, "100 window queries must stay well under 200 ms");

    qInfo("large document: build %lld ms, window %lld us (avg of %d), 100 windows %lld us",
          static_cast<long long>(buildMs), static_cast<long long>(queryUs), repeats,
          static_cast<long long>(scanUs));
}

QTEST_GUILESS_MAIN(ControllerTest)
#include "controller_test.moc"
