// Koma-San — X-sheet undo primitives.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Undo records O(edited span), never the whole sheet (docs/architecture/14 §4).
// Strategy follows OpenToonz's per-command undo classes (which record ranges or
// undo cells); the implementation is Koma-San's own transaction model.
#pragma once

#include "model.h"
#include "types.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace koma::anim::hist {

struct Primitive {
    enum class Kind : std::uint8_t {
        Rewrite,        //!< replace `before.size()` cells with `after` (equal size)
        ReplaceSpan,    //!< replace a row span with different-length content
        Insert,         //!< insert `after` at (level,row)
        Remove,         //!< erase `before.size()` cells at (level,row)
        DrawingsAdded,  //!< drawing present after the edit, absent before
        DrawingsRemoved,
        LevelInserted,  //!< `levelCopy` present after, absent before
        LevelRemoved,
        LevelMoved,
        DrawingRenamed
    };

    Kind kind = Kind::Rewrite;
    std::uint16_t level = 0;
    std::uint32_t row = 0;
    std::vector<Exposure> before;
    std::vector<Exposure> after;

    // Drawing primitives (full copies, so redo can restore them)
    std::vector<Drawing> drawings;

    // Level primitives
    Level levelCopy;
    std::uint16_t toIndex = 0;

    // Drawing rename primitive
    DrawingId drawingId = 0;
    std::string nameBefore;
    std::string nameAfter;
};

struct Command {
    std::string label;
    std::vector<Primitive> primitives;

    bool empty() const { return primitives.empty(); }
};

//! Collects primitives while an operation runs, then produces a Command.
//!
//! Conventions (deliberate, documented, tested):
//!  - `noteRewrite` is called *before* the cells are overwritten;
//!  - `noteInsert` is called *after* the rows were inserted;
//!  - `noteRemove` is called *before* the rows are erased;
//!  - drawing primitives are recorded before the cell primitives that expose
//!    them, so reverse-order undo restore cells first, then removes drawings.
class Txn {
public:
    explicit Txn(Scene& scene) : m_scene(scene) {}
    Txn(const Txn&) = delete;
    Txn& operator=(const Txn&) = delete;

    Scene& scene() { return m_scene; }

    //! Call *after* the cells were written, passing the pre-write snapshot.
    void noteRewrite(std::uint16_t level, std::uint32_t row,
                     std::vector<Exposure> before) {
        const Level* lv = m_scene.levelAt(level);
        if (!lv) return;
        // Defensive: a primitive that points outside the sheet would make undo
        // corrupt memory. Call sites are expected to be correct; this keeps a
        // mistake from becoming UB (found by the ASan adversarial run).
        if (row > lv->sheet.size()) return;
        if (before.size() > lv->sheet.size() - row)
            before.resize(lv->sheet.size() - row);
        Primitive p;
        p.kind = Primitive::Kind::Rewrite;
        p.level = level;
        p.row = row;
        p.before = std::move(before);
        const auto begin = lv->sheet.begin() + row;
        p.after.assign(begin, begin + p.before.size());
        m_primitives.push_back(std::move(p));
    }

    //! Call *after* the span was replaced, passing the pre-edit content.
    void noteReplaceSpan(std::uint16_t level, std::uint32_t row,
                         std::vector<Exposure> before,
                         std::vector<Exposure> after) {
        Primitive p;
        p.kind = Primitive::Kind::ReplaceSpan;
        p.level = level;
        p.row = row;
        p.before = std::move(before);
        p.after = std::move(after);
        m_primitives.push_back(std::move(p));
    }

    void noteInsert(std::uint16_t level, std::uint32_t row, std::uint32_t count) {
        const Level* lv = m_scene.levelAt(level);
        if (!lv || count == 0) return;
        if (row >= lv->sheet.size()) return;
        count = std::min<std::uint32_t>(
            count, static_cast<std::uint32_t>(lv->sheet.size() - row));
        Primitive p;
        p.kind = Primitive::Kind::Insert;
        p.level = level;
        p.row = row;
        const auto begin = lv->sheet.begin() + row;
        p.after.assign(begin, begin + count);
        m_primitives.push_back(std::move(p));
    }

