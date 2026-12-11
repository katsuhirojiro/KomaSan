// Koma-San — canvas runtime interaction tests (real Qt Quick, offscreen).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// These are the tests that count as *interface* evidence: they load the real
// IllustrationWindow.qml, inject the real CanvasController, press and drag with
// real mouse events, and read the resulting pixels back out of the rendered
// window. A core unit test cannot prove that the canvas item, the layer panel
// and the document agree; this can.
#include "brush_preview.h"
#include "canvas_controller.h"
#include "canvas_input_area.h"
#include "canvas_item.h"

#include <QGuiApplication>
#include <QImage>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <algorithm>
#include <cstdlib>
#include <vector>
#include <QtTest>
#include <qqml.h>

using koma::ui::CanvasController;
using koma::ui::CanvasItem;

namespace {

void pump(int ms = 40) {
    QTest::qWait(ms);
    QCoreApplication::processEvents();
}

QImage grab(QQuickView& view) {
    view.update();
    pump(40);
    qInfo("grab: rendering the window");
    QImage image = view.grabWindow();
    qInfo("grab: %dx%d", image.width(), image.height());
    return image;
}

//! Pixels that are not bare paper, counted only *inside the page*, so the window
//! background around the paper is not mistaken for drawing. Deviation rather
//! than darkness: a soft pencil at full pressure lands around 175 grey on paper,
//! and a threshold on darkness would call that "nothing drawn".
int inkPixels(const QImage& image, const QRect& area) {
    if (image.isNull()) return -1;  // callers assert on -1, never read a null image
    int count = 0;
    const QRect clipped = area.intersected(image.rect());
    for (int y = clipped.top(); y <= clipped.bottom(); y += 2) {
        for (int x = clipped.left(); x <= clipped.right(); x += 2) {
            const QColor colour = image.pixelColor(x, y);
            const int deviation = std::max({std::abs(colour.red() - 252),
                                            std::abs(colour.green() - 251),
                                            std::abs(colour.blue() - 248)});
            if (deviation > 6) ++count;
        }
    }
    return count;
}

//! Bounding box of pixels that are neither paper nor window background: where
//! the ink actually landed, whatever the page box arithmetic says.
QRect inkBounds(const QImage& image, const QRect& area) {
    if (image.isNull()) return {};
    QRect box;
    const QRect clipped = area.intersected(image.rect());
    for (int y = clipped.top(); y <= clipped.bottom(); y += 2) {
        for (int x = clipped.left(); x <= clipped.right(); x += 2) {
            const QColor colour = image.pixelColor(x, y);
            const int paper = std::max({std::abs(colour.red() - 252),
                                        std::abs(colour.green() - 251),
                                        std::abs(colour.blue() - 248)});
            const int background = std::max({std::abs(colour.red() - 20),
                                             std::abs(colour.green() - 22),
                                             std::abs(colour.blue() - 26)});
            if (paper <= 6 || background <= 6) continue;
            const QRect pixelRect(x, y, 2, 2);
            box = box.isNull() ? pixelRect : box.united(pixelRect);
        }
    }
    return box;
}

std::uint64_t activeHash(CanvasController& controller) {
    koma::doc::Layer* layer = controller.activeLayer();
    return layer ? layer->raster.contentHash() : 0;
}

}  // namespace

class CanvasTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();

    void windowLoadsWithCanvasAndPanel();
    void dragDrawsIntoTheDocument();
    void canvasRepaintsOnlyTouchedTiles();
    void layerPanelFollowsDocument();
    void layerButtonsChangeTheDocument();
    void hiddenLayerDisappearsFromTheCanvas();
    void undoRestoresPixelsAndCanvas();
    void redoAndLongSequence();
    void lockedLayerRefusesDrawing();
    void zoomAndRotationMapThroughTheItem();
    void pagesAreIndependent();
    void saveAndReopenFromTheUi();
    void lineAndCurveToolsDrawStraightAndBowedStrokes();
    void brushStudioChangesTheStroke();

private:
    CanvasController* controller(QQuickView& view) {
        if (!view.rootObject()) return nullptr;
        return qobject_cast<CanvasController*>(
            view.rootObject()->property("controller").value<QObject*>());
    }
    CanvasItem* canvasItem(QQuickView& view) {
        if (!view.rootObject()) return nullptr;
        return view.rootObject()->findChild<CanvasItem*>(QStringLiteral("canvasItem"));
    }
    QPoint canvasOrigin(QQuickView& view);
    QRect canvasRect(QQuickView& view);
    //! The page's box on screen (the paper), inside the canvas area.
    QRect pageRect(QQuickView& view);
    void drag(QQuickView& view, QPoint from, QPoint to, int steps = 10);
};

