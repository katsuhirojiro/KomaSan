// Koma-San — the canvas input area: where platform events become samples.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// This item receives pointer input the way every other Qt Quick item does: Qt
// Quick hit-tests the scene and delivers to the topmost item that accepts the
// event. That is the whole point of the design below, and it is a correction:
// an earlier version filtered *all* touch and tablet events on the window and
// consumed every one whose point fell inside the canvas rectangle, which meant
// that a panel, a button or a sheet drawn above the canvas could never receive a
// touch - the canvas took it first, because an event filter on the window runs
// before Qt Quick's hit-testing ever begins. A stylus is the one device that has
// no `tabletEvent()` on items, so the filter remains - as an *observer* that
// records pressure, tilt and rotation and always returns false. It never
// consumes, so it can never steal a press from a control.
//
// A MouseArea could only ever produce a mouse: no pressure, no tilt, no eraser
// end, no stylus identity, and touch would arrive as a cursor. Here each device
// keeps its own identity all the way into `paint::InputSample`:
//
//   stylus  -> PointerKind::Stylus, pressure/tilt/rotation exactly as reported
//   eraser  -> PointerKind::Eraser (the inverted end erases, whatever tool is up)
//   finger  -> PointerKind::Finger, with the device's own pressure if it has any
//   mouse   -> PointerKind::Mouse, *no* capabilities: absence of pressure is not
//              pressure of 1.0, and a brush must be able to tell
//
// Palm rejection is deliberately blunt and explainable: while a stylus is in
// proximity, or within 500 ms of the last stylus event, touch and emulated mouse
// events are refused and counted. A wrist resting on the glass must never draw,
// and a rejected sample that is *counted* is testable; a silent guess is not.
#pragma once

#include "canvas_controller.h"
#include "pointer_state.h"

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QQuickItem>
#include <cstdint>

class QMouseEvent;
class QTouchEvent;
class QTabletEvent;

namespace koma::ui {

class CanvasInputArea : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(koma::ui::CanvasController* controller READ controller WRITE setController
                   NOTIFY controllerChanged)
    Q_PROPERTY(QString lastPointerKind READ lastPointerKind NOTIFY sampleReceived)
    Q_PROPERTY(qreal lastPressure READ lastPressure NOTIFY sampleReceived)
    Q_PROPERTY(qreal lastTiltX READ lastTiltX NOTIFY sampleReceived)
    Q_PROPERTY(qreal lastTiltY READ lastTiltY NOTIFY sampleReceived)
    Q_PROPERTY(qreal lastOrientation READ lastOrientation NOTIFY sampleReceived)
    Q_PROPERTY(int lastCapabilities READ lastCapabilities NOTIFY sampleReceived)
    Q_PROPERTY(QString lastCapabilityNames READ lastCapabilityNames NOTIFY sampleReceived)
    Q_PROPERTY(bool stylusInProximity READ stylusInProximity NOTIFY sampleReceived)
    Q_PROPERTY(bool drawing READ drawing NOTIFY sampleReceived)
    Q_PROPERTY(int tabletEvents READ tabletEvents NOTIFY sampleReceived)
    Q_PROPERTY(int touchEvents READ touchEvents NOTIFY sampleReceived)
    Q_PROPERTY(int mouseEvents READ mouseEvents NOTIFY sampleReceived)
    Q_PROPERTY(int palmRejections READ palmRejections NOTIFY sampleReceived)
    Q_PROPERTY(int suppressedMouse READ suppressedMouse NOTIFY sampleReceived)
    Q_PROPERTY(int samplesDelivered READ samplesDelivered NOTIFY sampleReceived)

public:
    explicit CanvasInputArea(QQuickItem* parent = nullptr);
    ~CanvasInputArea() override;

    CanvasController* controller() const { return m_controller; }
    void setController(CanvasController* controller);

    QString lastPointerKind() const { return pointerKindName(m_lastState.kind); }
    qreal lastPressure() const { return static_cast<qreal>(m_lastState.pressure); }
    qreal lastTiltX() const { return static_cast<qreal>(m_lastState.tiltX); }
    qreal lastTiltY() const { return static_cast<qreal>(m_lastState.tiltY); }
    qreal lastOrientation() const { return static_cast<qreal>(m_lastState.orientation); }
    int lastCapabilities() const { return static_cast<int>(m_lastState.capabilities); }
    QString lastCapabilityNames() const { return capabilityNames(m_lastState.capabilities); }
    bool stylusInProximity() const { return m_stylusInProximity; }
    bool drawing() const { return m_drawing; }
    int tabletEvents() const { return m_tabletEvents; }
    int touchEvents() const { return m_touchEvents; }
    int mouseEvents() const { return m_mouseEvents; }
    int palmRejections() const { return m_palmRejections; }
    int suppressedMouse() const { return m_suppressedMouse; }
    int samplesDelivered() const { return m_samplesDelivered; }

