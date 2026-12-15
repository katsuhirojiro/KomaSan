// Koma-San — X-sheet undo implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "history.h"

namespace koma::anim::hist {

void UndoStack::push(Command command) {
    if (command.empty()) return;

    // Drop redo tail.
    if (m_cursor < m_commands.size())
        m_commands.erase(m_commands.begin() + static_cast<std::ptrdiff_t>(m_cursor),
                         m_commands.end());

    m_commands.push_back(std::move(command));

    if (m_commands.size() > m_limit)
        m_commands.erase(m_commands.begin(),
                         m_commands.begin() +
                             static_cast<std::ptrdiff_t>(m_commands.size() - m_limit));

    m_cursor = m_commands.size();
}

void UndoStack::clear() {
    m_commands.clear();
    m_cursor = 0;
}

std::string UndoStack::undoLabel() const {
    if (!canUndo()) return {};
    return m_commands[m_cursor - 1].label;
}

std::string UndoStack::redoLabel() const {
    if (!canRedo()) return {};
    return m_commands[m_cursor].label;
}

void UndoStack::applyForward(Scene& scene, const Command& command) {
    for (const Primitive& p : command.primitives) {
        switch (p.kind) {
        case Primitive::Kind::Rewrite: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            std::copy(p.after.begin(), p.after.end(),
                      level->sheet.begin() + p.row);
            break;
        }
        case Primitive::Kind::ReplaceSpan: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            level->sheet.erase(level->sheet.begin() + p.row,
                               level->sheet.begin() + p.row +
                                   static_cast<std::ptrdiff_t>(p.before.size()));
            level->sheet.insert(level->sheet.begin() + p.row, p.after.begin(),
                                p.after.end());
            break;
        }
        case Primitive::Kind::Insert: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            level->sheet.insert(level->sheet.begin() + p.row, p.after.begin(),
                                p.after.end());
            break;
        }
        case Primitive::Kind::Remove: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            level->sheet.erase(level->sheet.begin() + p.row,
                               level->sheet.begin() + p.row +
                                   static_cast<std::ptrdiff_t>(p.before.size()));
            break;
        }
        case Primitive::Kind::DrawingsAdded: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            for (const Drawing& drawing : p.drawings) level->addDrawing(drawing);
            break;
        }
        case Primitive::Kind::DrawingsRemoved: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            for (const Drawing& drawing : p.drawings)
                level->removeDrawing(drawing.id);
            break;
        }
        case Primitive::Kind::LevelInserted: {
            Level copy = p.levelCopy;
            scene.addLevel(std::move(copy), p.level);
            break;
        }
        case Primitive::Kind::LevelRemoved:
            scene.removeLevel(p.level);
            break;
        case Primitive::Kind::LevelMoved:
            scene.moveLevel(p.level, p.toIndex);
            break;
        case Primitive::Kind::DrawingRenamed: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            level->setDrawingName(p.drawingId, p.nameAfter);
            break;
        }
        }
    }
}

void UndoStack::applyBackward(Scene& scene, const Command& command) {
    for (auto it = command.primitives.rbegin(); it != command.primitives.rend();
         ++it) {
        const Primitive& p = *it;
        switch (p.kind) {
        case Primitive::Kind::Rewrite: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            std::copy(p.before.begin(), p.before.end(),
                      level->sheet.begin() + p.row);
            break;
        }
        case Primitive::Kind::ReplaceSpan: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            level->sheet.erase(level->sheet.begin() + p.row,
                               level->sheet.begin() + p.row +
                                   static_cast<std::ptrdiff_t>(p.after.size()));
            level->sheet.insert(level->sheet.begin() + p.row, p.before.begin(),
                                p.before.end());
            break;
        }
        case Primitive::Kind::Insert: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            level->sheet.erase(level->sheet.begin() + p.row,
                               level->sheet.begin() + p.row +
                                   static_cast<std::ptrdiff_t>(p.after.size()));
            break;
        }
        case Primitive::Kind::Remove: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            level->sheet.insert(level->sheet.begin() + p.row, p.before.begin(),
                                p.before.end());
            break;
        }
        case Primitive::Kind::DrawingsAdded: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            for (const Drawing& drawing : p.drawings)
                level->removeDrawing(drawing.id);
            break;
        }
        case Primitive::Kind::DrawingsRemoved: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            for (const Drawing& drawing : p.drawings) level->addDrawing(drawing);
            break;
        }
        case Primitive::Kind::LevelInserted:
            scene.removeLevel(p.level);
            break;
        case Primitive::Kind::LevelRemoved: {
            Level copy = p.levelCopy;
            scene.addLevel(std::move(copy), p.level);
            break;
        }
        case Primitive::Kind::LevelMoved:
            scene.moveLevel(p.toIndex, p.level);
            break;
        case Primitive::Kind::DrawingRenamed: {
            Level* level = scene.levelAt(p.level);
            if (!level) break;
            level->setDrawingName(p.drawingId, p.nameBefore);
            break;
        }
        }
    }
}

bool UndoStack::undo(Scene& scene) {
    if (!canUndo()) return false;
    --m_cursor;
    applyBackward(scene, m_commands[m_cursor]);
    return true;
}

bool UndoStack::redo(Scene& scene) {
    if (!canRedo()) return false;
    applyForward(scene, m_commands[m_cursor]);
    ++m_cursor;
    return true;
}

std::size_t UndoStack::recordedBytes() const {
    std::size_t bytes = 0;
    for (const Command& command : m_commands) {
        for (const Primitive& p : command.primitives)
            bytes += (p.before.size() + p.after.size()) * sizeof(Exposure);
    }
    return bytes;
}

}  // namespace koma::anim::hist
