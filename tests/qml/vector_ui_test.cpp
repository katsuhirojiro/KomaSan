// Koma-San — vector tools in the running application (P3).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The brief is explicit that core-only vector structures do not count as vector
// support, so every claim here is made through the running window: a vector layer
// is added from the layer panel, a stroke is drawn through the input item, it is
// *visible* (composited into tiles and drawn by the canvas item), it can be
// selected, moved, scaled, rotated and erased from the UI, undo and redo put it
// back, and it survives save and reopen.
#include "brush_preview.h"
#include "canvas_controller.h"
#include "canvas_input_area.h"
#include "canvas_item.h"

#include "canvas/compositor.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QImage>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickView>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>
#include <qqml.h>

using koma::ui::CanvasController;
using koma::ui::CanvasInputArea;
using koma::ui::CanvasItem;

namespace {

void pump(int ms = 30) {
    QTest::qWait(ms);
    QCoreApplication::processEvents();
}

//! Non-transparent pixels of the composited canvas over a rectangle: the same
//! path the canvas item draws, so a vector stroke that is in the document but not
//! in the tiles fails here.
int compositedInk(const koma::doc::Document& document, const koma::doc::Page& page,
                  const koma::doc::Rect& area) {
    int count = 0;
    const int tile = koma::doc::RasterImage::kTile;
    const int x0 = std::max(0, area.x) / tile;
    const int y0 = std::max(0, area.y) / tile;
    const int x1 = (area.x + area.width) / tile;
    const int y1 = (area.y + area.height) / tile;
    for (int ty = y0; ty <= y1; ++ty) {
        for (int tx = x0; tx <= x1; ++tx) {
            const koma::canvas::CompositeTile composite =
                koma::canvas::Compositor::tile(document, page, {tx, ty});
            for (std::size_t i = 3; i < composite.pixels.size(); i += 4) {
                if (composite.pixels[i] != 0) ++count;
            }
        }
    }
    return count;
}

int vectorStrokes(const CanvasController& controller) {
    const koma::doc::Page* page = controller.document().pageAt(0);
    if (!page) return -1;
    int count = 0;
    for (const koma::doc::Layer& layer : page->layers) {
        if (layer.kind == koma::doc::LayerKind::Vector) count += layer.strokes.size();
    }
    return count;
}

const koma::doc::VectorStroke* firstVectorStroke(const CanvasController& controller) {
    const koma::doc::Page* page = controller.document().pageAt(0);
    if (!page) return nullptr;
    for (const koma::doc::Layer& layer : page->layers) {
        if (layer.kind == koma::doc::LayerKind::Vector && !layer.strokes.empty())
            return &layer.strokes.front();
    }
    return nullptr;
}

}  // namespace

class VectorUiTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();

    void addingAVectorLayerSelectsTheVectorPen();
    void vectorPenDrawsAVisibleEditableStroke();
    void selectionMoveScaleRotateAreUndoable();
    void vectorEraserRemovesTheStrokeUnderThePointer();
    void brushRefusesAVectorLayerWithAnExplanation();
    void vectorArtworkSurvivesSaveAndReopen();

private:
    struct Fixture {
        CanvasController controller;
        QQuickView view;
        CanvasInputArea* input = nullptr;
        CanvasItem* canvas = nullptr;

        bool build() {
            controller.newIllustration(800, 600);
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

        //! Window position of a canvas point: mapped through the controller (the
        //! camera) and then into the window, so a test drives the same geometry a
        //! hand would.
        QPoint windowPoint(qreal canvasX, qreal canvasY) const {
            const QPointF item = controller.mapCanvasToItem(QPointF(canvasX, canvasY));
            const QPointF origin = input->mapToScene(QPointF(0, 0));
            return (item + origin).toPoint();
        }

        void drag(QPoint from, QPoint to, int steps = 10) {
            QTest::mousePress(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, from);
            for (int i = 1; i <= steps; ++i) {
                QTest::mouseMove(static_cast<QQuickWindow*>(&view), from + (to - from) * i / steps);
                pump(3);
            }
            QTest::mouseRelease(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, to);
            pump(80);
        }
    };
};

void VectorUiTest::initTestCase() {
    qmlRegisterType<CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
}

void VectorUiTest::addingAVectorLayerSelectsTheVectorPen() {
    Fixture f;
    QVERIFY(f.build());
    QVERIFY(!f.controller.isVectorLayer());

    auto* button = f.view.rootObject()->findChild<QObject*>(QStringLiteral("addVectorButton"));
    QVERIFY(button != nullptr);
    QVERIFY(QMetaObject::invokeMethod(button, "clicked"));
    pump(60);

    QVERIFY(f.controller.isVectorLayer());
    QCOMPARE(f.controller.toolMode(), 3);  // VectorPen
    QCOMPARE(f.controller.vectorStrokeCount(), 0);
    // The vector bar appears with the mode, so the transform controls are not
    // buttons that can do nothing.
    auto* bar = f.view.rootObject()->findChild<QObject*>(QStringLiteral("vectorBar"));
    QVERIFY(bar != nullptr);
}

