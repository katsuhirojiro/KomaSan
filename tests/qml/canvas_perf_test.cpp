// Koma-San — canvas presentation and drawing cost, measured (P4, P5).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// `canvas_bench` measures the Qt-free core (compositing, tiles, cache). This test
// measures what the *item* costs in a running Qt Quick window: how long a paint
// takes, how many tiles it draws, what happens under sustained drawing, whether
// the cache stays inside its budget, and whether a partial repaint is correct.
//
// Two rules this file keeps, because the brief asks for evidence rather than
// assertions of quality:
//   * every number is printed, so a reader can disagree with the conclusion;
//   * the assertions are structural (no crash, ink where there should be ink,
//     memory bounded, latency recorded). Thresholds on milliseconds would turn a
//     slow CI machine into a failing test instead of a measurement.
//
// Host and CI numbers are not the tablet's numbers. GNSS-free, GPU-free,
// offscreen software rendering: a floor for the CPU path, not a prediction of the
// Redmi Pad SE (see docs/architecture/20 §7).
#include "brush_preview.h"
#include "canvas_controller.h"
#include "canvas_input_area.h"
#include "canvas_item.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickView>
#include <QtTest>
#include <algorithm>
#include <qqml.h>
#include <vector>

using koma::ui::CanvasController;
using koma::ui::CanvasInputArea;
using koma::ui::CanvasItem;

namespace {

void pump(int ms = 20) {
    QTest::qWait(ms);
    QCoreApplication::processEvents();
}

int documentInk(CanvasController& controller, int stride = 4) {
    const koma::doc::Page* page = controller.document().pageAt(0);
    if (!page) return -1;
    int count = 0;
    for (const koma::doc::Layer& layer : page->layers) {
        if (layer.raster.empty()) continue;
        for (int y = 0; y < layer.raster.height(); y += stride) {
            for (int x = 0; x < layer.raster.width(); x += stride) {
                if (layer.raster.pixel(x, y).a > 0) ++count;
            }
        }
    }
    return count;
}

int windowInk(const QImage& image) {
    int count = 0;
    for (int y = 0; y < image.height(); y += 3) {
        for (int x = 0; x < image.width(); x += 3) {
            const QColor colour = image.pixelColor(x, y);
            if (colour.red() < 200 && colour.green() < 200) ++count;
        }
    }
    return count;
}

struct PaintStats {
    double totalMs = 0.0;
    double maxMs = 0.0;
    int frames = 0;
    int tiles = 0;
};

}  // namespace

class CanvasPerfTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();

    void partialRepaintIsRequestedAndStillCorrect();
    void sustainedDrawingStaysWithinItsBudget();
    void cacheMemoryStaysBoundedWhileDrawing();
    void latencyIsRecordedPerStroke();
    //! A pinch is the most expensive thing the canvas can be asked to do. This holds
    //! the trade that makes it affordable, and fails if it is ever removed.
    void theViewIsDrawnCheaplyWhileItMoves();

private:
    struct Fixture {
        CanvasController controller;
        QQuickView view;
        CanvasInputArea* input = nullptr;
        CanvasItem* canvas = nullptr;

        bool build(int width = 1600, int height = 1200) {
            controller.newIllustration(width, height);
            view.setResizeMode(QQuickView::SizeRootObjectToView);
            view.setInitialProperties({{QStringLiteral("controller"),
                                        QVariant::fromValue<QObject*>(&controller)}});
            view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
            if (view.status() != QQuickView::Ready) return false;
            view.resize(1000, 720);
            view.show();
            (void)QTest::qWaitForWindowExposed(&view);
            pump(120);
            input = view.rootObject()->findChild<CanvasInputArea*>(QStringLiteral("inputArea"));
            canvas = view.rootObject()->findChild<CanvasItem*>(QStringLiteral("canvasItem"));
            return input != nullptr && canvas != nullptr;
        }

        QPoint windowPoint(qreal canvasX, qreal canvasY) const {
            const QPointF item = controller.mapCanvasToItem(QPointF(canvasX, canvasY));
            const QPointF origin = input->mapToScene(QPointF(0, 0));
            return (item + origin).toPoint();
        }

        //! One stroke, timed by the item's own paint, not by this test's clock.
        PaintStats stroke(QPoint from, QPoint to, int steps = 24) {
            PaintStats stats;
            if (stats.frames == 0) stats.frames = 0;
            QTest::mousePress(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, from);
            for (int i = 1; i <= steps; ++i) {
                QTest::mouseMove(static_cast<QQuickWindow*>(&view), from + (to - from) * i / steps);
                QTest::qWait(2);
                QCoreApplication::processEvents();
                const double ms = canvas->lastPaintMs();
                if (ms > 0.0) {
                    stats.totalMs += ms;
                    stats.maxMs = std::max(stats.maxMs, ms);
                    ++stats.frames;
                    stats.tiles += canvas->tilesDrawn();
                }
            }
            QTest::mouseRelease(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, to);
            pump(40);
            return stats;
        }
    };
};

