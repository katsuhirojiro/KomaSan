// Koma-San — undoable document structure operations (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Every operation here does three things in one place: validates the request,
// changes the document, and pushes exactly one undo entry. The UI calls these
// functions instead of touching `Document` itself, which is what makes "the
// panel reflects the document" and "undo restores what the panel shows"
// the same code path rather than two that can drift apart.
//
// All of them refuse invalid requests and leave the document untouched; none of
// them throws.
#pragma once

#include "doc/history.h"

#include <cstdint>
#include <string>

namespace koma::doc::ops {

// --- layers -----------------------------------------------------------------

bool addLayer(Document& document, History& history, std::uint32_t pageId,
              LayerKind kind, const std::string& name, std::uint32_t* newLayerId = nullptr);
bool addTemplateLayer(Document& document, History& history, std::uint32_t pageId,
                      std::uint32_t assetId, const std::string& name,
                      std::uint32_t* newLayerId = nullptr);
bool removeLayer(Document& document, History& history, std::uint32_t pageId,
                 std::uint32_t layerId);
bool duplicateLayer(Document& document, History& history, std::uint32_t pageId,
                    std::uint32_t layerId, std::uint32_t* newLayerId = nullptr);
//! Moves a layer to `toIndex` within the page (clamped). Returns false when the
//! move would change nothing.
bool moveLayerTo(Document& document, History& history, std::uint32_t pageId,
                 std::uint32_t layerId, int toIndex);
bool moveLayerUp(Document& document, History& history, std::uint32_t pageId,
                 std::uint32_t layerId);
bool moveLayerDown(Document& document, History& history, std::uint32_t pageId,
                   std::uint32_t layerId);

//! One entry point for name/visibility/lock/opacity/blend, so a slider drag is
//! one undo step and no unrelated property changes behind the caller's back.
bool setLayerProps(Document& document, History& history, std::uint32_t pageId,
                   std::uint32_t layerId, const LayerProps& props);
bool setLayerVisible(Document& document, History& history, std::uint32_t pageId,
                     std::uint32_t layerId, bool visible);
bool setLayerLocked(Document& document, History& history, std::uint32_t pageId,
                    std::uint32_t layerId, bool locked);
bool setLayerOpacity(Document& document, History& history, std::uint32_t pageId,
                     std::uint32_t layerId, float opacity);
bool renameLayer(Document& document, History& history, std::uint32_t pageId,
                 std::uint32_t layerId, const std::string& name);

// --- pages ------------------------------------------------------------------

//! Inserts `page` at `index` (clamped) and returns its id.
bool insertPage(Document& document, History& history, int index, Page page,
                std::uint32_t* newPageId = nullptr);
//! Appends a new page of `width`x`height` with one raster layer.
bool addPage(Document& document, History& history, int width, int height,
             const std::string& name, std::uint32_t* newPageId = nullptr);
bool removePage(Document& document, History& history, std::uint32_t pageId);
bool duplicatePage(Document& document, History& history, std::uint32_t pageId,
                   std::uint32_t* newPageId = nullptr);
bool movePageTo(Document& document, History& history, std::uint32_t pageId, int toIndex);
bool renamePage(Document& document, History& history, std::uint32_t pageId,
                const std::string& name);

}  // namespace koma::doc::ops
