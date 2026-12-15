// Koma-San — undoable vector edits (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Same contract as `layer_ops`: validate, change the document, push exactly one
// undo entry, refuse invalid requests without touching anything. The payload of a
// vector edit is the layer's stroke list before and after (see the note on cost in
// docs/architecture/20 §8); strokes are small point lists, and a layer holds tens
// of them, but it is a *layer* copy and is recorded as such rather than pretended
// to be a per-stroke patch.
#pragma once

#include "doc/history.h"

#include <cstdint>
#include <functional>

namespace koma::doc::ops {

//! Appends `stroke` to a vector layer and returns its id.
bool addVectorStroke(Document& document, History& history, std::uint32_t pageId,
                     std::uint32_t layerId, VectorStroke stroke, std::uint32_t* strokeId = nullptr);

bool removeVectorStroke(Document& document, History& history, std::uint32_t pageId,
                        std::uint32_t layerId, std::uint32_t strokeId);

//! Applies `mutate` to one stroke (move/scale/rotate/point edit) as one entry.
//! `mutate` returning false cancels the edit and leaves the document untouched.
bool editVectorStroke(Document& document, History& history, std::uint32_t pageId,
                      std::uint32_t layerId, std::uint32_t strokeId,
                      const std::function<bool(VectorStroke&)>& mutate,
                      const std::string& label);

//! Finds a stroke by id, or null.
VectorStroke* findStroke(Document& document, std::uint32_t pageId, std::uint32_t layerId,
                         std::uint32_t strokeId);

}  // namespace koma::doc::ops
