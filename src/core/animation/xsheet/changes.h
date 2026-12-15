// Koma-San — incremental change notifications from X-sheet operations.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Every operation returns a ChangeSet so the view invalidates only what moved
// (docs/architecture/14 §3). Small change sets are allocation-free.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace koma::anim {

struct Change {
    enum class Kind : std::uint8_t {
        CellsChanged,
        RowsInserted,
        RowsRemoved,
        LevelsChanged,
        LengthChanged,
        Metadata
    };

    Kind kind = Kind::CellsChanged;
    std::uint16_t level = 0;   //!< ignored for LevelsChanged/LengthChanged
    std::uint32_t rowBegin = 0;
    std::uint32_t rowEnd = 0;  //!< inclusive; for empty ranges rowEnd < rowBegin

    constexpr bool empty() const {
        return kind != Kind::LevelsChanged && kind != Kind::LengthChanged &&
               kind != Kind::Metadata && rowEnd < rowBegin;
    }
};

class ChangeSet {
public:
    static constexpr std::size_t kInline = 8;

    void add(Change change) {
        if (change.empty()) return;
        if (m_count < kInline) {
            m_inline[m_count++] = change;
            return;
        }
        m_spill.push_back(change);
    }

    void addCells(std::uint16_t level, std::uint32_t rowBegin,
                  std::uint32_t rowEnd) {
        add({Change::Kind::CellsChanged, level, rowBegin, rowEnd});
    }
    void addInsert(std::uint16_t level, std::uint32_t rowBegin,
                   std::uint32_t rowEnd) {
        add({Change::Kind::RowsInserted, level, rowBegin, rowEnd});
    }
    void addRemove(std::uint16_t level, std::uint32_t rowBegin,
                   std::uint32_t rowEnd) {
        add({Change::Kind::RowsRemoved, level, rowBegin, rowEnd});
    }
    void addLevels() { add({Change::Kind::LevelsChanged, 0, 0, 0}); }
    void addMetadata(std::uint16_t level) {
        add({Change::Kind::Metadata, level, 0, 0});
    }
    void addLength() { add({Change::Kind::LengthChanged, 0, 0, 0}); }

    bool empty() const { return size() == 0; }
    std::size_t size() const { return m_count + m_spill.size(); }

    Change operator[](std::size_t i) const {
        return i < m_count ? m_inline[i] : m_spill[i - m_count];
    }

    //! Number of allocations performed. Tests assert this stays at zero for
    //! ordinary edits (docs/architecture/14 §9).
    std::size_t spillCount() const { return m_spill.size(); }

    template <typename Fn>
    void forEach(Fn&& fn) const {
        for (std::size_t i = 0; i < m_count; ++i) fn(m_inline[i]);
        for (const Change& change : m_spill) fn(change);
    }

private:
    std::array<Change, kInline> m_inline{};
    std::vector<Change> m_spill;
    std::size_t m_count = 0;
};

}  // namespace koma::anim
