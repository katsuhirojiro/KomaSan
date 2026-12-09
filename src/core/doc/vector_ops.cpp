// Koma-San — undoable vector edits, implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/vector_ops.h"

#include <algorithm>
#include <utility>

namespace koma::doc::ops {
namespace {

Layer* vectorLayerOf(Document& document, std::uint32_t pageId, std::uint32_t layerId) {
    Page* page = document.pageById(pageId);
    if (!page) return nullptr;
    Layer* layer = page->layerById(layerId);
    if (!layer || !layer->isVector() || layer->locked) return nullptr;
    return layer;
}

void pushStrokes(History& history, std::uint32_t pageId, std::uint32_t layerId,
                 std::vector<VectorStroke> before, std::vector<VectorStroke> after,
                 std::string label) {
    Edit edit;
    edit.kind = EditKind::VectorStrokes;
    edit.label = std::move(label);
    edit.pageId = pageId;
    edit.layerId = layerId;
    edit.vectorsBefore = std::move(before);
    edit.vectorsAfter = std::move(after);
    history.push(std::move(edit));
}

}  // namespace

VectorStroke* findStroke(Document& document, std::uint32_t pageId, std::uint32_t layerId,
                         std::uint32_t strokeId) {
    Layer* layer = vectorLayerOf(document, pageId, layerId);
    if (!layer) return nullptr;
    for (VectorStroke& stroke : layer->strokes) {
        if (stroke.id == strokeId) return &stroke;
    }
    return nullptr;
}

bool addVectorStroke(Document& document, History& history, std::uint32_t pageId,
                     std::uint32_t layerId, VectorStroke stroke, std::uint32_t* strokeId) {
    Layer* layer = vectorLayerOf(document, pageId, layerId);
    if (!layer) return false;
    if (stroke.points.size() < 2) return false;
    std::vector<VectorStroke> before = layer->strokes;
    std::uint32_t next = 1;
    for (const VectorStroke& existing : layer->strokes) next = std::max(next, existing.id + 1);
    stroke.id = next;
    layer->strokes.push_back(std::move(stroke));
    if (strokeId) *strokeId = layer->strokes.back().id;
    pushStrokes(history, pageId, layerId, std::move(before), layer->strokes, "Vector stroke");
    return true;
}

bool removeVectorStroke(Document& document, History& history, std::uint32_t pageId,
                        std::uint32_t layerId, std::uint32_t strokeId) {
    Layer* layer = vectorLayerOf(document, pageId, layerId);
    if (!layer) return false;
    const auto it = std::find_if(layer->strokes.begin(), layer->strokes.end(),
                                 [&](const VectorStroke& s) { return s.id == strokeId; });
    if (it == layer->strokes.end()) return false;
    std::vector<VectorStroke> before = layer->strokes;
    layer->strokes.erase(it);
    pushStrokes(history, pageId, layerId, std::move(before), layer->strokes, "Delete vector stroke");
    return true;
}

bool editVectorStroke(Document& document, History& history, std::uint32_t pageId,
                      std::uint32_t layerId, std::uint32_t strokeId,
                      const std::function<bool(VectorStroke&)>& mutate, const std::string& label) {
    Layer* layer = vectorLayerOf(document, pageId, layerId);
    if (!layer || !mutate) return false;
    const auto it = std::find_if(layer->strokes.begin(), layer->strokes.end(),
                                 [&](const VectorStroke& s) { return s.id == strokeId; });
    if (it == layer->strokes.end()) return false;
    std::vector<VectorStroke> before = layer->strokes;
    if (!mutate(*it)) return false;
    pushStrokes(history, pageId, layerId, std::move(before), layer->strokes, label);
    return true;
}

}  // namespace koma::doc::ops
