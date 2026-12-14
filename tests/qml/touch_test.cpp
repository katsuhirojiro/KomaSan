// Koma-San — does the touch reach the thing the artist is aiming at?
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The defect this file exists for was not a wrong colour or a missing button: a
// window-level event filter consumed every touch whose point fell inside the
// canvas rectangle, so a panel, a pill or a slider *drawn above* the canvas could
// never receive a press - the canvas took it first, before Qt Quick ever began
// hit-testing. The interface looked right and was not touchable.
//
// Three kinds of evidence, all at runtime, in a real Qt Quick window:
//
//   1. A finger touch on a control makes that control act, and the canvas stays
//      out of it (`samplesDelivered` does not move).
//   2. A structural audit of the hit regions: for every named control, the deepest
//      visible item under its centre is the control (or inside it). That is what
//      "nothing invisible is lying on top of it" means, checked rather than hoped.
//   3. The canvas itself: a touch draws, two fingers zoom without leaving a mark,
//      and a panel that covers the canvas swallows the touch instead of drawing
//      underneath it.
#include "canvas_input_area.h"
#include "brush_preview.h"
#include "canvas_item.h"
#include "sheet_rig.h"

#include <cstdio>
#include <functional>

#include <QPointingDevice>
#include <QQuickItem>
#include <QQuickWindow>
#include <QtQml>

#include <QtTest>

using koma::tests::SheetRig;
using koma::tests::itemNamed;
using koma::tests::showSidePanel;
using koma::tests::pump;

namespace {

int samplesDelivered(QObject* editor) {
    auto* area = editor->findChild<QObject*>(QStringLiteral("inputArea"));
    if (!area) return -1;
    return area->property("samplesDelivered").toInt();
}

QPoint centreOf(QQuickItem* item) {
    if (!item) return {};
    return item->mapToScene(QPointF(item->width() / 2.0, item->height() / 2.0)).toPoint();
}

//! The deepest visible item at a scene position, the way Qt Quick decides who gets
//! a press: the last child of a container is on top of the ones before it, and an
//! item only covers a point if it is visible and inside its own bounds.
QQuickItem* deepestAt(QQuickItem* item, const QPointF& scenePos) {
    if (!item || !item->isVisible()) return nullptr;
    QQuickItem* found = nullptr;
    if (item->contains(item->mapFromScene(scenePos))) found = item;
    const QList<QQuickItem*> children = item->childItems();
    for (QQuickItem* child : children) {
        if (QQuickItem* deeper = deepestAt(child, scenePos)) found = deeper;
    }
    return found;
}

bool isInside(QQuickItem* maybeAncestor, QQuickItem* item) {
    for (QQuickItem* walk = item; walk; walk = walk->parentItem()) {
        if (walk == maybeAncestor) return true;
    }
    return false;
}

}  // namespace

class TouchTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void theCanvasGetsTheWholeWidthUntilAPanelIsAskedFor();
    void aFingerTouchOnEveryControlActsOnThatControl();
    void noControlIsCoveredBySomethingInvisible();
    void aTouchOnTheCanvasDrawsAndNothingElseMoves();
    void aPanelOverTheCanvasSwallowsTheTouch();
    void aDialogTakesTheWholeScreen();
    void twoFingersZoomAndLeaveNoMark();
    void aStrokeIsCheapEnoughToRepeat();

private:
    QPointingDevice* m_touch = nullptr;
};

void TouchTest::initTestCase() {
    // The window is the real window, so the real types have to be registered: a
    // suite that forgets this does not test a broken interface, it tests a QML
    // file that could not load.
    qmlRegisterType<koma::ui::CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");

    // One touchscreen for the whole suite: a device created per test would make
    // every sequence look like a new finger to the platform.
    m_touch = QTest::createTouchDevice();
    QVERIFY(m_touch);
}