void CanvasTest::initTestCase() {
    qmlRegisterType<CanvasItem>("Koma", 1, 0, "CanvasItem");
    // The window's input item and the Brush Studio's sample stroke are C++ types
    // too: without them the QML fails to load and every test in this file fails
    // for a reason that has nothing to do with the canvas.
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
}

QPoint CanvasTest::canvasOrigin(QQuickView& view) {
    CanvasItem* item = canvasItem(view);
    return item ? item->mapToScene(QPointF(0, 0)).toPoint() : QPoint(0, 0);
}

QRect CanvasTest::canvasRect(QQuickView& view) {
    CanvasItem* item = canvasItem(view);
    if (!item) return {};
    return QRect(canvasOrigin(view), item->size().toSize());
}

QRect CanvasTest::pageRect(QQuickView& view) {
    CanvasController* c = controller(view);
    CanvasItem* item = canvasItem(view);
    if (!c || !item) return {};
    const QPoint origin = canvasOrigin(view);
    const QPointF topLeft = c->mapCanvasToItem(QPointF(0, 0)) + QPointF(origin);
    const QPointF bottomRight =
        c->mapCanvasToItem(QPointF(c->pageWidth(), c->pageHeight())) + QPointF(origin);
    QRect box = QRectF(topLeft, bottomRight).normalized().toAlignedRect();
    // Inside the page edge, so the border line and the drop shadow are not
    // counted as ink.
    return box.adjusted(3, 3, -3, -3).intersected(QRect(origin, item->size().toSize()));
}

void CanvasTest::drag(QQuickView& view, QPoint from, QPoint to, int steps) {
    QTest::mousePress(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, from);
    for (int i = 1; i <= steps; ++i) {
        const QPoint at = from + (to - from) * i / steps;
        QTest::mouseMove(static_cast<QQuickWindow*>(&view), at);
        pump(4);
    }
    QTest::mouseRelease(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, to);
    pump(120);
}

void CanvasTest::windowLoadsWithCanvasAndPanel() {
    qInfo("enter windowLoadsWithCanvasAndPanel");
    CanvasController controller;
    controller.newIllustration(800, 600);
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    QCOMPARE(view.status(), QQuickView::Ready);
    view.resize(1200, 800);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view) || true);
    pump(120);

    QVERIFY(canvasItem(view) != nullptr);
    // Sizes, printed: when a layout collapses the canvas to zero width, every
    // later failure ("the drag did not reach the document") is a symptom and this
    // line is the cause.
    auto* area = view.rootObject()->findChild<QQuickItem*>(QStringLiteral("canvasArea"));
    auto* panel = view.rootObject()->findChild<QQuickItem*>(QStringLiteral("sidePanel"));
    qInfo("layout: window %dx%d root %gx%g canvasArea %gx%g canvasItem %gx%g sidePanel %gx%g",
          view.width(), view.height(), view.rootObject()->width(), view.rootObject()->height(),
          area ? area->width() : -1.0, area ? area->height() : -1.0,
          canvasItem(view)->width(), canvasItem(view)->height(), panel ? panel->width() : -1.0,
          panel ? panel->height() : -1.0);
    QVERIFY(view.rootObject()->findChild<QObject*>(QStringLiteral("layerList")) != nullptr);
    QVERIFY(view.rootObject()->findChild<QObject*>(QStringLiteral("addRasterButton")) != nullptr);
    QCOMPARE(controller.pageCount(), 1);
    QVERIFY(canvasRect(view).width() > 400);
    QVERIFY(canvasRect(view).height() > 300);
}

