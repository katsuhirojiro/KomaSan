// Koma-San — live brush sample, drawn with the canvas's own pipeline.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "brush_preview.h"

#include "doc/image.h"
#include "paint/rasteriser.h"
#include "paint/stroke.h"

#include <QImage>
#include <QPainter>
#include <algorithm>
#include <cmath>

namespace koma::ui {

BrushPreviewItem::BrushPreviewItem(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setFlag(ItemHasContents, true);
    setAntialiasing(false);
    setOpaquePainting(false);
    setFillColor(Qt::transparent);
}

void BrushPreviewItem::setController(CanvasController* controller) {
    if (controller == m_controller) return;
    if (m_controller) disconnect(m_controller, nullptr, this, nullptr);
    m_controller = controller;
    if (m_controller) {
        connect(m_controller, &CanvasController::toolChanged, this,
                [this]() { update(); });
    }
    emit controllerChanged();
    update();
}

void BrushPreviewItem::paint(QPainter* painter) {
    painter->fillRect(QRectF(0, 0, width(), height()), QColor(252, 251, 248));
    if (!m_controller) return;

    const int w = std::max(1, static_cast<int>(width()));
    const int h = std::max(1, static_cast<int>(height()));
    koma::doc::RasterImage image(w, h);
    const koma::doc::Rgba colour{30, 30, 34, 255};

    const koma::paint::BrushSpec spec = m_controller->previewSpec();
    koma::paint::StrokeBuilder builder;
    koma::paint::InputSample first;
    first.x = static_cast<float>(w) * 0.06f;
    first.y = static_cast<float>(h) * 0.5f;
    first.pressure = 0.05f;
    first.capabilities = koma::paint::CapPressure;
    builder.begin(spec, first, {first.x, first.y});

    // A shallow arc with pressure ramping 0 -> 1 -> 0 across it, and a speed that
    // rises towards the middle: width, density, grain, taper and speed-thinning all
    // become visible in one stroke instead of five separate sliders.
    const int steps = 96;
    const float x0 = first.x;
    const float x1 = static_cast<float>(w) - first.x;
    const float midY = static_cast<float>(h) * 0.5f;
    const float amplitude = std::min(static_cast<float>(h) * 0.22f, 18.0f);
    float arc = 0.0f;
    float previousX = x0;
    float previousY = midY;
    for (int i = 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const float x = x0 + (x1 - x0) * t;
        const float y = midY - std::sin(t * 3.14159265f) * amplitude;
        const float pressure = std::sin(t * 3.14159265f);
        const float dx = x - previousX;
        const float dy = y - previousY;
        arc += std::sqrt(dx * dx + dy * dy);
        const float speed = 300.0f + 2400.0f * std::sin(t * 3.14159265f);
        builder.addPoint({x, y}, pressure, speed, arc);
        previousX = x;
        previousY = y;
    }
    builder.finish();
    for (const koma::paint::Dab& dab : builder.allDabs()) {
        koma::paint::rasteriseDab(image, dab, spec, colour, nullptr);
    }

    QImage result(w, h, QImage::Format_RGBA8888);
    for (int y = 0; y < h; ++y) {
        uchar* line = result.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const koma::doc::Rgba pixel = image.pixel(x, y);
            line[x * 4 + 0] = pixel.r;
            line[x * 4 + 1] = pixel.g;
            line[x * 4 + 2] = pixel.b;
            line[x * 4 + 3] = pixel.a;
        }
    }
    painter->drawImage(QPointF(0, 0), result);
}

}  // namespace koma::ui
