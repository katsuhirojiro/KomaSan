// Koma-San — the animation ↔ artwork workflow (implementation).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "workspace_bridge.h"

namespace koma::ui {
namespace {

QVariantMap refused(const QString& state, const QString& message) {
    QVariantMap map;
    map.insert(QStringLiteral("ok"), false);
    map.insert(QStringLiteral("state"), state);
    map.insert(QStringLiteral("message"), message);
    return map;
}

}  // namespace

WorkspaceBridge::WorkspaceBridge(CanvasController& canvas, SheetController& sheet,
                                 QObject* parent)
    : QObject(parent), m_canvas(&canvas), m_sheet(&sheet) {
    // The panel's hint line follows the selection and the document.
    QObject::connect(&sheet, &SheetController::selectionChanged, this,
                     &WorkspaceBridge::stateChanged);
    QObject::connect(&sheet, &SheetController::documentChanged, this,
                     &WorkspaceBridge::stateChanged);
    QObject::connect(&canvas, &CanvasController::documentChanged, this,
                     &WorkspaceBridge::stateChanged);
}

QString WorkspaceBridge::selectedDrawingLabel() const {
    const QVariantMap drawing = m_sheet->selectedDrawing();
    if (!drawing.value(QStringLiteral("valid")).toBool()) return QString();
    const QString state = drawing.value(QStringLiteral("state")).toString();
    if (state == QStringLiteral("blank")) return QStringLiteral("empty cell");
    if (state == QStringLiteral("missing")) return QStringLiteral("missing drawing");
    if (state == QStringLiteral("undrawn")) return QStringLiteral("no artwork yet");
    const QString label = drawing.value(QStringLiteral("label")).toString();
    return drawing.value(QStringLiteral("state")).toString() == QStringLiteral("held")
               ? label + QStringLiteral(" (held)")
               : label;
}

bool WorkspaceBridge::canOpenArtwork() const {
    const QVariantMap drawing = m_sheet->selectedDrawing();
    return drawing.value(QStringLiteral("valid")).toBool() &&
           drawing.value(QStringLiteral("state")).toString() == QStringLiteral("drawn") &&
           drawing.value(QStringLiteral("artworkPage")).toUInt() != 0;
}

QVariantMap WorkspaceBridge::openSelectedArtwork() {
    if (showingArtwork()) {
        const QVariantMap map{{QStringLiteral("ok"), true},
                              {QStringLiteral("pageId"), static_cast<int>(m_artworkPageId)},
                              {QStringLiteral("label"), m_openedLabel}};
        return map;
    }
    const QVariantMap drawing = m_sheet->selectedDrawing();
    if (!drawing.value(QStringLiteral("valid")).toBool())
        return refused(QStringLiteral("unbound"), QStringLiteral("Select a cell in the X-sheet first"));

    const QString state = drawing.value(QStringLiteral("state")).toString();
    if (state == QStringLiteral("blank"))
        return refused(state, QStringLiteral("That cell is empty — there is no drawing to open"));
    if (state == QStringLiteral("missing"))
        return refused(state, QStringLiteral("That exposure names a drawing this column does not "
                                             "have, so there is nothing to open"));
    if (state == QStringLiteral("undrawn"))
        return refused(state, QStringLiteral("%1 has no artwork yet — draw it first")
                                  .arg(drawing.value(QStringLiteral("label")).toString()));

    const std::uint32_t artworkPage = drawing.value(QStringLiteral("artworkPage")).toUInt();
    if (artworkPage == 0 || m_canvas->document().pageById(artworkPage) == nullptr)
        return refused(QStringLiteral("missing-artwork"),
                       QStringLiteral("The drawing's artwork page is not part of this document"));

    const koma::doc::Page* sheetPage = m_canvas->activePage();
    if (sheetPage == nullptr) return refused(QStringLiteral("unbound"), QStringLiteral("No page"));

    // Remember where the artist was *before* anything moves, then go.
    m_sheetPageId = sheetPage->id;
    m_sheet->rememberSheetPosition();
    if (!m_canvas->selectPageById(static_cast<int>(artworkPage))) {
        m_sheetPageId = 0;
        return refused(QStringLiteral("missing-artwork"),
                       QStringLiteral("That drawing's page could not be opened"));
    }
    m_artworkPageId = artworkPage;
    m_openedLabel = QStringLiteral("%1 of %2")
                        .arg(drawing.value(QStringLiteral("label")).toString(),
                             QString::fromStdString(sheetPage->name));
    emit openedDrawingChanged();
    emit stateChanged();
    emit artworkOpened();
    const QVariantMap map{{QStringLiteral("ok"), true},
                          {QStringLiteral("state"), QStringLiteral("drawn")},
                          {QStringLiteral("pageId"), static_cast<int>(artworkPage)},
                          {QStringLiteral("label"), m_openedLabel}};
    return map;
}

bool WorkspaceBridge::returnToSheet() {
    if (!showingArtwork()) return false;
    const std::uint32_t sheetPage = m_sheetPageId;
    m_artworkPageId = 0;
    m_openedLabel.clear();
    m_sheetPageId = 0;
    if (!m_canvas->selectPageById(static_cast<int>(sheetPage))) {
        emit openedDrawingChanged();
        return false;
    }
    // Selecting the page re-binds the sheet (workspace_binding.h); restoring the
    // position after that is what makes the return exact rather than approximate.
    m_sheet->returnToRememberedPosition();
    emit openedDrawingChanged();
    emit stateChanged();
    emit sheetReturned();
    return true;
}

}  // namespace koma::ui
