// Koma-San — X-sheet edit recording (Qt-free).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "doc/sheet_history.h"

#include "animation/xsheet/serialise.h"

#include <algorithm>
#include <utility>

namespace koma::doc {

SheetEditRecorder::SheetEditRecorder(const anim::Scene& scene) : m_before(scene) {}

namespace {

bool sameShape(const anim::Scene& a, const anim::Scene& b) {
    if (a.levels.size() != b.levels.size()) return false;
    for (std::size_t i = 0; i < a.levels.size(); ++i) {
        if (a.levels[i].id != b.levels[i].id) return false;
        if (a.levels[i].sheet.size() != b.levels[i].sheet.size()) return false;
    }
    return true;
}

bool sameContent(const anim::Scene& a, const anim::Scene& b) {
    if (!sameShape(a, b)) return false;
    for (std::size_t i = 0; i < a.levels.size(); ++i) {
        const anim::Level& la = a.levels[i];
        const anim::Level& lb = b.levels[i];
        if (la.sheet != lb.sheet) return false;
        if (la.drawings.size() != lb.drawings.size()) return false;
        for (std::size_t d = 0; d < la.drawings.size(); ++d) {
            if (la.drawings[d].id != lb.drawings[d].id) return false;
            if (la.drawings[d].number.value != lb.drawings[d].number.value) return false;
            if (la.drawings[d].number.suffix != lb.drawings[d].number.suffix) return false;
        }
        if (la.name != lb.name) return false;
        if (la.visible != lb.visible || la.locked != lb.locked) return false;
        if (la.opacity != lb.opacity) return false;
        if (la.drawingNames != lb.drawingNames) return false;
    }
    if (a.fps != b.fps) return false;
    if (a.nextLevelId != b.nextLevelId || a.nextDrawingId != b.nextDrawingId) return false;
    return true;
}

}  // namespace

bool SheetEditRecorder::changed(const anim::Scene& scene) const {
    return !sameContent(m_before, scene);
}

Edit SheetEditRecorder::finish(const anim::Scene& scene, std::uint32_t pageId,
                               std::string label) const {
    Edit edit;
    edit.pageId = pageId;
    edit.label = std::move(label);
    if (!sameShape(m_before, scene)) {
        edit.kind = EditKind::SheetScene;
        edit.sheetBefore = anim::serialiseScene(m_before);
        edit.sheetAfter = anim::serialiseScene(scene);
        return edit;
    }

    edit.kind = EditKind::SheetCells;
    for (std::size_t i = 0; i < m_before.levels.size(); ++i) {
        const anim::Level& before = m_before.levels[i];
        const anim::Level& after = scene.levels[i];
        const std::size_t rows = std::max(before.sheet.size(), after.sheet.size());
        for (std::size_t row = 0; row < rows; ++row) {
            const anim::Exposure b =
                row < before.sheet.size() ? before.sheet[row] : anim::Exposure::blank();
            const anim::Exposure a =
                row < after.sheet.size() ? after.sheet[row] : anim::Exposure::blank();
            if (b == a) continue;
            SheetCellPatch patch;
            patch.levelId = after.id;
            patch.row = static_cast<int>(row);
            patch.before = b;
            patch.after = a;
            edit.cells.push_back(patch);
        }
    }

    // A registry change with the same shape (a drawing added or renamed while
    // no cell moved) still has to be undoable: keep the scenes in that case.
    if (edit.cells.empty()) {
        if (sameContent(m_before, scene)) return Edit{};
        edit.kind = EditKind::SheetScene;
        edit.sheetBefore = anim::serialiseScene(m_before);
        edit.sheetAfter = anim::serialiseScene(scene);
        return edit;
    }
    // The registries can differ even when cells moved; a scene edit then.
    bool registrySame = true;
    for (std::size_t i = 0; i < m_before.levels.size() && registrySame; ++i)
        if (m_before.levels[i].drawings.size() != scene.levels[i].drawings.size() ||
            m_before.levels[i].name != scene.levels[i].name)
            registrySame = false;
    if (!registrySame) {
        edit.kind = EditKind::SheetScene;
        edit.sheetBefore = anim::serialiseScene(m_before);
        edit.sheetAfter = anim::serialiseScene(scene);
    }
    return edit;
}

Edit makeSheetLinkEdit(std::uint32_t sheetPageId, anim::DrawingId drawing,
                       std::uint32_t before, std::uint32_t after, std::string label) {
    Edit edit;
    edit.kind = EditKind::SheetLink;
    edit.pageId = sheetPageId;
    edit.drawing = drawing;
    edit.linkBefore = before;
    edit.linkAfter = after;
    edit.label = std::move(label);
    return edit;
}

}  // namespace koma::doc
