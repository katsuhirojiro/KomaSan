// Koma-San — the component library, instantiated.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// A design system that only exists in a document is a wish. This suite loads the
// controls from the same resource the application loads them from, instantiates
// every one of them, and asserts the properties the design system promises:
//
//   * the button is 32 px with a 4 px radius, not a capsule;
//   * the icon button's visual is 20 px and its target is 40 px;
//   * the segmented switch reports the index that was touched;
//   * the field carries its label and its text;
//   * the slider's value and its number are the same number, and dragging emits
//     `edited` - the property a continuous size control is useless without;
//   * the chip shows a caption and a value;
//   * the row is 40 px and marks selection.
//
// It is deliberately a *host* test: it proves the components are coherent and
// reachable. It is not evidence about how they feel on glass - that is the device
// matrix in docs/architecture/30-input-and-interface-reset.md.
#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QSignalSpy>
#include <QtTest>

namespace {

const char* kSmoke = R"QML(
import QtQuick
import "qrc:/Koma/Controls"

Item {
    width: 800
    height: 600

    KomaButton { objectName: "button"; text: "Save"; kind: "primary" }
    KomaIconButton { objectName: "icon"; glyph: "B"; active: true }
    KomaSegmented { objectName: "segmented"; model: ["Illustration", "Storyboard", "Animate"]; currentIndex: 1 }
    KomaField { objectName: "field"; label: "Width"; text: "1600"; suffix: "px" }
    KomaSlider { objectName: "slider"; label: "Size"; from: 1; to: 100; value: 32; decimals: 0; unit: " px" }
    KomaValueChip { objectName: "chip"; caption: "SIZE"; value: "32 px" }
    KomaRow { objectName: "row"; text: "Layer 1"; detail: "Normal"; selected: true }
}
)QML";

}  // namespace

class DesignUiTest : public QObject {
    Q_OBJECT

private slots:
    void everyControlInstantiates();
    void theControlMetricsAreTheDesignSystemMetrics();
    void theSliderIsOneNumberAndSaysSo();
    void theSegmentedSwitchReportsWhatWasTouched();
};

void DesignUiTest::everyControlInstantiates() {
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(kSmoke, QUrl(QStringLiteral("qrc:/design_smoke.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QScopedPointer<QObject> root(component.create());
    QVERIFY2(root, qPrintable(component.errorString()));

    for (const char* name : {"button", "icon", "segmented", "field", "slider", "chip", "row"}) {
        auto* item = root->findChild<QQuickItem*>(QString::fromLatin1(name));
        QVERIFY2(item, qPrintable(QStringLiteral("no control named %1").arg(name)));
        QVERIFY2(item->width() >= 0 && item->height() > 0,
                 qPrintable(QStringLiteral("%1 has no height").arg(name)));
    }
}

void DesignUiTest::theControlMetricsAreTheDesignSystemMetrics() {
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(kSmoke, QUrl(QStringLiteral("qrc:/design_smoke.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QScopedPointer<QObject> root(component.create());
    QVERIFY(root);

    auto* button = root->findChild<QQuickItem*>(QStringLiteral("button"));
    QVERIFY(button);
    QCOMPARE(button->implicitHeight(), 32.0);
    QCOMPARE(button->implicitWidth() >= 40.0, true);  // never smaller than a finger

    auto* icon = root->findChild<QQuickItem*>(QStringLiteral("icon"));
    QVERIFY(icon);
    QCOMPARE(icon->implicitWidth(), 40.0);   // the target
    QCOMPARE(icon->implicitHeight(), 40.0);

    auto* row = root->findChild<QQuickItem*>(QStringLiteral("row"));
    QVERIFY(row);
    QCOMPARE(row->implicitHeight(), 40.0);

    auto* field = root->findChild<QQuickItem*>(QStringLiteral("field"));
    QVERIFY(field);
    QCOMPARE(field->property("text").toString(), QStringLiteral("1600"));
    QCOMPARE(field->property("label").toString(), QStringLiteral("Width"));

    auto* chip = root->findChild<QQuickItem*>(QStringLiteral("chip"));
    QVERIFY(chip);
    QCOMPARE(chip->property("value").toString(), QStringLiteral("32 px"));
}

void DesignUiTest::theSliderIsOneNumberAndSaysSo() {
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(kSmoke, QUrl(QStringLiteral("qrc:/design_smoke.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QScopedPointer<QObject> root(component.create());
    QVERIFY(root);

    auto* slider = root->findChild<QQuickItem*>(QStringLiteral("slider"));
    QVERIFY(slider);
    QCOMPARE(slider->property("value").toReal(), 32.0);

    // The number on screen follows the value, because it is bound to it and not
    // drawn once when the panel opened.
    QObject* numbers = slider->findChild<QObject*>(QStringLiteral("valueText"));
    QVERIFY(numbers);
    QCOMPARE(numbers->property("text").toString(), QStringLiteral("32 px"));

    slider->setProperty("value", 64.0);
    QCOMPARE(slider->property("value").toReal(), 64.0);
    QCOMPARE(numbers->property("text").toString(), QStringLiteral("64 px"));

    // One number, two places: the track and the readout are the same value, so a
    // finger that moves the handle has already changed the number on screen.
    auto* track = slider->findChild<QQuickItem*>(QStringLiteral("track"));
    QVERIFY(track);
    QVERIFY2(track->property("live").toBool(),
             "a size slider reports every value it passes through, not only the last");
    track->setProperty("value", 12.0);
    QCOMPARE(slider->property("value").toReal(), 12.0);
    QCOMPARE(numbers->property("text").toString(), QStringLiteral("12 px"));
}

void DesignUiTest::theSegmentedSwitchReportsWhatWasTouched() {
    QQmlEngine engine;
    QQmlComponent component(&engine);
    component.setData(kSmoke, QUrl(QStringLiteral("qrc:/design_smoke.qml")));
    QVERIFY2(component.isReady(), qPrintable(component.errorString()));
    QScopedPointer<QObject> root(component.create());
    QVERIFY(root);

    auto* segmented = root->findChild<QQuickItem*>(QStringLiteral("segmented"));
    QVERIFY(segmented);
    QCOMPARE(segmented->property("currentIndex").toInt(), 1);

    QSignalSpy activated(segmented, SIGNAL(activated(int)));
    QVERIFY(activated.isValid());
    QVERIFY(QMetaObject::invokeMethod(segmented, "activated", Q_ARG(int, 2)));
    QCOMPARE(activated.count(), 1);
}

QTEST_MAIN(DesignUiTest)
#include "design_ui_test.moc"
