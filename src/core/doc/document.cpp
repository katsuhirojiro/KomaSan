// Koma-San — the shared document implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/document.h"

#include <algorithm>
#include <set>

namespace koma::doc {
namespace {

bool validSize(int width, int height) { return width > 0 && height > 0; }

}  // namespace

Layer* Page::layerAt(int index) {
    if (index < 0 || index >= static_cast<int>(layers.size())) return nullptr;
    return &layers[static_cast<std::size_t>(index)];
}

const Layer* Page::layerAt(int index) const {
    if (index < 0 || index >= static_cast<int>(layers.size())) return nullptr;
    return &layers[static_cast<std::size_t>(index)];
}

Layer* Page::layerById(std::uint32_t id) {
    for (Layer& layer : layers)
        if (layer.id == id) return &layer;
    return nullptr;
}

const Layer* Page::layerById(std::uint32_t id) const {
    for (const Layer& layer : layers)
        if (layer.id == id) return &layer;
    return nullptr;
}

int Page::layerIndex(std::uint32_t id) const {
    for (int i = 0; i < layerCount(); ++i)
        if (layers[static_cast<std::size_t>(i)].id == id) return i;
    return -1;
}

Page* Document::pageAt(int index) {
    if (index < 0 || index >= pageCount()) return nullptr;
    return &pages[static_cast<std::size_t>(index)];
}

const Page* Document::pageAt(int index) const {
    if (index < 0 || index >= pageCount()) return nullptr;
    return &pages[static_cast<std::size_t>(index)];
}

Page* Document::pageById(std::uint32_t id) {
    for (Page& page : pages)
        if (page.id == id) return &page;
    return nullptr;
}

const Page* Document::pageById(std::uint32_t id) const {
    for (const Page& page : pages)
        if (page.id == id) return &page;
    return nullptr;
}

int Document::pageIndexById(std::uint32_t id) const {
    for (int i = 0; i < pageCount(); ++i)
        if (pages[static_cast<std::size_t>(i)].id == id) return i;
    return -1;
}

Page Document::makePage(int width, int height, const std::string& name) {
    Page page;
    page.id = allocatePageId();
    page.width = std::max(1, width);
    page.height = std::max(1, height);
    page.name = name.empty() ? ("Page " + std::to_string(pageCount() + 1)) : name;
    Layer firstLayer;
    firstLayer.id = allocateLayerId();
    firstLayer.name = "Layer 1";
    firstLayer.kind = LayerKind::Raster;
    firstLayer.raster.resize(page.width, page.height);
    page.layers.push_back(std::move(firstLayer));
    return page;
}

Page& Document::addPage(int width, int height, const std::string& name) {
    Page page = makePage(width, height, name);
    pages.push_back(std::move(page));
    return pages.back();
}

Page& Document::duplicatePage(int index) {
    Page copy = *pageAt(index);  // caller checked the index; copy is intentional
    copy.id = allocatePageId();
    copy.name = copy.name + " copy";
    for (Layer& layer : copy.layers) layer.id = allocateLayerId();
    pages.insert(pages.begin() + index + 1, std::move(copy));
    return pages[static_cast<std::size_t>(index) + 1];
}

bool Document::removePage(int index) {
    if (index < 0 || index >= pageCount()) return false;
    pages.erase(pages.begin() + index);
    return true;
}

bool Document::movePage(int from, int to) {
    if (from < 0 || from >= pageCount()) return false;
    if (to < 0) to = 0;
    if (to >= pageCount()) to = pageCount() - 1;
    if (from == to) return true;
    Page moved = std::move(pages[static_cast<std::size_t>(from)]);
    pages.erase(pages.begin() + from);
    pages.insert(pages.begin() + to, std::move(moved));
    return true;
}

bool Document::renamePage(int index, const std::string& name) {
    Page* page = pageAt(index);
    if (!page || name.empty()) return false;
    page->name = name;
    return true;
}

std::uint32_t Document::addAsset(RasterImage image, const std::string& name) {
    Asset asset;
    asset.id = allocateAssetId();
    asset.image = std::move(image);
    asset.name = name.empty() ? ("Asset " + std::to_string(asset.id)) : name;
    assets.push_back(std::move(asset));
    return assets.back().id;
}

Asset* Document::assetById(std::uint32_t id) {
    for (Asset& asset : assets)
        if (asset.id == id) return &asset;
    return nullptr;
}

const Asset* Document::assetById(std::uint32_t id) const {
    for (const Asset& asset : assets)
        if (asset.id == id) return &asset;
    return nullptr;
}

int Document::assetReferenceCount(std::uint32_t id) const {
    int count = 0;
    for (const Page& page : pages)
        for (const Layer& layer : page.layers)
            if (layer.templateAssetId == id) ++count;
    return count;
}

bool Document::removeAsset(std::uint32_t id) {
    if (assetReferenceCount(id) != 0) return false;
    for (std::size_t i = 0; i < assets.size(); ++i) {
        if (assets[i].id != id) continue;
        assets.erase(assets.begin() + static_cast<std::ptrdiff_t>(i));
        return true;
    }
    return false;
}

bool Document::createStoryboard(int pageCount, int width, int height, std::uint32_t assetId) {
    if (pageCount < 1 || !validSize(width, height)) return false;
    if (!assetById(assetId) || assetById(assetId)->image.empty()) return false;
    pages.clear();
    for (int i = 0; i < pageCount; ++i) {
        addPage(width, height, "Page " + std::to_string(i + 1));
    }
    for (int i = 0; i < pageCount; ++i) {
        Layer& templateLayer = addLayer(i, LayerKind::Template, "Reference");
        if (!templateLayer.attachTemplate(assetId)) return false;
    }
    kind = DocumentKind::Storyboard;
    return true;
}

Layer& Document::addLayer(int pageIndex, LayerKind kind, const std::string& name) {
    Page* page = pageAt(pageIndex);
    // Callers are expected to check; a null page would be a bug, so keep the
    // contract honest by returning a static sink instead of dereferencing null.
    static Layer sink;
    if (!page) return sink;
    Layer layer;
    layer.id = allocateLayerId();
    layer.kind = kind;
    layer.name = name.empty()
                     ? (kind == LayerKind::Vector ? "Vector Layer" : "Layer " +
                        std::to_string(page->layerCount() + 1))
                     : name;
    if (kind == LayerKind::Vector) {
        layer.name = name.empty() ? "Vector Layer" : name;
    } else if (kind == LayerKind::Template) {
        // A template owns no pixels: the caller attaches a document asset with
        // Layer::attachTemplate(). Until then the document does not validate,
        // which is the point - a half-built template is never saved.
        layer.name = name.empty() ? "Template" : name;
        layer.locked = false;
    } else {
        layer.raster.resize(page->width, page->height);
    }
    page->layers.push_back(std::move(layer));
    return page->layers.back();
}

bool Document::removeLayer(int pageIndex, int layerIndex) {
    Page* page = pageAt(pageIndex);
    if (!page || layerIndex < 0 || layerIndex >= page->layerCount()) return false;
    page->layers.erase(page->layers.begin() + layerIndex);
    return true;
}

bool Document::moveLayer(int pageIndex, int from, int to) {
    Page* page = pageAt(pageIndex);
    if (!page || from < 0 || from >= page->layerCount()) return false;
    if (to < 0 || to >= page->layerCount()) return false;
    if (from == to) return true;
    Layer moved = std::move(page->layers[static_cast<std::size_t>(from)]);
    page->layers.erase(page->layers.begin() + from);
    page->layers.insert(page->layers.begin() + to, std::move(moved));
    return true;
}

bool Document::validate(std::string* problem) const {
    const auto fail = [&](const std::string& text) {
        if (problem) *problem = text;
        return false;
    };
    if (pages.empty()) return fail("document has no pages");

    std::set<std::uint32_t> assetIds;
    for (std::size_t a = 0; a < assets.size(); ++a) {
        const Asset& asset = assets[a];
        const std::string tag = "asset " + std::to_string(a);
        if (asset.id == 0) return fail(tag + " has no id");
        if (!assetIds.insert(asset.id).second) return fail(tag + " repeats an id");
        if (asset.image.empty()) return fail(tag + " has no pixels");
    }

    std::set<std::uint32_t> pageIds;
    std::set<std::uint32_t> layerIds;
    for (std::size_t i = 0; i < pages.size(); ++i) {
        const Page& page = pages[i];
        const std::string tag = "page " + std::to_string(i);
        if (page.id == 0) return fail(tag + " has no id");
        if (!pageIds.insert(page.id).second) return fail(tag + " repeats an id");
        if (!validSize(page.width, page.height)) return fail(tag + " has no size");
        for (std::size_t l = 0; l < page.layers.size(); ++l) {
            const Layer& layer = page.layers[l];
            const std::string layerTag = tag + " layer " + std::to_string(l);
            if (layer.id == 0) return fail(layerTag + " has no id");
            if (!layerIds.insert(layer.id).second) return fail(layerTag + " repeats an id");
            if (layer.opacity < 0.0f || layer.opacity > 1.0f)
                return fail(layerTag + " opacity outside [0,1]");
            if (layer.isVector()) {
                if (!layer.raster.empty()) return fail(layerTag + " is vector but holds pixels");
            } else {
                if (!layer.raster.empty() &&
                    (layer.raster.width() != page.width ||
                     layer.raster.height() != page.height))
                    return fail(layerTag + " raster size differs from its page");
            }
            if (layer.isTemplate()) {
                if (!layer.locked) return fail(layerTag + " is a template but not locked");
                if (layer.templateAssetId == 0)
                    return fail(layerTag + " is a template without an asset");
                const Asset* asset = assetById(layer.templateAssetId);
                if (!asset)
                    return fail(layerTag + " references a missing asset " +
                                std::to_string(layer.templateAssetId));
                if (asset->image.empty())
                    return fail(layerTag + " references an empty asset");
                if (layer.raster.tileCount() != 0)
                    return fail(layerTag + " is a template but owns pixels");
                if (!layer.strokes.empty())
                    return fail(layerTag + " is a template but owns vector strokes");
            } else if (layer.templateAssetId != 0) {
                return fail(layerTag + " is not a template but references an asset");
            }
        }
    }
    return true;
}

}  // namespace koma::doc
