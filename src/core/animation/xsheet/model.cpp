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

const Drawing* Level::findDrawing(DrawingId id) const {
    auto it = drawingIndex.find(id);
    if (it == drawingIndex.end()) return nullptr;
    return &drawings[it->second];
}

const Drawing* Level::findDrawingByNumber(const DrawingNumber& number) const {
    for (const Drawing& drawing : drawings)
        if (drawing.number == number) return &drawing;
    return nullptr;
}

void Level::addDrawing(Drawing drawing) {
    drawingIndex.emplace(drawing.id, static_cast<std::uint32_t>(drawings.size()));
    drawings.push_back(std::move(drawing));
}

bool Level::removeDrawing(DrawingId id) {
    auto it = drawingIndex.find(id);
    if (it == drawingIndex.end()) return false;
    std::uint32_t index = it->second;
    drawings.erase(drawings.begin() + index);
    drawingIndex.erase(it);
    // Reindex the tail. Drawing counts are small compared to cell counts.
    for (std::uint32_t i = index; i < drawings.size(); ++i)
        drawingIndex[drawings[i].id] = i;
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
            if (level.findDrawing(cell.drawing) == nullptr) {
                result.fail("level " + std::to_string(index) + " row " +
                            std::to_string(row) +
                            ": exposure references missing drawing " +
                            std::to_string(cell.drawing));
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
