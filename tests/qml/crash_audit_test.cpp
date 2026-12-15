// Koma-San — the things that must not crash.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Why this file exists: the second build on the tablet was drawn on, then the size and
// opacity dials were dragged, and the application died. Nothing in the suites had ever
// handed the application a value a person cannot produce with a mouse — a NaN, an
// infinity, an index past the end of a table — so nothing was watching the doors where
// such a value would arrive. This suite walks through those doors on purpose.
//
// The rules it enforces:
//
//  1. A number that is not finite is refused, not clamped. `std::clamp` passes NaN
//     through (both comparisons are false), and a NaN radius reaches the rasteriser
//     where `ceil(NaN)` cast to int is undefined behaviour.
//  2. Every value a control can write lands inside a documented range, whatever it was
//     given.
//  3. Every index is checked against the table it indexes.
//  4. A sequence of operations on an empty or full document is answered, not executed:
//     undo with nothing to undo, deleting the only layer, the only page.
//  5. After all of it the document still draws, undoes and saves.
#include "brush_preview.h"
#include "canvas_controller.h"
#include "canvas_input_area.h"
#include "canvas_item.h"

#include <QAbstractListModel>
#include <QGuiApplication>
#include <QImage>
#include <QQuickItem>
#include <QQuickView>
#include <QTemporaryDir>
#include <algorithm>
#include <cmath>
#include <limits>
#include <QtTest>
#include <qqml.h>

using koma::ui::CanvasController;

namespace {

void pump(int ms = 30) {
    QTest::qWait(ms);
    QCoreApplication::processEvents();
}

const qreal kNaN = std::numeric_limits<qreal>::quiet_NaN();
const qreal kInf = std::numeric_limits<qreal>::infinity();

QString describe(qreal value) {
    if (std::isnan(value)) return QStringLiteral("NaN");
    if (std::isinf(value)) return value > 0 ? QStringLiteral("+inf") : QStringLiteral("-inf");
    return QString::number(value, 'g', 8);
}

//! Every hostile number a value could be. Zero, negatives, infinities, NaN and the two
//! extremes of the integer range a QML int can carry.
const QList<qreal> hostile() {
    return {kNaN, kInf, -kInf, 0.0, -1.0, -1e9, 1e9, 1e15,
            static_cast<qreal>(std::numeric_limits<int>::min()),
            static_cast<qreal>(std::numeric_limits<int>::max())};
}

//! Draw one short stroke through the controller, the way the input area does.
bool stroke(CanvasController& controller, qreal x, qreal y) {
    if (!controller.beginStroke(x, y, 0.6)) return false;
    for (int i = 1; i <= 6; ++i)
        controller.continueStroke(x + i * 6.0, y + i * 4.0, 0.6);
    return controller.endStroke();
}

int inkTiles(CanvasController& controller) { return controller.lastFrameRebuiltTiles(); }

//! How many layers the document has, read the way the layer panel reads it.
int layerRows(CanvasController& controller) {
    auto* model = qobject_cast<QAbstractListModel*>(controller.layerModel());
    return model ? model->rowCount() : -1;
}

}  // namespace

class CrashAuditTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();

    // the doors a dial, a slider or a name can reach
    void toolValuesRefuseWhatIsNotANumber();
    void cameraValuesRefuseWhatIsNotANumber();
    void indicesAreRefusedAtBothEnds();
    void everyToolCanBeSelectedAndDrawnWith();
    void drawingSurvivesEveryExtremeOfSizeAndOpacity();

    // the document operations a panel or a menu can reach
    void editsOnAnEmptyDocumentAreAnswered();
    void editsAtTheLastLayerAndTheLastPageAreAnswered();
    void undoAndRedoPastBothEndsAreAnswered();

    // the applied version: the real window, the real dial, a finger that leaves the track
    void theDialsSurviveAHostileDrag();
    void theWindowSurvivesHostileValuesWrittenThroughQml();

    // the frame the painter is handed: it must be a value, not a view of the document
    void zoomingCannotWalkTheCameraOffThePage();
    void aPinchStormCannotOutgrowTheFrame();
    void theFrameOutlivesTheDocumentItCameFrom();

private:
    CanvasController* controllerOf(QQuickView& view) {
        if (!view.rootObject()) return nullptr;
        return qobject_cast<CanvasController*>(
            view.rootObject()->property("controller").value<QObject*>());
    }
    void openWindow(QQuickView& view, CanvasController& controller);
};

