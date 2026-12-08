// Koma-San — the shared document (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Illustration, storyboard and animation all edit *this* structure. A page is a
// canvas with layers; an animation page additionally carries its X-sheet blob,
// which is the existing sheet serialisation, not a second exposure model. That
// is the whole reason the three areas can share one file format: there is only
// one document to save.
#pragma once

#include "doc/layer.h"

#include <cstdint>
#include <string>
#include <vector>

namespace koma::doc {

enum class DocumentKind : std::uint8_t {
    Illustration = 0,
    Storyboard = 1,
    Animation = 2,
};

struct Page {
    std::uint32_t id = 0;
    std::string name;
    int width = 0;   //!< document pixels
    int height = 0;
    std::vector<Layer> layers;
    //! X-sheet section for this page (empty for pure illustration pages).
    //! This is the byte stream from `koma::anim::serialiseScene`, so the
    //! exposure model is the X-sheet's own, not a copy.
    std::vector<std::uint8_t> sheet;

    Layer* layerAt(int index);
    const Layer* layerAt(int index) const;
    Layer* layerById(std::uint32_t id);
    const Layer* layerById(std::uint32_t id) const;
    int layerIndex(std::uint32_t id) const;
    int layerCount() const { return static_cast<int>(layers.size()); }
};

//! A document-level image shared by reference: the imported storyboard
//! reference, a photo frame, a texture. Assets are stored once no matter how
//! many pages or layers point at them.
struct Asset {
    std::uint32_t id = 0;
    std::string name;
    RasterImage image;
};

struct DocumentMetadata {
    std::string title = "Untitled";
    std::string author;
    std::string created;   //!< ISO-8601, informational only
    std::string modified;
    std::uint16_t formatVersion = 1;
};

class Document {
public:
    Document() = default;

    DocumentMetadata metadata;
    DocumentKind kind = DocumentKind::Illustration;
    std::vector<Page> pages;
    std::vector<Asset> assets;

    // --- assets ---------------------------------------------------------
    //! Takes ownership of `image` and returns the new id (never 0).
    std::uint32_t addAsset(RasterImage image, const std::string& name = {});
    Asset* assetById(std::uint32_t id);
    const Asset* assetById(std::uint32_t id) const;
    //! Refuses while any layer still references the asset (no silent breakage).
    bool removeAsset(std::uint32_t id);
    int assetReferenceCount(std::uint32_t id) const;

    //! Multipage storyboard: `pageCount` independent pages of one size, each
    //! carrying a locked template layer that references `assetId` (one copy of
    //! the image for the whole document). Replaces the current pages. Returns
    //! false and changes nothing when the arguments do not make sense.
    bool createStoryboard(int pageCount, int width, int height, std::uint32_t assetId);

    // --- pages ----------------------------------------------------------
    int pageCount() const { return static_cast<int>(pages.size()); }
    Page* pageAt(int index);
    const Page* pageAt(int index) const;
    Page* pageById(std::uint32_t id);
    const Page* pageById(std::uint32_t id) const;
    int pageIndexById(std::uint32_t id) const;

    //! Builds a page with fresh ids and one empty raster layer (not appended).
    //! Structural undo uses this to re-create pages and layers consistently.
    Page makePage(int width, int height, const std::string& name = {});
    //! Appends a page with a fresh id and one empty raster layer.
    Page& addPage(int width, int height, const std::string& name = {});
    //! Inserts a copy of `page` after it, with new ids for page and layers.
    Page& duplicatePage(int index);
    bool removePage(int index);
    bool movePage(int from, int to);
    bool renamePage(int index, const std::string& name);

    // --- layers ---------------------------------------------------------
    Layer& addLayer(int pageIndex, LayerKind kind, const std::string& name = {});
    bool removeLayer(int pageIndex, int layerIndex);
    bool moveLayer(int pageIndex, int from, int to);

    //! Stable ids: pages and layers never reuse an id inside a document.
    std::uint32_t allocatePageId() { return m_nextPageId++; }
    std::uint32_t allocateLayerId() { return m_nextLayerId++; }
    std::uint32_t allocateAssetId() { return m_nextAssetId++; }
    void reserveIds(std::uint32_t nextPageId, std::uint32_t nextLayerId,
                    std::uint32_t nextAssetId = 0) {
        m_nextPageId = nextPageId;
        m_nextLayerId = nextLayerId;
        if (nextAssetId != 0) m_nextAssetId = nextAssetId;
    }
    std::uint32_t nextPageId() const { return m_nextPageId; }
    std::uint32_t nextLayerId() const { return m_nextLayerId; }
    std::uint32_t nextAssetId() const { return m_nextAssetId; }

    //! Structural check used by tests and by the loader: page sizes sane, ids
    //! unique, template layers locked, layer payload matching its kind.
    bool validate(std::string* problem = nullptr) const;

private:
    std::uint32_t m_nextPageId = 1;
    std::uint32_t m_nextLayerId = 1;
    std::uint32_t m_nextAssetId = 1;
};

}  // namespace koma::doc