    //! The last state that was handed to the controller (tests read it, the panel
    //! reports it, and nothing else needs to know how it was obtained).
    const PointerState& lastState() const { return m_lastState; }

signals:
    void controllerChanged();
    void sampleReceived();

protected:
    void componentComplete() override;
    void itemChange(ItemChange change, const ItemChangeData& data) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseUngrabEvent() override;
    void touchEvent(QTouchEvent* event) override;

private:
    void attachToWindow();
    void detachFromWindow();
    std::int64_t nowUs() const { return m_clock.nsecsElapsed() / 1000; }
    //! The single funnel: stamps the arrival time, hands the sample to the
    //! controller and tells the UI a sample happened.
    void deliver(PointerState state);
    //! True when this move is worth a dab: a finger on glass sends jitter below a
    //! pixel, and each of those costs a rasterisation and a repaint. On a tablet the
    //! queue of such samples is what turns a slow stroke into a frozen window.
    bool worthDelivering(const PointerState& state);
    QPointF m_lastDeliveredItem;   //!< where the last delivered sample landed
    bool m_moving = false;         //!< a move has been delivered since the press
    void cancelInput();
    bool stylusBlocking() const;
    //! One touch event, already mapped into item coordinates. Returns true when it
    //! belonged to the canvas.
    bool handleTouch(QTouchEvent* event, const QPointF& local);
    //! Records a tablet sample and, when the sample lands on this item, delivers it
    //! as a stroke. The event is never consumed: Qt Quick still hit-tests the scene,
    //! and a stylus press on a control above the canvas is that control's press.
    void noteTablet(QTabletEvent* event);
    //! The deepest visible item at a scene position - the same question Qt Quick's
    //! delivery agent asks, asked here because tablet events have no item delivery.
    QQuickItem* itemAtScene(const QPointF& scenePos) const;
    //! The state for a mouse or stylus press, with pressure and tilt taken from
    //! whichever source actually reported them.
    PointerState stateFromMouse(QMouseEvent* event, koma::paint::Phase phase);
    //! Keeps the list of fingers actually down. Platforms differ: some send every
    //! finger in every event, others send one finger per event. Counting the points
    //! of a single event therefore answers the wrong question, and a pinch on the
    //! second kind of platform kept drawing with its second finger.
    void trackFingers(const QList<QEventPoint>& points);
    //! Two fingers: navigation, never ink. Pinch zooms, twist rotates, drag pans.
    void beginGesture();
    void updateGesture();
    void endGesture();
    //! The first two fingers that are down, in item coordinates.
    void gesturePair(QPointF* a, QPointF* b) const;

    CanvasController* m_controller = nullptr;
    QElapsedTimer m_clock;
    PointerState m_lastState;
    bool m_stylusInProximity = false;
    //! After a tablet event Qt also delivers an emulated mouse event; drawing from
    //! both would double every stroke, so mouse input is refused for a short while
    //! after real tablet input.
    std::int64_t m_suppressMouseUntilUs = 0;
    bool m_drawing = false;
    bool m_tabletActive = false;
    bool m_touchActive = false;
    bool m_mouseActive = false;
    int m_tabletEvents = 0;
    int m_touchEvents = 0;
    int m_mouseEvents = 0;
    int m_palmRejections = 0;
    int m_suppressedMouse = 0;
    int m_samplesDelivered = 0;

    // The last stylus sample the window filter saw, used only to fill in pressure
    // and tilt on the mouse event Qt derives from it.
    float m_tabletPressure = 0.0f;
    float m_tabletTiltX = 0.0f;
    float m_tabletTiltY = 0.0f;
    float m_tabletRotation = 0.0f;
    koma::paint::PointerKind m_tabletKind = koma::paint::PointerKind::Stylus;
    std::int64_t m_tabletSampleUs = 0;
    std::uint8_t m_tabletCaps = 0;

    // Fingers that are down, in the order they arrived, with their last position.
    QList<int> m_fingers;
    QHash<int, QPointF> m_fingerPos;

    // Two-finger camera gesture.
    bool m_gestureActive = false;
    //! This contact set has been a camera: what is left of it stays a camera until
    //! every finger is lifted, so a lifted pinch finger never becomes a pen.
    bool m_gestureUsed = false;
    bool m_gestureFollow = false;
    QPointF m_gestureFollowPos;
    QPointF m_gestureCentroid;
    qreal m_gestureSpan = 0.0;
    qreal m_gestureAngle = 0.0;
    int m_gestureCount = 0;
};

}  // namespace koma::ui