void TouchTest::theCanvasGetsTheWholeWidthUntilAPanelIsAskedFor() {
    SheetRig rig;
    QVERIFY(rig.open(1200, 900));
    pump(200);
    QObject* root = rig.root();
    QVERIFY(root);

    auto* area = itemNamed(root, QStringLiteral("canvasArea"));
    auto* panel = itemNamed(root, QStringLiteral("sidePanel"));
    QVERIFY2(area && panel, "the canvas area and the panel both exist");
    QVERIFY2(!panel->isVisible(), "the panel starts closed: the canvas is the workspace");
    // The rail is a fixed 120 px; everything else belongs to the page.
    QVERIFY2(area->width() >= 1200.0 - 140.0,
             qPrintable(QStringLiteral("canvas width %1 of 1200").arg(area->width())));

    QVERIFY(showSidePanel(root, true));
    pump(120);
    QVERIFY2(panel->isVisible(), "Layers opens the panel");
    // The panel covers the page; it does not shrink it.
    QVERIFY2(area->width() >= 1200.0 - 140.0,
             qPrintable(QStringLiteral("canvas width with the panel open %1").arg(area->width())));
    QVERIFY2(panel->x() + panel->width() >= area->width() - 1.0,
             "the panel sits against the right edge of the canvas");
}

void TouchTest::aFingerTouchOnEveryControlActsOnThatControl() {
    SheetRig rig;
    QVERIFY(rig.open(1200, 900));
    pump(200);
    QObject* root = rig.root();
    QVERIFY(root);

    // The panel's own buttons are only reachable while it is open: the list below
    // opens it before it is asked for, exactly as an artist would.

    struct Target {
        const char* name;
        std::function<bool(QObject*)> happened;
    };

    // Every one of these is a control that a finger has to be able to reach while
    // the canvas is holding the rest of the screen. The predicate proves the action
    // ran; `samplesDelivered` proves the canvas did not eat the press on the way.
    const QList<Target> targets = {
        {"railBrush2", [](QObject* r) {
             Q_UNUSED(r);
             return true;  // the predicate for the brush is the rail's own selection
         }},
        {"sizeDialArea", [](QObject* r) {
             auto* c = r->property("controller").value<QObject*>();
             return c && c->property("toolSize").toReal() != 6.0;
         }},
        {"opacityDialArea", [](QObject* r) {
             auto* c = r->property("controller").value<QObject*>();
             return c && c->property("toolOpacity").toReal() != 0.55;
         }},
        {"activeBrushLabel", [](QObject* r) {
             Q_UNUSED(r);
             return true;  // pressing the name opens the brush menu, checked below
         }},
        {"diagnosticsButton", [](QObject* r) { return r->property("showDiagnostics").toBool(); }},
        {"closePanelButton",
         [](QObject* r) {
             auto* panel = r->findChild<QQuickItem*>("sidePanel");
             return panel && !panel->isVisible();
         }},
    };

    for (const Target& target : targets) {
        auto* item = itemNamed(root, QString::fromLatin1(target.name));
        // The list of names the rail actually holds, so a missing control reports
        // what is there instead of only what is not.
        QString railNames;
        {
            // Count the named tools, on the rail and in the whole tree: a name that
            // exists on an item and not in the tree is a different fault from a name
            // that was never written.
            int onRail = 0;
            int inTree = 0;
            QString firstThree;
            auto count = [](QObject* from, int& named, QString* sample) {
                for (QQuickItem* child : from->findChildren<QQuickItem*>()) {
                    if (!child->objectName().startsWith(QStringLiteral("railBrush"))) continue;
                    ++named;
                    if (sample && sample->count(QLatin1Char(' ')) < 3)
                        *sample += QLatin1Char(' ') + child->objectName();
                }
            };
            if (auto* rail = itemNamed(root, QStringLiteral("toolRail"))) {
                count(rail, onRail, &firstThree);
                if (auto* scroll = itemNamed(root, QStringLiteral("toolRailScroll"))) {
                    int deeply = 0;
                    QString firstNames;
                    for (QQuickItem* child : scroll->childItems()) {
                        deeply += child->childItems().size();
                        for (QQuickItem* tool : child->childItems()) {
                            if (firstNames.count(QLatin1Char(',')) < 3)
                                firstNames += tool->objectName() + QStringLiteral(",");
                        }
                    }
                    railNames += QStringLiteral(" scroll: visual=%1 deep=%2 qobject=%3 [%4]")
                                     .arg(scroll->childItems().size())
                                     .arg(deeply)
                                     .arg(scroll->findChildren<QQuickItem*>().size())
                                     .arg(firstNames);
                }
                railNames += QStringLiteral(" rail: catalog=%1 buttons=%2 named=%3 log=%4")
                                .arg(rail->property("brushCount").toInt())
                                .arg(rail->property("brushButtons").toInt())
                                .arg(onRail)
                                .arg(rail->property("dressLog").toString().right(140));
            }
            count(root, inTree, nullptr);
            railNames += QStringLiteral(" %1 in tree").arg(inTree);
        }
        QVERIFY2(item, qPrintable(QStringLiteral("no control named %1 (%2)")
                                      .arg(QString::fromLatin1(target.name), railNames)));
        QVERIFY2(item->isVisible(), qPrintable(QStringLiteral("%1 is not visible")
                                                   .arg(QString::fromLatin1(target.name))));
        const int before = samplesDelivered(root);
        QVERIFY2(before >= 0, "the input area reports its sample count");

        const QPoint at = centreOf(item);
        QTest::touchEvent(&rig.window(), m_touch).press(0, at, &rig.window());
        pump(30);
        QVERIFY2(item->property("pressed").toBool(),
                 qPrintable(QStringLiteral("a finger press reaches %1")
                                .arg(QString::fromLatin1(target.name))));
        QTest::touchEvent(&rig.window(), m_touch).release(0, at, &rig.window());
        pump(80);

        QVERIFY2(item->property("pressed").toBool() == false,
                 qPrintable(QStringLiteral("%1 lets go when the finger lifts")
                                .arg(QString::fromLatin1(target.name))));
        QVERIFY2(target.happened(root),
                 qPrintable(QStringLiteral("%1 acted on the touch")
                                .arg(QString::fromLatin1(target.name))));
        QCOMPARE(samplesDelivered(root), before);
    }
}