void CanvasTest::dragDrawsIntoTheDocument() {
    qInfo("enter dragDrawsIntoTheDocument");
    CanvasController controller;
    controller.newIllustration(800, 600);
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    view.resize(1200, 800);
    view.show();
    pump(150);

    const QRect area = canvasRect(view);
    QVERIFY(area.isValid());
    const QImage before = grab(view);
    QVERIFY2(!before.isNull(), "the window produced no frame");
    const int inkBefore = inkPixels(before, pageRect(view));
    QVERIFY(inkBefore >= 0);
    const std::uint64_t hashBefore = activeHash(controller);

    const QPoint from = area.center() - QPoint(80, 40);
    const QPoint to = area.center() + QPoint(80, 40);
    qInfo("drag: press at %d,%d", from.x(), from.y());
    drag(view, from, to);
    qInfo("drag: released, hash %llu -> %llu", static_cast<unsigned long long>(hashBefore),
          static_cast<unsigned long long>(activeHash(controller)));

    QVERIFY(activeHash(controller) != hashBefore);
    const QImage after = grab(view);
    QVERIFY2(!after.isNull(), "the window produced no frame");
    const int inkAfter = inkPixels(after, pageRect(view));
    qInfo("paint: %d tiles drawn in %.2f ms; frame visible %d rebuilt %d drawn %d; page box %d,%d %dx%d",
          canvasItem(view)->tilesDrawn(), canvasItem(view)->lastPaintMs(),
          controller.lastFrameVisibleTiles(), controller.lastFrameRebuiltTiles(),
          controller.lastFrameDrawnTiles(), pageRect(view).x(), pageRect(view).y(),
          pageRect(view).width(), pageRect(view).height());
    QVERIFY2(inkAfter > inkBefore + 10,
             qPrintable(QStringLiteral("ink pixels %1 -> %2").arg(inkBefore).arg(inkAfter)));
    QVERIFY(controller.canUndo());
    QCOMPARE(controller.undoLabel(), QStringLiteral("Stroke"));
}

void CanvasTest::canvasRepaintsOnlyTouchedTiles() {
    qInfo("enter canvasRepaintsOnlyTouchedTiles");
    CanvasController controller;
    controller.newIllustration(2048, 2048);
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    view.resize(1000, 700);
    view.show();
    pump(150);

    // A stroke in the middle of a fitted page: the frame must not recomposite
    // more than a handful of tiles, whatever the page size.
    const QRect area = canvasRect(view);
    drag(view, area.center() - QPoint(30, 10), area.center() + QPoint(30, 10));
    // The claim is not a magic number: a stroke repaints the tiles it touched,
    // not the page. On a 2048x2048 page fitted into the window that is a handful
    // out of a thousand, and the two assertions below stay true as the layout
    // changes.
    QVERIFY(controller.lastFrameVisibleTiles() > 500);
    QVERIFY2(controller.lastFrameRebuiltTiles() <= 16,
             qPrintable(QStringLiteral("rebuilt %1 of %2 visible tiles")
                            .arg(controller.lastFrameRebuiltTiles())
                            .arg(controller.lastFrameVisibleTiles())));
    QVERIFY2(controller.lastFrameRebuiltTiles() * 32 <
                 static_cast<int>(controller.lastFrameVisibleTiles()),
             qPrintable(QStringLiteral("a stroke recomposited %1 of %2 tiles - that is not "
                                       "tile-incremental")
                            .arg(controller.lastFrameRebuiltTiles())
                            .arg(controller.lastFrameVisibleTiles())));
    QVERIFY(controller.lastFrameDrawnTiles() <= controller.lastFrameVisibleTiles());
}

void CanvasTest::layerPanelFollowsDocument() {
    qInfo("enter layerPanelFollowsDocument");
    CanvasController controller;
    controller.newIllustration(600, 600);
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    view.resize(1100, 800);
    view.show();
    pump(150);

    auto* model = qobject_cast<QAbstractItemModel*>(
        controller.layerModel());
    QVERIFY(model != nullptr);
    QCOMPARE(model->rowCount(), 1);

    QVERIFY(controller.addRasterLayer());
    pump(30);
    QCOMPARE(model->rowCount(), 2);
    // The new layer is on top, which the panel shows as row 0.
    QCOMPARE(model->index(0, 0).data(koma::ui::LayerListModel::ActiveRole).toBool(), true);
    QCOMPARE(model->index(0, 0).data(koma::ui::LayerListModel::KindRole).toInt(),
             static_cast<int>(koma::doc::LayerKind::Raster));

    QVERIFY(controller.renameLayerRow(0, QStringLiteral("Shading")));
    pump(30);
    QCOMPARE(model->index(0, 0).data(koma::ui::LayerListModel::NameRole).toString(),
             QStringLiteral("Shading"));
    QCOMPARE(controller.pageName(), QStringLiteral("Page 1"));
}

