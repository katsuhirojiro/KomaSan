// Koma-San — undo history implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/history.h"

#include <algorithm>
#include <utility>

namespace koma::doc {

std::size_t LayerEdit::byteSize() const {
    std::size_t total = 0;
    for (const TilePatch& patch : tiles) {
        if (patch.before) total += patch.before->size();
        if (patch.after) total += patch.after->size();
    }
    total += vectorsBefore.size() * sizeof(VectorStroke);
    total += vectorsAfter.size() * sizeof(VectorStroke);
    return total;
}

History::History(std::size_t byteBudget) : m_budget(byteBudget) {}

void History::push(LayerEdit edit) {
    m_bytes += edit.byteSize();
    m_undo.push_back(std::move(edit));
    m_redo.clear();
    trim();
}

void History::trim() {
    while (m_bytes > m_budget && !m_undo.empty()) {
        m_bytes -= m_undo.front().byteSize();
        m_undo.erase(m_undo.begin());
    }
}

void History::clear() {
    m_undo.clear();
    m_redo.clear();
    m_bytes = 0;
}

std::string History::undoLabel() const {
    return m_undo.empty() ? std::string{} : m_undo.back().label;
}

std::string History::redoLabel() const {
    return m_redo.empty() ? std::string{} : m_redo.back().label;
}

void History::apply(Document& document, const LayerEdit& edit, bool forward) {
    Page* page = document.pageAt(edit.pageIndex);
    if (!page) return;
    Layer* layer = page->layerById(edit.layerId);
    if (!layer) return;

    if (edit.touchesVectors) {
        layer->strokes = forward ? edit.vectorsAfter : edit.vectorsBefore;
        return;
    }
    for (const TilePatch& patch : edit.tiles) {
        const std::optional<TileData>& state = forward ? patch.after : patch.before;
        if (state) {
            layer->raster.setTile(patch.coord, *state);
        } else {
            layer->raster.eraseTile(patch.coord);
            layer->raster.markDirty(layer->raster.tileRect(patch.coord));
        }
    }
}

bool History::undo(Document& document) {
    if (m_undo.empty()) return false;
    LayerEdit edit = std::move(m_undo.back());
    m_undo.pop_back();
    apply(document, edit, /*forward=*/false);
    m_bytes -= std::min(m_bytes, edit.byteSize());
    m_redo.push_back(std::move(edit));
    return true;
}

bool History::redo(Document& document) {
    if (m_redo.empty()) return false;
    LayerEdit edit = std::move(m_redo.back());
    m_redo.pop_back();
    apply(document, edit, /*forward=*/true);
    m_bytes += edit.byteSize();
    m_undo.push_back(std::move(edit));
    trim();
    return true;
}

void TileRecorder::capture(const Rect& rect) {
    if (!m_image) return;
    const Rect clipped = intersect(rect, m_image->bounds());
    if (clipped.empty()) return;
    const int tx0 = clipped.x / RasterImage::kTile;
    const int ty0 = clipped.y / RasterImage::kTile;
    const int tx1 = (clipped.right() - 1) / RasterImage::kTile;
    const int ty1 = (clipped.bottom() - 1) / RasterImage::kTile;
    for (int ty = ty0; ty <= ty1; ++ty) {
        for (int tx = tx0; tx <= tx1; ++tx) {
            const TileCoord coord{tx, ty};
            if (m_before.count(coord) != 0) continue;
            if (m_image->hasTile(coord)) {
                m_before.emplace(coord, m_image->tile(coord));
            } else {
                m_before.emplace(coord, std::nullopt);
            }
        }
    }
}

void TileRecorder::restore(RasterImage& image) const {
    for (const auto& entry : m_before) {
        if (entry.second) {
            image.setTile(entry.first, *entry.second);
        } else {
            image.eraseTile(entry.first);
            image.markDirty(image.tileRect(entry.first));
        }
    }
}

LayerEdit TileRecorder::finish(const RasterImage& image, int pageIndex,
                               std::uint32_t layerId, std::string label) {
    LayerEdit edit;
    edit.label = std::move(label);
    edit.pageIndex = pageIndex;
    edit.layerId = layerId;
    edit.tiles.reserve(m_before.size());
    for (const auto& entry : m_before) {
        TilePatch patch;
        patch.coord = entry.first;
        patch.before = entry.second;
        if (image.hasTile(entry.first)) patch.after = image.tile(entry.first);
        // A tile that did not exist and still does not is not worth keeping.
        if (!patch.before && !patch.after) continue;
        if (patch.before && patch.after && *patch.before == *patch.after) continue;
        edit.tiles.push_back(std::move(patch));
    }
    m_before.clear();
    return edit;
}

}  // namespace koma::doc