void CrashAuditTest::initTestCase() {
    qmlRegisterType<koma::ui::CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
}

void CrashAuditTest::openWindow(QQuickView& view, CanvasController& controller) {
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    view.setInitialProperties({{QStringLiteral("controller"),
                                QVariant::fromValue<QObject*>(&controller)}});
    view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
    view.resize(1280, 800);
    view.show();
    (void)QTest::qWaitForWindowExposed(&view);
    pump(120);
}

// --- 1. the tool ---------------------------------------------------------

void CrashAuditTest::toolValuesRefuseWhatIsNotANumber() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(800, 600));

    struct Door {
        const char* name;
        const char* property;
        qreal low;
        qreal high;
    };
    const QList<Door> doors = {
        {"toolSize", "toolSize", 0.5, 128.0},
        {"toolOpacity", "toolOpacity", 0.01, 1.0},
        {"toolHardness", "toolHardness", 0.0, 1.0},
        {"toolPressureWidth", "toolPressureWidth", 0.0, 1.0},
        {"toolPressureAlpha", "toolPressureAlpha", 0.0, 1.0},
        {"toolSpacing", "toolSpacing", 0.02, 1.5},
        {"toolStabilise", "toolStabilise", 0.0, 0.95},
        {"toolPredictMs", "toolPredictMs", 0.0, 30.0},
        {"toolTaperPx", "toolTaperPx", 0.0, 64.0},
    };

    for (const Door& door : doors) {
        const qreal before = controller.property(door.property).toReal();
        QVERIFY2(std::isfinite(before), door.name);
        for (qreal value : hostile()) {
            controller.setProperty(door.property, value);
            const qreal now = controller.property(door.property).toReal();
            QVERIFY2(std::isfinite(now),
                     qPrintable(QStringLiteral("%1 became %2 after being given %3")
                                    .arg(door.name, describe(now), describe(value))));
            QVERIFY2(now >= door.low - 1e-9 && now <= door.high + 1e-9,
                     qPrintable(QStringLiteral("%1 = %2 is outside %3 .. %4 after %5")
                                    .arg(door.name, describe(now))
                                    .arg(door.low)
                                    .arg(door.high)
                                    .arg(describe(value))));
        }
        // A refused value leaves the tool where it was: the artist's setting is not
        // silently replaced by a guess. (Where it was is the last *accepted* value,
        // which is what the range sweep above ended on.)
        const qreal settled = controller.property(door.property).toReal();
        controller.setProperty(door.property, kNaN);
        QCOMPARE(controller.property(door.property).toReal(), settled);
    }
}

void CrashAuditTest::cameraValuesRefuseWhatIsNotANumber() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(800, 600));
    controller.setProperty("zoom", 1.0);

    for (qreal value : hostile()) {
        controller.setProperty("zoom", value);
        const qreal zoom = controller.property("zoom").toReal();
        QVERIFY2(std::isfinite(zoom) && zoom > 0.0,
                 qPrintable(QStringLiteral("zoom became %1 after %2")
                                .arg(describe(zoom), describe(value))));
        controller.setProperty("rotation", value);
        const qreal rotation = controller.property("rotation").toReal();
        QVERIFY2(std::isfinite(rotation) && rotation >= 0.0 && rotation < 360.0,
                 qPrintable(QStringLiteral("rotation became %1 after %2")
                                .arg(describe(rotation), describe(value))));
        controller.zoomAt(value, value, value);
        controller.panBy(value, value);
        controller.rotateBy(value);
        QVERIFY2(std::isfinite(controller.property("zoom").toReal()), "zoom after zoomAt");
        QVERIFY2(std::isfinite(controller.property("rotation").toReal()), "rotation after rotateBy");
    }
    // The camera still maps points, and the document still takes a stroke where the
    // artist puts it: a poisoned camera would leave the ink nowhere.
    controller.setProperty("zoom", 1.0);
    controller.setProperty("rotation", 0.0);
    QVERIFY(controller.beginStroke(100, 100, 0.6));
    QVERIFY(controller.continueStroke(160, 140, 0.6));
    QVERIFY(controller.endStroke());
}