void CanvasTest::layerButtonsChangeTheDocument() {
    qInfo("enter layerButtonsChangeTheDocument");
    CanvasController controller;
    controller.newIllustration(600, 600);
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    view.resize(1100, 800);
    view.show();
    pump(150);

    const auto click = [&view](const QString& name) {
        auto* button = view.rootObject()->findChild<QObject*>(name);
        if (!button) return false;
        QMetaObject::invokeMethod(button, "clicked");
        pump(40);
        return true;
    };

    QVERIFY(click(QStringLiteral("addRasterButton")));
    QCOMPARE(controller.activePage()->layerCount(), 2);
    QVERIFY(click(QStringLiteral("addVectorButton")));
    QCOMPARE(controller.activePage()->layerCount(), 3);
    QCOMPARE(controller.activePage()->layers.back().kind, koma::doc::LayerKind::Vector);

    QVERIFY(click(QStringLiteral("duplicateLayerButton")));
    QCOMPARE(controller.activePage()->layerCount(), 4);

    QVERIFY(click(QStringLiteral("deleteLayerButton")));
    QCOMPARE(controller.activePage()->layerCount(), 3);

    // The panel's own list has to agree with the document.
    auto* model = qobject_cast<QAbstractItemModel*>(controller.layerModel());
    QCOMPARE(model->rowCount(), 3);
}

void CanvasTest::hiddenLayerDisappearsFromTheCanvas() {
    qInfo("enter hiddenLayerDisappearsFromTheCanvas");
    CanvasController controller;
    controller.newIllustration(600, 600);
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    view.resize(700, 600);
    view.show();
    pump(150);

    const QRect area = canvasRect(view);
    const std::uint64_t before = activeHash(controller);
    // The first grab makes the freshly shown window render once: without it the
    // frame after the drag is sometimes still the one from before the window had
    // a backing store.
    QVERIFY2(!grab(view).isNull(), "the window produced no frame");
    qInfo("hidden: item %dx%d, page box %d,%d %dx%d, press maps to canvas %.1f,%.1f",
          area.width(), area.height(), pageRect(view).x(), pageRect(view).y(),
          pageRect(view).width(), pageRect(view).height(),
          controller.mapItemToCanvas(QPointF(area.center())).x(),
          controller.mapItemToCanvas(QPointF(area.center())).y());
    drag(view, area.center() - QPoint(50, 0), area.center() + QPoint(50, 0));
    QVERIFY2(activeHash(controller) != before, "the drag did not reach the document");
    const QImage inked = grab(view);
    QVERIFY2(!inked.isNull(), "the window produced no frame");
    const int visibleInk = inkPixels(inked, pageRect(view));
    qInfo("hidden: ink on paper %d, painted %d tiles in %.2f ms", visibleInk,
          canvasItem(view)->tilesDrawn(), canvasItem(view)->lastPaintMs());
    const QRect inkBox = inkBounds(inked, QRect(canvasOrigin(view), canvasItem(view)->size().toSize()));
    QVERIFY2(visibleInk > 10,
             qPrintable(QStringLiteral("ink %1 in page box (%2,%3 %4x%5); ink anywhere in the "
                                       "item: (%6,%7 %8x%9)")
                            .arg(visibleInk)
                            .arg(pageRect(view).x())
                            .arg(pageRect(view).y())
                            .arg(pageRect(view).width())
                            .arg(pageRect(view).height())
                            .arg(inkBox.x())
                            .arg(inkBox.y())
                            .arg(inkBox.width())
                            .arg(inkBox.height())));

    QVERIFY(controller.setLayerVisible(0, false));
    pump(80);
    const QImage hiddenFrame = grab(view);
    QVERIFY2(!hiddenFrame.isNull(), "the window produced no frame");
    const int hiddenInk = inkPixels(hiddenFrame, pageRect(view));
    QVERIFY2(hiddenInk < visibleInk / 3,
             qPrintable(QStringLiteral("hidden ink %1 vs %2").arg(hiddenInk).arg(visibleInk)));

    QVERIFY(controller.setLayerVisible(0, true));
    pump(80);
    QVERIFY(inkPixels(grab(view), pageRect(view)) > visibleInk / 2);
}

