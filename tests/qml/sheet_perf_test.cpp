// Koma-San — X-sheet scrolling benchmark, in the real QML view (offscreen Qt).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Why this file exists: the core suite can time a cache lookup (0.0000 ms) and
// still say nothing about what a finger on a 1,000-row sheet feels. This suite
// builds a real document, loads the real `IllustrationWindow.qml` in a real Qt
// Quick window, scrolls it the way the flickable scrolls, and measures:
//
//   * the model step — a `contentY` change to the sheet being ready to paint
//     (cell queries, preview publication, Canvas repaint request);
//   * the frame — `grabWindow()` after that step, which forces synchronise and
//     render of the whole window, software rasteriser, no vsync;
//   * how many previews were rendered by that step (and so whether scrolling is
//     a cache hit or a re-render);
//   * what the thumbnail cache and the image provider are holding.
//
// It is a benchmark with loose regression guards, not a pass/fail gate on feel.
// Every number is a *host* number under `QT_QPA_PLATFORM=offscreen`; the Redmi
// Pad SE has not run any of it (docs 23 §D).
#include "sheet_rig.h"

#include "brush_preview.h"
#include "canvas_input_area.h"
#include "canvas_item.h"

#include <QElapsedTimer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtTest>
#include <qqml.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using koma::tests::pump;

namespace {

constexpr double kFrameBudgetMs = 16.7;

struct Stats {
    int count = 0;
    double mean = 0.0;
    double p50 = 0.0;
    double p95 = 0.0;
    double max = 0.0;
    int overBudget = 0;
};

Stats summarise(std::vector<double> samples, double budgetMs = kFrameBudgetMs) {
    Stats stats;
    if (samples.empty()) return stats;
    std::sort(samples.begin(), samples.end());
    stats.count = static_cast<int>(samples.size());
    double total = 0.0;
    for (const double value : samples) total += value;
    stats.mean = total / double(samples.size());
    stats.p50 = samples[samples.size() / 2];
    stats.p95 = samples[std::min(samples.size() - 1, samples.size() * 95 / 100)];
    stats.max = samples.back();
    for (const double value : samples)
        if (value > budgetMs) ++stats.overBudget;
    return stats;
}

void report(const char* what, const Stats& s) {
    std::printf("  %-22s n=%3d mean %6.2f  p50 %6.2f  p95 %6.2f  max %6.2f ms  "
                "over %.1f ms: %d\n",
                what, s.count, s.mean, s.p50, s.p95, s.max, kFrameBudgetMs, s.overBudget);
    std::fflush(stdout);
}

//! One more column in the sheet's scene. The document model already has levels;
//! this only adds one, the way the engine would when a second layer of action is
//! needed.
int addColumn(koma::doc::Page* page, const std::string& name) {
    if (page == nullptr || !page->scene) return -1;
    koma::anim::Level level;
    level.id = page->scene->allocateLevelId();
    level.name = name;
    level.kind = koma::anim::LevelKind::Drawing;
    page->scene->addLevel(std::move(level));
    return page->scene->levelCount() - 1;
}

//! Fill `rows` of one column with drawings held `hold` rows each. Returns how
//! many drawings were created, or -1 when the controller refused.
int fillColumn(koma::tests::SheetRig& rig, int level, int rows, int hold) {
    int created = 0;
    for (int row = 0; row < rows; row += hold) {
        const int number = rig.canvas.newDrawingOnSheet(level);
        if (number <= 0) return -1;
        for (int i = 0; i < hold && row + i < rows; ++i)
            if (!rig.sheet.setCell(row + i, level, number)) return -1;
        ++created;
    }
    return created;
}

//! The X-sheet view inside the window. `IllustrationWindow.qml` names it; a suite
//! that loads `XSheetView.qml` directly gets it as the root.
QObject* sheetViewOf(QObject* root) {
    if (root == nullptr) return nullptr;
    if (root->property("rowHeight").isValid()) return root;
    return root->findChild<QObject*>(QStringLiteral("sheetView"));
}

//! The viewport items a benchmark has to count: the preview repeater and how
//! many of its images are actually shown.
struct ViewCounts {
    int cells = 0;        //!< cells in the window model (rows x columns)
    int previews = 0;     //!< cells carrying a preview URL
    int visibleImages = 0;
};

ViewCounts countView(QObject* sheetView) {
    ViewCounts counts;
    if (sheetView == nullptr) return counts;
    // The view holds no window-wide cell array any more (rows fetch their own cells
    // and cache them), so the count of *live* cell items is the honest measure of
    // what the window is holding.
    counts.cells = sheetView->property("cellItemsCreated").toInt();
    counts.previews = sheetView->property("cellsFetched").toInt();
    // Virtualisation proof: the view is a ListView, so the number of live cell
    // previews is bounded by the window, not by the row count.
    const auto images = sheetView->findChildren<QQuickItem*>(QStringLiteral("cellThumb"));
    for (QQuickItem* image : images) {
        if (image != nullptr && image->isVisible()) ++counts.visibleImages;
    }
    return counts;
}

}  // namespace

class SheetPerfTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void thousandRowScroll();
    void horizontalScroll();
    void playheadAndSelectionDuringScroll();
    void playheadJumpCost();
    void freshPreviewCost();
    void twoThousandRowScroll();
    void cleanupTestCase();
};

void SheetPerfTest::initTestCase() {
    qmlRegisterType<koma::ui::CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
    qRegisterMetaType<QPointF>("QPointF");
}

void SheetPerfTest::cleanupTestCase() {}

// ------------------------------------------------------- vertical, 1,000 rows

void SheetPerfTest::thousandRowScroll() {
    // Build the document *before* the window exists: the sheet is the thing under
    // test, not the cost of filling it.
    koma::tests::SheetRig rig;
    QVERIFY(rig.canvas.newIllustration(640, 480));
    QVERIFY(rig.canvas.ensureAnimationForPage());
    koma::ui::followCanvasPage(rig.sheet, rig.canvas);

    constexpr int kRows = 1200;
    constexpr int kHold = 8;
    koma::doc::Page* page = rig.canvas.document().pageAt(0);
    QVERIFY(page && page->scene);
    QCOMPARE(addColumn(page, "Level 2"), 1);
    page = rig.canvas.document().pageAt(0);
    QCOMPARE(addColumn(page, "Level 3"), 2);

    const int drawingsMain = fillColumn(rig, 0, kRows, kHold);
    const int drawingsSecond = fillColumn(rig, 1, 320, kHold);
    const int drawingsThird = fillColumn(rig, 2, 320, kHold);
    QVERIFY2(drawingsMain > 0 && drawingsSecond > 0 && drawingsThird > 0,
             "the sheet must have drawings in every column");
    const int drawings = drawingsMain + drawingsSecond + drawingsThird;

    QElapsedTimer build;
    build.start();
    QVERIFY(rig.attach());
    QVERIFY(rig.showSheet());
    const double openMs = build.nsecsElapsed() / 1e6;
    QObject* root = rig.root();
    QVERIFY(root != nullptr);
    QObject* sheetView = sheetViewOf(root);
    QVERIFY2(sheetView != nullptr, "the window must have loaded the X-sheet view");
    auto* flick = root->findChild<QQuickItem*>(QStringLiteral("flick"));
    QVERIFY2(flick != nullptr, "the sheet's flickable must exist");
    const double rowHeight = sheetView->property("rowHeight").toDouble();
    QVERIFY2(rowHeight > 0, "the sheet's row height must reach the window");

    // The sheet is in the Animate workspace and scrolled to the top.
    QCOMPARE(sheetView->property("firstRow").toInt(), 0);
    const ViewCounts startCounts = countView(sheetView);
    QVERIFY2(startCounts.cells > 0, "the window must have cells to scroll");
    const std::size_t rendersAfterOpen = rig.sheet.thumbnailCache().renders();

    // Scroll down the whole sheet, a few rows per step, the way a finger does.
    constexpr int kStepRows = 6;
    std::vector<double> modelMs;
    std::vector<double> frameMs;
    std::size_t rendersDuringScroll = 0;
    int maxRendersInAStep = 0;
    int maxCellsCreatedInAStep = 0;
    int cellsBeforeStep = startCounts.cells;
    int maxFetchesInAStep = 0;
    int fetchesBeforeStep = sheetView->property("cellsFetched").toInt();
    double worstModelStep = 0.0;
    int rowsSeen = 0;
    const int maxFirstRow = std::max(0, kRows - int(sheetView->property("visibleRows").toInt()));

    for (int row = 0; row <= maxFirstRow; row += kStepRows) {
        QElapsedTimer step;
        step.start();
        flick->setProperty("contentY", double(row) * rowHeight);
        QCoreApplication::processEvents();
        const double elapsed = step.nsecsElapsed() / 1e6;
        modelMs.push_back(elapsed);
        worstModelStep = std::max(worstModelStep, elapsed);
        const std::size_t renders = rig.sheet.thumbnailCache().renders();
        const int delta = int(renders - rendersAfterOpen) - int(rendersDuringScroll);
        rendersDuringScroll = renders - rendersAfterOpen;
        maxRendersInAStep = std::max(maxRendersInAStep, delta);
        rowsSeen = std::max(rowsSeen, sheetView->property("firstRow").toInt());
        const int created = sheetView->property("cellItemsCreated").toInt();
        maxCellsCreatedInAStep = std::max(maxCellsCreatedInAStep, created - cellsBeforeStep);
        cellsBeforeStep = created;
        const int fetched = sheetView->property("cellsFetched").toInt();
        maxFetchesInAStep = std::max(maxFetchesInAStep, fetched - fetchesBeforeStep);
        fetchesBeforeStep = fetched;
        // Every tenth step, force a real frame: synchronise the scene graph and
        // render the window with the software rasteriser.
        if (modelMs.size() % 10 == 1) {
            QElapsedTimer frame;
            frame.start();
            (void)rig.view.grabWindow();
            frameMs.push_back(frame.nsecsElapsed() / 1e6);
        }
    }

    const Stats model = summarise(modelMs);
    const Stats frame = summarise(frameMs);
    const ViewCounts endCounts = countView(sheetView);

    std::printf("== sheet perf: %d rows, %d columns, %d drawings (hold %d)\n", kRows, 3,
                drawings, kHold);
    std::printf("  open (build already done): %.1f ms; window cells %d, previews %d\n",
                openMs, endCounts.cells, endCounts.previews);
    report("scroll model step", model);
    report("frame (grabWindow)", frame);
    std::printf("  cell items created: %d in total, at most %d in one %d-row step; "
                "row queries per step: at most %d\n",
                endCounts.cells - startCounts.cells, maxCellsCreatedInAStep, kStepRows,
                maxFetchesInAStep);
    std::printf("  renders: %zu at open, %zu after scrolling %d rows (max %d in one step)\n",
                rendersAfterOpen, rig.sheet.thumbnailCache().renders(), rowsSeen,
                maxRendersInAStep);
    std::printf("  cache: %zu entries, %zu bytes of %zu (hits %zu, misses %zu, evictions %zu)\n",
                rig.sheet.thumbnailCache().entryCount(), rig.sheet.thumbnailCache().byteSize(),
                rig.sheet.thumbnailCache().budget(), rig.sheet.thumbnailCache().hits(),
                rig.sheet.thumbnailCache().misses(), rig.sheet.thumbnailCache().evictions());
    std::printf("  provider: %d images, %zu bytes\n", rig.provider->entryCount(),
                rig.provider->byteSize());
    std::fflush(stdout);
    qInfo().noquote() << QStringLiteral("sheet-perf: %1 rows x 3 columns, %2 drawings: model step "
                                        "p50 %3 p95 %4 max %5 ms (%6 steps over 16.7 ms of %7); "
                                        "frame p50 %8 max %9 ms; %10 renders, cache hits %11 "
                                        "misses %12 evictions %13, %14 KiB of %15 KiB; %16 cells, "
                                        "%17 preview items visible")
                             .arg(kRows)
                             .arg(drawings)
                             .arg(model.p50, 0, 'f', 2)
                             .arg(model.p95, 0, 'f', 2)
                             .arg(model.max, 0, 'f', 2)
                             .arg(model.overBudget)
                             .arg(model.count)
                             .arg(frame.p50, 0, 'f', 2)
                             .arg(frame.max, 0, 'f', 2)
                             .arg(qulonglong(rendersDuringScroll))
                             .arg(qulonglong(rig.sheet.thumbnailCache().hits()))
                             .arg(qulonglong(rig.sheet.thumbnailCache().misses()))
                             .arg(qulonglong(rig.sheet.thumbnailCache().evictions()))
                             .arg(qulonglong((rig.sheet.thumbnailCache().byteSize() + 1023) / 1024))
                             .arg(qulonglong((rig.sheet.thumbnailCache().budget() + 1023) / 1024))
                             .arg(endCounts.cells)
                             .arg(endCounts.visibleImages);

    // Regression guards, deliberately loose: a shared runner is not a phone, and
    // this suite must fail on a structural regression (a re-render per row, a
    // window that grows with the sheet), not on a busy minute.
    QVERIFY2(rowsSeen >= maxFirstRow - kStepRows,
             qPrintable(QStringLiteral("the sheet only reached row %1 of %2")
                            .arg(rowsSeen)
                            .arg(maxFirstRow)));
    QVERIFY2(model.p95 < 40.0,
             qPrintable(QStringLiteral("a scroll step cost p95 %1 ms").arg(model.p95)));
    QVERIFY2(frame.max < 500.0,
             qPrintable(QStringLiteral("one frame took %1 ms").arg(frame.max)));
    QVERIFY2(rendersDuringScroll <= std::size_t(drawings) + 5,
             qPrintable(QStringLiteral("%1 renders for %2 drawings: scrolling re-rendered")
                            .arg(qulonglong(rendersDuringScroll))
                            .arg(drawings)));
    QVERIFY(rig.sheet.thumbnailCache().byteSize() <= rig.sheet.thumbnailCache().budget());
    // Virtualisation, measured per step: a six-row step may create items only for
    // the rows that entered the window (six rows x three columns, plus slack). It
    // must not re-create the window, and it must not depend on the sheet's length.
    QVERIFY2(maxCellsCreatedInAStep <= (kStepRows + 3) * 3,
             qPrintable(QStringLiteral("one %1-row scroll step created %2 cell items")
                            .arg(kStepRows)
                            .arg(maxCellsCreatedInAStep)));
    const int rowsInWindow = sheetView->property("visibleRows").toInt();
    QVERIFY2(endCounts.visibleImages <= (rowsInWindow + 2 * 4 + 2) * 3,
             qPrintable(QStringLiteral("%1 live previews for a %2-row window")
                            .arg(endCounts.visibleImages)
                            .arg(rowsInWindow)));

    rig.view.close();
}

