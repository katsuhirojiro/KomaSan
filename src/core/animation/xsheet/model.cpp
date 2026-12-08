// Koma-San — X-sheet document model implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "model.h"

#include <algorithm>

namespace koma::anim {
const Exposure& Level::cell(int row) const {
    static const Exposure blank{};
    if (row < 0 || row >= static_cast<int>(sheet.size())) return blank;
    return sheet[static_cast<std::size_t>(row)];
}

int Level::lastDrawnRow() const {
    for (int row = static_cast<int>(sheet.size()) - 1; row >= 0; --row)
        if (!sheet[static_cast<std::size_t>(row)].empty()) return row;
    return -1;
}

std::string displayName(const Drawing& drawing, const std::string& override_) {
    return override_.empty() ? drawing.number.str() : override_;
}

std::size_t Level::drawingIndex(DrawingId id) const {
    const auto it = std::lower_bound(drawingIds.begin(), drawingIds.end(), id);
    if (it == drawingIds.end() || *it != id) return drawings.size();
    return static_cast<std::size_t>(it - drawingIds.begin());
}

const Drawing* Level::findDrawing(DrawingId id) const {
    const std::size_t index = drawingIndex(id);
    return index == drawings.size() ? nullptr : &drawings[index];
}

const Drawing* Level::findDrawingNear(DrawingId id, std::size_t& hint) const {
    if (drawings.empty()) return nullptr;
    if (hint >= drawings.size()) hint = 0;

    if (drawingIds[hint] == id) return &drawings[hint];

    std::size_t lo = 0;
    std::size_t hi = drawingIds.size();
    if (drawingIds[hint] < id) {
        // Gallop forward, then binary search the bracket.
        std::size_t step = 1;
        std::size_t start = hint;
        while (start + step < drawingIds.size() && drawingIds[start + step] < id)
            step <<= 1;
        lo = start;
        hi = std::min(drawingIds.size(), start + step + 1);
    } else {
        hi = hint + 1;
    }

    const auto it = std::lower_bound(drawingIds.begin() + static_cast<std::ptrdiff_t>(lo),
                                     drawingIds.begin() + static_cast<std::ptrdiff_t>(hi), id);
    if (it == drawingIds.end() || *it != id) return nullptr;
    hint = static_cast<std::size_t>(it - drawingIds.begin());
    return &drawings[hint];
}

const Drawing* Level::findDrawingByNumber(const DrawingNumber& number) const {
    for (const Drawing& drawing : drawings)
        if (drawing.number == number) return &drawing;
    return nullptr;
}

void Level::addDrawing(Drawing drawing) {
    const auto at = std::upper_bound(drawingIds.begin(), drawingIds.end(), drawing.id);
    const auto offset = at - drawingIds.begin();
    drawingIds.insert(at, drawing.id);
    drawings.insert(drawings.begin() + offset, std::move(drawing));
}

void Level::setDrawingName(DrawingId id, std::string name) {
    if (name.empty())
        drawingNames.erase(id);
    else
        drawingNames[id] = std::move(name);
}

std::string Level::drawingName(DrawingId id) const {
    const auto it = drawingNames.find(id);
    return it == drawingNames.end() ? std::string{} : it->second;
}

std::string Level::displayNameOf(DrawingId id) const {
    if (const Drawing* drawing = findDrawing(id)) return displayName(*drawing, drawingName(id));
    return {};
}

bool Level::removeDrawing(DrawingId id) {
    const auto it = std::lower_bound(drawingIds.begin(), drawingIds.end(), id);
    if (it == drawingIds.end() || *it != id) return false;
    const auto offset = it - drawingIds.begin();
    drawingIds.erase(it);
    drawings.erase(drawings.begin() + offset);
    drawingNames.erase(id);
    return true;
}

int Level::maxDrawingNumber() const {
    int result = 0;
    for (const Drawing& drawing : drawings)
        result = std::max(result, drawing.number.value);
    return result;
}

int Scene::maxRows() const {
    int rows = 0;
    for (const Level& level : levels) rows = std::max(rows, level.rowCount());
    return rows;
}

Level* Scene::levelAt(int index) {
    if (index < 0 || index >= static_cast<int>(levels.size())) return nullptr;
    return &levels[static_cast<std::size_t>(index)];
}

const Level* Scene::levelAt(int index) const {
    if (index < 0 || index >= static_cast<int>(levels.size())) return nullptr;
    return &levels[static_cast<std::size_t>(index)];
}

Level* Scene::levelById(LevelId id) {
    for (Level& level : levels)
        if (level.id == id) return &level;
    return nullptr;
}

const Level* Scene::levelById(LevelId id) const {
    for (const Level& level : levels)
        if (level.id == id) return &level;
    return nullptr;
}

int Scene::levelIndexOf(LevelId id) const {
    for (int i = 0; i < static_cast<int>(levels.size()); ++i)
        if (levels[static_cast<std::size_t>(i)].id == id) return i;
    return -1;
}

int Scene::addLevel(Level level, int index) {
    if (level.id == 0) level.id = allocateLevelId();
    if (index < 0 || index > static_cast<int>(levels.size()))
        index = static_cast<int>(levels.size());
    levels.insert(levels.begin() + index, std::move(level));
    return index;
}

bool Scene::removeLevel(int index) {
    if (index < 0 || index >= static_cast<int>(levels.size())) return false;
    levels.erase(levels.begin() + index);
    return true;
}

bool Scene::moveLevel(int from, int to) {
    const int count = static_cast<int>(levels.size());
    if (from < 0 || from >= count || to < 0 || to >= count || from == to)
        return false;
    Level moved = std::move(levels[static_cast<std::size_t>(from)]);
    levels.erase(levels.begin() + from);
    levels.insert(levels.begin() + to, std::move(moved));
    return true;
}

ValidationResult validate(const Scene& scene) {
    ValidationResult result;

    if (scene.fps.denominator <= 0) result.fail("fps denominator must be > 0");

    for (int index = 0; index < scene.levelCount(); ++index) {
        const Level& level = scene.levels[static_cast<std::size_t>(index)];

        if (level.kind != LevelKind::Drawing) {
            result.fail("level " + std::to_string(index) +
                        ": kind '" + std::string(toString(level.kind)) +
                        "' is reserved and not implemented in v1");
        }

        std::size_t hint = 0;
        for (std::size_t row = 0; row < level.sheet.size(); ++row) {
            const Exposure& cell = level.sheet[row];
            if (!cell.valid()) {
                result.fail("level " + std::to_string(index) + " row " +
                            std::to_string(row) + ": malformed exposure");
                continue;
            }
            if (cell.empty()) continue;

            if (cell.level != index) {
                result.fail("level " + std::to_string(index) + " row " +
                            std::to_string(row) +
                            ": exposure points at level index " +
                            std::to_string(cell.level));
            }
            if (static_cast<LevelKind>(cell.levelKind) != LevelKind::Drawing) {
                result.fail("level " + std::to_string(index) + " row " +
                            std::to_string(row) + ": reserved level kind");
            }
            if (level.findDrawingNear(cell.drawing, hint) == nullptr) {
                result.fail("level " + std::to_string(index) + " row " +
                            std::to_string(row) +
                            ": exposure references missing drawing " +
                            std::to_string(cell.drawing));
            }
        }

        // The registry is sorted by id, ids are unique and the parallel id
        // array agrees (findDrawing relies on all three).
        if (level.drawingIds.size() != level.drawings.size()) {
            result.fail("level " + std::to_string(index) +
                        ": drawing id index is out of step with the registry");
        }
        for (std::size_t i = 1; i < level.drawings.size(); ++i) {
            if (level.drawings[i - 1].id >= level.drawings[i].id) {
                result.fail("level " + std::to_string(index) +
                            ": drawing registry is not sorted by id at " +
                            std::to_string(i));
                break;
            }
        }

        // Drawing numbers are unique per level. Sorted-adjacent detection is
        // O(n log n); the pairwise form was O(n^2) and made validating a
        // 10 000 x 96 document take seconds (measured, docs 14 §8a).
        std::vector<const DrawingNumber*> numbers;
        numbers.reserve(level.drawings.size());
        for (const Drawing& drawing : level.drawings)
            numbers.push_back(&drawing.number);
        std::sort(numbers.begin(), numbers.end(),
                  [](const DrawingNumber* a, const DrawingNumber* b) {
                      return *a < *b;
                  });
        for (std::size_t i = 1; i < numbers.size(); ++i) {
            if (*numbers[i - 1] == *numbers[i]) {
                result.fail("level " + std::to_string(index) +
                            ": duplicate drawing number " + numbers[i]->str());
                break;
            }
        }
    }

    return result;
}

}  // namespace koma::anim