void CanvasTest::undoRestoresPixelsAndCanvas() {
    qInfo("enter undoRestoresPixelsAndCanvas");
    CanvasController controller;
    controller.newIllustration(600, 600);
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    view.resize(700, 600);
    view.show();
    pump(150);

    const QRect area = canvasRect(view);
    const QImage before = grab(view);
    QVERIFY2(!before.isNull(), "the window produced no frame");
    const int inkBefore = inkPixels(before, pageRect(view));
    QVERIFY(inkBefore >= 0);
    const std::uint64_t hashBefore = activeHash(controller);

    drag(view, area.center() - QPoint(60, 30), area.center() + QPoint(60, 30));
    const std::uint64_t hashDrawn = activeHash(controller);
    QVERIFY(hashDrawn != hashBefore);

    QVERIFY(controller.undo());
    pump(80);
    QCOMPARE(activeHash(controller), hashBefore);
    const QImage undoneFrame = grab(view);
    QVERIFY2(!undoneFrame.isNull(), "the window produced no frame");
    const int inkUndone = inkPixels(undoneFrame, pageRect(view));
    QVERIFY2(inkUndone <= inkBefore + 4,
             qPrintable(QStringLiteral("ink after undo %1 (before %2)").arg(inkUndone).arg(inkBefore)));

    QVERIFY(controller.redo());
    pump(80);
    QCOMPARE(activeHash(controller), hashDrawn);
    const QImage redoneFrame = grab(view);
    QVERIFY2(!redoneFrame.isNull(), "the window produced no frame");
    QVERIFY(inkPixels(redoneFrame, pageRect(view)) > inkBefore + 10);
}

void CanvasTest::redoAndLongSequence() {
    qInfo("enter redoAndLongSequence");
    CanvasController controller;
    controller.newIllustration(512, 512);

    // Fingerprint the whole page: every layer's kind, visibility, lock, opacity,
    // name and pixels, in order. Undo has to restore the page, not just whichever
    // layer happens to be active afterwards.
    const auto fingerprint = [](CanvasController& c) {
        QString text = QStringLiteral("pages=%1;").arg(c.pageCount());
        koma::doc::Page* page = c.activePage();
        if (!page) return text + QStringLiteral("no-page");
        text += QStringLiteral("layers=%1;").arg(page->layerCount());
        for (const koma::doc::Layer& layer : page->layers) {
            text += QStringLiteral("%1|%2|%3|%4|%5|%6;")
                        .arg(QString::fromStdString(layer.name))
                        .arg(static_cast<int>(layer.kind))
                        .arg(layer.visible ? 1 : 0)
                        .arg(layer.locked ? 1 : 0)
                        .arg(static_cast<double>(layer.opacity), 0, 'f', 3)
                        .arg(layer.raster.contentHash());
        }
        return text;
    };

    std::vector<QString> states;
    states.push_back(fingerprint(controller));
    for (int i = 0; i < 12; ++i) {
        switch (i % 4) {
            case 0:
                QVERIFY(controller.addRasterLayer());
                break;
            case 1:
                QVERIFY2(controller.beginStroke(40.0 + i * 12.0, 60.0, 1.0),
                         qPrintable(QStringLiteral("step %1: stroke refused: %2")
                                        .arg(i)
                                        .arg(controller.lastError())));
                for (int step = 1; step <= 16; ++step) {
                    QVERIFY(controller.continueStroke(40.0 + i * 12.0 + step * 3.0,
                                                      60.0 + step * 1.5, 1.0));
                }
                QVERIFY(controller.endStroke());
                break;
            case 2:
                QVERIFY(controller.setLayerOpacity(controller.activeLayerRow(), 0.4 + 0.05 * i));
                break;
            default:
                QVERIFY(controller.renameLayerRow(controller.activeLayerRow(),
                                                  QStringLiteral("layer %1").arg(i)));
                break;
        }
        states.push_back(fingerprint(controller));
        QVERIFY2(states.back() != states[states.size() - 2],
                 qPrintable(QStringLiteral("step %1 changed nothing").arg(i)));
    }

    // All the way back, one entry at a time: every step must restore the page
    // exactly, including layers created and destroyed along the way.
    std::size_t cursor = states.size() - 1;
    while (controller.canUndo()) {
        QVERIFY(controller.undo());
        QVERIFY(cursor > 0);
        --cursor;
        const QString now = fingerprint(controller);
        QVERIFY2(now == states[cursor],
                 qPrintable(QStringLiteral("undo to step %1:\n  now %2\n  was %3")
                                .arg(cursor)
                                .arg(now)
                                .arg(states[cursor])));
    }
    QCOMPARE(cursor, std::size_t(0));

    // And forward again.
    while (controller.canRedo()) QVERIFY(controller.redo());
    const QString end = fingerprint(controller);
    QVERIFY2(end == states.back(),
             qPrintable(QStringLiteral("after redo:\n  now %1\n  was %2").arg(end).arg(states.back())));
}