// --------------------------------------------------- horizontal, many columns

void SheetPerfTest::horizontalScroll() {
    koma::tests::SheetRig rig;
    QVERIFY(rig.canvas.newIllustration(480, 360));
    QVERIFY(rig.canvas.ensureAnimationForPage());
    koma::ui::followCanvasPage(rig.sheet, rig.canvas);
    // Eight columns in a narrow window: the sheet must be wider than the screen
    // before horizontal scrolling means anything, exactly as on a tablet held in
    // portrait.
    constexpr int kColumns = 8;
    for (int i = 1; i < kColumns; ++i) {
        koma::doc::Page* page = rig.canvas.document().pageAt(0);
        QCOMPARE(addColumn(page, "Level " + std::to_string(i + 1)), i);
    }
    for (int level = 0; level < kColumns; ++level)
        QVERIFY(fillColumn(rig, level, 40, 4) > 0);
    QVERIFY(rig.attach());
    rig.view.resize(420, 700);
    QVERIFY(rig.showSheet());
    pump(80);

    QObject* root = rig.root();
    QObject* sheetView = sheetViewOf(root);
    QVERIFY(sheetView != nullptr);
    auto* flick = root->findChild<QQuickItem*>(QStringLiteral("flick"));
    QVERIFY(flick != nullptr);
    const double levelWidth = sheetView->property("levelWidth").toDouble();
    QVERIFY(levelWidth > 0);

    std::vector<double> steps;
    int levelsSeen = 0;
    int maxCells = 0;
    for (int level = 0; level < kColumns; ++level) {
        QElapsedTimer step;
        step.start();
        flick->setProperty("contentX", double(level) * levelWidth);
        QCoreApplication::processEvents();
        steps.push_back(step.nsecsElapsed() / 1e6);
        levelsSeen = std::max(levelsSeen, sheetView->property("firstLevel").toInt());
        maxCells = std::max(maxCells, sheetView->property("cellItemsCreated").toInt());
    }
    // And back again: horizontal scrolling must be as reversible as vertical.
    for (int level = kColumns - 1; level >= 0; --level) {
        QElapsedTimer step;
        step.start();
        flick->setProperty("contentX", double(level) * levelWidth);
        QCoreApplication::processEvents();
        steps.push_back(step.nsecsElapsed() / 1e6);
    }
    const Stats stats = summarise(steps);
    std::printf("== sheet perf: horizontal scrolling across %d columns, %d visible\n", kColumns,
                int(sheetView->property("visibleLevels").toInt()));
    report("column step", stats);
    std::printf("  cells in the window: %d, columns reached: %d of %d\n", maxCells, levelsSeen,
                kColumns);
    std::fflush(stdout);
    qInfo().noquote() << QStringLiteral("sheet-perf: horizontal across %1 columns: p50 %2 ms "
                                        "p95 %3 ms max %4 ms, %5 cells in the window")
                             .arg(kColumns)
                             .arg(stats.p50, 0, 'f', 2)
                             .arg(stats.p95, 0, 'f', 2)
                             .arg(stats.max, 0, 'f', 2)
                             .arg(maxCells);

    QVERIFY2(levelsSeen >= 2,
             qPrintable(QStringLiteral("horizontal scrolling only reached column %1")
                            .arg(levelsSeen)));
    QVERIFY2(maxCells > 0, "an eight-column window still has cells");
    QVERIFY2(stats.p95 < 40.0,
             qPrintable(QStringLiteral("a column step cost p95 %1 ms").arg(stats.p95)));
    rig.view.close();
}