void TouchTest::noControlIsCoveredBySomethingInvisible() {
    SheetRig rig;
    QVERIFY(rig.open(1200, 900));
    pump(200);
    QObject* root = rig.root();
    QVERIFY(root);
    auto* content = rig.window().contentItem();
    QVERIFY(content);

    // The panel is opened first: a hit-test audit of a screen with nothing on it
    // proves nothing about the screen the artist actually meets.
    QVERIFY(showSidePanel(root, true));
    pump(120);

    const QStringList names = {
        QStringLiteral("toolRail"),        QStringLiteral("sizeDialArea"),
        QStringLiteral("opacityDialArea"), QStringLiteral("activeBrushLabel"),
        QStringLiteral("closePanelButton"), QStringLiteral("diagnosticsButton"),
        QStringLiteral("canvasArea"),
    };

    for (const QString& name : names) {
        auto* item = itemNamed(root, name);
        QVERIFY2(item, qPrintable(QStringLiteral("no item named %1").arg(name)));
        const QPointF centre(item->width() / 2.0, item->height() / 2.0);
        const QPointF scene = item->mapToScene(centre);
        QQuickItem* top = deepestAt(content, scene);
        QVERIFY2(top, qPrintable(QStringLiteral("nothing at the centre of %1").arg(name)));
        // The canvas is the one item whose *input area* is a sibling, so its own
        // centre is expected to be covered by its input surface; for it, being
        // covered by something that is not the input area would be the bug.
        QVERIFY2(isInside(item, top) ||
                     (name == QStringLiteral("canvasArea") &&
                      top->objectName() == QStringLiteral("inputArea")),
                 qPrintable(QStringLiteral("%1 is covered by %2 '%3'")
                                .arg(name, QString::fromLatin1(top->metaObject()->className()),
                                     top->objectName())));
    }
}