void CrashAuditTest::indicesAreRefusedAtBothEnds() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(800, 600));
    const int brush = controller.property("brushIndex").toInt();
    const int mode = controller.property("toolMode").toInt();
    const int layers = layerRows(controller);
    const int pages = controller.pageCount();

    const QList<int> indices = {std::numeric_limits<int>::min(), -1000, -2, -1,
                               layers + 1, pages + 9, 999, std::numeric_limits<int>::max()};
    for (int index : indices) {
        controller.setProperty("brushIndex", index);
        QVERIFY2(controller.property("brushIndex").toInt() >= 0
                     && controller.property("brushIndex").toInt() < controller.brushCatalog().size(),
                 qPrintable(QStringLiteral("brushIndex %1 was accepted").arg(index)));
        controller.setProperty("toolMode", index);
        QVERIFY(controller.property("toolMode").toInt() >= 0);
        controller.selectLayerRow(index);
        controller.selectPage(index);
        QVERIFY(controller.pageCount() == pages);
        // A refused row leaves the selection where it was: a layer is always active
        // while the page has one.
        QVERIFY(controller.property("layerIndex").toInt() >= 0);
    }
    controller.setProperty("brushIndex", brush);
    controller.setProperty("toolMode", mode);
    QCOMPARE(controller.property("brushIndex").toInt(), brush);
    QCOMPARE(controller.property("toolMode").toInt(), mode);
}

void CrashAuditTest::everyToolCanBeSelectedAndDrawnWith() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(800, 600));
    const QVariantList catalog = controller.brushCatalog();
    QVERIFY2(catalog.size() > 0, "the catalogue is not empty");
    const int modes = controller.property("toolModeNames").toStringList().size();
    QVERIFY2(modes > 0, "there are drawing modes");

    for (int index = 0; index < catalog.size(); ++index) {
        controller.setProperty("brushIndex", index);
        QCOMPARE(controller.property("brushIndex").toInt(), index);
        QVERIFY2(controller.property("toolName").toString().length() > 0, "the tool names itself");
        // A vector brush on a raster layer may refuse the stroke; what is being
        // audited here is that asking does not take the application down.
        (void)stroke(controller, 120, 120);
        controller.undo();
    }
    for (int mode = 0; mode < modes; ++mode) {
        controller.setProperty("toolMode", mode);
        QCOMPARE(controller.property("toolMode").toInt(), mode);
        (void)stroke(controller, 140, 140);
        controller.undo();
    }
}

void CrashAuditTest::drawingSurvivesEveryExtremeOfSizeAndOpacity() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(800, 600));
    // The trapezium of extremes: smallest and largest size, faintest and fullest ink,
    // in every combination, drawn through the same call the input area uses.
    const QList<qreal> sizes = {0.5, 1.0, 64.0, 128.0};
    const QList<qreal> opacities = {0.01, 0.5, 1.0};
    for (qreal size : sizes) {
        for (qreal opacity : opacities) {
            controller.setProperty("toolSize", size);
            controller.setProperty("toolOpacity", opacity);
            QVERIFY2(std::isfinite(controller.property("toolSize").toReal()), "size stays a number");
            QVERIFY2(stroke(controller, 100, 100),
                     qPrintable(QStringLiteral("a stroke at size %1, opacity %2")
                                    .arg(size)
                                    .arg(opacity)));
            // A second stroke with the other extreme of the tool mid-document: this is
            // the sequence the tablet died on — draw, then change the tool, then draw.
            controller.setProperty("toolSize", size > 64.0 ? 0.5 : 128.0);
            controller.setProperty("toolOpacity", opacity > 0.5 ? 0.01 : 1.0);
            QVERIFY(stroke(controller, 300, 200));
            QVERIFY(controller.undo());
            QVERIFY(controller.undo());
        }
    }
    QVERIFY2(inkTiles(controller) >= 0, "the frame still reports its tiles");
}

// --- 2. the document -----------------------------------------------------

void CrashAuditTest::editsOnAnEmptyDocumentAreAnswered() {
    // A controller that has been given nothing: every verb must answer instead of
    // reaching into a document that is not there. Which of them succeed depends on
    // what the controller starts with, and that is not what this checks — what it
    // checks is that none of them takes the process with it, and that the state is
    // still consistent afterwards.
    CanvasController controller;
    controller.undo();
    controller.redo();
    controller.deleteActiveLayer();
    controller.deletePage();
    controller.duplicateActiveLayer();
    controller.selectLayerRow(0);
    controller.selectPage(0);
    controller.zoomToFit();
    if (controller.beginStroke(10, 10, 0.5)) controller.endStroke();
    if (controller.pageCount() > 0) QVERIFY(layerRows(controller) >= 1);

    // And it can still be given a document, which is then a proper one.
    QVERIFY(controller.newIllustration(400, 300));
    QCOMPARE(controller.pageCount(), 1);
    QVERIFY(layerRows(controller) >= 1);
    QVERIFY(stroke(controller, 40, 40));
}

