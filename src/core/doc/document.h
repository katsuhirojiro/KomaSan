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

#include "animation/xsheet/model.h"
#include "doc/layer.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace koma::doc {

enum class DocumentKind : std::uint8_t {
    Illustration = 0,
    Storyboard = 1,
    Animation = 2,
};

//! Which page holds the artwork of an X-sheet drawing.
//!
//! The sheet owns drawing *identity* (`anim::DrawingId`, what an exposure
//! references); the document owns the artwork, which lives in one page. A hold
//! repeats the drawing id, so ten held frames cost one exposure each and one
//! drawing — never ten copies of the pixels.
struct AnimationLink {
    anim::DrawingId drawing = 0;      //!< what the X-sheet references
    std::uint32_t artworkPageId = 0;  //!< page with the artwork; 0 = not drawn yet

    friend bool operator==(const AnimationLink&, const AnimationLink&) = default;
};

struct Page {
    std::uint32_t id = 0;
    std::string name;
    int width = 0;   //!< document pixels
    int height = 0;
    //! Intended print resolution, dots per inch. Metadata: it is stored, shown in
    //! the project summary and used for the physical size line, but it never
    //! rescales artwork - a page is its pixel grid (docs 05).
    int dpi = 72;
    std::vector<Layer> layers;
    //! The page's X-sheet, live and typed — the same `anim::Scene` the engine
    //! edits, not a serialised copy. Absent on pages that carry no animation
    //! data, so an ordinary illustration page pays nothing for this feature.
    std::optional<anim::Scene> scene;
    //! Drawing id → artwork page, for the drawings this sheet can show.
    std::vector<AnimationLink> drawingLinks;

    bool hasAnimation() const { return scene.has_value(); }
    const AnimationLink* linkForDrawing(anim::DrawingId drawing) const;
    //! Artwork page for a sheet drawing, or 0 when the drawing has no artwork
    //! yet (the third state: blank cell, missing artwork, drawn).
    std::uint32_t artworkPageFor(anim::DrawingId drawing) const;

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

    // --- animation (the X-sheet as part of the document) -----------------
    //! Gives the page an X-sheet: one drawing level, no rows, no drawings.
    //! Idempotent: a page that already has one is left untouched (false).
    bool enableAnimation(int pageIndex, const std::string& levelName = {});
    //! Drops the page's X-sheet and its drawing links. Purely presentational
    //! for a page that also holds artwork, so it is allowed at any time.
    bool disableAnimation(int pageIndex);

    //! Creates a drawing page (fresh page and layer ids, one raster layer) and
    //! registers `drawing` in one of the sheet's levels (column `levelIndex`),
    //! linked to it. The drawing number continues that column's numbering.
    //! Returns the new drawing id, or 0 when the page has no X-sheet or the
    //! level index is out of range.
    anim::DrawingId addAnimationDrawing(int pageIndex, int width, int height,
                                        const std::string& name = {},
                                        int levelIndex = 0);

    //! Links (or, with 0, unlinks) the artwork page of `drawing`.
    bool linkAnimationDrawing(int pageIndex, anim::DrawingId drawing,
                              std::uint32_t artworkPageId);
    //! True when any page's X-sheet links this page as a drawing's artwork.
    //! Such a page cannot be deleted (same rule as a referenced asset).
    bool pageIsLinked(std::uint32_t pageId) const;

    //! The first page whose sheet exposes `drawing`, or nullptr.
    const Page* sheetPageForDrawing(anim::DrawingId drawing) const;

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
    //! unique, template layers locked, layer payload matching its kind, every
    //! X-sheet valid, every drawing link resolving to a real page.
    bool validate(std::string* problem = nullptr) const;

private:
    std::uint32_t m_nextPageId = 1;
    std::uint32_t m_nextLayerId = 1;
    std::uint32_t m_nextAssetId = 1;
};

}  // namespace koma::doc
