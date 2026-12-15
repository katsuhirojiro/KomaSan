// Koma-San — canvas camera implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas/camera.h"

#include <algorithm>
#include <cmath>

namespace koma::canvas {
namespace {

constexpr float kPi = 3.14159265358979323846f;

geom::Vec2 rotate(geom::Vec2 v, float degrees) {
    if (degrees == 0.0f) return v;
    const float radians = degrees * kPi / 180.0f;
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}

}  // namespace

void Camera::setViewport(int width, int height) {
    viewportWidth = std::max(0, width);
    viewportHeight = std::max(0, height);
}

void Camera::setZoom(float value) {
    // Not a number is not a zoom. NaN survives std::clamp, and a NaN zoom maps every
    // point to NaN, which the renderer turns into an undefined pixel coordinate.
    if (!std::isfinite(value)) return;
    zoom = std::clamp(value, kMinZoom, kMaxZoom);
}

void Camera::setRotation(float degrees) {
    if (!std::isfinite(degrees)) return;
    float wrapped = std::fmod(degrees, 360.0f);
    if (wrapped < 0.0f) wrapped += 360.0f;
    // Treat values within a rounding error of 360 as 0 so equality tests and
    // saved documents do not flip between 0 and 359.9999.
    if (wrapped > 360.0f - 1e-4f) wrapped = 0.0f;
    rotationDeg = wrapped;
}

void Camera::setCentre(geom::Vec2 canvasPoint) {
    if (!std::isfinite(canvasPoint.x) || !std::isfinite(canvasPoint.y)) return;
    // Clamped, not just checked: a finite-but-astronomical point is what a pinch at
    // the minimum zoom produces when its anchor is near the viewport edge, and the
    // view rectangle built from it is where the int conversion and the tile count
    // overflow.
    centre = {std::clamp(canvasPoint.x, -kMaxCentre, kMaxCentre),
              std::clamp(canvasPoint.y, -kMaxCentre, kMaxCentre)};
}

geom::Vec2 Camera::canvasToScreen(geom::Vec2 canvasPoint) const {
    const geom::Vec2 scaled{(canvasPoint.x - centre.x) * zoom, (canvasPoint.y - centre.y) * zoom};
    const geom::Vec2 rotated = rotate(scaled, rotationDeg);
    return {rotated.x + static_cast<float>(viewportWidth) * 0.5f,
            rotated.y + static_cast<float>(viewportHeight) * 0.5f};
}

geom::Vec2 Camera::screenToCanvas(geom::Vec2 screenPoint) const {
    const geom::Vec2 offset{screenPoint.x - static_cast<float>(viewportWidth) * 0.5f,
                            screenPoint.y - static_cast<float>(viewportHeight) * 0.5f};
    const geom::Vec2 unrotated = rotate(offset, -rotationDeg);
    const float z = zoom <= 0.0f ? kMinZoom : zoom;
    return {centre.x + unrotated.x / z, centre.y + unrotated.y / z};
}

void Camera::zoomAt(geom::Vec2 screenPoint, float newZoom) {
    if (!std::isfinite(screenPoint.x) || !std::isfinite(screenPoint.y)) return;
    const geom::Vec2 anchor = screenToCanvas(screenPoint);
    setZoom(newZoom);
    // Move the centre so the anchor maps back to the same screen point.
    const geom::Vec2 offset{screenPoint.x - static_cast<float>(viewportWidth) * 0.5f,
                            screenPoint.y - static_cast<float>(viewportHeight) * 0.5f};
    const geom::Vec2 unrotated = rotate(offset, -rotationDeg);
    // Through the setter, not by assignment: this line used to write `centre`
    // directly, which meant a pinch whose anchor came out infinite left the camera
    // holding a non-finite centre for the rest of the session. Every later frame
    // then asked QPainter for a NaN transform and the tile list for a coordinate
    // that cannot be converted to an int.
    setCentre({anchor.x - unrotated.x / zoom, anchor.y - unrotated.y / zoom});
    sanitise();
}

void Camera::panByScreen(float dx, float dy) {
    if (!std::isfinite(dx) || !std::isfinite(dy)) return;
    const geom::Vec2 unrotated = rotate({dx, dy}, -rotationDeg);
    const float z = zoom <= 0.0f ? kMinZoom : zoom;
    setCentre({centre.x - unrotated.x / z, centre.y - unrotated.y / z});
    sanitise();
}

void Camera::rotateBy(float degrees) {
    // Rotation is always about the viewport centre, so the centre does not move.
    setRotation(rotationDeg + degrees);
}

void Camera::fit(int pageWidth, int pageHeight, float marginFraction) {
    if (pageWidth <= 0 || pageHeight <= 0 || viewportWidth <= 0 || viewportHeight <= 0) return;
    const float usableW = static_cast<float>(viewportWidth) * (1.0f - 2.0f * marginFraction);
    const float usableH = static_cast<float>(viewportHeight) * (1.0f - 2.0f * marginFraction);
    const float fitZoom = std::min(usableW / static_cast<float>(pageWidth),
                                   usableH / static_cast<float>(pageHeight));
    setZoom(std::max(fitZoom, kMinZoom));
    centre = {static_cast<float>(pageWidth) * 0.5f, static_cast<float>(pageHeight) * 0.5f};
    setRotation(0.0f);
}

void Camera::sanitise() {
    // Zoom: a value outside the range is a bug somewhere upstream, not a view.
    if (!std::isfinite(zoom)) zoom = 1.0f;
    zoom = std::clamp(zoom, kMinZoom, kMaxZoom);
    // Rotation: the same normalisation `setRotation` performs, written here too
    // because `sanitise` is also the recovery path for a camera built by hand.
    if (!std::isfinite(rotationDeg)) rotationDeg = 0.0f;
    float wrapped = std::fmod(rotationDeg, 360.0f);
    if (wrapped < 0.0f) wrapped += 360.0f;
    rotationDeg = (wrapped > 360.0f - 1e-4f) ? 0.0f : wrapped;
    // Centre: finite and inside the plane the page lives on.
    if (!std::isfinite(centre.x)) centre.x = 0.0f;
    if (!std::isfinite(centre.y)) centre.y = 0.0f;
    centre.x = std::clamp(centre.x, -kMaxCentre, kMaxCentre);
    centre.y = std::clamp(centre.y, -kMaxCentre, kMaxCentre);
    if (viewportWidth < 0) viewportWidth = 0;
    if (viewportHeight < 0) viewportHeight = 0;
}

doc::Rect Camera::visibleCanvasBounds() const {
    if (viewportWidth <= 0 || viewportHeight <= 0) return {};
    // Map the four viewport corners back to canvas space; their bounding box is
    // exactly what the screen can show at this rotation.
    const geom::Vec2 corners[4] = {
        screenToCanvas({0.0f, 0.0f}),
        screenToCanvas({static_cast<float>(viewportWidth), 0.0f}),
        screenToCanvas({0.0f, static_cast<float>(viewportHeight)}),
        screenToCanvas({static_cast<float>(viewportWidth), static_cast<float>(viewportHeight)}),
    };
    float minX = corners[0].x;
    float maxX = corners[0].x;
    float minY = corners[0].y;
    float maxY = corners[0].y;
    for (const geom::Vec2& corner : corners) {
        minX = std::min(minX, corner.x);
        maxX = std::max(maxX, corner.x);
        minY = std::min(minY, corner.y);
        maxY = std::max(maxY, corner.y);
    }
    // Clamped *before* the cast. A float outside the int range converts to an
    // unspecified value (on arm64: INT_MIN), and the rectangle built from two such
    // values overflows `width` into the tile list - which is how a hostile camera
    // becomes an allocation measured in gigabytes.
    const auto safe = [](float v) {
        if (!std::isfinite(v)) return 0.0f;
        return std::clamp(v, -kMaxCentre, kMaxCentre);
    };
    const int x0 = static_cast<int>(std::floor(safe(minX)));
    const int y0 = static_cast<int>(std::floor(safe(minY)));
    const int x1 = static_cast<int>(std::ceil(safe(maxX)));
    const int y1 = static_cast<int>(std::ceil(safe(maxY)));
    return {x0, y0, std::max(0, x1 - x0), std::max(0, y1 - y0)};
}

std::vector<doc::TileCoord> Camera::visibleTiles(const doc::RasterImage& page) const {
    return visibleTiles(page.width(), page.height());
}

std::vector<doc::TileCoord> Camera::visibleTiles(int pageWidth, int pageHeight) const {
    std::vector<doc::TileCoord> tiles;
    if (pageWidth <= 0 || pageHeight <= 0) return tiles;
    const doc::Rect view =
        doc::intersect(visibleCanvasBounds(), doc::Rect{0, 0, pageWidth, pageHeight});
    if (view.empty()) return tiles;
    const int tile = doc::RasterImage::kTile;
    const int tx0 = view.x / tile;
    const int ty0 = view.y / tile;
    const int tx1 = (view.right() - 1) / tile;
    const int ty1 = (view.bottom() - 1) / tile;
    // 64-bit, and bounded: `(tx1 - tx0 + 1) * (ty1 - ty0 + 1)` in int is the other
    // multiplication here that can overflow into a huge `reserve`.
    const std::int64_t across = static_cast<std::int64_t>(tx1) - tx0 + 1;
    const std::int64_t down = static_cast<std::int64_t>(ty1) - ty0 + 1;
    const std::int64_t count = across * down;
    if (count <= 0) return tiles;
    const std::size_t capped = static_cast<std::size_t>(
        std::min<std::int64_t>(count, static_cast<std::int64_t>(kMaxVisibleTiles)));
    tiles.reserve(capped);
    for (int ty = ty0; ty <= ty1 && tiles.size() < kMaxVisibleTiles; ++ty)
        for (int tx = tx0; tx <= tx1; ++tx) {
            if (tiles.size() >= kMaxVisibleTiles) break;
            tiles.push_back({tx, ty});
        }
    return tiles;
}

bool Camera::tileIsVisible(const doc::TileCoord& coord, const doc::RasterImage& page) const {
    const doc::Rect rect = page.tileRect(coord);
    if (rect.empty()) return false;
    return !doc::intersect(rect, visibleCanvasBounds()).empty();
}

doc::Rect Camera::tileScreenBounds(const doc::TileCoord& coord, int pageWidth,
                                   int pageHeight) const {
    const int tile = doc::RasterImage::kTile;
    const doc::Rect canvasRect = doc::intersect(
        {coord.x * tile, coord.y * tile, tile, tile}, {0, 0, pageWidth, pageHeight});
    if (canvasRect.empty()) return {};
    const geom::Vec2 p0 = canvasToScreen({static_cast<float>(canvasRect.x),
                                          static_cast<float>(canvasRect.y)});
    const geom::Vec2 p1 = canvasToScreen({static_cast<float>(canvasRect.right()),
                                          static_cast<float>(canvasRect.bottom())});
    const float minX = std::min(p0.x, p1.x);
    const float minY = std::min(p0.y, p1.y);
    const float maxX = std::max(p0.x, p1.x);
    const float maxY = std::max(p0.y, p1.y);
    return {static_cast<int>(std::floor(minX)), static_cast<int>(std::floor(minY)),
            static_cast<int>(std::ceil(maxX - minX)), static_cast<int>(std::ceil(maxY - minY))};
}

}  // namespace koma::canvas