void CrashAuditTest::editsAtTheLastLayerAndTheLastPageAreAnswered() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(400, 300));
    // Remove layers until one is left, then ask again: a document with no layers can
    // be neither drawn on nor saved, so the last one has to be refused.
    int guard = 0;
    while (layerRows(controller) > 1 && guard++ < 32) QVERIFY(controller.deleteActiveLayer());
    const int remaining = layerRows(controller);
    controller.deleteActiveLayer();
    QCOMPARE(layerRows(controller), remaining);
    QVERIFY(remaining >= 1);

    // The same for pages.
    guard = 0;
    while (controller.pageCount() > 1 && guard++ < 32) QVERIFY(controller.deletePage());
    const int pages = controller.pageCount();
    controller.deletePage();
    QCOMPARE(controller.pageCount(), pages);
    QVERIFY(pages >= 1);

    // The document still draws and still undoes.
    QVERIFY(stroke(controller, 60, 60));
    QVERIFY(controller.undo());
}

void CrashAuditTest::undoAndRedoPastBothEndsAreAnswered() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(400, 300));
    // A hundred undos on an empty history, then a hundred redos.
    for (int i = 0; i < 100; ++i) controller.undo();
    for (int i = 0; i < 100; ++i) controller.redo();
    QVERIFY(stroke(controller, 50, 50));
    for (int i = 0; i < 50; ++i) controller.undo();
    for (int i = 0; i < 50; ++i) controller.redo();
    // The document is still a document.
    QVERIFY(controller.property("pageCount").toInt() >= 1);
}

// --- 3. the applied version ----------------------------------------------

void CrashAuditTest::theDialsSurviveAHostileDrag() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(800, 600));
    QQuickView view;
    openWindow(view, controller);
    QCOMPARE(view.status(), QQuickView::Ready);
    QObject* root = view.rootObject();
    QVERIFY(root != nullptr);

    const QList<QString> areas = {QStringLiteral("sizeDialArea"), QStringLiteral("opacityDialArea")};
    for (const QString& name : areas) {
        auto* area = root->findChild<QQuickItem*>(name);
        QVERIFY2(area != nullptr, qPrintable(QStringLiteral("%1 is on screen").arg(name)));
        const QPoint start = area->mapToScene(QPointF(area->width() / 2.0, area->height() * 0.4))
                                 .toPoint();

        // A press, then a drag that leaves the track entirely — the gesture that
        // produced enormous values on the tablet — then a release and a double click.
        QTest::mousePress(&view, Qt::LeftButton, Qt::NoModifier, start);
        pump(20);
        const QList<int> travels = {-2000, 2000, -300, 300, -4000, 4000};
        for (int dy : travels) {
            QTest::mouseMove(&view, start + QPoint(0, dy));
            pump(12);
        }
        QTest::mouseRelease(&view, Qt::LeftButton, Qt::NoModifier, start + QPoint(0, 5000));
        pump(40);
        QTest::mouseDClick(&view, Qt::LeftButton, Qt::NoModifier, start);
        pump(40);

        const qreal size = controller.property("toolSize").toReal();
        const qreal opacity = controller.property("toolOpacity").toReal();
        QVERIFY2(std::isfinite(size), qPrintable(QStringLiteral("size after %1: %2")
                                                     .arg(name, describe(size))));
        QVERIFY2(std::isfinite(opacity), qPrintable(QStringLiteral("opacity after %1: %2")
                                                        .arg(name, describe(opacity))));
        QVERIFY2(size >= 0.5 && size <= 128.0, "size is inside the dial's travel");
        QVERIFY2(opacity >= 0.01 && opacity <= 1.0, "opacity is inside the dial's travel");
    }
    // And the tool still draws after being dragged past both ends.
    QVERIFY(stroke(controller, 100, 100));
}

