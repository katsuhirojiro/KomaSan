// Koma-San — line and curve tools (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// A shape tool is not a second renderer. It is a *path generator* feeding the
// same dabs, the same mask and the same composite code the freehand stroke uses,
// which is why a ruled line has the same edge, grain and blend as the brush that
// drew it.
//
// Preview semantics: the tool stamps the whole shape into the layer while the
// hand moves, and reverts it through the same `TileRecorder` that provides the
// undo entry. Every intermediate shape is therefore really on the layer (what you
// see is the brush, not a guide line) and none of it survives except the one that
// was released.
#pragma once

#include "doc/history.h"
#include "doc/image.h"
#include "paint/input.h"
#include "paint/rasteriser.h"
#include "paint/stroke.h"
#include "paint/tools.h"

#include <vector>

namespace koma::paint {

enum class ShapeKind : std::uint8_t {
    Line = 0,   //!< straight from press to release
    Curve = 1,  //!< quadratic through the furthest point the hand reached
};

struct ShapeUpdate {
    doc::Rect dirty{};        //!< union of the previous and the new preview
    bool committed = false;   //!< the shape is final and must not be reverted
};

class ShapeTool {
public:
    //! Starts a shape. `x`/`y` are canvas coordinates.
    bool begin(doc::RasterImage& target, const BrushSpec& spec, doc::Rgba colour, ShapeKind kind,
               float x, float y, doc::TileRecorder* recorder);

    //! Moves the end point (line) or bends the curve. Reverts the previous
    //! preview and stamps the new one.
    ShapeUpdate update(float x, float y);

    //! Ends the shape: the preview becomes committed ink and stays.
    ShapeUpdate finish();

    //! Ends the shape and removes every trace of it.
    void cancel();

    bool active() const { return m_active; }
    ShapeKind kind() const { return m_kind; }
    const std::vector<doc::VectorPoint>& previewOutline() const { return m_outline; }
    const doc::Rect& bounds() const { return m_bounds; }
    float startX() const { return m_startX; }
    float startY() const { return m_startY; }

private:
    //! Samples anchor→`end` (line) or the quadratic through the control point.
    void buildOutline(float endX, float endY);
    //! Stamps the outline into the target and reports what it touched.
    doc::Rect stamp();
    void revertPreview();

    doc::RasterImage* m_target = nullptr;
    doc::TileRecorder* m_recorder = nullptr;
    doc::Rgba m_colour{0, 0, 0, 255};
    BrushSpec m_spec;
    ShapeKind m_kind = ShapeKind::Line;
    bool m_active = false;
    bool m_committed = false;

    float m_startX = 0.0f;
    float m_startY = 0.0f;
    float m_endX = 0.0f;
    float m_endY = 0.0f;
    //! The point of the drag furthest from the chord. The curve is defined to
    //! *pass through* it: its control point is the mirror of that point about the
    //! chord's midpoint, so the bow follows the hand rather than a formula the
    //! artist has to learn.
    float m_deviateX = 0.0f;
    float m_deviateY = 0.0f;
    float m_controlX = 0.0f;
    float m_controlY = 0.0f;
    float m_controlDistance = -1.0f;

    //! Every position the drag passed through, so the bow can be recomputed when
    //! the chord moves: the point furthest from the *final* chord is the one the
    //! curve must pass through.
    std::vector<doc::VectorPoint> m_path;
    std::vector<doc::VectorPoint> m_outline;
    doc::Rect m_previewRect{};
    doc::Rect m_bounds{};
};

}  // namespace koma::paint
