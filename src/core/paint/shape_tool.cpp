// Koma-San — line and curve tools implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "paint/shape_tool.h"

#include <algorithm>
#include <cmath>

namespace koma::paint {
namespace {

float distanceToChord(float px, float py, float ax, float ay, float bx, float by) {
    const float dx = bx - ax;
    const float dy = by - ay;
    const float lengthSq = dx * dx + dy * dy;
    if (lengthSq < 1e-6f) {
        const float px0 = px - ax;
        const float py0 = py - ay;
        return std::sqrt(px0 * px0 + py0 * py0);
    }
    const float t = std::clamp(((px - ax) * dx + (py - ay) * dy) / lengthSq, 0.0f, 1.0f);
    const float cx = ax + t * dx;
    const float cy = ay + t * dy;
    const float ex = px - cx;
    const float ey = py - cy;
    return std::sqrt(ex * ex + ey * ey);
}

}  // namespace

bool ShapeTool::begin(doc::RasterImage& target, const BrushSpec& spec, doc::Rgba colour,
                      ShapeKind kind, float x, float y, doc::TileRecorder* recorder) {
    if (target.empty()) return false;
    if (!recorder) return false;  // without a recorder a preview cannot be reverted
    m_target = &target;
    m_recorder = recorder;
    m_spec = spec;
    m_colour = colour;
    m_kind = kind;
    m_active = true;
    m_committed = false;
    m_startX = x;
    m_startY = y;
    m_endX = x;
    m_endY = y;
    m_deviateX = x;
    m_deviateY = y;
    m_controlX = x;
    m_controlY = y;
    m_controlDistance = -1.0f;
    m_previewRect = {};
    m_bounds = {};
    m_path.clear();
    m_outline.clear();
    doc::VectorPoint first;
    first.x = x;
    first.y = y;
    m_path.push_back(first);
    return true;
}

void ShapeTool::buildOutline(float endX, float endY) {
    m_outline.clear();
    const float radius = std::max(0.35f, radiusForPressure(m_spec, 1.0f));
    const float spacing = effectiveSpacing(m_spec, radius);
    const int steps = std::max(1, static_cast<int>(std::ceil(
                                      (std::abs(endX - m_startX) + std::abs(endY - m_startY) +
                                       std::abs(m_controlX - m_startX) * 2.0f) /
                                      spacing)));
    const int count = std::clamp(steps, 2, 4096);
    for (int i = 0; i <= count; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(count);
        float x = 0.0f;
        float y = 0.0f;
        if (m_kind == ShapeKind::Line) {
            x = m_startX + (endX - m_startX) * t;
            y = m_startY + (endY - m_startY) * t;
        } else {
            const float u = 1.0f - t;
            x = u * u * m_startX + 2.0f * u * t * m_controlX + t * t * endX;
            y = u * u * m_startY + 2.0f * u * t * m_controlY + t * t * endY;
        }
        doc::VectorPoint point;
        point.x = x;
        point.y = y;
        point.radius = radius;
        point.pressure = 1.0f;
        point.alpha = alphaForPressure(m_spec, 1.0f);
        m_outline.push_back(point);
    }
}

doc::Rect ShapeTool::stamp() {
    if (!m_target || m_outline.empty()) return {};
    StrokeMask mask;
    mask.resize(m_target->width(), m_target->height());
    std::uint32_t seed = 0x9e3779b9u;
    for (const doc::VectorPoint& point : m_outline) {
        Dab dab;
        dab.x = point.x;
        dab.y = point.y;
        dab.radius = point.radius;
        dab.alpha = point.alpha;
        dab.seed = seed++;
        mask.stamp(dab, m_spec.hardness);
    }
    const doc::Rect area = doc::intersect(mask.bounds(), m_target->bounds());
    if (area.empty()) return {};
    // The recorder already holds the pristine pixels of every tile this shape has
    // ever touched, so capturing again is a no-op and nothing accumulates.
    m_recorder->capture(area);
    if (m_spec.eraser) {
        eraseWithMask(*m_target, mask, area, m_spec, m_recorder);
    } else {
        compositeMask(*m_target, mask, area, m_colour, m_spec, seed, m_recorder);
    }
    return area;
}

void ShapeTool::revertPreview() {
    if (!m_target || !m_recorder) return;
    m_recorder->restore(*m_target);
}

ShapeUpdate ShapeTool::update(float x, float y) {
    ShapeUpdate result;
    if (!m_active || m_committed) return result;
    m_endX = x;
    m_endY = y;
    if (m_kind == ShapeKind::Curve) {
        // The curve must pass through the point of the drag that is furthest from
        // the chord the shape now has, so the control point is that point mirrored
        // about the chord's midpoint. Recomputed on every move because the chord
        // moves too; a drag that never leaves the chord is a straight line, which
        // is what dragging in a straight line should give.
        doc::VectorPoint latest;
        latest.x = x;
        latest.y = y;
        m_path.push_back(latest);
        if (m_path.size() > 512) m_path.erase(m_path.begin() + 1);
        float best = -1.0f;
        for (const doc::VectorPoint& point : m_path) {
            const float distance =
                distanceToChord(point.x, point.y, m_startX, m_startY, x, y);
            if (distance > best) {
                best = distance;
                m_deviateX = point.x;
                m_deviateY = point.y;
            }
        }
        m_controlDistance = best;
        const float midX = (m_startX + x) * 0.5f;
        const float midY = (m_startY + y) * 0.5f;
        m_controlX = 2.0f * m_deviateX - midX;
        m_controlY = 2.0f * m_deviateY - midY;
    }
    revertPreview();
    buildOutline(x, y);
    const doc::Rect area = stamp();
    result.dirty = doc::unite(m_previewRect, area);
    m_previewRect = area;
    m_bounds = doc::unite(m_bounds, area);
    return result;
}

ShapeUpdate ShapeTool::finish() {
    ShapeUpdate result;
    if (!m_active) return result;
    revertPreview();
    buildOutline(m_endX, m_endY);
    const doc::Rect area = stamp();
    result.dirty = doc::unite(m_previewRect, area);
    result.committed = true;
    m_bounds = doc::unite(m_bounds, area);
    m_previewRect = area;
    m_active = false;
    m_committed = true;
    return result;
}

void ShapeTool::cancel() {
    if (!m_active) return;
    revertPreview();
    m_active = false;
    m_committed = false;
    m_previewRect = {};
    m_outline.clear();
}

}  // namespace koma::paint