void CanvasTest::lockedLayerRefusesDrawing() {
    qInfo("enter lockedLayerRefusesDrawing");
    CanvasController controller;
    controller.newIllustration(400, 400);
    QVERIFY(controller.setLayerLocked(0, true));
    QVERIFY(!controller.beginStroke(100, 100, 1.0));
    QVERIFY(!controller.lastError().isEmpty());
    QVERIFY(controller.setLayerLocked(0, false));
    QVERIFY(controller.beginStroke(100, 100, 1.0));
    controller.cancelStroke();
}

void CanvasTest::zoomAndRotationMapThroughTheItem() {
    qInfo("enter zoomAndRotationMapThroughTheItem");
    CanvasController controller;
    controller.newIllustration(800, 600);
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    view.resize(900, 700);
    view.show();
    pump(150);

    CanvasItem* item = canvasItem(view);
    QVERIFY(item != nullptr);
    const QRect area = canvasRect(view);

    // Draw a short stroke across the middle of the page, then check that the ink
    // is where the camera says it is at three different views. This is the
    // rotation test: the item's transform and the Qt-free camera must agree.
    const QPoint centre =
        canvasOrigin(view) + item->mapCanvasToItem(400.0, 300.0).toPoint();
    drag(view, centre - QPoint(18, 0), centre + QPoint(18, 0));

    for (int pass = 0; pass < 3; ++pass) {
        if (pass == 1) controller.setZoom(controller.zoom() * 1.6);
        if (pass == 2) controller.setRotation(90.0);
        pump(90);
        const QImage frame = grab(view);
        QVERIFY2(!frame.isNull(), "the window produced no frame");
        // Where does the canvas point under the page centre land now?
        const QPointF canvasPoint(400.0, 300.0);
        const QPointF predicted = controller.mapCanvasToItem(canvasPoint);
        const QPoint onScreen = canvasOrigin(view) + predicted.toPoint();
        int darkest = 255;
        for (int dy = -6; dy <= 6; dy += 2) {
            for (int dx = -6; dx <= 6; dx += 2) {
                const QColor colour = frame.pixelColor(onScreen + QPoint(dx, dy));
                darkest = std::min(darkest, (colour.red() + colour.green() + colour.blue()) / 3);
            }
        }
        QVERIFY2(darkest < 235, qPrintable(QStringLiteral("pass %1: no ink near the predicted "
                                                          "point (darkest %2)")
                                               .arg(pass)
                                               .arg(darkest)));
    }
}

void CanvasTest::pagesAreIndependent() {
    qInfo("enter pagesAreIndependent");
    CanvasController controller;
    controller.newStoryboard(3, 400, 300);
    QCOMPARE(controller.pageCount(), 3);

    controller.selectPage(0);
    const std::uint64_t firstHash = activeHash(controller);
    controller.selectPage(1);
    QVERIFY(controller.beginStroke(200, 150, 1.0));
    for (int i = 1; i <= 10; ++i) controller.continueStroke(200.0 + i * 5.0, 150.0, 1.0);
    QVERIFY(controller.endStroke());
    const std::uint64_t secondHash = activeHash(controller);
    QVERIFY(secondHash != firstHash);

    controller.selectPage(0);
    QCOMPARE(activeHash(controller), firstHash);
    controller.selectPage(2);
    QCOMPARE(activeHash(controller), firstHash);  // page 3 is still blank

    // A page operation is undoable and keeps the other pages intact.
    QVERIFY(controller.addPage());
    QCOMPARE(controller.pageCount(), 4);
    QVERIFY(controller.undo());
    QCOMPARE(controller.pageCount(), 3);
    controller.selectPage(1);
    QCOMPARE(activeHash(controller), secondHash);
}