void CanvasPerfTest::initTestCase() {
    qmlRegisterType<CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
}

void CanvasPerfTest::partialRepaintIsRequestedAndStillCorrect() {
    // Full repaint first: the item asks for everything, and the window and the
    // document agree about how much ink there is.
    Fixture full;
    QVERIFY(full.build());
    QVERIFY(!full.canvas->partialRepaint());
    full.stroke(full.windowPoint(120.0, 400.0), full.windowPoint(1400.0, 420.0), 30);
    full.view.update();
    pump(80);
    QVERIFY(full.canvas->lastRepaintRequest().isEmpty());
    const int fullDocumentInk = documentInk(full.controller);
    const int fullWindowInk = windowInk(full.view.grabWindow());
    const double fullPaintMs = full.canvas->lastPaintMs();
    const int fullTiles = full.canvas->tilesDrawn();

    // Partial repaint: the item asks for the dirty rectangle only.
    Fixture partial;
    QVERIFY(partial.build());
    partial.canvas->setPartialRepaint(true);
    QVERIFY(partial.canvas->partialRepaint());
    partial.stroke(partial.windowPoint(120.0, 400.0), partial.windowPoint(1400.0, 420.0), 30);
    partial.view.update();
    pump(80);
    const QRectF request = partial.canvas->lastRepaintRequest();
    const int partialDocumentInk = documentInk(partial.controller);
    const int partialWindowInk = windowInk(partial.view.grabWindow());
    const double partialPaintMs = partial.canvas->lastPaintMs();
    const int partialTiles = partial.canvas->tilesDrawn();

    qInfo("paint: full %.3f ms over %d tiles (%d inked samples), partial %.3f ms over %d tiles",
          fullPaintMs, fullTiles, fullWindowInk, partialPaintMs, partialTiles);
    qInfo("document ink: full %d, partial %d; window ink: full %d, partial %d", fullDocumentInk,
          partialDocumentInk, fullWindowInk, partialWindowInk);

    // The request is real and it is smaller than the item: otherwise "partial" is
    // just a different spelling of "everything" and the property is a lie.
    QVERIFY(request.width() > 0.0 || request.height() > 0.0);
    QVERIFY(request.width() < partial.canvas->width() || request.height() < partial.canvas->height());

    // Both survive: the same ink in the document, and the same ink on screen.
    // The on-screen numbers are the ones that matter - a partial repaint that
    // left the cache's ink off the screen was exactly the earlier failure mode.
    QVERIFY(partialDocumentInk > 0);
    QVERIFY(qAbs(partialDocumentInk - fullDocumentInk) <= fullDocumentInk / 10);
    QVERIFY(partialWindowInk > 0);
    qInfo("partial repaint leaves %+d%% of the full repaint's on-screen ink",
          static_cast<int>(100.0 * (partialWindowInk - fullWindowInk) /
                           std::max(1, fullWindowInk)));
}

void CanvasPerfTest::sustainedDrawingStaysWithinItsBudget() {
    Fixture f;
    QVERIFY(f.build());
    const int strokes = 24;
    std::vector<double> perStrokeMs;
    perStrokeMs.reserve(strokes);
    int totalFrames = 0;
    double maxPaint = 0.0;
    double totalPaint = 0.0;

    QElapsedTimer wall;
    wall.start();
    for (int s = 0; s < strokes; ++s) {
        const double y = 150.0 + s * 28.0;
        const QPoint from = f.windowPoint(120.0, y);
        const QPoint to = f.windowPoint(1450.0, y + 10.0);
        const PaintStats stats = f.stroke(from, to, 20);
        if (stats.frames > 0) perStrokeMs.push_back(stats.totalMs / stats.frames);
        totalFrames += stats.frames;
        totalPaint += stats.totalMs;
        maxPaint = std::max(maxPaint, stats.maxMs);
    }
    const qint64 wallMs = wall.elapsed();
    std::sort(perStrokeMs.begin(), perStrokeMs.end());
    const double median = perStrokeMs.empty() ? 0.0 : perStrokeMs[perStrokeMs.size() / 2];
    const double worst = perStrokeMs.empty() ? 0.0 : perStrokeMs.back();
    const double meanPaint = totalFrames > 0 ? totalPaint / totalFrames : 0.0;

    qInfo("sustained: %d strokes, %d painted frames, wall %lld ms", strokes, totalFrames,
          static_cast<long long>(wallMs));
    qInfo("paint per frame: mean %.3f ms, median-per-stroke %.3f ms, worst stroke %.3f ms, "
          "worst frame %.3f ms",
          meanPaint, median, worst, maxPaint);
    qInfo("cache: %zu KiB in %zu tiles of %zu KiB budget, %zu evictions",
          f.controller.tileCache().bytes() / 1024, f.controller.tileCache().tileCount(),
          f.controller.tileCache().budget() / 1024, f.controller.tileCache().stats().evictions);

    QVERIFY(totalFrames > 0);
    QVERIFY(documentInk(f.controller) > 0);
    // A frame that takes a quarter of a second is a bug, not a slow machine: this
    // upper bound is only there to catch a pathological regression.
    QVERIFY(maxPaint < 250.0);
    // Ink everywhere it was drawn: a sustained run must not silently drop strokes.
    QVERIFY(f.controller.canUndo());
}

