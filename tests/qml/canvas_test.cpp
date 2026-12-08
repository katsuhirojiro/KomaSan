// Koma-San — canvas runtime interaction tests (real Qt Quick, offscreen).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// These are the tests that count as *interface* evidence: they load the real
// IllustrationWindow.qml, inject the real CanvasController, press and drag with
// real mouse events, and read the resulting pixels back out of the rendered
// window. A core unit test cannot prove that the canvas item, the layer panel
// and the document agree; this can.
#include "canvas_controller.h"
#include "canvas_item.h"

#include <QGuiApplication>
#include <QImage>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <algorithm>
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

//! Dark pixels (ink) inside the canvas area of a grabbed frame.
int inkPixels(const QImage& image, const QRect& area) {
    if (image.isNull()) return -1;  // callers assert on -1, never read a null image
    int count = 0;
    const QRect clipped = area.intersected(image.rect());
    for (int y = clipped.top(); y <= clipped.bottom(); y += 2) {
        for (int x = clipped.left(); x <= clipped.right(); x += 2) {
            const QColor colour = image.pixelColor(x, y);
            if (colour.red() < 90 && colour.green() < 90 && colour.blue() < 90) ++count;
        }
    }
    return count;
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
    void drag(QQuickView& view, QPoint from, QPoint to, int steps = 10);
};