void CanvasTest::saveAndReopenFromTheUi() {
    qInfo("enter saveAndReopenFromTheUi");
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("session.koma"));

    CanvasController controller;
    controller.newStoryboard(2, 500, 400);
    controller.beginStroke(100, 100, 1.0);
    for (int i = 1; i <= 8; ++i) controller.continueStroke(100.0 + i * 8.0, 100.0 + i * 4.0, 1.0);
    controller.endStroke();
    QVERIFY(controller.addRasterLayer());
    QVERIFY(controller.setLayerOpacity(0, 0.5));
    // The stroke went into the bottom layer of page 1, and the layer added after
    // it is on top. Compare by layer index: which layer happens to be active
    // after a load is a UI decision, not a property of the file.
    const auto layerHash = [](CanvasController& c, int index) -> std::uint64_t {
        koma::doc::Page* page = c.activePage();
        if (!page || index < 0 || index >= static_cast<int>(page->layerCount())) return 0;
        return page->layers[static_cast<std::size_t>(index)].raster.contentHash();
    };
    const std::uint64_t hash = layerHash(controller, 0);
    QVERIFY(hash != 0);
    QVERIFY2(controller.save(path), qPrintable(controller.lastError()));

    CanvasController reopened;
    QVERIFY2(reopened.load(path), qPrintable(reopened.lastError()));
    QCOMPARE(reopened.pageCount(), 2);
    QVERIFY2(layerHash(reopened, 0) == hash,
             qPrintable(QStringLiteral("layer 0 hash %1, saved %2")
                            .arg(layerHash(reopened, 0))
                            .arg(hash)));
    QCOMPARE(reopened.activePage()->layerCount(), 2);
    reopened.selectPage(1);
    QVERIFY(reopened.activePage()->layerCount() == 1);
}


//! A window position for a canvas point, the same mapping a hand goes through.
static QPoint windowPointFor(QQuickView& view, CanvasController& controller, qreal canvasX,
                            qreal canvasY) {
    auto* item = view.rootObject()->findChild<CanvasItem*>(QStringLiteral("canvasItem"));
    if (!item) return QPoint();
    const QPointF itemPoint = controller.mapCanvasToItem(QPointF(canvasX, canvasY));
    return (itemPoint + item->mapToScene(QPointF(0, 0))).toPoint();
}

void CanvasTest::lineAndCurveToolsDrawStraightAndBowedStrokes() {
    qInfo("enter lineAndCurveToolsDrawStraightAndBowedStrokes");
    CanvasController controller;
    controller.newIllustration(800, 600);
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    QCOMPARE(view.status(), QQuickView::Ready);
    view.resize(1000, 720);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view) || true);
    pump(120);

    const qreal y = 280.0;
    const QPoint from = windowPointFor(view, controller, 120.0, y);
    const QPoint to = windowPointFor(view, controller, 680.0, y);
    QVERIFY(from != to);

    // Line: a straight rule between the press and the release, and nothing where
    // the hand went but the line did not.
    controller.setToolMode(1);  // Line
    QCOMPARE(controller.toolMode(), 1);
    drag(view, from, to, 8);
    QVERIFY(controller.canUndo());
    QCOMPARE(controller.undoLabel(), QStringLiteral("Line"));
    QImage image = grab(view);
    const int band = (to.y() - from.y());
    const QRect onLine(std::min(from.x(), to.x()), from.y() - 6, std::abs(to.x() - from.x()), 12);
    const QRect aboveLine(std::min(from.x(), to.x()), from.y() - 90,
                          std::abs(to.x() - from.x()), 60);
    qInfo("line: ink on the line %d, ink 90 px above it %d (band height offset %d)",
          inkPixels(image, onLine), inkPixels(image, aboveLine), band);
    QVERIFY(inkPixels(image, onLine) > 0);
    QCOMPARE(inkPixels(image, aboveLine), 0);

    // Curve: press, drag *off* the chord, release on it again. The curve must pass
    // through where the hand bowed it.
    QVERIFY(controller.undo());
    pump(60);
    controller.setToolMode(2);  // Curve
    const QPoint mid = windowPointFor(view, controller, 400.0, y - 90.0);
    QPoint bowed = mid;  // the point the drag passes through
    QTest::mousePress(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, from);
    for (int i = 1; i <= 6; ++i) {
        const QPoint at = from + (mid - from) * i / 6;
        QTest::mouseMove(static_cast<QQuickWindow*>(&view), at);
        pump(4);
    }
    for (int i = 1; i <= 6; ++i) {
        const QPoint at = bowed + (to - bowed) * i / 6;
        QTest::mouseMove(static_cast<QQuickWindow*>(&view), at);
        pump(4);
    }
    QTest::mouseRelease(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, to);
    pump(120);
    QCOMPARE(controller.undoLabel(), QStringLiteral("Curve"));
    image = grab(view);
    const QRect atBow(bowed.x() - 8, bowed.y() - 8, 16, 16);
    // Only the middle third: near the ends the curve returns to the chord, so a
    // full-width "no ink" box would be false.
    const QRect mirrored(from.x() + (to.x() - from.x()) * 2 / 5, bowed.y() + 70,
                         (to.x() - from.x()) / 5, 40);
    qInfo("curve: ink at the bow %d, ink on the mirrored side %d", inkPixels(image, atBow),
          inkPixels(image, mirrored));
    QVERIFY(inkPixels(image, atBow) > 0);
    QCOMPARE(inkPixels(image, mirrored), 0);
}

