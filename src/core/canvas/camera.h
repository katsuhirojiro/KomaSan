// Koma-San — canvas camera: the one definition of "where the page is on screen".
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Zoom, pan and rotation live here, in canvas pixels and screen pixels, with no
// GUI toolkit involved. The Qt item applies the same transform for display; the
// tests prove the two agree by round-tripping through both.
//
// Convention: canvas coordinates have their origin at the page's top-left and
// grow right/down in *page pixels*, whatever the zoom. Screen coordinates are
// item-local pixels with the origin at the item's top-left. Rotation is about
// the viewport centre, clockwise, in degrees.
#pragma once

#include "doc/image.h"
#include "geom/curve.h"

#include <cstdint>
#include <vector>

namespace koma::canvas {

struct Camera {
    float zoom = 1.0f;          //!< screen pixels per canvas pixel
    geom::Vec2 centre{};        //!< canvas point shown at the viewport centre
    float rotationDeg = 0.0f;   //!< clockwise, about the viewport centre
    int viewportWidth = 0;
    int viewportHeight = 0;

    static constexpr float kMinZoom = 0.02f;
    static constexpr float kMaxZoom = 32.0f;

    void setViewport(int width, int height);
    void setZoom(float value);
    void setRotation(float degrees);  //!< normalised to [0, 360)
    void setCentre(geom::Vec2 canvasPoint);

    //! Furthest the centre may sit from the page's own plane, in canvas pixels.
    //! A camera that has been walked away from the artwork is not a camera: it
    //! produces a view rectangle whose int conversion is undefined behaviour (see
    //! `visibleCanvasBounds`), and the tile list built from it is the one that can
    //! ask for millions of tiles.
    static constexpr float kMaxCentre = 1.0e6f;
    //! The most tiles a single view may ask for. A viewport large enough to need
    //! more than this is not a view of a page, and returning a bounded list is
    //! better than an allocation the device cannot serve.
    static constexpr std::size_t kMaxVisibleTiles = 4096;

    //! Restores an invariant a camera must always hold: every field finite, the
    //! zoom inside its range, the centre inside `kMaxCentre`, the rotation
    //! normalised. Every mutator ends here, so no sequence of gestures can leave a
    //! camera the renderer has to guess about.
    void sanitise();

    geom::Vec2 canvasToScreen(geom::Vec2 canvasPoint) const;
    geom::Vec2 screenToCanvas(geom::Vec2 screenPoint) const;

    //! Zooms while keeping the canvas point under `screenPoint` where it is.
    void zoomAt(geom::Vec2 screenPoint, float newZoom);
    //! Pans by a screen-space delta (what a finger drag gives).
    void panByScreen(float dx, float dy);
    //! Rotation about the viewport centre, keeping the centre fixed.
    void rotateBy(float degrees);
    //! Centres a page of this size and fits it inside the viewport.
    void fit(int pageWidth, int pageHeight, float marginFraction = 0.06f);
    void fit(const doc::RasterImage& page, float marginFraction = 0.06f) {
        fit(page.width(), page.height(), marginFraction);
    }

    //! Axis-aligned bounding box of what the viewport shows, in canvas pixels.
    doc::Rect visibleCanvasBounds() const;

    //! Tiles of `page` that intersect the view, in painting order (rows first).
    //! Empty when the page is off-screen, never a guessed tile.
    std::vector<doc::TileCoord> visibleTiles(const doc::RasterImage& page) const;
    std::vector<doc::TileCoord> visibleTiles(int pageWidth, int pageHeight) const;

    //! Screen-space axis-aligned box of one tile (the tile itself is drawn as a
    //! rotated quad by the display layer; this is for culling and hit tests).
    doc::Rect tileScreenBounds(const doc::TileCoord& coord, int pageWidth,
                               int pageHeight) const;

    bool tileIsVisible(const doc::TileCoord& coord, const doc::RasterImage& page) const;
};

}  // namespace koma::canvas
