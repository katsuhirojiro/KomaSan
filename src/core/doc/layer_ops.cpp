// Koma-San — undoable document structure operations.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/layer_ops.h"

#include <algorithm>

namespace koma::doc::ops {
namespace {

Page* pageOf(Document& document, std::uint32_t pageId) { return document.pageById(pageId); }

Layer* layerOf(Document& document, std::uint32_t pageId, std::uint32_t layerId) {
    Page* page = pageOf(document, pageId);
    return page ? page->layerById(layerId) : nullptr;
}

//! Pushes a layer copy in and records it, so undo can take it out again.
bool insertLayerEntry(Document& document, History& history, std::uint32_t pageId,
                      int index, Layer layer, const char* label, std::uint32_t* newLayerId) {
    Page* page = pageOf(document, pageId);
    if (!page) return false;
    const int at = std::clamp(index, 0, page->layerCount());
    const std::uint32_t id = layer.id;
    Edit edit;
    edit.kind = EditKind::LayerInsert;
    edit.label = label;
    edit.pageId = pageId;
    edit.layerId = id;
    edit.index = at;
    edit.layer = std::move(layer);
    page->layers.insert(page->layers.begin() + at, edit.layer);
    history.push(std::move(edit));
    if (newLayerId) *newLayerId = id;
    return true;
}

bool updateProps(Document& document, History& history, std::uint32_t pageId,
                 std::uint32_t layerId, const LayerProps& props, const char* label) {
    Layer* layer = layerOf(document, pageId, layerId);
    if (!layer) return false;
    LayerProps before = LayerProps::of(*layer);
    LayerProps target = props;
    if (layer->isTemplate()) target.locked = true;  // a template is locked, always
    target.opacity = std::clamp(target.opacity, 0.0f, 1.0f);
    if (target.name.empty()) target.name = before.name;
    if (target == before) return false;
    Edit edit;
    edit.kind = EditKind::LayerUpdate;
    edit.label = label;
    edit.pageId = pageId;
    edit.layerId = layerId;
    edit.propsBefore = before;
    edit.propsAfter = target;
    edit.nameBefore = before.name;
    edit.nameAfter = target.name;
    target.applyTo(*layer);
    history.push(std::move(edit));
    return true;
}

}  // namespace

bool addLayer(Document& document, History& history, std::uint32_t pageId, LayerKind kind,
              const std::string& name, std::uint32_t* newLayerId) {
    Page* page = pageOf(document, pageId);
    if (!page) return false;
    if (kind == LayerKind::Template) return false;  // use addTemplateLayer
    Layer layer;
    layer.id = document.allocateLayerId();
    layer.kind = kind;
    layer.name = name;
    if (name.empty()) {
        layer.name = kind == LayerKind::Vector ? "Vector Layer"
                                              : "Layer " + std::to_string(page->layerCount() + 1);
    }
    if (kind == LayerKind::Vector) {
        layer.raster = RasterImage{};
    } else {
        layer.raster.resize(page->width, page->height);
    }
    return insertLayerEntry(document, history, pageId, page->layerCount(), std::move(layer),
                            kind == LayerKind::Vector ? "Add vector layer" : "Add layer",
                            newLayerId);
}

bool addTemplateLayer(Document& document, History& history, std::uint32_t pageId,
                      std::uint32_t assetId, const std::string& name,
                      std::uint32_t* newLayerId) {
    Page* page = pageOf(document, pageId);
    const Asset* asset = document.assetById(assetId);
    if (!page || !asset || asset->image.empty()) return false;
    Layer layer;
    layer.id = document.allocateLayerId();
    layer.name = name;
    if (!layer.attachTemplate(assetId)) return false;
    return insertLayerEntry(document, history, pageId, page->layerCount(), std::move(layer),
                            "Add template layer", newLayerId);
}

bool removeLayer(Document& document, History& history, std::uint32_t pageId,
                 std::uint32_t layerId) {
    Page* page = pageOf(document, pageId);
    if (!page) return false;
    const int index = page->layerIndex(layerId);
    if (index < 0) return false;
    Edit edit;
    edit.kind = EditKind::LayerRemove;
    edit.label = "Delete layer";
    edit.pageId = pageId;
    edit.layerId = layerId;
    edit.index = index;
    edit.layer = page->layers[static_cast<std::size_t>(index)];
    page->layers.erase(page->layers.begin() + index);
    history.push(std::move(edit));
    return true;
}

bool duplicateLayer(Document& document, History& history, std::uint32_t pageId,
                    std::uint32_t layerId, std::uint32_t* newLayerId) {
    Page* page = pageOf(document, pageId);
    if (!page) return false;
    const int index = page->layerIndex(layerId);
    if (index < 0) return false;
    Layer copy = page->layers[static_cast<std::size_t>(index)];
    copy.id = document.allocateLayerId();
    copy.name = copy.name + " copy";
    return insertLayerEntry(document, history, pageId, index + 1, std::move(copy),
                            "Duplicate layer", newLayerId);
}

bool moveLayerTo(Document& document, History& history, std::uint32_t pageId,
                 std::uint32_t layerId, int toIndex) {
    Page* page = pageOf(document, pageId);
    if (!page) return false;
    const int from = page->layerIndex(layerId);
    if (from < 0) return false;
    const int to = std::clamp(toIndex, 0, page->layerCount() - 1);
    if (from == to) return false;
    Edit edit;
    edit.kind = EditKind::LayerMove;
    edit.label = "Reorder layer";
    edit.pageId = pageId;
    edit.layerId = layerId;
    edit.index = from;
    edit.indexTo = to;
    Layer moved = std::move(page->layers[static_cast<std::size_t>(from)]);
    page->layers.erase(page->layers.begin() + from);
    page->layers.insert(page->layers.begin() + to, std::move(moved));
    history.push(std::move(edit));
    return true;
}

bool moveLayerUp(Document& document, History& history, std::uint32_t pageId,
                 std::uint32_t layerId) {
    Page* page = pageOf(document, pageId);
    if (!page) return false;
    const int index = page->layerIndex(layerId);
    if (index < 0) return false;
    return moveLayerTo(document, history, pageId, layerId, index + 1);
}

bool moveLayerDown(Document& document, History& history, std::uint32_t pageId,
                   std::uint32_t layerId) {
    Page* page = pageOf(document, pageId);
    if (!page) return false;
    const int index = page->layerIndex(layerId);
    if (index < 0) return false;
    return moveLayerTo(document, history, pageId, layerId, index - 1);
}

bool setLayerProps(Document& document, History& history, std::uint32_t pageId,
                   std::uint32_t layerId, const LayerProps& props) {
    return updateProps(document, history, pageId, layerId, props, "Change layer");
}

bool setLayerVisible(Document& document, History& history, std::uint32_t pageId,
                     std::uint32_t layerId, bool visible) {
    Layer* layer = layerOf(document, pageId, layerId);
    if (!layer) return false;
    LayerProps props = LayerProps::of(*layer);
    props.visible = visible;
    return updateProps(document, history, pageId, layerId, props,
                       visible ? "Show layer" : "Hide layer");
}

bool setLayerLocked(Document& document, History& history, std::uint32_t pageId,
                    std::uint32_t layerId, bool locked) {
    Layer* layer = layerOf(document, pageId, layerId);
    if (!layer) return false;
    if (layer->isTemplate() && !locked) return false;  // templates stay locked
    LayerProps props = LayerProps::of(*layer);
    props.locked = locked;
    return updateProps(document, history, pageId, layerId, props,
                       locked ? "Lock layer" : "Unlock layer");
}

bool setLayerOpacity(Document& document, History& history, std::uint32_t pageId,
                     std::uint32_t layerId, float opacity) {
    Layer* layer = layerOf(document, pageId, layerId);
    if (!layer) return false;
    LayerProps props = LayerProps::of(*layer);
    props.opacity = std::clamp(opacity, 0.0f, 1.0f);
    return updateProps(document, history, pageId, layerId, props, "Layer opacity");
}

bool renameLayer(Document& document, History& history, std::uint32_t pageId,
                 std::uint32_t layerId, const std::string& name) {
    if (name.empty()) return false;
    Layer* layer = layerOf(document, pageId, layerId);
    if (!layer) return false;
    LayerProps props = LayerProps::of(*layer);
    props.name = name;
    return updateProps(document, history, pageId, layerId, props, "Rename layer");
}

bool insertPage(Document& document, History& history, int index, Page page,
                std::uint32_t* newPageId) {
    if (page.id == 0 || page.layers.empty()) return false;
    if (document.pageById(page.id) != nullptr) return false;  // ids are never reused
    const int at = std::clamp(index, 0, document.pageCount());
    Edit edit;
    edit.kind = EditKind::PageInsert;
    edit.label = "Insert page";
    edit.pageId = page.id;
    edit.index = at;
    const std::uint32_t id = page.id;
    edit.page = std::move(page);
    document.pages.insert(document.pages.begin() + at, edit.page);
    history.push(std::move(edit));
    if (newPageId) *newPageId = id;
    return true;
}

bool addPage(Document& document, History& history, int width, int height,
             const std::string& name, std::uint32_t* newPageId) {
    if (width <= 0 || height <= 0) return false;
    return insertPage(document, history, document.pageCount(),
                      document.makePage(width, height, name), newPageId);
}

bool removePage(Document& document, History& history, std::uint32_t pageId) {
    const int index = document.pageIndexById(pageId);
    if (index < 0) return false;
    // The page may be the artwork of an X-sheet drawing. Deleting it would leave
    // an exposure pointing at nothing, so it is refused here as well as in
    // Document::removePage: there is no path that skips the rule.
    if (document.pageIsLinked(pageId)) return false;
    Edit edit;
    edit.kind = EditKind::PageRemove;
    edit.label = "Delete page";
    edit.pageId = pageId;
    edit.index = index;
    edit.page = document.pages[static_cast<std::size_t>(index)];
    document.pages.erase(document.pages.begin() + index);
    history.push(std::move(edit));
    return true;
}

bool duplicatePage(Document& document, History& history, std::uint32_t pageId,
                   std::uint32_t* newPageId) {
    const int index = document.pageIndexById(pageId);
    if (index < 0) return false;
    Page copy = document.pages[static_cast<std::size_t>(index)];
    copy.id = document.allocatePageId();
    copy.name = copy.name + " copy";
    for (Layer& layer : copy.layers) layer.id = document.allocateLayerId();
    return insertPage(document, history, index + 1, std::move(copy), newPageId);
}

bool movePageTo(Document& document, History& history, std::uint32_t pageId, int toIndex) {
    const int from = document.pageIndexById(pageId);
    if (from < 0) return false;
    const int to = std::clamp(toIndex, 0, document.pageCount() - 1);
    if (from == to) return false;
    Edit edit;
    edit.kind = EditKind::PageMove;
    edit.label = "Reorder page";
    edit.pageId = pageId;
    edit.index = from;
    edit.indexTo = to;
    Page moved = std::move(document.pages[static_cast<std::size_t>(from)]);
    document.pages.erase(document.pages.begin() + from);
    document.pages.insert(document.pages.begin() + to, std::move(moved));
    history.push(std::move(edit));
    return true;
}

bool renamePage(Document& document, History& history, std::uint32_t pageId,
                const std::string& name) {
    if (name.empty()) return false;
    Page* page = document.pageById(pageId);
    if (!page || page->name == name) return false;
    Edit edit;
    edit.kind = EditKind::PageRename;
    edit.label = "Rename page";
    edit.pageId = pageId;
    edit.nameBefore = page->name;
    edit.nameAfter = name;
    page->name = name;
    history.push(std::move(edit));
    return true;
}

}  // namespace koma::doc::ops