// ------------------------------------------- playhead and selection in motion

void SheetPerfTest::playheadAndSelectionDuringScroll() {
    koma::tests::SheetRig rig;
    QVERIFY(rig.canvas.newIllustration(480, 360));
    QVERIFY(rig.canvas.ensureAnimationForPage());
    koma::ui::followCanvasPage(rig.sheet, rig.canvas);
    QVERIFY(fillColumn(rig, 0, 400, 5) > 0);
    QVERIFY(rig.attach());
    QVERIFY(rig.showSheet());

    QObject* root = rig.root();
    QObject* sheetView = sheetViewOf(root);
    QVERIFY(sheetView != nullptr);
    auto* flick = root->findChild<QQuickItem*>(QStringLiteral("flick"));
    QVERIFY(flick != nullptr);
    const double rowHeight = sheetView->property("rowHeight").toDouble();
    QVERIFY(rowHeight > 0);

    // The normal interaction path: the artist steps frames *inside* the window the
    // sheet is showing, a few rows per second, and the sheet scrolls with them. This
    // is the case the 60 FPS budget is about. (Stepping a frame that is hundreds of
    // rows outside the window makes the view jump to it - measured separately below,
    // because that is a jump and not a scroll.)
    rig.sheet.setFrame(100);
    pump(40);
    const int rowsInViewFirst = sheetView->property("followRowsInView").toInt();
    QVERIFY2(rowsInViewFirst > 4, "the sheet must show enough rows to scroll within");

    const std::size_t rendersBefore = rig.sheet.thumbnailCache().renders();
    std::vector<Stats> runs;
    std::vector<double> frameOnlyMs;
    std::vector<double> scrollMs;
    int framesSeen = 0;
    for (int run = 0; run < 3; ++run) {
        rig.sheet.selectCell(100, 0);
        pump(20);
        std::vector<double> steps;
        for (int step = 0; step < 60; ++step) {
            const int row = 100 + step * 3;  // the window follows the playhead
            QElapsedTimer timer;
            timer.start();
            // Frame and window move together: the playhead stays in view, so the
            // view's follow is a no-op and the step is scroll + repaint.
            rig.sheet.stepFrame(3);
            const double frameOnly = timer.nsecsElapsed() / 1e6;
            frameOnlyMs.push_back(frameOnly);
            flick->setProperty("contentY", double(row) * rowHeight);
            QCoreApplication::processEvents();
            const double elapsed = timer.nsecsElapsed() / 1e6;
            scrollMs.push_back(std::max(0.0, elapsed - frameOnly));
            steps.push_back(elapsed);
            framesSeen = std::max(framesSeen, rig.sheet.frame());
        }
        runs.push_back(summarise(steps));
        std::printf("  run %d: p50 %.2f p95 %.2f max %.2f ms\n", run + 1, runs.back().p50,
                    runs.back().p95, runs.back().max);
    }
    const Stats frameOnly = summarise(frameOnlyMs);
    const Stats scrollOnly = summarise(scrollMs);
    Stats worst{};
    double bestP95 = 0.0;
    for (const Stats& run : runs) {
        worst.p50 = std::max(worst.p50, run.p50);
        worst.p95 = std::max(worst.p95, run.p95);
        worst.max = std::max(worst.max, run.max);
        worst.overBudget = std::max(worst.overBudget, run.overBudget);
        worst.count = run.count;
        bestP95 = bestP95 == 0.0 ? run.p95 : std::min(bestP95, run.p95);
    }
    const std::size_t rendersAfter = rig.sheet.thumbnailCache().renders();
    const QString split =
        QStringLiteral("playhead step p50 %1 ms; scroll+layout p50 %2 p95 %3 ms; worst run "
                       "p50 %4 p95 %5; best-of-three p95 %6; frame reached %7; %8 new renders")
            .arg(frameOnly.p50, 0, 'f', 2)
            .arg(scrollOnly.p50, 0, 'f', 2)
            .arg(scrollOnly.p95, 0, 'f', 2)
            .arg(worst.p50, 0, 'f', 2)
            .arg(worst.p95, 0, 'f', 2)
            .arg(bestP95, 0, 'f', 2)
            .arg(framesSeen)
            .arg(qulonglong(rendersAfter - rendersBefore));
    std::printf("== sheet perf: playhead and selection during 60 scroll steps, three runs\n");
    std::printf("  %s\n", qPrintable(split));
    std::fflush(stdout);
    qInfo().noquote() << QStringLiteral("sheet-perf: playhead during scroll: ") + split;

    // The selection is where the artist left it: the anchor does not move because the
    // playhead stepped or the sheet scrolled.
    const QVariantMap after = rig.sheet.selection();
    QCOMPARE(after.value(QStringLiteral("row")).toInt(), 100);

    // Stability first: even the worst of three runs must not be a disaster.
    QVERIFY2(worst.p95 < 40.0, qPrintable(split));
    QVERIFY2(bestP95 < 16.7, qPrintable(split));

    // And the increment, measured on its own: with the playhead inside the window a
    // frame step rebuilds no model.
    flick->setProperty("contentY", double(rig.sheet.frame() - 4) * rowHeight);
    pump(80);
    const int revisionBefore = sheetView->property("revisionCount").toInt();
    std::vector<double> inner;
    for (int i = 0; i < 40; ++i) {
        QElapsedTimer timer;
        timer.start();
        rig.sheet.setFrame(rig.sheet.frame() + (i % 2 == 0 ? 1 : -1));
        QCoreApplication::processEvents();
        inner.push_back(timer.nsecsElapsed() / 1e6);
    }
    const Stats innerStats = summarise(inner);
    const int revisionAfter = sheetView->property("revisionCount").toInt();
    report("frame step inside the window", innerStats);
    qInfo().noquote() << QStringLiteral("sheet-perf: frame step inside the window: p50 %1 ms "
                                        "p95 %2 ms, model rebuilds %3")
                             .arg(innerStats.p50, 0, 'f', 2)
                             .arg(innerStats.p95, 0, 'f', 2)
                             .arg(revisionAfter - revisionBefore);
    QCOMPARE(revisionAfter, revisionBefore);
    QVERIFY2(innerStats.p95 < 10.0,
             qPrintable(QStringLiteral("a frame step inside the window cost p95 %1 ms")
                            .arg(innerStats.p95)));
    rig.view.close();
}


