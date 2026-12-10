// Koma-San — undo history implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/history.h"

#include "animation/xsheet/serialise.h"

#include <algorithm>
#include <utility>

namespace koma::doc {
namespace {

std::size_t layerBytes(const Layer& layer) {
    std::size_t total = 0;
    for (const TileCoord& coord : layer.raster.tiles()) total += layer.raster.tile(coord).size();
    for (const VectorStroke& stroke : layer.strokes) {
        total += sizeof(VectorStroke);
        total += stroke.points.size() * sizeof(VectorPoint);
    }
    total += layer.name.size();
    return total;
}

std::size_t sceneBytes(const anim::Scene& scene) {
    std::size_t total = sizeof(anim::Scene) + scene.levels.size() * sizeof(anim::Level);
    for (const anim::Level& level : scene.levels) {
        total += level.sheet.size() * sizeof(anim::Exposure);
        total += level.drawings.size() * sizeof(anim::Drawing);
        total += level.name.size();
        for (const auto& entry : level.drawingNames) total += entry.second.size();
    }
    return total;
}

std::size_t pageBytes(const Page& page) {
    std::size_t total = sizeof(Page) + page.name.size();
    if (page.scene) total += sceneBytes(*page.scene);
    total += page.drawingLinks.size() * sizeof(AnimationLink);
    for (const Layer& layer : page.layers) total += layerBytes(layer);
    return total;
}

void moveLayerInside(Page& page, std::uint32_t layerId, int from, int to) {
    const int count = page.layerCount();
    if (count <= 1) return;
    int actualFrom = from;
    if (actualFrom < 0 || actualFrom >= count || page.layers[static_cast<std::size_t>(actualFrom)].id != layerId) {
        actualFrom = page.layerIndex(layerId);
    }
    if (actualFrom < 0) return;
    int actualTo = std::clamp(to, 0, count - 1);
    if (actualFrom == actualTo) return;
    Layer moved = std::move(page.layers[static_cast<std::size_t>(actualFrom)]);
    page.layers.erase(page.layers.begin() + actualFrom);
    page.layers.insert(page.layers.begin() + actualTo, std::move(moved));
}

}  // namespace

LayerProps LayerProps::of(const Layer& layer) {
    LayerProps props;
    props.name = layer.name;
    props.visible = layer.visible;
    props.locked = layer.locked;
    props.opacity = layer.opacity;
    props.blend = layer.blend;
    return props;
}

void LayerProps::applyTo(Layer& layer) const {
    layer.name = name;
    layer.visible = visible;
    layer.opacity = opacity;
    layer.blend = blend;
    // A template layer is locked by construction; unlocking one would produce a
    // document that cannot be saved (validate() refuses it).
    layer.locked = layer.isTemplate() ? true : locked;
}

std::size_t Edit::byteSize() const {
    std::size_t total = 0;
    for (const TilePatch& patch : tiles) {
        if (patch.before) total += patch.before->size();
        if (patch.after) total += patch.after->size();
    }
    for (const VectorStroke& stroke : vectorsBefore) {
        total += sizeof(VectorStroke) + stroke.points.size() * sizeof(VectorPoint);
    }
    for (const VectorStroke& stroke : vectorsAfter) {
        total += sizeof(VectorStroke) + stroke.points.size() * sizeof(VectorPoint);
    }
    if (kind == EditKind::LayerInsert || kind == EditKind::LayerRemove) {
        total += layerBytes(layer);
    }
    // A created drawing carries a whole artwork page inside the edit, exactly as a
    // copied one does, so it must be charged the same bytes (D-7: one edit, and the
    // budget must see it).
    if (kind == EditKind::PageInsert || kind == EditKind::PageRemove ||
        kind == EditKind::DrawingCopy || kind == EditKind::DrawingCreate)
        total += pageBytes(page);
    total += cells.size() * sizeof(SheetCellPatch);
    total += sheetBefore.size() + sheetAfter.size();
    total += nameBefore.size() + nameAfter.size() + label.size() + propsBefore.name.size() +
             propsAfter.name.size();
    return total;
}

History::History(std::size_t byteBudget) : m_budget(byteBudget) {}

void History::setBudget(std::size_t bytes) {
    m_budget = bytes;
    trim();
}

void History::push(Edit edit) {
    edit.sequence = ++m_nextSequence;
    ++m_stateRevision;
    m_bytes += edit.byteSize();
    m_undo.push_back(std::move(edit));
    m_redo.clear();
    trim();
}

void History::trim() {
    while (m_bytes > m_budget && !m_undo.empty()) {
        m_bytes -= m_undo.front().byteSize();
        m_undo.erase(m_undo.begin());
        ++m_trimmed;
    }
}

void History::clear() {
    m_undo.clear();
    m_redo.clear();
    m_bytes = 0;
    m_cleanUndo = 0;
    m_cleanTop = 0;
    m_cleanTrims = m_trimmed;
}

void History::markClean() {
    m_cleanUndo = m_undo.size();
    m_cleanTop = m_undo.empty() ? 0 : m_undo.back().sequence;
    m_cleanTrims = m_trimmed;
}

void History::markDirty() {
    m_cleanUndo = m_undo.size();
    m_cleanTop = ~std::uint64_t{0};  // no edit can carry this sequence
    m_cleanTrims = m_trimmed;
}

bool History::isClean() const {
    // A trim after the mark removed entries the comparison would rely on, so the
    // only safe answer is "not clean".
    if (m_trimmed != m_cleanTrims) return false;
    if (m_undo.size() != m_cleanUndo) return false;
    const std::uint64_t top = m_undo.empty() ? 0 : m_undo.back().sequence;
    return top == m_cleanTop;
}

std::string History::undoLabel() const {
    return m_undo.empty() ? std::string{} : m_undo.back().label;
}

std::string History::redoLabel() const {
    return m_redo.empty() ? std::string{} : m_redo.back().label;
}

bool History::apply(Document& document, const Edit& edit, bool forward) {
    switch (edit.kind) {
    case EditKind::RasterTiles: {
        Page* page = document.pageById(edit.pageId);
        Layer* layer = page ? page->layerById(edit.layerId) : nullptr;
        if (!layer) {
            m_lastApplyError = "the layer this edit belongs to no longer exists";
            return false;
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
        return true;
    }
    case EditKind::VectorStrokes: {
        Page* page = document.pageById(edit.pageId);
        Layer* layer = page ? page->layerById(edit.layerId) : nullptr;
        if (!layer) {
            m_lastApplyError = "the vector layer this edit belongs to no longer exists";
            return false;
        }
        layer->strokes = forward ? edit.vectorsAfter : edit.vectorsBefore;
        return true;
    }
    case EditKind::LayerInsert:
    case EditKind::LayerRemove: {
        Page* page = document.pageById(edit.pageId);
        if (!page) {
            m_lastApplyError = "the page this layer edit belongs to no longer exists";
            return false;
        }
        const bool insert = (edit.kind == EditKind::LayerInsert) == forward;
        if (insert) {
            const int index = std::clamp(edit.index, 0, page->layerCount());
            page->layers.insert(page->layers.begin() + index, edit.layer);
        } else {
            const int index = page->layerIndex(edit.layerId != 0 ? edit.layerId : edit.layer.id);
            if (index < 0) {
                m_lastApplyError = "the layer to remove is not in the page";
                return false;
            }
            page->layers.erase(page->layers.begin() + index);
        }
        return true;
    }
    case EditKind::LayerMove: {
        Page* page = document.pageById(edit.pageId);
        if (!page) {
            m_lastApplyError = "the page this move belongs to no longer exists";
            return false;
        }
        if (page->layerIndex(edit.layerId) < 0) {
            m_lastApplyError = "the layer this move belongs to no longer exists";
            return false;
        }
        moveLayerInside(*page, edit.layerId, forward ? edit.index : edit.indexTo,
                        forward ? edit.indexTo : edit.index);
        return true;
    }
    case EditKind::LayerUpdate: {
        Page* page = document.pageById(edit.pageId);
        Layer* layer = page ? page->layerById(edit.layerId) : nullptr;
        if (!layer) {
            m_lastApplyError = "the layer this property edit belongs to no longer exists";
            return false;
        }
        (forward ? edit.propsAfter : edit.propsBefore).applyTo(*layer);
        return true;
    }
    case EditKind::PageInsert:
    case EditKind::PageRemove: {
        const bool insert = (edit.kind == EditKind::PageInsert) == forward;
        if (insert) {
            const int index = std::clamp(edit.index, 0, document.pageCount());
            document.pages.insert(document.pages.begin() + index, edit.page);
        } else {
            const int index = document.pageIndexById(edit.pageId != 0 ? edit.pageId : edit.page.id);
            if (index < 0) {
                m_lastApplyError = "the page to remove is not in the document";
                return false;
            }
            document.pages.erase(document.pages.begin() + index);
        }
        return true;
    }
    case EditKind::PageMove: {
        const int count = document.pageCount();
        if (count < 2) {
            m_lastApplyError = "there is no page left to reorder";
            return false;
        }
        const int from = forward ? edit.index : edit.indexTo;
        const int to = forward ? edit.indexTo : edit.index;
        if (from < 0 || from >= count) {
            m_lastApplyError = "the page to reorder is not at the recorded position";
            return false;
        }
        const int clampedTo = std::clamp(to, 0, count - 1);
        if (from == clampedTo) return true;
        Page moved = std::move(document.pages[static_cast<std::size_t>(from)]);
        document.pages.erase(document.pages.begin() + from);
        document.pages.insert(document.pages.begin() + clampedTo, std::move(moved));
        return true;
    }
    case EditKind::PageRename: {
        Page* page = document.pageById(edit.pageId);
        if (!page) {
            m_lastApplyError = "the page to rename no longer exists";
            return false;
        }
        page->name = forward ? edit.nameAfter : edit.nameBefore;
        return true;
    }
    case EditKind::SheetCells: {
        Page* page = document.pageById(edit.pageId);
        if (!page || !page->scene) {
            m_lastApplyError = "the page this X-sheet edit belongs to no longer has one";
            return false;
        }
        for (const SheetCellPatch& patch : edit.cells) {
            anim::Level* level = page->scene->levelById(patch.levelId);
            if (!level) {
                m_lastApplyError = "the X-sheet level this edit belongs to no longer exists";
                return false;
            }
            if (patch.row < 0) continue;
            if (static_cast<int>(level->sheet.size()) <= patch.row)
                level->sheet.resize(static_cast<std::size_t>(patch.row) + 1,
                                    anim::Exposure::blank());
            level->sheet[static_cast<std::size_t>(patch.row)] =
                forward ? patch.after : patch.before;
        }
        return true;
    }
    case EditKind::SheetScene: {
        Page* page = document.pageById(edit.pageId);
        if (!page) {
            m_lastApplyError = "the page this X-sheet change belongs to no longer exists";
            return false;
        }
        const std::vector<std::uint8_t>& bytes = forward ? edit.sheetAfter : edit.sheetBefore;
        if (bytes.empty()) {
            page->scene.reset();
            page->drawingLinks.clear();
            return true;
        }
        anim::DeserialiseResult loaded = anim::deserialiseScene(bytes);
        if (!loaded.ok()) {
            m_lastApplyError = "the stored X-sheet could not be read back: " + loaded.error.message;
            return false;
        }
        page->scene = std::move(*loaded.scene);
        return true;
    }
    case EditKind::DrawingCreate:
    case EditKind::DrawingCopy: {
        // DrawingCreate and DrawingCopy share this body on purpose: creating a
        // drawing on an empty frame and copying one are the same document shape —
        // one artwork page, one registered drawing, one exposure, one link — so
        // they must not grow two implementations that can disagree. The only
        // difference is where the page's pixels came from (a stroke or a copy);
        // that is decided before the edit is built.
        // One action: a new artwork page, a registered drawing and the cell that
        // exposes it. The two scene blobs carry the registration and the exposure
        // together, so undo cannot leave the registry and the cells disagreeing.
        Page* sheetPage = document.pageById(edit.pageId);
        if (!sheetPage || !sheetPage->scene) {
            m_lastApplyError = "the page this drawing belongs to no longer has an X-sheet";
            return false;
        }
        if (forward) {
            if (document.pageById(edit.page.id)) {
                m_lastApplyError = "the copied drawing's page already exists";
                return false;
            }
            const int at = std::clamp(edit.index, 0, document.pageCount());
            document.pages.insert(document.pages.begin() + at, edit.page);
            // The insertion moved `pages`, so the pointer must be re-taken.
            sheetPage = document.pageById(edit.pageId);
            anim::DeserialiseResult loaded = anim::deserialiseScene(edit.sheetAfter);
            if (!sheetPage || !loaded.ok()) {
                m_lastApplyError = "the stored X-sheet could not be read back: " +
                                   (loaded.ok() ? std::string("page gone")
                                                : loaded.error.message);
                return false;
            }
            sheetPage->scene = std::move(*loaded.scene);
            const int sheetIndex = document.pageIndexById(edit.pageId);
            if (!document.linkAnimationDrawing(sheetIndex, edit.drawing, edit.linkAfter)) {
                m_lastApplyError = "the copied drawing could not be linked to its artwork";
                return false;
            }
            return true;
        }
        const int sheetIndex = document.pageIndexById(edit.pageId);
        document.linkAnimationDrawing(sheetIndex, edit.drawing, 0);
        const int at = document.pageIndexById(edit.page.id);
        if (at < 0) {
            m_lastApplyError = "the copied drawing's page is already gone";
            return false;
        }
        document.pages.erase(document.pages.begin() + at);
        sheetPage = document.pageById(edit.pageId);
        anim::DeserialiseResult loaded = anim::deserialiseScene(edit.sheetBefore);
        if (!sheetPage || !loaded.ok()) {
            m_lastApplyError = "the stored X-sheet could not be read back";
            return false;
        }
        sheetPage->scene = std::move(*loaded.scene);
        return true;
    }

    case EditKind::DrawingNumber: {
        Page* page = document.pageById(edit.pageId);
        if (!page || !page->scene) {
            m_lastApplyError = "the page this drawing number belongs to no longer has an X-sheet";
            return false;
        }
        anim::Level* level = page->scene->levelById(edit.layerId);
        if (!level) {
            m_lastApplyError = "the X-sheet column this drawing belongs to no longer exists";
            return false;
        }
        const std::size_t index = level->drawingIndex(edit.drawing);
        if (index >= level->drawings.size()) {
            m_lastApplyError = "the drawing this number belongs to no longer exists";
            return false;
        }
        level->drawings[index].number = forward ? edit.numberAfter : edit.numberBefore;
        return true;
    }

    case EditKind::SheetLink: {
        Page* page = document.pageById(edit.pageId);
        const int pageIndex = document.pageIndexById(edit.pageId);
        if (!page || !page->scene || pageIndex < 0) {
            m_lastApplyError = "the page this drawing link belongs to no longer has an X-sheet";
            return false;
        }
        if (!document.linkAnimationDrawing(pageIndex, edit.drawing,
                                           forward ? edit.linkAfter : edit.linkBefore)) {
            m_lastApplyError = "the artwork page for this drawing no longer exists";
            return false;
        }
        return true;
    }
    }
    return false;
}

bool History::undo(Document& document) {
    if (m_undo.empty()) return false;
    m_lastApplyError.clear();
    Edit edit = std::move(m_undo.back());
    m_undo.pop_back();
    if (!apply(document, edit, /*forward=*/false)) {
        m_undo.push_back(std::move(edit));  // nothing happened: keep the step
        return false;
    }
    m_bytes -= std::min(m_bytes, edit.byteSize());
    m_redo.push_back(std::move(edit));
    ++m_stateRevision;
    return true;
}

bool History::redo(Document& document) {
    if (m_redo.empty()) return false;
    m_lastApplyError.clear();
    Edit edit = std::move(m_redo.back());
    m_redo.pop_back();
    if (!apply(document, edit, /*forward=*/true)) {
        m_redo.push_back(std::move(edit));
        return false;
    }
    m_bytes += edit.byteSize();
    m_undo.push_back(std::move(edit));
    trim();
    ++m_stateRevision;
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

Edit TileRecorder::finish(const RasterImage& image, std::uint32_t pageId,
                          std::uint32_t layerId, std::string label) {
    Edit edit;
    edit.kind = EditKind::RasterTiles;
    edit.label = std::move(label);
    edit.pageId = pageId;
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
    return edit;
}

}  // namespace koma::doc