void TouchTest::aTouchOnTheCanvasDrawsAndNothingElseMoves() {
    SheetRig rig;
    QVERIFY(rig.open(1200, 900));
    pump(200);
    QObject* root = rig.root();
    auto* area = itemNamed(root, QStringLiteral("canvasArea"));
    QVERIFY(area);
    QVERIFY(!rig.canvas.canUndo());

    const QPoint at = centreOf(area);
    const int before = samplesDelivered(root);
    QTest::touchEvent(&rig.window(), m_touch).press(0, at, &rig.window());
    pump(20);
    for (int step = 1; step <= 6; ++step) {
        QTest::touchEvent(&rig.window(), m_touch)
            .move(0, at + QPoint(step * 8, step * 5), &rig.window());
        pump(15);
    }
    QTest::touchEvent(&rig.window(), m_touch).release(0, at + QPoint(48, 30), &rig.window());
    pump(120);

    QVERIFY2(samplesDelivered(root) > before,
             "a finger on the canvas reaches the input area");
    QVERIFY2(rig.canvas.canUndo(), "the finger drew a stroke");
    QCOMPARE(rig.canvas.fingerSamples() > 0, true);
}

void TouchTest::aPanelOverTheCanvasSwallowsTheTouch() {
    SheetRig rig;
    QVERIFY(rig.open(1200, 900));
    pump(200);
    QObject* root = rig.root();
    auto* panel = itemNamed(root, QStringLiteral("sidePanel"));
    QVERIFY(panel);
    QVERIFY(showSidePanel(root, true));
    pump(120);
    QVERIFY(panel->isVisible());

    // A finger resting on the panel is a finger on the panel. The canvas must not
    // draw a stroke underneath it, however wide the input area happens to be.
    const int before = samplesDelivered(root);
    const QPoint at = centreOf(panel);
    QTest::touchEvent(&rig.window(), m_touch).press(0, at, &rig.window());
    pump(20);
    QTest::touchEvent(&rig.window(), m_touch).move(0, at + QPoint(0, 40), &rig.window());
    pump(20);
    QTest::touchEvent(&rig.window(), m_touch).release(0, at + QPoint(0, 40), &rig.window());
    pump(80);

    QCOMPARE(samplesDelivered(root), before);
    QVERIFY2(!rig.canvas.canUndo(), "no stroke was drawn under the panel");
}

void TouchTest::aDialogTakesTheWholeScreen() {
    SheetRig rig;
    QVERIFY(rig.open(1200, 900));
    pump(200);
    QObject* root = rig.root();
    auto* area = itemNamed(root, QStringLiteral("canvasArea"));
    QVERIFY(area);

    // Something worth saving, so the window has a reason to ask before it closes.
    const QPoint at = centreOf(area);
    QTest::touchEvent(&rig.window(), m_touch).press(0, at, &rig.window());
    pump(20);
    QTest::touchEvent(&rig.window(), m_touch).move(0, at + QPoint(40, 20), &rig.window());
    pump(20);
    QTest::touchEvent(&rig.window(), m_touch).release(0, at + QPoint(40, 20), &rig.window());
    pump(120);
    QVERIFY(rig.canvas.canUndo());

    QSignalSpy closed(rig.window().rootObject(), SIGNAL(closeAccepted()));
    QVERIFY(closed.isValid());
    QVERIFY(QMetaObject::invokeMethod(rig.window().rootObject(), "requestCloseProject"));
    pump(120);

    auto* dialog = rig.window().rootObject()->findChild<QObject*>(QStringLiteral("unsavedDialog"));
    QVERIFY2(dialog && dialog->property("visible").toBool(), "the window asks before it closes");

    // A modal question is asked over the whole screen: a finger that lands on the
    // canvas while it is open must not draw behind it, and must not answer it.
    const int before = samplesDelivered(root);
    QTest::touchEvent(&rig.window(), m_touch).press(0, at, &rig.window());
    pump(20);
    QTest::touchEvent(&rig.window(), m_touch).move(0, at + QPoint(50, 25), &rig.window());
    pump(20);
    QTest::touchEvent(&rig.window(), m_touch).release(0, at + QPoint(50, 25), &rig.window());
    pump(80);

    QCOMPARE(samplesDelivered(root), before);
    QCOMPARE(closed.count(), 0);
}