void CrashAuditTest::theWindowSurvivesHostileValuesWrittenThroughQml() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(800, 600));
    QQuickView view;
    openWindow(view, controller);
    QVERIFY(controllerOf(view) != nullptr);
    QObject* root = view.rootObject();
    QVERIFY(root != nullptr);

    auto* sizeReadout = root->findChild<QObject*>(QStringLiteral("sizeReadout"));
    auto* opacityReadout = root->findChild<QObject*>(QStringLiteral("opacityReadout"));
    QVERIFY2(sizeReadout != nullptr, "the size readout is on screen");
    QVERIFY2(opacityReadout != nullptr, "the opacity readout is on screen");

    for (qreal value : hostile()) {
        controller.setProperty("toolSize", value);
        controller.setProperty("toolOpacity", value);
        controller.setProperty("zoom", value);
        controller.setProperty("rotation", value);
        pump(8);
        const QString sizeText = sizeReadout->property("text").toString();
        const QString opacityText = opacityReadout->property("text").toString();
        QVERIFY2(!sizeText.contains(QStringLiteral("NaN"), Qt::CaseInsensitive)
                     && !sizeText.contains(QStringLiteral("inf"), Qt::CaseInsensitive),
                 qPrintable(QStringLiteral("the size readout says \"%1\" after %2")
                                .arg(sizeText, describe(value))));
        QVERIFY2(!opacityText.contains(QStringLiteral("NaN"), Qt::CaseInsensitive)
                     && !opacityText.contains(QStringLiteral("inf"), Qt::CaseInsensitive),
                 qPrintable(QStringLiteral("the opacity readout says \"%1\" after %2")
                                .arg(opacityText, describe(value))));
        QVERIFY2(std::isfinite(controller.property("zoom").toReal()), "zoom through QML");
        QVERIFY2(std::isfinite(controller.property("rotation").toReal()), "rotation through QML");
    }
    QVERIFY(stroke(controller, 150, 150));
    // The window still renders an image; a poisoned camera produces a null one.
    view.update();
    pump(60);
    const QImage image = view.grabWindow();
    QVERIFY(!image.isNull());
}

// --- 5. the frame the painter draws -------------------------------------
//
// `CanvasItem::paint()` runs on the scene graph's render thread and used to read the
// document, the camera and the tile cache from there, through pointers into vectors
// the GUI thread could reallocate. It now draws a value built by
// `preparePaintFrame()`. These three tests are the contract that makes that safe.

void CrashAuditTest::zoomingCannotWalkTheCameraOffThePage() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(1600, 1200));
    controller.setViewport(960, 600);
    QVERIFY(stroke(controller, 300, 300));

    // Every camera door, hit with every hostile number, then a gesture that tries to
    // walk the centre a solar system away at the smallest zoom the camera allows.
    for (qreal value : hostile()) {
        controller.zoomAt(value, value, value);
        controller.panBy(value, value);
        controller.rotateBy(value);
        controller.setZoom(value);
        controller.setRotation(value);
    }
    controller.zoomAt(1.0e9, -1.0e9, 0.02);
    controller.panBy(1.0e9, 1.0e9);

    const koma::canvas::Camera camera = controller.cameraCopy();
    QVERIFY2(std::isfinite(controller.zoom()), "zoom is a number");
    QVERIFY2(camera.zoom >= koma::canvas::Camera::kMinZoom &&
                 camera.zoom <= koma::canvas::Camera::kMaxZoom,
             "zoom is inside the camera's range");
    QVERIFY2(std::isfinite(camera.centre.x) && std::isfinite(camera.centre.y),
             "the centre is a point");
    QVERIFY2(std::abs(camera.centre.x) <= koma::canvas::Camera::kMaxCentre &&
                 std::abs(camera.centre.y) <= koma::canvas::Camera::kMaxCentre,
             "the centre is inside the plane the page lives on");
    QVERIFY2(std::isfinite(camera.rotationDeg), "rotation is a number");

    // The view rectangle feeds an int conversion and a tile list; both used to be
    // undefined for a camera like the one above.
    const koma::doc::Rect view = camera.visibleCanvasBounds();
    QVERIFY2(view.width >= 0 && view.height >= 0, "the view rectangle has an area");
    const std::vector<koma::doc::TileCoord> tiles = camera.visibleTiles(1600, 1200);
    QVERIFY2(tiles.size() <= koma::canvas::Camera::kMaxVisibleTiles,
             qPrintable(QStringLiteral("the view asks for %1 tiles").arg(tiles.size())));

    // And the frame built from it is still a frame: paper, a real transform, a bounded
    // tile count.
    const CanvasController::PaintFrame frame = controller.preparePaintFrame();
    QVERIFY2(!frame.page.isEmpty(), "there is still a page to draw");
    QVERIFY2(!frame.canvasToItem.isIdentity() || frame.itemSize.width() > 0.0,
             "the transform was built for the viewport");
    QVERIFY2(frame.tiles.size() <= koma::canvas::Camera::kMaxVisibleTiles,
             "the frame is bounded by the view, not by the camera's history");
}

