// Koma-San — document-level animation operations (implementation).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/animation_ops.h"

#include "animation/xsheet/serialise.h"

#include <utility>

namespace koma::doc::ops {
namespace {

//! Copies the artwork of `source` into a page with fresh ids. Animation data is
//! deliberately dropped: a copy of a drawing's artwork is not a second X-sheet.
Page copyArtwork(Document& document, const Page& source, const std::string& name) {
    Page copy = source;
    copy.id = document.allocatePageId();
    copy.name = name;
    copy.scene.reset();
    copy.drawingLinks.clear();
    for (Layer& layer : copy.layers) layer.id = document.allocateLayerId();
    return copy;
}

}  // namespace

bool drawingNumberTaken(const anim::Level& level, const anim::DrawingNumber& number) {
    for (const anim::Drawing& drawing : level.drawings)
        if (drawing.number == number) return true;
    return false;
}

bool drawingNumberAvailable(const anim::Level& level, anim::DrawingId drawing,
                            const anim::DrawingNumber& number) {
    for (const anim::Drawing& entry : level.drawings) {
        if (entry.id == drawing) continue;  // its own number is always available
        if (entry.number == number) return false;
    }
    return true;
}

anim::DrawingId copyDrawing(Document& document, History& history, int pageIndex, int row,
                           int levelIndex, int width, int height) {
    Page* sheetPage = document.pageAt(pageIndex);
    if (!sheetPage || !sheetPage->scene) return 0;
    anim::Level* level = sheetPage->scene->levelAt(levelIndex);
    if (!level || row < 0) return 0;
    const anim::Exposure exposure = level->cell(row);
    if (exposure.empty()) return 0;

    const anim::DrawingId source = exposure.drawingId();
    const std::uint32_t sourceArtwork = sheetPage->artworkPageFor(source);
    const Page* sourcePage = sourceArtwork != 0 ? document.pageById(sourceArtwork) : nullptr;
    if (sourcePage == nullptr && (width <= 0 || height <= 0)) return 0;

    // Everything below happens on copies first: a rejected copy leaves no trace.
    anim::Scene before = *sheetPage->scene;
    const anim::DrawingId drawing = sheetPage->scene->allocateDrawingId();
    const int number = level->maxDrawingNumber() + 1;

    Page artwork;
    if (sourcePage != nullptr) {
        artwork = copyArtwork(document, *sourcePage,
                              "Drawing " + std::to_string(number) + " (copy)");
    } else {
        artwork = document.makePage(width, height, "Drawing " + std::to_string(number));
    }
    const std::uint32_t artworkId = artwork.id;
    const int insertAt = sourcePage != nullptr ? document.pageIndexById(sourceArtwork) + 1
                                               : document.pageCount();

    // Register the drawing and expose it at the cell, in the sheet's own scene.
    sheetPage = document.pageAt(pageIndex);
    anim::Drawing entry;
    entry.id = drawing;
    entry.number = anim::DrawingNumber{number, {}};
    anim::Level* target = sheetPage->scene->levelAt(levelIndex);
    target->addDrawing(entry);
    if (static_cast<int>(target->sheet.size()) <= row)
        target->sheet.resize(static_cast<std::size_t>(row) + 1, anim::Exposure::blank());
    target->sheet[static_cast<std::size_t>(row)] =
        anim::Exposure::ref(static_cast<std::uint16_t>(levelIndex), drawing);

    Edit edit;
    edit.kind = EditKind::DrawingCopy;
    edit.label = "Copy drawing";
    edit.pageId = sheetPage->id;
    edit.index = insertAt;
    edit.page = std::move(artwork);
    edit.drawing = drawing;
    edit.linkAfter = artworkId;
    edit.sheetBefore = anim::serialiseScene(before);
    edit.sheetAfter = anim::serialiseScene(*document.pageAt(pageIndex)->scene);

    document.pages.insert(document.pages.begin() + insertAt, std::move(edit.page));
    const int sheetIndex = document.pageIndexById(edit.pageId);
    if (!document.linkAnimationDrawing(sheetIndex, drawing, artworkId)) {
        // Cannot happen for a scene that was just built, but a half-applied copy
        // would be worse than no copy: put the document back exactly as it was.
        return 0;
    }
    history.push(std::move(edit));
    return drawing;
}

bool renumberDrawing(Document& document, History& history, int pageIndex, int levelIndex,
                     anim::DrawingId drawing, anim::DrawingNumber number) {
    Page* page = document.pageAt(pageIndex);
    if (!page || !page->scene) return false;
    anim::Level* level = page->scene->levelAt(levelIndex);
    if (!level || drawing == 0) return false;
    if (number.value <= 0) return false;
    const std::size_t index = level->drawingIndex(drawing);
    if (index >= level->drawings.size()) return false;
    const anim::DrawingNumber before = level->drawings[index].number;
    if (before == number) return false;  // nothing changed: nothing to undo
    if (!drawingNumberAvailable(*level, drawing, number)) return false;

    Edit edit;
    edit.kind = EditKind::DrawingNumber;
    edit.label = "Renumber drawing";
    edit.pageId = page->id;
    edit.layerId = level->id;
    edit.drawing = drawing;
    edit.numberBefore = before;
    edit.numberAfter = number;

    level->drawings[index].number = number;
    history.push(std::move(edit));
    return true;
}

}  // namespace koma::doc::ops