void VectorUiTest::vectorPenDrawsAVisibleEditableStroke() {
    Fixture f;
    QVERIFY(f.build());
    QVERIFY(f.controller.addVectorLayer());
    pump(40);

    const QPoint from = f.windowPoint(100.0, 300.0);
    const QPoint to = f.windowPoint(700.0, 380.0);
    f.drag(from, to, 14);

    QCOMPARE(vectorStrokes(f.controller), 1);
    const koma::doc::VectorStroke* stroke = firstVectorStroke(f.controller);
    QVERIFY(stroke != nullptr);
    QVERIFY(stroke->points.size() >= 4);
    QCOMPARE(static_cast<int>(stroke->tool), static_cast<int>(koma::paint::BrushId::VectorPen));
    // Pressure-free input still produces a stroke with a radius at every point.
    for (const koma::doc::VectorPoint& point : stroke->points) QVERIFY(point.radius > 0.0f);

    const koma::doc::Page* page = f.controller.document().pageAt(0);
    QVERIFY(page != nullptr);
    const koma::doc::Rect bounds = koma::doc::strokeBounds(*stroke);
    QVERIFY(compositedInk(f.controller.document(), *page, bounds) > 0);

    // The canvas item really draws it: grab and count dark pixels in the stroke's
    // band, which is the difference between "in the tiles" and "on screen".
    f.view.update();
    pump(60);
    const QImage image = f.view.grabWindow();
    QVERIFY(!image.isNull());
    int dark = 0;
    const QRect band(from.x(), std::min(from.y(), to.y()) - 20, to.x() - from.x() + 1, 60);
    for (int y = band.top(); y < band.bottom(); y += 2) {
        for (int x = band.left(); x < band.right(); x += 2) {
            if (!image.rect().contains(x, y)) continue;
            const QColor colour = image.pixelColor(x, y);
            if (colour.red() < 180 && colour.green() < 180) ++dark;
        }
    }
    qInfo("vector stroke on screen: %d dark samples", dark);
    QVERIFY(dark > 0);
    QVERIFY(f.controller.canUndo());
}

void VectorUiTest::selectionMoveScaleRotateAreUndoable() {
    Fixture f;
    QVERIFY(f.build());
    QVERIFY(f.controller.addVectorLayer());
    pump(40);
    f.drag(f.windowPoint(120.0, 300.0), f.windowPoint(680.0, 300.0), 12);
    QCOMPARE(vectorStrokes(f.controller), 1);
    const koma::doc::VectorStroke* stroke = firstVectorStroke(f.controller);
    QVERIFY(stroke != nullptr);
    const koma::doc::Rect original = koma::doc::strokeBounds(*stroke);

    // Select by clicking the stroke itself, through the input item.
    f.controller.setToolMode(4);  // VectorSelect
    QPoint onStroke = f.windowPoint(400.0, 300.0);
    QTest::mousePress(static_cast<QQuickWindow*>(&f.view), Qt::LeftButton, Qt::NoModifier, onStroke);
    QTest::mouseRelease(static_cast<QQuickWindow*>(&f.view), Qt::LeftButton, Qt::NoModifier, onStroke);
    pump(40);
    QVERIFY(f.controller.hasVectorSelection());
    QVERIFY(f.controller.vectorSelectionLabel() != QStringLiteral("none"));

    // Move: the stroke follows, and undo puts it back exactly.
    QVERIFY(f.controller.nudgeSelectedVector(12.0, -8.0));
    pump(20);
    const koma::doc::Rect moved = koma::doc::strokeBounds(*firstVectorStroke(f.controller));
    QVERIFY(qAbs(moved.x - original.x - 12) <= 2);
    QVERIFY(qAbs(moved.y - original.y + 8) <= 2);
    QVERIFY(f.controller.undo());
    pump(20);
    const koma::doc::Rect undone = koma::doc::strokeBounds(*firstVectorStroke(f.controller));
    QCOMPARE(undone.x, original.x);
    QCOMPARE(undone.y, original.y);
    QVERIFY(f.controller.redo());
    pump(20);
    const koma::doc::Rect redone = koma::doc::strokeBounds(*firstVectorStroke(f.controller));
    QVERIFY(qAbs(redone.x - moved.x) <= 2);

    // Scale about the selection's own centre: bigger, and the centre stays put.
    const koma::doc::Rect beforeScale = koma::doc::strokeBounds(*firstVectorStroke(f.controller));
    QVERIFY(f.controller.scaleSelectedVectorBy(1.5));
    pump(20);
    const koma::doc::Rect scaled = koma::doc::strokeBounds(*firstVectorStroke(f.controller));
    QVERIFY(scaled.width > beforeScale.width);
    // About the selection's own centre: the middle must not move, which is what
    // separates "make it bigger" from "fling it across the page".
    const double centreBefore = beforeScale.x + beforeScale.width / 2.0;
    const double centreAfter = scaled.x + scaled.width / 2.0;
    QVERIFY(qAbs(centreAfter - centreBefore) <= 2.0);
    QVERIFY(f.controller.undo());
    pump(20);

    // Rotate: a horizontal stroke becomes taller.
    const int heightBefore = koma::doc::strokeBounds(*firstVectorStroke(f.controller)).height;
    QVERIFY(f.controller.rotateSelectedVectorBy(45.0));
    pump(20);
    const koma::doc::Rect rotated = koma::doc::strokeBounds(*firstVectorStroke(f.controller));
    QVERIFY(rotated.height > heightBefore);
    QVERIFY(f.controller.undo());
    pump(20);

    // Everything above was one entry each. Counted directly rather than by undoing
    // to the start: the scale and the rotation were undone in place, so they are on
    // the redo stack and a forward-only walk would not see them.
    int steps = 0;
    while (f.controller.canUndo()) {
        QVERIFY(f.controller.undo());
        ++steps;
        if (steps > 40) break;
    }
    int redoable = 0;
    while (f.controller.canRedo()) {
        QVERIFY(f.controller.redo());
        ++redoable;
    }
    qInfo("vector history: %d undoable + %d redoable steps for a layer, a stroke, a "
          "move, a scale and a rotation",
          steps, redoable);
    // Five edits were made and four survive as history: layer, stroke, move,
    // rotation. The scale was undone and then the rotation was pushed, which by
    // definition discards the redo branch - losing a redo you have moved past is
    // what an undo stack is supposed to do, not a bug. Each survivor was exactly
    // one entry, which is the property that matters for "one operation, one undo".
    QCOMPARE(steps, 3);      // layer, stroke, move - the rotation was undone above
    QCOMPARE(redoable, 4);   // the rotation, then the three undone here
}