// -------------------------------------------------------- vertical, 2,000 rows
//
// The mandated sizes are 200, 1,200 and 2,000 rows: 1,200 is `thousandRowScroll`,
// this is the long one. Its point is the *shape* of the cost - a scroll step creates
// items for the rows that entered, not for the sheet - so it is asserted on item
// creation as well as on time.
void SheetPerfTest::twoThousandRowScroll() {
    koma::tests::SheetRig rig;
    QVERIFY(rig.canvas.newIllustration(640, 480));
    QVERIFY(rig.canvas.ensureAnimationForPage());
    koma::ui::followCanvasPage(rig.sheet, rig.canvas);

    constexpr int kRows = 2000;
    constexpr int kHold = 6;
    koma::doc::Page* page = rig.canvas.document().pageAt(0);
    QVERIFY(page && page->scene);
    QCOMPARE(addColumn(page, "Level 2"), 1);
    page = rig.canvas.document().pageAt(0);
    QCOMPARE(addColumn(page, "Level 3"), 2);
    QVERIFY(fillColumn(rig, 0, kRows, kHold) > 0);
    QVERIFY(fillColumn(rig, 1, 400, kHold) > 0);
    QVERIFY(fillColumn(rig, 2, 400, kHold) > 0);

    QVERIFY(rig.attach());
    QVERIFY(rig.showSheet());
    QObject* root = rig.root();
    QObject* sheetView = sheetViewOf(root);
    QVERIFY(sheetView != nullptr);
    auto* flick = root->findChild<QQuickItem*>(QStringLiteral("flick"));
    QVERIFY(flick != nullptr);
    const double rowHeight = sheetView->property("rowHeight").toDouble();
    QVERIFY(rowHeight > 0);
    pump(80);

    const int startItems = sheetView->property("cellItemsCreated").toInt();
    std::vector<double> modelMs;
    int maxCreated = 0;
    int previousItems = startItems;
    int rowsSeen = 0;
    constexpr int kStepRows = 6;
    const int maxFirstRow = std::max(0, kRows - int(sheetView->property("visibleRows").toInt()));
    for (int row = 0; row <= maxFirstRow; row += kStepRows) {
        QElapsedTimer step;
        step.start();
        flick->setProperty("contentY", double(row) * rowHeight);
        QCoreApplication::processEvents();
        modelMs.push_back(step.nsecsElapsed() / 1e6);
        const int items = sheetView->property("cellItemsCreated").toInt();
        maxCreated = std::max(maxCreated, items - previousItems);
        previousItems = items;
        rowsSeen = std::max(rowsSeen, sheetView->property("firstRow").toInt());
    }
    const Stats stats = summarise(modelMs);
    std::printf("== sheet perf: %d rows, 3 columns\n", kRows);
    report("scroll model step", stats);
    std::printf("  cell items created in total: %d, at most %d in one step\n",
                previousItems - startItems, maxCreated);
    std::fflush(stdout);
    qInfo().noquote() << QStringLiteral("sheet-perf: %1 rows: scroll p50 %2 p95 %3 max %4 ms; "
                                        "at most %5 cell items created per 6-row step")
                             .arg(kRows)
                             .arg(stats.p50, 0, 'f', 2)
                             .arg(stats.p95, 0, 'f', 2)
                             .arg(stats.max, 0, 'f', 2)
                             .arg(maxCreated);
    QVERIFY2(rowsSeen >= maxFirstRow - kStepRows,
             qPrintable(QStringLiteral("the sheet only reached row %1 of %2")
                            .arg(rowsSeen)
                            .arg(maxFirstRow)));
    QVERIFY2(stats.p95 < 40.0,
             qPrintable(QStringLiteral("a scroll step on %1 rows cost p95 %2 ms")
                            .arg(kRows)
                            .arg(stats.p95, 0, 'f', 2)));
    QVERIFY2(maxCreated <= (kStepRows + 3) * 3,
             qPrintable(QStringLiteral("one step created %1 cell items").arg(maxCreated)));
    rig.view.close();
}

