// Koma-San — canvas input area implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas_input_area.h"

#include <QInputDevice>
#include <QMouseEvent>
#include <QPointingDevice>
#include <QQuickWindow>
#include <QTabletEvent>
#include <QTouchEvent>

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
    m_controller = controller;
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

void CanvasInputArea::deliver(PointerState state) {
    state.arrivalUs = nowUs();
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

bool CanvasInputArea::handleTablet(QTabletEvent* event) {
    const QPointF local = mapFromScene(event->position());
    const bool inside = QRectF(0.0, 0.0, width(), height()).contains(local);
    const bool press = event->type() == QEvent::TabletPress;
    const bool release = event->type() == QEvent::TabletRelease;
    // A stroke that leaves the item must keep drawing: the stroke owns the pointer
    // until the release, the same rule the mouse path uses.
    if (!inside && !m_tabletActive && !press) return false;
    if (!inside && press) return false;

    const QPointingDevice* device = event->pointingDevice();
    PointerState state;
    state.x = static_cast<float>(local.x());
    state.y = static_cast<float>(local.y());
    state.pressure = static_cast<float>(event->pressure());
    state.tiltX = static_cast<float>(event->xTilt());
    state.tiltY = static_cast<float>(event->yTilt());
    state.orientation = static_cast<float>(event->rotation());
    state.tangentialPressure = static_cast<float>(event->tangentialPressure());
    state.kind = kindForDevice(device);
    state.capabilities = capsForDevice(device, state.pressure);
    // Qt's tablet timestamp is in milliseconds; keep the device value in
    // microseconds so a future platform with better resolution needs no changes.
    state.deviceUs = static_cast<std::int64_t>(event->timestamp()) * 1000;
    state.pointerId = device ? device->uniqueId().numericId() : 0;
    state.phase = press ? koma::paint::Phase::Press
                        : (release ? koma::paint::Phase::Release : koma::paint::Phase::Move);

    m_stylusInProximity = true;
    m_suppressMouseUntilUs = nowUs() + kMouseSuppressionUs;
    ++m_tabletEvents;
    if (press) m_tabletActive = true;
    deliver(state);
    if (release) m_tabletActive = false;
    return true;
}

bool CanvasInputArea::eventFilter(QObject* watched, QEvent* event) {
    if (watched != window()) return QQuickItem::eventFilter(watched, event);
    switch (event->type()) {
        case QEvent::TabletPress:
        case QEvent::TabletMove:
        case QEvent::TabletRelease: {
            auto* tablet = static_cast<QTabletEvent*>(event);
            if (handleTablet(tablet)) {
                event->accept();
                return true;  // consumed: Qt must not also synthesise mouse events
            }
            return false;
        }
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
        case QEvent::TouchCancel: {
            auto* touch = static_cast<QTouchEvent*>(event);
            const QList<QEventPoint> points = touch->points();
            if (points.isEmpty()) return false;
            // Scene position, not position(): a point built for a window-level
            // event carries the scene position, and that is the one that maps.
            const QPointF local = mapFromScene(points.first().scenePosition());
            const bool inside = QRectF(0.0, 0.0, width(), height()).contains(local);
            // A finger that starts on the canvas belongs to the canvas; a finger
            // that starts on the layer panel belongs to the panel, which is why
            // this filter consumes only what is inside the drawing area.
            if (!inside && !m_touchActive) return false;
            if (handleTouch(touch, local)) {
                event->accept();
                return true;
            }
            return false;
        }
        case QEvent::TabletEnterProximity:
            m_stylusInProximity = true;
            emit sampleReceived();
            return false;  // the window may still want to know
        case QEvent::TabletLeaveProximity:
            m_stylusInProximity = false;
            emit sampleReceived();
            return false;
        default:
            break;
    }
    return QQuickItem::eventFilter(watched, event);
}

// --- mouse ----------------------------------------------------------------

void CanvasInputArea::mousePressEvent(QMouseEvent* event) {
    if (!m_controller || event->button() != Qt::LeftButton) {
        event->ignore();
        return;
    }
    if (stylusBlocking()) {
        // Either a stylus is hovering or this is the mouse event Qt emulated from
        // one: accepting it silently (rather than ignoring) stops the window from
        // turning it into a second, unpressured stroke.
        ++m_suppressedMouse;
        event->accept();
        return;
    }
    setKeepMouseGrab(true);
    ++m_mouseEvents;
    m_mouseActive = true;
    PointerState state;
    state.x = static_cast<float>(event->position().x());
    state.y = static_cast<float>(event->position().y());
    // A mouse has no pressure and no tilt. Saying so in the capability mask is the
    // difference between "fall back deliberately" and "pretend it is a stylus".
    state.pressure = 1.0f;
    state.capabilities = koma::paint::CapNone;
    state.kind = koma::paint::PointerKind::Mouse;
    state.deviceUs = static_cast<std::int64_t>(event->timestamp()) * 1000;
    state.pointerId = -1;
    state.phase = koma::paint::Phase::Press;
    deliver(state);
    event->accept();
}

void CanvasInputArea::mouseMoveEvent(QMouseEvent* event) {
    if (!m_controller || !m_mouseActive) {
        event->ignore();
        return;
    }
    ++m_mouseEvents;
    PointerState state = m_lastState;
    state.x = static_cast<float>(event->position().x());
    state.y = static_cast<float>(event->position().y());
    state.deviceUs = static_cast<std::int64_t>(event->timestamp()) * 1000;
    state.phase = koma::paint::Phase::Move;
    deliver(state);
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
    PointerState state = m_lastState;
    state.x = static_cast<float>(event->position().x());
    state.y = static_cast<float>(event->position().y());
    state.deviceUs = static_cast<std::int64_t>(event->timestamp()) * 1000;
    state.phase = koma::paint::Phase::Release;
    deliver(state);
    event->accept();
}

void CanvasInputArea::mouseUngrabEvent() {
    // Something else took the pointer (a popup, a window change): the stroke must
    // not be left half-open in the document.
    cancelInput();
}

// --- touch ----------------------------------------------------------------

bool CanvasInputArea::handleTouch(QTouchEvent* event, const QPointF& local) {
    if (!m_controller) return false;
    const QList<QEventPoint> points = event->points();
    if (points.isEmpty()) return false;
    if (points.size() > 1) {
        // Two fingers is a navigation intent, not drawing. Cancelling instead of
        // picking a finger is what keeps a pinch from leaving a stray line behind.
        if (m_touchActive) {
            cancelInput();
            ++m_palmRejections;
        }
        return true;
    }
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
            deliver(state);
            break;
        case QEvent::TouchEnd:
            if (!m_touchActive) return true;
            ++m_touchEvents;
            m_touchActive = false;
            state.phase = koma::paint::Phase::Release;
            deliver(state);
            break;
        case QEvent::TouchCancel:
            ++m_touchEvents;
            cancelInput();
            break;
        default:
            break;
    }
    return true;
}

void CanvasInputArea::touchEvent(QTouchEvent* event) {
    // Touch is normally taken from the window filter (below), which is the only
    // place that can also see tablet events; this override exists so an item-level
    // touch delivery - if one happens first - still works and is not dropped.
    const QList<QEventPoint> points = event->points();
    const QPointF local =
        points.isEmpty() ? QPointF() : mapFromScene(points.first().scenePosition());
    if (handleTouch(event, local)) {
        event->accept();
        return;
    }
    QQuickItem::touchEvent(event);
}

}  // namespace koma::ui