    void noteRemove(std::uint16_t level, std::uint32_t row, std::uint32_t count) {
        const Level* lv = m_scene.levelAt(level);
        if (!lv || count == 0) return;
        if (row >= lv->sheet.size()) return;
        count = std::min<std::uint32_t>(
            count, static_cast<std::uint32_t>(lv->sheet.size() - row));
        Primitive p;
        p.kind = Primitive::Kind::Remove;
        p.level = level;
        p.row = row;
        const auto begin = lv->sheet.begin() + row;
        p.before.assign(begin, begin + count);
        m_primitives.push_back(std::move(p));
    }

    void noteDrawingsAdded(std::uint16_t level, std::vector<Drawing> drawings) {
        if (drawings.empty()) return;
        Primitive p;
        p.kind = Primitive::Kind::DrawingsAdded;
        p.level = level;
        p.drawings = std::move(drawings);
        m_primitives.push_back(std::move(p));
    }

    void noteDrawingsRemoved(std::uint16_t level, std::vector<Drawing> drawings) {
        if (drawings.empty()) return;
        Primitive p;
        p.kind = Primitive::Kind::DrawingsRemoved;
        p.level = level;
        p.drawings = std::move(drawings);
        m_primitives.push_back(std::move(p));
    }

    void noteDrawingRenamed(std::uint16_t level, DrawingId drawing,
                            std::string before, std::string after) {
        Primitive p;
        p.kind = Primitive::Kind::DrawingRenamed;
        p.level = level;
        p.drawingId = drawing;
        p.nameBefore = std::move(before);
        p.nameAfter = std::move(after);
        m_primitives.push_back(std::move(p));
    }

    void noteLevelInserted(std::uint16_t index, const Level& level) {
        Primitive p;
        p.kind = Primitive::Kind::LevelInserted;
        p.level = index;
        p.levelCopy = level;
        m_primitives.push_back(std::move(p));
    }

    void noteLevelMoved(std::uint16_t from, std::uint16_t to) {
        Primitive p;
        p.kind = Primitive::Kind::LevelMoved;
        p.level = from;
        p.toIndex = to;
        m_primitives.push_back(std::move(p));
    }

    void noteLevelRemoved(std::uint16_t index, const Level& level) {
        Primitive p;
        p.kind = Primitive::Kind::LevelRemoved;
        p.level = index;
        p.levelCopy = level;
        m_primitives.push_back(std::move(p));
    }

    bool empty() const { return m_primitives.empty(); }

    Command finish(std::string label) {
        Command command;
        command.label = std::move(label);
        command.primitives = std::move(m_primitives);
        m_primitives.clear();
        return command;
    }

private:
    Scene& m_scene;
    std::vector<Primitive> m_primitives;
};

//! Applies undo/redo. Holds commands until the engine pushes them.
class UndoStack {
public:
    static constexpr std::size_t kDefaultLimit = 200;

    void setLimit(std::size_t limit) { m_limit = limit; }
    std::size_t limit() const { return m_limit; }

    void push(Command command);
    void clear();

    bool canUndo() const { return m_cursor > 0; }
    bool canRedo() const { return m_cursor < m_commands.size(); }

    //! Labels for UI. Empty when unavailable.
    std::string undoLabel() const;
    std::string redoLabel() const;

    bool undo(Scene& scene);
    bool redo(Scene& scene);

    std::size_t size() const { return m_commands.size(); }

    //! Approximate bytes held by recorded cells (tests and diagnostics).
    std::size_t recordedBytes() const;

private:
    void applyForward(Scene& scene, const Command& command);
    void applyBackward(Scene& scene, const Command& command);

    std::vector<Command> m_commands;
    std::size_t m_cursor = 0;
    std::size_t m_limit = kDefaultLimit;
};

}  // namespace koma::anim::hist