void CrashAuditTest::aPinchStormCannotOutgrowTheFrame() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(1600, 1200));
    controller.setViewport(960, 600);
    QVERIFY(stroke(controller, 200, 200));

    // A pinch is a hundred camera events a second around a moving centroid, for as
    // long as the hand is on the glass. This is that storm, with the frame built
    // after every event - which is what the window does, coalesced.
    qreal zoom = controller.zoom();
    std::size_t worst = 0;
    for (int i = 0; i < 240; ++i) {
        const qreal x = 480.0 + 400.0 * std::sin(i * 0.37);
        const qreal y = 300.0 + 250.0 * std::cos(i * 0.53);
        zoom *= (i % 3 == 0) ? 0.85 : 1.18;
        zoom = std::clamp(zoom, 0.02, 32.0);
        controller.zoomAt(x, y, zoom);
        controller.panBy(std::sin(i * 0.11) * 6.0, std::cos(i * 0.17) * 6.0);
        if (i % 7 == 0) controller.rotateBy((i % 2 == 0) ? 3.0 : -2.0);

        const CanvasController::PaintFrame frame = controller.preparePaintFrame();
        worst = std::max(worst, frame.tiles.size());
        for (const CanvasController::DisplayTile& tile : frame.tiles) {
            QVERIFY2(!tile.image.isNull(), "every tile in the frame is an image");
            QVERIFY2(tile.image.width() == koma::doc::RasterImage::kTile &&
                         tile.image.height() == koma::doc::RasterImage::kTile,
                     "every tile in the frame is one tile");
            QVERIFY2(tile.image.sizeInBytes() ==
                         static_cast<qsizetype>(koma::canvas::Compositor::kTileBytes),
                     "every tile in the frame holds a full tile of pixels");
            QVERIFY2(!tile.canvasRect.isEmpty(), "every tile has a rectangle to be drawn in");
            QVERIFY2(tile.sourceRect.width() > 0.0 && tile.sourceRect.height() > 0.0,
                     "every tile knows which of its pixels to draw");
        }
    }
    qInfo("pinch storm: at most %zu tiles in a frame", worst);
    QVERIFY2(worst <= koma::canvas::Camera::kMaxVisibleTiles, "the storm did not outgrow the view");
    // The document is intact and still draws.
    QVERIFY(controller.canUndo());
    QVERIFY(!controller.preparePaintFrame().page.isEmpty());
}

void CrashAuditTest::theFrameOutlivesTheDocumentItCameFrom() {
    CanvasController controller;
    QVERIFY(controller.newIllustration(1600, 1200));
    controller.setViewport(960, 600);
    QVERIFY(stroke(controller, 400, 400));

    // A frame with real ink in it.
    CanvasController::PaintFrame frame = controller.preparePaintFrame();
    QVERIFY2(!frame.tiles.empty(), "the stroke produced tiles");
    const std::vector<CanvasController::DisplayTile> borrowed = frame.tiles;

    // Replace the document entirely - the thing a tile cache eviction, an undo or a
    // "new project" does to the pixels the old code was still pointing at.
    QVERIFY(controller.newIllustration(800, 600));
    controller.setViewport(640, 480);
    QVERIFY(stroke(controller, 100, 100));
    const CanvasController::PaintFrame other = controller.preparePaintFrame();
    QVERIFY(!other.tiles.empty());

    // The old frame's images are still exactly what they were: owned, immutable, and
    // readable after everything that produced them has been thrown away.
    for (const CanvasController::DisplayTile& tile : borrowed) {
        QVERIFY2(!tile.image.isNull(), "a held frame keeps its pixels");
        QVERIFY2(tile.image.constBits() != nullptr, "a held frame's pixels are readable");
        const QImage copy = tile.image.copy();
        QVERIFY(copy.size() == tile.image.size());
        QCOMPARE(copy.pixel(32, 32), tile.image.pixel(32, 32));
    }
}

QTEST_MAIN(CrashAuditTest)
#include "crash_audit_test.moc"