// ------------------------------------------------- stepping far from the window
//
// Not the scroll path: if the artist has scrolled a thousand rows away and then steps
// the frame, the view jumps back to the playhead and the ListView has to build the
// whole new window. That is a jump, it is what the artist asked for, and it is
// measured here so its cost is stated rather than hidden inside a scroll number.
void SheetPerfTest::playheadJumpCost() {
    koma::tests::SheetRig rig;
    QVERIFY(rig.canvas.newIllustration(480, 360));
    QVERIFY(rig.canvas.ensureAnimationForPage());
    koma::ui::followCanvasPage(rig.sheet, rig.canvas);
    QVERIFY(fillColumn(rig, 0, 1200, 5) > 0);
    QVERIFY(rig.attach());
    QVERIFY(rig.showSheet());
    QObject* root = rig.root();
    QObject* sheetView = sheetViewOf(root);
    QVERIFY(sheetView != nullptr);
    auto* flick = root->findChild<QQuickItem*>(QStringLiteral("flick"));
    QVERIFY(flick != nullptr);
    const double rowHeight = sheetView->property("rowHeight").toDouble();
    QVERIFY(rowHeight > 0);

    rig.sheet.setFrame(20);
    pump(60);
    flick->setProperty("contentY", 900.0 * rowHeight);
    pump(120);

    std::vector<double> steps;
    for (int i = 0; i < 30; ++i) {
        // Scroll far away, then step: the view must come back to the playhead.
        flick->setProperty("contentY", double(900 + i * 3) * rowHeight);
        QCoreApplication::processEvents();
        QElapsedTimer timer;
        timer.start();
        rig.sheet.stepFrame(1);
        QCoreApplication::processEvents();
        steps.push_back(timer.nsecsElapsed() / 1e6);
    }
    const Stats stats = summarise(steps);
    report("jump back to the playhead", stats);
    qInfo().noquote() << QStringLiteral("sheet-perf: jumping back to the playhead: p50 %1 "
                                        "p95 %2 max %3 ms")
                             .arg(stats.p50, 0, 'f', 2)
                             .arg(stats.p95, 0, 'f', 2)
                             .arg(stats.max, 0, 'f', 2);
    QVERIFY2(stats.p95 < 60.0,
             qPrintable(QStringLiteral("a jump back to the playhead cost p95 %1 ms")
                            .arg(stats.p95)));
    rig.view.close();
}