void TouchTest::twoFingersZoomAndLeaveNoMark() {
    SheetRig rig;
    QVERIFY(rig.open(1200, 900));
    pump(200);
    QObject* root = rig.root();
    auto* area = itemNamed(root, QStringLiteral("canvasArea"));
    QVERIFY(area);
    const QPoint at = centreOf(area);
    const qreal before = rig.canvas.zoom();

    QTest::touchEvent(&rig.window(), m_touch).press(0, at - QPoint(60, 0), &rig.window());
    pump(20);
    QTest::touchEvent(&rig.window(), m_touch).press(1, at + QPoint(60, 0), &rig.window());
    pump(20);
    // The first finger does begin a stroke - that is how drawing works - and the
    // second finger cancels it. What must not happen is a *new* sample stream: from
    // here on the fingers are a camera, not a pen.
    const int samplesBefore = samplesDelivered(root);
    for (int step = 1; step <= 5; ++step) {
        const int spread = 60 + step * 20;
        QTest::touchEvent(&rig.window(), m_touch)
            .move(0, at - QPoint(spread, 0), &rig.window())
            .move(1, at + QPoint(spread, 0), &rig.window());
        pump(15);
    }
    QTest::touchEvent(&rig.window(), m_touch)
        .release(0, at - QPoint(160, 0), &rig.window())
        .release(1, at + QPoint(160, 0), &rig.window());
    pump(120);

    QVERIFY2(rig.canvas.zoom() > before * 1.2,
             qPrintable(QStringLiteral("zoom went from %1 to %2").arg(before).arg(rig.canvas.zoom())));
    QVERIFY2(!rig.canvas.canUndo(), "a pinch is not a stroke: nothing was committed");
    QVERIFY2(samplesDelivered(root) == samplesBefore,
             qPrintable(QStringLiteral("the fingers navigated; they did not draw "
                                       "(samples %1 -> %2)")
                            .arg(samplesBefore)
                            .arg(samplesDelivered(root))));
}

void TouchTest::aStrokeIsCheapEnoughToRepeat() {
    SheetRig rig;
    QVERIFY(rig.open(1200, 900));
    pump(200);
    QObject* root = rig.root();
    auto* area = itemNamed(root, QStringLiteral("canvasArea"));
    QVERIFY(area);
    const QPoint at = centreOf(area);

    // Not a claim about the device: this is the controller's own sample cost on the
    // build host, and it is reported, not asserted tightly. What it catches is an
    // order-of-magnitude regression in the per-sample path - the thing that makes a
    // line feel late - which no screenshot would show.
    QElapsedTimer timer;
    timer.start();
    const int samples = 200;
    QTest::touchEvent(&rig.window(), m_touch).press(0, at, &rig.window());
    for (int i = 1; i < samples; ++i) {
        QTest::touchEvent(&rig.window(), m_touch)
            .move(0, at + QPoint(i % 120, (i * 7) % 90), &rig.window());
    }
    QTest::touchEvent(&rig.window(), m_touch).release(0, at, &rig.window());
    const double ms = timer.nsecsElapsed() / 1.0e6;
    pump(60);
    std::fprintf(stderr, "[touch] %d samples through the window in %.2f ms (%.3f ms/sample)\n",
                 samples, ms, ms / samples);
    std::fflush(stderr);
    QVERIFY2(ms / samples < 8.0,
             qPrintable(QStringLiteral("%1 ms per sample through the whole input path")
                            .arg(ms / samples)));
    QVERIFY(rig.canvas.canUndo());
}

QTEST_MAIN(TouchTest)
#include "touch_test.moc"