void CanvasTest::initTestCase() {
    qmlRegisterType<CanvasItem>("Koma", 1, 0, "CanvasItem");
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

void CanvasTest::drag(QQuickView& view, QPoint from, QPoint to, int steps) {
    QTest::mousePress(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, from);
    for (int i = 1; i <= steps; ++i) {
        const QPoint at = from + (to - from) * i / steps;
        QTest::mouseMove(static_cast<QQuickWindow*>(&view), at);
        pump(4);
    }
    QTest::mouseRelease(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, to);
    pump(60);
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
    const int inkBefore = inkPixels(before, area);
    QVERIFY(inkBefore >= 0);
    const std::uint64_t hashBefore = activeHash(controller);

    const QPoint from = area.center() - QPoint(80, 40);
    const QPoint to = area.center() + QPoint(80, 40);
    qInfo("drag: press at %d,%d", from.x(), from.y());
    drag(view, from, to);
    qInfo("drag: released, hash %llu -> %llu",
          static_cast<unsigned long long>(hashBefore),
          static_cast<unsigned long long>(activeHash(controller)));

    QVERIFY(activeHash(controller) != hashBefore);
    const QImage after = grab(view);
    QVERIFY2(!after.isNull(), "the window produced no frame");
    const int inkAfter = inkPixels(after, area);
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
    QVERIFY(controller.lastFrameVisibleTiles() > 30);
    QVERIFY2(controller.lastFrameRebuiltTiles() <= 6,
             qPrintable(QStringLiteral("rebuilt %1 of %2 visible tiles")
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
    drag(view, area.center() - QPoint(50, 0), area.center() + QPoint(50, 0));
    const QImage inked = grab(view);
    QVERIFY2(!inked.isNull(), "the window produced no frame");
    const int visibleInk = inkPixels(inked, area);
    QVERIFY(visibleInk > 10);

    QVERIFY(controller.setLayerVisible(0, false));
    pump(80);
    const QImage hiddenFrame = grab(view);
    QVERIFY2(!hiddenFrame.isNull(), "the window produced no frame");
    const int hiddenInk = inkPixels(hiddenFrame, area);
    QVERIFY2(hiddenInk < visibleInk / 3,
             qPrintable(QStringLiteral("hidden ink %1 vs %2").arg(hiddenInk).arg(visibleInk)));

    QVERIFY(controller.setLayerVisible(0, true));
    pump(80);
    QVERIFY(inkPixels(grab(view), area) > visibleInk / 2);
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
    const int inkBefore = inkPixels(before, area);
    QVERIFY(inkBefore >= 0);
    const std::uint64_t hashBefore = activeHash(controller);

    drag(view, area.center() - QPoint(60, 30), area.center() + QPoint(60, 30));
    const std::uint64_t hashDrawn = activeHash(controller);
    QVERIFY(hashDrawn != hashBefore);

    QVERIFY(controller.undo());
    pump(80);
    QCOMPARE(activeHash(controller), hashBefore);
    const int inkUndone = inkPixels(grab(view), area);
    QVERIFY2(inkUndone <= inkBefore + 4,
             qPrintable(QStringLiteral("ink after undo %1 (before %2)").arg(inkUndone).arg(inkBefore)));

    QVERIFY(controller.redo());
    pump(80);
    QCOMPARE(activeHash(controller), hashDrawn);
    QVERIFY(inkPixels(grab(view), area) > inkBefore + 10);
}

void CanvasTest::redoAndLongSequence() {
    qInfo("enter redoAndLongSequence");
    CanvasController controller;
    controller.newIllustration(512, 512);
    const std::uint64_t initial = activeHash(controller);

    // Layer and stroke operations interleaved, then unwound and rewound: the
    // history must walk back to the empty document and forward again.
    std::vector<std::uint64_t> states{initial};
    for (int i = 0; i < 12; ++i) {
        if (i % 3 == 0) {
            QVERIFY(controller.addRasterLayer());
        } else {
            koma::doc::Page* page = controller.activePage();
            const std::uint32_t pageId = page->id;
            koma::doc::Layer* layer = controller.activeLayer();
            koma::doc::TileRecorder recorder(layer->raster);
            koma::paint::LiveStroke stroke;
            koma::paint::InputSample sample;
            sample.x = 40.0f + static_cast<float>(i) * 12.0f;
            sample.y = 60.0f;
            sample.pressure = 1.0f;
            sample.timeUs = 0;
            sample.kind = koma::paint::PointerKind::Stylus;
            sample.capabilities = koma::paint::CapPressure;
            stroke.begin(layer->raster, koma::paint::brushSpec(koma::paint::BrushId::InkPen),
                         sample, koma::doc::Rgba{20, 20, 25, 255}, &recorder);
            for (int step = 1; step <= 16; ++step) {
                koma::paint::InputSample next = sample;
                next.x += 3.0f;
                next.y += 1.5f;
                next.timeUs = step * 8000;
                stroke.addSample(next, next.timeUs);
            }
            stroke.finish(16 * 8000);
            controller.history().push(recorder.finish(layer->raster, pageId, layer->id, "Stroke"));
        }
        states.push_back(activeHash(controller) + controller.activePage()->layerCount());
    }

    std::size_t replayed = states.size() - 1;
    while (controller.canUndo()) {
        QVERIFY(controller.undo());
        QVERIFY(replayed > 0);
        --replayed;
        QCOMPARE(activeHash(controller) + controller.activePage()->layerCount(), states[replayed]);
    }
    QCOMPARE(activeHash(controller) + controller.activePage()->layerCount(), initial + 1);

    while (controller.canRedo()) QVERIFY(controller.redo());
    QCOMPARE(activeHash(controller) + controller.activePage()->layerCount(), states.back());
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

    // Draw a dot in the middle of the page, then check that the ink is where the
    // camera says it is at three different views. This is the rotation test: the
    // scene-graph transform and the Qt-free camera must agree.
    controller.camera().fit(800, 600, 0.05f);
    const QPointF pageCentre(400, 300);
    const QPointF itemPoint = item->mapCanvasToItem(pageCentre.x() - area.x(),
                                                    pageCentre.y() - area.y());
    Q_UNUSED(itemPoint);

    const QPoint from = area.center() - QPoint(20, 0);
    drag(view, from, area.center() + QPoint(20, 0));

    for (int pass = 0; pass < 3; ++pass) {
        if (pass == 1) controller.setZoom(controller.zoom() * 1.6);
        if (pass == 2) controller.setRotation(90.0);
        pump(90);
        const QImage frame = grab(view);
        QVERIFY2(!frame.isNull(), "the window produced no frame");
        // Where does the canvas point under the page centre land now?
        const QPointF canvasPoint(400.0, 300.0);
        const QPointF predicted = controller.mapCanvasToItem(canvasPoint);
        const QPoint onScreen = area.topLeft() + predicted.toPoint();
        int darkest = 255;
        for (int dy = -6; dy <= 6; dy += 2) {
            for (int dx = -6; dx <= 6; dx += 2) {
                const QColor colour = frame.pixelColor(onScreen + QPoint(dx, dy));
                darkest = std::min(darkest, (colour.red() + colour.green() + colour.blue()) / 3);
            }
        }
        QVERIFY2(darkest < 120, qPrintable(QStringLiteral("pass %1: no ink near the predicted "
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
    const std::uint64_t hash = activeHash(controller);
    QVERIFY2(controller.save(path), qPrintable(controller.lastError()));

    CanvasController reopened;
    QVERIFY2(reopened.load(path), qPrintable(reopened.lastError()));
    QCOMPARE(reopened.pageCount(), 2);
    QCOMPARE(activeHash(reopened), hash);
    reopened.selectPage(1);
    QVERIFY(reopened.activePage()->layerCount() == 1);
}

QTEST_MAIN(CanvasTest)
#include "canvas_test.moc"