// ---------------------------------------------- what one fresh preview costs

void SheetPerfTest::freshPreviewCost() {
    koma::tests::SheetRig rig;
    QVERIFY(rig.canvas.newIllustration(640, 480));
    QVERIFY(rig.canvas.ensureAnimationForPage());
    koma::ui::followCanvasPage(rig.sheet, rig.canvas);
    QVERIFY(fillColumn(rig, 0, 200, 4) > 0);  // 50 drawings, 200 rows
    QVERIFY(rig.attach());
    QVERIFY(rig.showSheet());

    QObject* root = rig.root();
    QObject* sheetView = sheetViewOf(root);
    QVERIFY(sheetView != nullptr);
    auto* flick = root->findChild<QQuickItem*>(QStringLiteral("flick"));
    QVERIFY2(flick != nullptr, "the sheet's flickable must exist");

    // A region no query has touched yet: everything in it is a cache miss.
    const int rows = sheetView->property("visibleRows").toInt();
    const std::size_t rendersBefore = rig.sheet.thumbnailCache().renders();
    QElapsedTimer fresh;
    fresh.start();
    const QVariantList cells = rig.sheet.cells(120, rows, 0, 1, 2, 1);
    const double freshMs = fresh.nsecsElapsed() / 1e6;
    const std::size_t rendered = rig.sheet.thumbnailCache().renders() - rendersBefore;

    // The same window again: cached.
    QElapsedTimer cached;
    cached.start();
    const QVariantList again = rig.sheet.cells(120, rows, 0, 1, 2, 1);
    const double cachedMs = cached.nsecsElapsed() / 1e6;

    const double perPreview = rendered > 0 ? freshMs / double(rendered) : 0.0;
    std::printf("== sheet perf: first query of an unscrolled window\n");
    std::printf("  fresh: %.2f ms for %zu new previews (%.2f ms each), %d cells\n", freshMs,
                rendered, perPreview, int(cells.size()));
    std::printf("  cached: %.3f ms for the same window\n", cachedMs);
    std::fflush(stdout);
    qInfo().noquote() << QStringLiteral("sheet-perf: fresh preview window %1 ms for %2 previews "
                                        "(%3 ms each), cached %4 ms, provider holds %5 KiB "
                                        "in %6 images")
                             .arg(freshMs, 0, 'f', 2)
                             .arg(qulonglong(rendered))
                             .arg(perPreview, 0, 'f', 2)
                             .arg(cachedMs, 0, 'f', 3)
                             .arg(qulonglong((rig.provider->byteSize() + 1023) / 1024))
                             .arg(rig.provider->entryCount());

    QVERIFY2(rendered > 0, "an unscrolled window has previews to render");
    QCOMPARE(again.size(), cells.size());
    QVERIFY2(freshMs < 100.0,
             qPrintable(QStringLiteral("one window of fresh previews cost %1 ms").arg(freshMs)));
    QVERIFY2(cachedMs < freshMs,
             "a cached window must be cheaper than a fresh one on the same host");
    rig.view.close();
}

QTEST_MAIN(SheetPerfTest)
#include "sheet_perf_test.moc"
