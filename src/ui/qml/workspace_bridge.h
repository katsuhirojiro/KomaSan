// Koma-San — the animation ↔ artwork workflow, in one place.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// `CanvasController` owns the document; `SheetController` edits the X-sheet inside
// it. Neither may know the other (ADR-0012). Moving from a cell to a drawing and
// back needs both, so this small object is the only one that holds both, exactly
// as `workspace_binding.h` does for the binding itself.
//
// What it owns is *view state*: which drawing is open, where the sheet was when
// the artist left it, and whether a return is possible. No document data, no
// second history, no second document.
#pragma once

#include "canvas_controller.h"
#include "controller.h"

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <cstdint>

namespace koma::ui {

class WorkspaceBridge : public QObject {
    Q_OBJECT
    //! "Drawing 12 of Sheet" while artwork is open, empty in the X-sheet.
    Q_PROPERTY(QString openedDrawingLabel READ openedDrawingLabel NOTIFY openedDrawingChanged)
    Q_PROPERTY(bool showingArtwork READ showingArtwork NOTIFY openedDrawingChanged)
    Q_PROPERTY(int artworkPageId READ artworkPageId NOTIFY openedDrawingChanged)
    //! What the selected cell means, for the panel's hint line.
    Q_PROPERTY(QString selectedDrawingLabel READ selectedDrawingLabel NOTIFY stateChanged)
    Q_PROPERTY(bool canOpenArtwork READ canOpenArtwork NOTIFY stateChanged)

public:
    WorkspaceBridge(CanvasController& canvas, SheetController& sheet,
                    QObject* parent = nullptr);

    QString openedDrawingLabel() const { return m_openedLabel; }
    bool showingArtwork() const { return m_artworkPageId != 0; }
    int artworkPageId() const { return static_cast<int>(m_artworkPageId); }
    QString selectedDrawingLabel() const;
    bool canOpenArtwork() const;

    //! Resolve the selected exposure, open its artwork page, remember where the
    //! sheet was. Returns { ok, state, pageId, label, message }. Blank, missing and
    //! registered-but-undrawn cells are refused with an explanation — opening an
    //! unrelated page would be worse than nothing.
    Q_INVOKABLE QVariantMap openSelectedArtwork();
    //! Back to the X-sheet page, with its frame, selection and scroll position.
    Q_INVOKABLE bool returnToSheet();

signals:
    void openedDrawingChanged();
    void stateChanged();
    //! The workspace should switch to Illustration (an artwork page was opened).
    void artworkOpened();
    //! The workspace should switch back to Animate.
    void sheetReturned();

private:
    CanvasController* m_canvas = nullptr;
    SheetController* m_sheet = nullptr;
    std::uint32_t m_sheetPageId = 0;
    std::uint32_t m_artworkPageId = 0;
    QString m_openedLabel;
};

}  // namespace koma::ui