void VectorUiTest::vectorEraserRemovesTheStrokeUnderThePointer() {
    Fixture f;
    QVERIFY(f.build());
    QVERIFY(f.controller.addVectorLayer());
    pump(40);
    f.drag(f.windowPoint(150.0, 320.0), f.windowPoint(650.0, 320.0), 12);
    QCOMPARE(vectorStrokes(f.controller), 1);
    const koma::doc::VectorStroke* stroke = firstVectorStroke(f.controller);
    QVERIFY(stroke != nullptr);
    QVERIFY(compositedInk(f.controller.document(), *f.controller.document().pageAt(0),
                          koma::doc::strokeBounds(*stroke)) > 0);

    // Erase by pressing on the stroke in VectorErase mode.
    f.controller.setToolMode(5);
    const QPoint onStroke = f.windowPoint(400.0, 320.0);
    QTest::mousePress(static_cast<QQuickWindow*>(&f.view), Qt::LeftButton, Qt::NoModifier, onStroke);
    QTest::mouseRelease(static_cast<QQuickWindow*>(&f.view), Qt::LeftButton, Qt::NoModifier, onStroke);
    pump(60);
    QCOMPARE(vectorStrokes(f.controller), 0);
    QCOMPARE(f.controller.vectorStrokeCount(), 0);

    QVERIFY(f.controller.undo());
    pump(40);
    qInfo("after undo: %d vector strokes on the page", vectorStrokes(f.controller));
    QCOMPARE(vectorStrokes(f.controller), 1);
}

void VectorUiTest::brushRefusesAVectorLayerWithAnExplanation() {
    Fixture f;
    QVERIFY(f.build());
    QVERIFY(f.controller.addVectorLayer());
    pump(40);
    f.controller.setToolMode(0);  // Freehand brush
    const int strokesBefore = vectorStrokes(f.controller);
    f.drag(f.windowPoint(200.0, 200.0), f.windowPoint(400.0, 260.0), 6);
    QCOMPARE(vectorStrokes(f.controller), strokesBefore);
    QVERIFY(!f.controller.lastError().isEmpty());
    qInfo("refusal: %s", qPrintable(f.controller.lastError()));
}

void VectorUiTest::vectorArtworkSurvivesSaveAndReopen() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("vector.koma"));

    {
        Fixture f;
        QVERIFY(f.build());
        QVERIFY(f.controller.addVectorLayer());
        pump(40);
        f.drag(f.windowPoint(140.0, 260.0), f.windowPoint(660.0, 320.0), 12);
        QCOMPARE(vectorStrokes(f.controller), 1);
        QVERIFY(f.controller.save(path));
    }

    CanvasController reopened;
    qInfo("saved %lld bytes; reopening", static_cast<long long>(QFileInfo(path).size()));
    QVERIFY(reopened.load(path));
    pump(40);
    QCOMPARE(vectorStrokes(reopened), 1);
    const koma::doc::VectorStroke* stroke = firstVectorStroke(reopened);
    QVERIFY(stroke != nullptr);
    QVERIFY(stroke->points.size() >= 4);
    qInfo("after reopen: %d vector strokes, %zu points", vectorStrokes(reopened),
          firstVectorStroke(reopened) ? firstVectorStroke(reopened)->points.size() : 0u);
    // And it still displays through the compositor after a round trip.
    QVERIFY(compositedInk(reopened.document(), *reopened.document().pageAt(0),
                          koma::doc::strokeBounds(*stroke)) > 0);
}

QTEST_MAIN(VectorUiTest)
#include "vector_ui_test.moc"
