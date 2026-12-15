// Koma-San — canvas input area implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas_input_area.h"

#include "diag_phase.h"

#include <QInputDevice>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QQuickWindow>
#include <QTabletEvent>
#include <QTouchEvent>
#include <QtMath>

#include <cmath>
#include <functional>

namespace koma::ui {

namespace {

//! How long after a tablet event Qt's emulated mouse events are refused.
//! Long enough to cover the press/move/release triplet, short enough that a
//! person who puts the stylus down and picks up the mouse is not locked out.
constexpr std::int64_t kMouseSuppressionUs = 500 * 1000;

koma::paint::PointerKind kindForDevice(const QPointingDevice* device) {
    if (!device) return koma::paint::PointerKind::Unknown;
    switch (device->pointerType()) {
        case QPointingDevice::PointerType::Pen:
            return koma::paint::PointerKind::Stylus;
        case QPointingDevice::PointerType::Eraser:
            return koma::paint::PointerKind::Eraser;
        case QPointingDevice::PointerType::Finger:
            return koma::paint::PointerKind::Finger;
        case QPointingDevice::PointerType::Cursor:
            return koma::paint::PointerKind::Mouse;
        default:
            break;
    }
    // Qt has no palm pointer type (the name does not exist in QPointingDevice on
    // every Qt build): a palm arrives as a touch from a touch screen and is
    // rejected by the stroke path's palm heuristics, not by the device type.
    if (device->type() == QInputDevice::DeviceType::TouchScreen)
        return koma::paint::PointerKind::Finger;
    return koma::paint::PointerKind::Unknown;
}

//! What the *device* reports, translated into the core's capability bits. Nothing
//! is inferred from the values: a tablet that reports no tilt says so, and the
//! stroke pipeline then does not pretend it has tilt.
std::uint8_t capsForDevice(const QPointingDevice* device, float pressure = 0.0f) {
    std::uint8_t caps = koma::paint::CapNone;
    if (!device) return caps;
    const QInputDevice::Capabilities reported = device->capabilities();
    if (reported.testFlag(QInputDevice::Capability::Pressure) || pressure > 0.0f)
        caps |= koma::paint::CapPressure;
    if (reported.testFlag(QInputDevice::Capability::XTilt) ||
        reported.testFlag(QInputDevice::Capability::YTilt))
        caps |= koma::paint::CapTilt;
    if (reported.testFlag(QInputDevice::Capability::Rotation))
        caps |= koma::paint::CapOrientation;
    return caps;
}

}  // namespace

CanvasInputArea::CanvasInputArea(QQuickItem* parent) : QQuickItem(parent) {
    m_clock.start();
    setAcceptTouchEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setFiltersChildMouseEvents(true);
    // The item exists to receive input; it draws nothing (the canvas item draws).
    setFlag(ItemHasContents, false);
}

CanvasInputArea::~CanvasInputArea() { detachFromWindow(); }

void CanvasInputArea::setController(CanvasController* controller) {
    if (controller == m_controller) return;
    if (m_controller) disconnect(m_controller, nullptr, this, nullptr);
    m_controller = controller;
    // Whichever of the two outlives the other, the surviving one must not keep a
    // pointer to a destroyed controller: every event handler here dereferences it.
    if (m_controller) {
        connect(m_controller, &QObject::destroyed, this, [this]() {
            m_controller = nullptr;
            cancelInput();
            emit controllerChanged();
        });
    }
    emit controllerChanged();
}

void CanvasInputArea::componentComplete() {
    QQuickItem::componentComplete();
    attachToWindow();
}

void CanvasInputArea::itemChange(ItemChange change, const ItemChangeData& data) {
    QQuickItem::itemChange(change, data);
    if (change == ItemSceneChange) {
        detachFromWindow();
        attachToWindow();
    }
}

void CanvasInputArea::attachToWindow() {
    // Tablet events are delivered to the window, not to items: there is no
    // `QQuickItem::tabletEvent`. Filtering the window is the documented way to see
    // them, and it is why this class is an item and not a QML MouseArea.
    if (window()) window()->installEventFilter(this);
}

void CanvasInputArea::detachFromWindow() {
    if (window()) window()->removeEventFilter(this);
}

bool CanvasInputArea::worthDelivering(const PointerState& state) {
    // A press and a release are always delivered: they begin and end the stroke, and
    // dropping either leaves a line with no end. A move is delivered when it has
    // actually moved the pen by a visible amount in item pixels.
    if (state.phase != koma::paint::Phase::Move) return true;
    if (!m_moving) {
        m_moving = true;
        return true;
    }
    const QPointF here(state.x, state.y);
    const QPointF delta = here - m_lastDeliveredItem;
    return std::hypot(delta.x(), delta.y()) >= 0.75;
}

void CanvasInputArea::deliver(PointerState state) {
    state.arrivalUs = nowUs();
    m_lastDeliveredItem = QPointF(state.x, state.y);
    if (state.phase == koma::paint::Phase::Press) m_moving = false;
    if (state.phase == koma::paint::Phase::Release ||
        state.phase == koma::paint::Phase::Cancel)
        m_moving = false;
    m_lastState = state;
    ++m_samplesDelivered;
    if (state.phase == koma::paint::Phase::Press) m_drawing = true;
    if (state.phase == koma::paint::Phase::Release || state.phase == koma::paint::Phase::Cancel)
        m_drawing = false;
    if (m_controller) m_controller->handlePointer(state);
    emit sampleReceived();
}

void CanvasInputArea::cancelInput() {
    if (!m_drawing && !m_tabletActive && !m_touchActive && !m_mouseActive) return;
    m_tabletActive = false;
    m_touchActive = false;
    m_mouseActive = false;
    PointerState state = m_lastState;
    state.phase = koma::paint::Phase::Cancel;
    deliver(state);
    m_drawing = false;
}

bool CanvasInputArea::stylusBlocking() const {
    return m_stylusInProximity || m_tabletActive || nowUs() < m_suppressMouseUntilUs;
}

// --- tablet ---------------------------------------------------------------

//! Record a stylus sample. Nothing is consumed: Qt Quick must still hit-test the
//! scene so that a control above the canvas receives a stylus press, and the
//! stroke itself is drawn from the mouse event Qt derives from this event (which
//! carries the same QEventPoint pressure on Qt 6). This is the difference between
//! observing a device and hijacking it.
void CanvasInputArea::noteTablet(QTabletEvent* event) {
    m_tabletPressure = static_cast<float>(event->pressure());
    m_tabletTiltX = static_cast<float>(event->xTilt());
    m_tabletTiltY = static_cast<float>(event->yTilt());
    m_tabletRotation = static_cast<float>(event->rotation());
    m_tabletSampleUs = nowUs();
    const QPointingDevice* device = event->pointingDevice();
    m_tabletKind = (device && device->pointerType() == QPointingDevice::PointerType::Eraser)
                       ? koma::paint::PointerKind::Eraser
                       : koma::paint::PointerKind::Stylus;
    ++m_tabletEvents;

    if (!m_controller) return;

    // A tablet event is not delivered to items by Qt Quick, so this filter is the
    // only place a stylus can become a stroke. It is *not* a licence to take every
    // stylus press on the window: the press belongs to the canvas only if the
    // deepest item under it is the canvas. A stylus tap on a panel, a sheet or a
    // button is that control's tap, and this filter returns false either way, so
    // nothing downstream is swallowed.
    const QPointF scenePos = event->position();
    const bool press = event->type() == QEvent::TabletPress;
    if (press) {
        if (itemAtScene(scenePos) != this) return;
        m_tabletActive = true;
        m_tabletCaps = koma::paint::CapPressure | koma::paint::CapTilt;
        if (device && device->capabilities().testFlag(QInputDevice::Capability::Rotation))
            m_tabletCaps |= koma::paint::CapOrientation;
        if (!qFuzzyIsNull(event->rotation()))
            m_tabletCaps |= koma::paint::CapOrientation;
    } else if (!m_tabletActive) {
        return;  // a hover sample: recorded for the inspector, never a stroke
    }

    PointerState state;
    const QPointF local = mapFromScene(scenePos);
    state.x = static_cast<float>(local.x());
    state.y = static_cast<float>(local.y());
    state.pressure = static_cast<float>(event->pressure());
    state.tiltX = static_cast<float>(event->xTilt());
    state.tiltY = static_cast<float>(event->yTilt());
    state.orientation = static_cast<float>(event->rotation());
    state.kind = m_tabletKind;
    state.capabilities = m_tabletCaps;
    state.deviceUs = static_cast<std::int64_t>(event->timestamp()) * 1000;
    state.pointerId = device ? device->uniqueId().numericId() : 0;
    state.phase = press ? koma::paint::Phase::Press
                        : (event->type() == QEvent::TabletRelease ? koma::paint::Phase::Release
                                                                  : koma::paint::Phase::Move);
    if (!press) state.capabilities = m_tabletCaps;
    if (event->type() == QEvent::TabletRelease) m_tabletActive = false;
    m_stylusInProximity = event->type() != QEvent::TabletRelease;
    if (!worthDelivering(state)) return;
    deliver(state);
}

namespace {

//! The deepest visible, enabled item under `scene`, or null.
//!
//! A plain recursive function, not a `std::function` that captures itself by
//! reference: that pattern allocates on every call and reads a variable while it is
//! still being assigned - which works by luck, and stops working the day someone
//! moves the lambda into a member. There is also a depth limit, because a hit test
//! that recurses without one is a stack overflow waiting for a deep scene.
QQuickItem* deepestItemAt(QQuickItem* root, const QPointF& scene, int depth = 0) {
    if (!root || depth > 64) return nullptr;
    QQuickItem* hit = nullptr;
    const QList<QQuickItem*> children = root->childItems();
    for (QQuickItem* child : children) {
        if (!child->isVisible() || !child->isEnabled()) continue;
        if (!child->contains(child->mapFromScene(scene))) continue;
        QQuickItem* deeper = deepestItemAt(child, scene, depth + 1);
        hit = deeper ? deeper : child;
    }
    return hit;
}

}  // namespace

QQuickItem* CanvasInputArea::itemAtScene(const QPointF& scenePos) const {
    QQuickWindow* w = window();
    if (!w || !w->contentItem()) return nullptr;
    QQuickItem* hit = deepestItemAt(w->contentItem(), scenePos);
    return hit ? hit : w->contentItem();
}

bool CanvasInputArea::eventFilter(QObject* watched, QEvent* event) {
    if (watched != window()) return QQuickItem::eventFilter(watched, event);
    // Named for the watchdog: a touch that never returns is a freeze in the input
    // path, and it must not look like a freeze in the painter.
    diag::GuiPhase routing("routing a touch");
    switch (event->type()) {
        case QEvent::TabletPress:
        case QEvent::TabletMove:
        case QEvent::TabletRelease:
            noteTablet(static_cast<QTabletEvent*>(event));
            return false;  // observed, never consumed
        case QEvent::TabletEnterProximity:
            m_stylusInProximity = true;
            emit sampleReceived();
            return false;
        case QEvent::TabletLeaveProximity:
            m_stylusInProximity = false;
            emit sampleReceived();
            return false;
        default:
            break;
    }
    return QQuickItem::eventFilter(watched, event);
}

// --- pointer state --------------------------------------------------------

PointerState CanvasInputArea::stateFromMouse(QMouseEvent* event, koma::paint::Phase phase) {
    const QEventPoint& point = event->points().constFirst();
    const QPointingDevice* device = event->pointingDevice();
    PointerState state;
    state.x = static_cast<float>(point.position().x());
    state.y = static_cast<float>(point.position().y());
    // A synthesised mouse event may arrive with no device at all. It is still a
    // mouse: calling it "Unknown" made the inspector lie and made a plain mouse
    // stroke disappear from the counts.
    state.kind = device ? kindForDevice(device) : koma::paint::PointerKind::Mouse;
    if (state.kind == koma::paint::PointerKind::Unknown)
        state.kind = koma::paint::PointerKind::Mouse;
    state.deviceUs = static_cast<std::int64_t>(event->timestamp()) * 1000;
    state.pointerId = device ? device->uniqueId().numericId() : 0;
    state.phase = phase;

    // A stylus reports pressure on the event itself (QEventPoint::pressure), and
    // some platforms report the rest of it only in the tablet event the window
    // filter observed. Take each value from whichever source has it, and say so in
    // the capability mask: a mouse is not a stylus at pressure 1.0.
    const bool tabletFresh = (nowUs() - m_tabletSampleUs) < 250 * 1000;
    if (state.kind == koma::paint::PointerKind::Stylus ||
        state.kind == koma::paint::PointerKind::Eraser) {
        const float reported = static_cast<float>(point.pressure());
        state.pressure = reported > 0.0f ? reported : (tabletFresh ? m_tabletPressure : 0.0f);
        state.capabilities = capsForDevice(device, state.pressure);
        if (tabletFresh) {
            state.tiltX = m_tabletTiltX;
            state.tiltY = m_tabletTiltY;
            state.orientation = m_tabletRotation;
            state.capabilities |= koma::paint::CapTilt;
            if (m_tabletKind == koma::paint::PointerKind::Eraser)
                state.kind = koma::paint::PointerKind::Eraser;
        }
    } else if (state.kind == koma::paint::PointerKind::Finger) {
        state.pressure = static_cast<float>(point.pressure());
        state.capabilities = capsForDevice(device, state.pressure);
    } else {
        state.pressure = 1.0f;
        state.capabilities = koma::paint::CapNone;
    }
    m_stylusInProximity = state.kind == koma::paint::PointerKind::Stylus ||
                          state.kind == koma::paint::PointerKind::Eraser;
    if (m_stylusInProximity) m_suppressMouseUntilUs = nowUs() + kMouseSuppressionUs;
    return state;
}

// --- mouse ----------------------------------------------------------------

void CanvasInputArea::mousePressEvent(QMouseEvent* event) {
    if (!m_controller || event->button() != Qt::LeftButton) {
        event->ignore();
        return;
    }
    // Qt derives a mouse event from every touch for the benefit of items that only
    // understand mice. This item understands touch - it is the one item that must -
    // so accepting the derived press would mean two strokes from one finger, and a
    // second finger would draw as well as navigate.
    if (event->source() == Qt::MouseEventSynthesizedByQt) {
        event->accept();
        return;
    }
    // A press that arrives while a stroke is still open means the release was lost
    // to a panel, a popup or a platform hiccup. Close it rather than leaving the
    // document with an unterminated stroke.
    if (m_mouseActive || m_drawing) cancelInput();
    const koma::paint::PointerKind kind = kindForDevice(event->pointingDevice());
    const bool fromStylus = kind == koma::paint::PointerKind::Stylus ||
                            kind == koma::paint::PointerKind::Eraser;
    if (!fromStylus && stylusBlocking()) {
        // The heel of a hand, or the mouse event Qt derives from a hovering stylus:
        // refused and counted, never drawn.
        ++m_suppressedMouse;
        event->accept();
        return;
    }
    setKeepMouseGrab(true);
    ++m_mouseEvents;
    m_mouseActive = true;
    deliver(stateFromMouse(event, koma::paint::Phase::Press));
    event->accept();
}

void CanvasInputArea::mouseMoveEvent(QMouseEvent* event) {
    if (!m_controller || !m_mouseActive) {
        event->ignore();
        return;
    }
    ++m_mouseEvents;
    const PointerState state = stateFromMouse(event, koma::paint::Phase::Move);
    if (worthDelivering(state)) deliver(state);
    event->accept();
}

void CanvasInputArea::mouseReleaseEvent(QMouseEvent* event) {
    if (!m_controller || !m_mouseActive) {
        event->ignore();
        return;
    }
    ++m_mouseEvents;
    setKeepMouseGrab(false);
    m_mouseActive = false;
    deliver(stateFromMouse(event, koma::paint::Phase::Release));
    event->accept();
}

void CanvasInputArea::mouseUngrabEvent() {
    // Something else took the pointer (a popup, a window change): the stroke must
    // not be left half-open in the document.
    cancelInput();
}

// --- touch ----------------------------------------------------------------

void CanvasInputArea::trackFingers(const QList<QEventPoint>& points) {
    for (const QEventPoint& point : points) {
        switch (point.state()) {
            case QEventPoint::Pressed:
            case QEventPoint::Updated:
            case QEventPoint::Stationary:
                if (!m_fingers.contains(point.id())) m_fingers.append(point.id());
                m_fingerPos.insert(point.id(), mapFromScene(point.scenePosition()));
                break;
            case QEventPoint::Released:
                m_fingers.removeAll(point.id());
                m_fingerPos.remove(point.id());
                break;
            default:
                break;
        }
    }
}

bool CanvasInputArea::handleTouch(QTouchEvent* event, const QPointF& local) {
    if (!m_controller) return false;
    const QList<QEventPoint> points = event->points();
    if (points.isEmpty()) return false;

    trackFingers(points);
    if (event->type() == QEvent::TouchCancel) {
        m_fingers.clear();
        m_fingerPos.clear();
    }
    const int fingers = m_fingers.size();

    // --- every finger is up -------------------------------------------------
    if (fingers == 0) {
        const bool wasGesture = m_gestureActive || m_gestureUsed;
        if (m_gestureActive) endGesture();
        m_gestureUsed = false;
        m_gestureFollow = false;
        if (m_touchActive) {
            m_touchActive = false;
            ++m_touchEvents;
            if (!wasGesture) {
                // The stroke that started with this finger ends here, with its
                // release position rather than with wherever the last move was.
                const QEventPoint& point = points.last();
                PointerState state;
                state.x = static_cast<float>(local.x());
                state.y = static_cast<float>(local.y());
                state.pressure = static_cast<float>(point.pressure());
                const QPointingDevice* device = event->pointingDevice();
                state.capabilities = capsForDevice(device, state.pressure);
                state.kind = koma::paint::PointerKind::Finger;
                state.deviceUs = static_cast<std::int64_t>(event->timestamp()) * 1000;
                state.pointerId = device ? device->uniqueId().numericId() : 0;
                state.phase = koma::paint::Phase::Release;
                deliver(state);
            }
        }
        return true;
    }

    // --- two or more fingers: a camera, never a pen --------------------------
    if (fingers >= 2) {
        if (!m_gestureActive) {
            if (m_touchActive) {
                // The stroke the first finger began is cancelled: a pinch must not
                // leave a line behind.
                cancelInput();
                m_touchActive = false;
                ++m_palmRejections;
            }
            m_gestureUsed = true;
            m_gestureFollow = false;
            beginGesture();
        } else {
            updateGesture();
        }
        return true;
    }

    // --- one finger that was part of a pinch --------------------------------
    if (m_gestureUsed) {
        // Lifting one finger changes the gesture; it does not turn the other into a
        // pen. What is left keeps moving the page, which is what a hand expects.
        if (m_gestureActive) endGesture();
        const QPointF p = m_fingerPos.value(m_fingers.first());
        if (m_gestureFollow) {
            const QPointF delta = p - m_gestureFollowPos;
            if (!qFuzzyIsNull(delta.x()) || !qFuzzyIsNull(delta.y()))
                m_controller->panBy(delta.x(), delta.y());
        }
        m_gestureFollow = true;
        m_gestureFollowPos = p;
        return true;
    }

    // --- one finger, the pen -------------------------------------------------
    if (event->type() == QEvent::TouchBegin && stylusBlocking()) {
        // The heel of the hand. Refused, counted, and never turned into a stroke.
        ++m_palmRejections;
        return true;
    }

    const QEventPoint& point = points.first();
    const QPointingDevice* device = event->pointingDevice();
    PointerState state;
    state.x = static_cast<float>(local.x());
    state.y = static_cast<float>(local.y());
    state.pressure = static_cast<float>(point.pressure());
    state.capabilities = capsForDevice(device, state.pressure);
    state.kind = koma::paint::PointerKind::Finger;
    state.deviceUs = static_cast<std::int64_t>(event->timestamp()) * 1000;
    state.pointerId = device ? device->uniqueId().numericId() : 0;

    // The event type decides the phase, not `QEventPoint::state()`: a sequence
    // built by a test harness (and some platforms) reports a press inside a
    // TouchBegin whose point carries a different state, and relying on the point
    // state alone meant a finger produced no samples at all.
    switch (event->type()) {
        case QEvent::TouchBegin:
            ++m_touchEvents;
            m_touchActive = true;
            state.phase = koma::paint::Phase::Press;
            deliver(state);
            break;
        case QEvent::TouchUpdate:
            if (!m_touchActive) return true;
            ++m_touchEvents;
            state.phase = koma::paint::Phase::Move;
            if (worthDelivering(state)) deliver(state);
            break;
        default:
            break;
    }
    return true;
}

// --- two-finger camera gesture --------------------------------------------

void CanvasInputArea::gesturePair(QPointF* a, QPointF* b) const {
    if (m_fingers.size() >= 2) {
        *a = m_fingerPos.value(m_fingers.at(0));
        *b = m_fingerPos.value(m_fingers.at(1));
    } else if (m_fingers.size() == 1) {
        *a = m_fingerPos.value(m_fingers.first());
        *b = *a;
    } else {
        *a = QPointF();
        *b = QPointF();
    }
}

void CanvasInputArea::beginGesture() {
    QPointF a;
    QPointF b;
    gesturePair(&a, &b);
    m_gestureActive = true;
    m_gestureCount = 0;
    m_gestureCentroid = (a + b) / 2.0;
    m_gestureSpan = std::hypot(b.x() - a.x(), b.y() - a.y());
    m_gestureAngle = qRadiansToDegrees(std::atan2(b.y() - a.y(), b.x() - a.x()));
    ++m_gestureCount;
    ++m_touchEvents;
}

void CanvasInputArea::updateGesture() {
    if (!m_controller) return;
    QPointF a;
    QPointF b;
    gesturePair(&a, &b);
    const QPointF centroid = (a + b) / 2.0;
    const qreal span = std::hypot(b.x() - a.x(), b.y() - a.y());
    const qreal angle = qRadiansToDegrees(std::atan2(b.y() - a.y(), b.x() - a.x()));

    // Pan first (the fingers moved together), then zoom about the new centroid,
    // then rotation: each is independent of the others, so a gesture that only
    // takes the fingers for a walk does not accidentally rescale the page.
    const QPointF delta = centroid - m_gestureCentroid;
    if (!qFuzzyIsNull(delta.x()) || !qFuzzyIsNull(delta.y()))
        m_controller->panBy(delta.x(), delta.y());

    if (m_gestureSpan > 1.0 && span > 1.0) {
        const qreal current = static_cast<qreal>(m_controller->cameraCopy().zoom);
        const qreal target = current * (span / m_gestureSpan);
        if (qAbs(target - current) > 1e-4)
            m_controller->zoomAt(centroid.x(), centroid.y(), target);
    }

    qreal turned = angle - m_gestureAngle;
    while (turned > 180.0) turned -= 360.0;
    while (turned < -180.0) turned += 360.0;
    if (qAbs(turned) > 0.25) m_controller->rotateBy(turned);

    m_gestureCentroid = centroid;
    m_gestureSpan = span;
    m_gestureAngle = angle;
    ++m_gestureCount;
    ++m_touchEvents;
}

void CanvasInputArea::endGesture() {
    m_gestureActive = false;
    m_gestureSpan = 0.0;
}

void CanvasInputArea::touchEvent(QTouchEvent* event) {
    const QList<QEventPoint> points = event->points();
    const QPointF local =
        points.isEmpty() ? QPointF() : mapFromScene(points.first().scenePosition());
    if (handleTouch(event, local)) {
        event->accept();
        return;
    }
    event->ignore();
}

}  // namespace koma::ui