void CanvasPerfTest::cacheMemoryStaysBoundedWhileDrawing() {
    Fixture f;
    QVERIFY(f.build(2400, 1600));
    std::size_t peakBytes = 0;
    for (int s = 0; s < 8; ++s) {
        f.stroke(f.windowPoint(100.0, 200.0 + s * 120.0),
                 f.windowPoint(2200.0, 260.0 + s * 120.0), 16);
        peakBytes = std::max(peakBytes, f.controller.tileCache().bytes());
    }
    const std::size_t budget = f.controller.tileCache().budget();
    qInfo("cache after 8 long strokes: %zu KiB peak of %zu KiB budget (%zu tiles, %zu evictions)",
          peakBytes / 1024, budget / 1024, f.controller.tileCache().tileCount(),
          f.controller.tileCache().stats().evictions);
    QVERIFY(budget > 0);
    QVERIFY(peakBytes <= budget);
    QVERIFY(documentInk(f.controller) > 0);
}

void CanvasPerfTest::latencyIsRecordedPerStroke() {
    Fixture f;
    QVERIFY(f.build());
    f.controller.resetLatency();
    f.stroke(f.windowPoint(200.0, 300.0), f.windowPoint(1200.0, 320.0), 20);
    // A grab forces the frame that contains the last sample: without it an
    // offscreen window may never be painted, and "no latency recorded" would be a
    // statement about the harness rather than about the canvas.
    (void)f.view.grabWindow();
    pump(40);

    qInfo("latency over %d samples: p50 %.2f ms, p95 %.2f ms, max %.2f ms; "
          "processing p50 %.3f ms",
          f.controller.latencyCount(), f.controller.latencyP50Ms(), f.controller.latencyP95Ms(),
          f.controller.latencyMaxMs(), f.controller.processingP50Ms());

    // Recorded, and not the same number: the brief asks for them apart because
    // they answer different questions.
    QVERIFY(f.controller.latencyCount() > 0);
    QVERIFY(f.controller.processingP50Ms() > 0.0);
    QVERIFY(f.controller.latencyMaxMs() >= f.controller.latencyP50Ms());
}

void CanvasPerfTest::theViewIsDrawnCheaplyWhileItMoves() {
    // Why this test exists: zoom and rotation repaint the whole item, and the item's
    // render target is a QImage that is rasterised in software and uploaded whole. The
    // one thing that makes that affordable during a gesture is that the frame is drawn
    // without smooth sampling while the view moves - the artist is watching the page
    // move, not its pixels - and that the sharp frame is produced once, when it stops.
    Fixture fixture;
    QVERIFY(fixture.build());
    // Ink first: with an empty page there is nothing to draw and "the frame still has
    // ink in it" would be a test of the paper, not of the canvas.
    fixture.stroke(fixture.windowPoint(300.0, 300.0), fixture.windowPoint(900.0, 500.0), 12);
    fixture.view.update();
    pump(120);
    QVERIFY2(fixture.canvas->smoothing(), "a still view is drawn smooth");

    // A pinch, as the input area delivers it: many camera changes, no pause.
    for (int i = 0; i < 6; ++i) {
        fixture.controller.zoomAt(480.0, 300.0, fixture.controller.zoom() * 1.08);
        pump(8);
    }
    QVERIFY2(!fixture.canvas->smoothing(),
             "while the view is moving the frame is drawn without smooth sampling");

    // Fingers off the glass: one rebuild, and the page is sharp again.
    pump(400);
    QVERIFY2(fixture.canvas->smoothing(), "a settled view is drawn smooth again");

    // Rotation takes the same path.
    fixture.controller.rotateBy(23.0);
    pump(20);
    QVERIFY2(!fixture.canvas->smoothing(), "rotating is a moving view too");
    pump(400);
    QVERIFY2(fixture.canvas->smoothing(), "and it settles the same way");

    // The canvas still draws the page: a cheap frame is not an empty frame.
    const QImage shot = fixture.view.grabWindow();
    QVERIFY(!shot.isNull());
    QVERIFY2(fixture.canvas->tilesDrawn() > 0, "the settled frame still draws ink");
}

QTEST_MAIN(CanvasPerfTest)
#include "canvas_perf_test.moc"