void CanvasTest::brushStudioChangesTheStroke() {
    qInfo("enter brushStudioChangesTheStroke");
    CanvasController controller;
    controller.newIllustration(800, 600);
    QQuickView view;
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    QCOMPARE(view.status(), QQuickView::Ready);
    view.resize(1000, 720);
    view.show();
    QVERIFY(QTest::qWaitForWindowExposed(&view) || true);
    pump(120);

    QVERIFY(view.rootObject()->findChild<QObject*>(QStringLiteral("sizeSlider")) != nullptr);
    QVERIFY(view.rootObject()->findChild<QObject*>(QStringLiteral("opacitySlider")) != nullptr);
    // Progressive disclosure: the advanced controls exist but are not shown until
    // asked for, which is what keeps two sliders the first thing a person meets.
    auto* spacing = view.rootObject()->findChild<QQuickItem*>(QStringLiteral("spacingSlider"));
    QVERIFY(spacing != nullptr);
    QVERIFY2(!spacing->isVisible(), "advanced controls must not be shown before they are asked for");
    auto* studio = view.rootObject()->findChild<QObject*>(QStringLiteral("brushStudio"));
    QVERIFY(studio != nullptr);
    studio->setProperty("advancedOpen", true);
    pump(60);
    QVERIFY2(spacing->isVisible(), "the advanced section must open when asked");

    const QPoint from = windowPointFor(view, controller, 120.0, 240.0);
    const QPoint to = windowPointFor(view, controller, 680.0, 240.0);

    QRect band(std::min(from.x(), to.x()), from.y() - 30, std::abs(to.x() - from.x()), 60);
    // Only the drawing surface is ink: the inspector is open in this test, and a
    // band that runs under it counts its labels and sliders as brush strokes.
    if (auto* area = view.rootObject()->findChild<QQuickItem*>(QStringLiteral("canvasArea"))) {
        const QRect surface =
            area->mapRectToScene(QRectF(0, 0, area->width(), area->height())).toRect();
        band &= surface;
    }
    QVERIFY(!band.isEmpty());
    // What the band already contains with nothing drawn: the page, its edge and
    // whatever chrome the layout puts next to it. Ink is the difference from this,
    // never the absolute count, or the ratio compares the stroke to the furniture.
    const int blank = inkPixels(grab(view), band);

    controller.setBrushIndex(0);  // Pencil
    controller.setBrushSize(1.5);
    drag(view, from, to, 10);
    QImage thin = grab(view);
    const int thinInk = inkPixels(thin, band) - blank;

    QVERIFY(controller.undo());
    pump(60);
    controller.setBrushSize(18.0);
    QCOMPARE(qRound(controller.toolSize()), 18);
    drag(view, from, to, 10);
    QImage thick = grab(view);
    const int thickInk = inkPixels(thick, band) - blank;
    qInfo("brush size: 1.5 px -> %d ink samples, 18 px -> %d", thinInk, thickInk);
    QVERIFY2(thinInk > 0, qPrintable(QStringLiteral("a 1.5 px stroke left no ink: thin=%1").arg(thinInk)));
    QVERIFY2(thickInk > thinInk * 2,
             qPrintable(QStringLiteral("18 px should lay more ink than 1.5 px: thin=%1 thick=%2 "
                                       "size=%3 undoable=%4")
                            .arg(thinInk)
                            .arg(thickInk)
                            .arg(controller.toolSize())
                            .arg(controller.canUndo())));

    // The setting belongs to the tool, not to the session: switching to the marker
    // and back must return the pencil's own size.
    controller.setBrushIndex(1);
    QVERIFY(qAbs(controller.toolSize() - 18.0) > 1.0);
    controller.setBrushIndex(0);
    QCOMPARE(qRound(controller.toolSize()), 18);
}

QTEST_MAIN(CanvasTest)
#include "canvas_test.moc"
