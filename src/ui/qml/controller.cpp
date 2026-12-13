// Koma-San — X-sheet controller implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "controller.h"

#include "clipboard.h"
#include "doc/animation_ops.h"
#include "ops.h"
#include "serialise.h"

#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cstring>
#include <functional>
#include <optional>

namespace koma::ui {
using namespace koma::anim;

//! Previews are small on purpose: a preview that costs a page render is not a
//! preview, it is a second renderer. 112x158 covers a 2:3 page.
constexpr int kMaxThumbWidth = 112;
constexpr int kMaxThumbHeight = 158;

namespace {

QVariantMap cellToMap(const CellView& cell) {
    QVariantMap map;
    map.insert(QStringLiteral("row"), cell.row);
    map.insert(QStringLiteral("level"), cell.level);
    map.insert(QStringLiteral("visual"), static_cast<int>(cell.visual));
    map.insert(QStringLiteral("number"), QString::fromStdString(cell.number));
    map.insert(QStringLiteral("runStart"), cell.runStart);
    map.insert(QStringLiteral("runLength"), cell.runLength);
    map.insert(QStringLiteral("onPlayhead"), cell.onPlayhead);
    map.insert(QStringLiteral("onionDistance"), cell.onionDistance);
    map.insert(QStringLiteral("drawing"), static_cast<uint>(cell.drawing));
    return map;
}

QVariantMap rowToMap(const RowView& row) {
    QVariantMap map;
    map.insert(QStringLiteral("row"), row.row);
    map.insert(QStringLiteral("number"), row.displayedNumber);
    map.insert(QStringLiteral("onPlayhead"), row.onPlayhead);
    map.insert(QStringLiteral("onionDistance"), row.onionDistance);
    map.insert(QStringLiteral("hasDrawing"), row.hasDrawing);
    return map;
}

QString describeSpan(const RowSpanView& span) {
    return QStringLiteral("rows %1..%2%3")
        .arg(span.firstRow)
        .arg(span.lastRow)
        .arg(span.needsFullReload ? QStringLiteral(" (full reload)") : QString());
}

}  // namespace

SheetController::SheetController(QObject* parent) : QObject(parent) {
    m_playback.frame = 0;
    m_playback.rangeStart = 0;
    m_playback.rangeEnd = -1;
    m_geometryMap = QVariantMap{{QStringLiteral("firstRow"), 0},
                                {QStringLiteral("rowCount"), 40},
                                {QStringLiteral("firstLevel"), 0},
                                {QStringLiteral("levelCount"), 8},
                                {QStringLiteral("rowHeight"), 24},
                                {QStringLiteral("levelWidth"), 88},
                                {QStringLiteral("headerWidth"), 56}};
    m_playTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_playTimer, &QTimer::timeout, this, &SheetController::onPlaybackTick);
}

// ----------------------------------------------------------- shared document

bool SheetController::attach(koma::doc::Document* document, koma::doc::History* history,
                             std::uint32_t pageId, bool createIfMissing) {
    if (!document || !history) {
        reportError(QStringLiteral("attach: a document and its history are required"));
        return false;
    }
    const int index = document->pageIndexById(pageId);
    koma::doc::Page* page = index >= 0 ? document->pageAt(index) : nullptr;
    if (!page) {
        reportError(QStringLiteral("attach: page %1 is not in this document")
                        .arg(static_cast<uint>(pageId)));
        return false;
    }
    if (!page->scene) {
        if (!createIfMissing) {
            reportError(QStringLiteral("attach: page %1 has no X-sheet")
                            .arg(static_cast<uint>(pageId)));
            return false;
        }
        if (!document->enableAnimation(index))
            reportError(QStringLiteral("attach: could not give page %1 an X-sheet")
                            .arg(static_cast<uint>(pageId)));
        page = document->pageAt(index);
        if (!page || !page->scene) return false;
    }

    // Same page id means the same editing session, even if the scene moved in
    // memory (a drawing was added, a page was inserted before it).
    const bool samePage = bound() && m_pageId == pageId;
    m_document = document;
    m_history = history;
    m_pageId = pageId;
    // The engine edits the document's scene; it keeps no undo stack of its own,
    // because the document's history is the one the artist sees.
    //
    // Re-binding is deliberately *not* the same as re-opening: adding a drawing
    // appends a page, which can move the scene in memory, and a rebind on every
    // document change keeps that pointer honest without resetting the frame or
    // the selection out from under the artist.
    m_engine.rebindScene(&*page->scene);
    m_engine.setUndoTracking(false);
    if (samePage) {
        m_lastError.clear();
        emit documentChanged();
        return true;
    }
    m_clipboard = koma::anim::CellClipboard{};
    m_playback.frame = 0;
    m_playback.rangeStart = 0;
    m_playback.rangeEnd = -1;
    refreshPlayRange();
    m_lastError.clear();
    emit documentChanged();
    emit frameChanged(m_playback.frame);
    emit selectionChanged();
    return true;
}

void SheetController::detach() {
    if (!m_document) return;
    m_document = nullptr;
    m_history = nullptr;
    m_pageId = 0;
    m_engine.setUndoTracking(true);
    m_engine.bindScene(nullptr);
    m_clipboard = koma::anim::CellClipboard{};
    m_lastError.clear();
    emit documentChanged();
}

void SheetController::resync() {
    if (!m_document) return;
    const int index = m_document->pageIndexById(m_pageId);
    koma::doc::Page* page = index >= 0 ? m_document->pageAt(index) : nullptr;
    if (!page || !page->scene) {
        // The page or its sheet is gone (an undo of "enable animation", a page
        // deletion). Editing a freed scene would be the bug this prevents.
        m_engine.bindScene(nullptr);
        m_document = nullptr;
        m_history = nullptr;
        m_pageId = 0;
        m_engine.setUndoTracking(true);
        reportError(QStringLiteral("this page no longer has an X-sheet"));
        emit documentChanged();
        return;
    }
    m_engine.bindScene(&*page->scene);
    m_engine.setUndoTracking(false);
}

// ------------------------------------------------------------------ document

bool SheetController::newDocument(int levels, int drawingsPerLevel, int hold) {
    if (bound()) {
        reportError(QStringLiteral("this X-sheet belongs to a document; a second "
                                   "document here would be a competing one"));
        return false;
    }
    if (levels <= 0 || drawingsPerLevel <= 0 || hold <= 0) {
        reportError(QStringLiteral("newDocument: levels, drawings and hold must be positive"));
        return false;
    }
    Scene scene;
    for (int level = 0; level < levels; ++level) {
        Level lv;
        lv.id = scene.allocateLevelId();
        lv.name = "Level " + std::to_string(level + 1);
        scene.levels.push_back(std::move(lv));
    }

    hist::Txn txn(scene);
    for (int level = 0; level < levels; ++level) {
        for (int drawing = 0; drawing < drawingsPerLevel; ++drawing) {
            const int row = drawing * hold;
            createBlankDrawing(scene, txn, level, row);
            const Level* lv = scene.levelAt(level);
            const DrawingId id = lv->drawings.back().id;
            const Exposure held = Exposure::ref(static_cast<std::uint16_t>(level), id);
            for (int k = 1; k < hold; ++k)
                koma::anim::setCell(scene, txn, row + k, level, held);
        }
    }
    m_engine.reset(std::move(scene));
    // Clipboards hold DrawingIds of the document they were copied from: keep a
    // stale one and a paste could point at another document's artwork.
    m_clipboard = koma::anim::CellClipboard{};
    m_playback.frame = 0;
    m_playback.rangeStart = 0;
    m_playback.rangeEnd = -1;
    refreshPlayRange();
    m_lastError.clear();
    emit documentChanged();
    emit frameChanged(m_playback.frame);
    emit selectionChanged();
    return true;
}

bool SheetController::saveSheet(const QString& path) {
    const std::vector<std::uint8_t> data = serialiseScene(m_engine.scene());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        reportError(QStringLiteral("cannot write %1: %2").arg(path, file.errorString()));
        return false;
    }
    const auto written = file.write(reinterpret_cast<const char*>(data.data()),
                                    static_cast<qint64>(data.size()));
    if (written != static_cast<qint64>(data.size())) {
        reportError(QStringLiteral("short write to %1").arg(path));
        return false;
    }
    file.close();
    m_lastError.clear();
    return true;
}

bool SheetController::loadSheet(const QString& path) {
    if (bound()) {
        reportError(QStringLiteral("this X-sheet belongs to a document; open the "
                                   "document instead of a bare sheet"));
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        reportError(QStringLiteral("cannot read %1: %2").arg(path, file.errorString()));
        return false;
    }
    const QByteArray data = file.readAll();
    const DeserialiseResult result = deserialiseScene(
        reinterpret_cast<const std::uint8_t*>(data.constData()),
        static_cast<std::size_t>(data.size()));
    if (!result.ok()) {
        reportError(QStringLiteral("invalid sheet %1 at byte %2: %3")
                        .arg(path)
                        .arg(result.error.byte)
                        .arg(QString::fromStdString(result.error.message)));
        return false;  // document untouched
    }
    m_engine.reset(std::move(*result.scene));
    m_clipboard = koma::anim::CellClipboard{};
    m_playback.frame = 0;
    refreshPlayRange();
    m_lastError.clear();
    emit documentChanged();
    emit frameChanged(m_playback.frame);
    emit selectionChanged();
    return true;
}

int SheetController::rowCount() const { return m_engine.scene().rowCount(); }

int SheetController::levelCount() const { return m_engine.scene().levelCount(); }

int SheetController::frame() const { return m_playback.frame; }

void SheetController::setFrame(int frame) {
    const int clamped = std::clamp(frame, 0, std::max(0, rowCount() - 1));
    if (clamped == m_playback.frame) return;
    m_playback.frame = clamped;
    m_engine.selection().active.row = clamped;
    emit frameChanged(m_playback.frame);
    emit selectionChanged();
    // No `changed(span)` here, deliberately: moving the playhead repaints two rows
    // in the view (the old and the new playhead row, both derived properties) and
    // rebuilds nothing. Emitting a change span made every frame step re-create the
    // window's delegates - measured at 43 rebuilds for 40 steps (sheet_perf_test).
}

bool SheetController::canUndo() const {
    if (bound()) return m_history && m_history->canUndo();
    return m_engine.canUndo();
}

bool SheetController::canRedo() const {
    if (bound()) return m_history && m_history->canRedo();
    return m_engine.canRedo();
}

QString SheetController::undoLabel() const {
    // Bound: the label comes from the document's one history, so the sheet says
    // "Ink" when the last action was a stroke and "Set Cell" when it was a cell.
    if (bound()) return m_history ? QString::fromStdString(m_history->undoLabel()) : QString();
    return QString::fromStdString(m_engine.undoLabel());
}

QVariantList SheetController::levelNames() const {
    QVariantList names;
    for (int level = 0; level < levelCount(); ++level) {
        const Level* lv = m_engine.scene().levelAt(level);
        names.push_back(QString::fromStdString(lv ? lv->name : std::string{}));
    }
    return names;
}

// ------------------------------------------------------------------ queries

ViewGeometry SheetController::viewGeometry() const {
    ViewGeometry g;
    g.firstRow = m_geometryMap.value(QStringLiteral("firstRow")).toInt();
    g.rowCount = m_geometryMap.value(QStringLiteral("rowCount")).toInt();
    g.firstLevel = m_geometryMap.value(QStringLiteral("firstLevel")).toInt();
    g.levelCount = m_geometryMap.value(QStringLiteral("levelCount")).toInt();
    g.rowHeight = m_geometryMap.value(QStringLiteral("rowHeight")).toInt();
    g.levelWidth = m_geometryMap.value(QStringLiteral("levelWidth")).toInt();
    g.headerWidth = m_geometryMap.value(QStringLiteral("headerWidth")).toInt();
    return g;
}

void SheetController::setViewport(int firstRow, int rowCount_, int firstLevel,
                                  int levelCount_, int rowHeight, int levelWidth,
                                  int headerWidth) {
    m_geometryMap = QVariantMap{{QStringLiteral("firstRow"), std::max(0, firstRow)},
                                {QStringLiteral("rowCount"), std::max(1, rowCount_)},
                                {QStringLiteral("firstLevel"), std::max(0, firstLevel)},
                                {QStringLiteral("levelCount"), std::max(1, levelCount_)},
                                {QStringLiteral("rowHeight"), std::max(1, rowHeight)},
                                {QStringLiteral("levelWidth"), std::max(1, levelWidth)},
                                {QStringLiteral("headerWidth"), std::max(0, headerWidth)}};
}

QVariantList SheetController::rows(int firstRow, int rowCount_, int onionBefore,
                                   int onionAfter) const {
    ViewGeometry g = viewGeometry();
    g.firstRow = std::max(0, firstRow);
    g.rowCount = std::max(0, rowCount_);
    QVariantList list;
    const auto rowsView = visibleRows(m_engine.scene(), g, m_playback.frame,
                                      std::max(0, onionBefore), std::max(0, onionAfter));
    list.reserve(static_cast<int>(rowsView.size()));
    for (const RowView& row : rowsView) list.push_back(rowToMap(row));
    return list;
}

QVariantList SheetController::cells(int firstRow, int rowCount_, int firstLevel,
                                    int levelCount_, int onionBefore,
                                    int onionAfter) const {
    // Thumbnails are attached to the drawing's *first* frame only: a hold is the
    // same drawing, and repeating its preview down ten rows would say otherwise
    // (docs 22 §3).
    ViewGeometry g = viewGeometry();
    g.firstRow = std::max(0, firstRow);
    g.rowCount = std::max(0, rowCount_);
    g.firstLevel = std::max(0, firstLevel);
    g.levelCount = std::max(0, levelCount_);
    QVariantList list;
    const auto cellsView = visibleCells(m_engine.scene(), g, m_playback.frame,
                                        std::max(0, onionBefore), std::max(0, onionAfter));
    list.reserve(static_cast<int>(cellsView.size()));

    const koma::doc::Page* page =
        (m_document && m_pageId != 0) ? m_document->pageById(m_pageId) : nullptr;
    for (const CellView& cell : cellsView) {
        QVariantMap map = cellToMap(cell);
        map.insert(QStringLiteral("state"), QStringLiteral("blank"));
        map.insert(QStringLiteral("artworkPage"), 0u);
        map.insert(QStringLiteral("thumb"), QString());
        if (page != nullptr && page->scene && cell.drawing != 0) {
            const anim::Level* level = page->scene->levelAt(cell.level);
            const anim::Drawing* entry = level ? level->findDrawing(cell.drawing) : nullptr;
            const std::uint32_t artwork = page->artworkPageFor(cell.drawing);
            const bool held = cell.runStart != cell.row;
            // A hold is the *same drawing* on later frames: it carries the same
            // preview and the same identity, and only its state differs. Gating the
            // preview on "not held" (as this did) gave every frame of a hold an empty
            // cell, which is the one thing the paper preview exists to prevent.
            if (entry == nullptr) {
                map.insert(QStringLiteral("state"), QStringLiteral("missing"));
            } else if (artwork == 0) {
                map.insert(QStringLiteral("state"), QStringLiteral("undrawn"));
            } else if (const koma::doc::Page* artworkPage = m_document->pageById(artwork)) {
                const std::uint64_t revision = m_revision ? m_revision(artwork) : 0;
                map.insert(QStringLiteral("state"),
                           held ? QStringLiteral("held") : QStringLiteral("drawn"));
                map.insert(QStringLiteral("artworkPage"), artwork);
                const koma::canvas::ThumbnailImage* preview =
                    m_thumbnails.get(*m_document, *artworkPage, revision, kMaxThumbWidth,
                                     kMaxThumbHeight);
                if (preview != nullptr) {
                    const QString key = QStringLiteral("%1/%2").arg(artwork).arg(revision);
                    // The sink is keyed by the provider's *id* — the part after
                    // `image://koma-thumb/` — so the URL below and the published
                    // image cannot drift apart.
                    if (m_sink) m_sink(key, preview->width, preview->height, preview->rgba);
                    map.insert(QStringLiteral("thumb"),
                               QStringLiteral("image://koma-thumb/") + key);
                }
            }
        }
        list.push_back(map);
    }
    return list;
}

QVariantMap SheetController::hitTest(int x, int y) const {
    QVariantMap map;
    int row = 0;
    int level = 0;
    const ViewGeometry g = viewGeometry();
    // The view passes coordinates relative to the cell area; the header lives
    // left of it, so shift x by the header width before testing.
    const bool valid = koma::anim::hitTest(m_engine.scene(), g, x + g.headerWidth, y, row, level);
    map.insert(QStringLiteral("valid"), valid);
    if (valid) {
        map.insert(QStringLiteral("row"), row);
        map.insert(QStringLiteral("level"), level);
    }
    return map;
}

// ---------------------------------------------------------------- selection

void SheetController::selectCell(int row, int level) {
    const int rows = std::max(1, rowCount());
    const int levels = std::max(1, levelCount());
    const CellPos pos{std::clamp(row, 0, rows - 1), std::clamp(level, 0, levels - 1)};
    m_engine.selection().begin(pos);
    emit selectionChanged();
    const QVariantMap span{{QStringLiteral("firstRow"), pos.row},
                           {QStringLiteral("lastRow"), pos.row},
                           {QStringLiteral("needsFullReload"), false}};
    emit changed(span);
}

void SheetController::extendSelection(int row, int level) {
    const int rows = std::max(1, rowCount());
    const int levels = std::max(1, levelCount());
    const CellPos pos{std::clamp(row, 0, rows - 1), std::clamp(level, 0, levels - 1)};
    m_engine.selection().extendTo(pos);
    emit selectionChanged();
    const CellRange range = m_engine.selection().range();
    const QVariantMap span{{QStringLiteral("firstRow"), range.from.row},
                           {QStringLiteral("lastRow"), range.to.row},
                           {QStringLiteral("needsFullReload"), false}};
    emit changed(span);
}

void SheetController::selectRows(int firstRow, int lastRow) {
    const int rows = std::max(1, rowCount());
    const int begin = std::clamp(std::min(firstRow, lastRow), 0, rows - 1);
    const int end = std::clamp(std::max(firstRow, lastRow), 0, rows - 1);
    m_engine.selection().selectRows(begin, end, levelCount());
    emit selectionChanged();
    const QVariantMap span{{QStringLiteral("firstRow"), begin},
                           {QStringLiteral("lastRow"), end},
                           {QStringLiteral("needsFullReload"), false}};
    emit changed(span);
}

void SheetController::selectLevel(int level) {
    const int rows = std::max(1, rowCount());
    m_engine.selection().selectLevel(std::clamp(level, 0, std::max(0, levelCount() - 1)),
                                     rows);
    emit selectionChanged();
    const QVariantMap span{{QStringLiteral("firstRow"), 0},
                           {QStringLiteral("lastRow"), rows - 1},
                           {QStringLiteral("needsFullReload"), true}};
    emit changed(span);
}

QVariantMap SheetController::selection() const {
    const CellRange range = m_engine.selection().range();
    QVariantMap map;
    map.insert(QStringLiteral("row"), range.from.row);
    map.insert(QStringLiteral("level"), range.from.level);
    map.insert(QStringLiteral("width"), std::max(1, range.levelCount()));
    map.insert(QStringLiteral("height"), std::max(1, range.rowCount()));
    map.insert(QStringLiteral("empty"), !m_engine.selection().hasSelection);
    return map;
}

// -------------------------------------------------------------------- edits

void SheetController::clampSelection() {
    SelectionState& selection = m_engine.selection();
    if (!selection.hasSelection) return;
    const int rows = std::max(1, rowCount());
    const int levels = std::max(1, levelCount());
    auto clampPos = [&](CellPos& pos) {
        pos.row = std::clamp(pos.row, 0, rows - 1);
        pos.level = std::clamp(pos.level, 0, levels - 1);
    };
    clampPos(selection.anchor);
    clampPos(selection.active);
}

void SheetController::reportError(const QString& message) {
    m_lastError = message;
    emit errorOccurred(message);
}

bool SheetController::commit(const ChangeSet& changes, const QString& label) {
    if (changes.empty()) {
        reportError(label + QStringLiteral(": operation had no effect"));
        return false;
    }
    clampSelection();
    const ViewGeometry g = viewGeometry();
    const RowSpanView span = changedRows(changes, g.firstRow, g.rowCount);
    emit changed(QVariantMap{{QStringLiteral("firstRow"), span.firstRow},
                             {QStringLiteral("lastRow"), span.lastRow},
                             {QStringLiteral("needsFullReload"), span.needsFullReload}});
    emit documentChanged();
    m_lastError.clear();
    return true;
}

bool SheetController::commitEdit(
    const QString& label,
    const std::function<ChangeSet(Scene&, hist::Txn&)>& fn) {
    // Snapshot before the edit so the document history can record exactly what
    // changed: cells when values moved, the whole scene when a level appeared.
    std::optional<koma::doc::SheetEditRecorder> recorder;
    if (bound()) recorder.emplace(m_engine.scene());

    const ChangeSet changes = m_engine.edit(label.toStdString(), fn);
    if (changes.empty()) {
        reportError(label + QStringLiteral(": rejected (locked or out of range)"));
        return false;
    }
    if (bound() && m_history && recorder) {
        koma::doc::Edit edit = recorder->finish(m_engine.scene(), m_pageId, label.toStdString());
        if (edit.kind == koma::doc::EditKind::SheetCells && edit.cells.empty()) {
            // The operation ran but changed nothing that is stored: no entry, so
            // undo cannot become a no-op step the artist has to click through.
        } else {
            m_history->push(std::move(edit));
        }
    }
    return commit(changes, label);
}

bool SheetController::setCell(int row, int level, int drawingNumber) {
    if (drawingNumber == 0) return eraseSelection();
    const Level* lv = m_engine.scene().levelAt(level);
    if (!lv) {
        reportError(QStringLiteral("setCell: no such level"));
        return false;
    }
    const Drawing* drawing = lv->findDrawingByNumber(DrawingNumber{drawingNumber, {}});
    if (!drawing) {
        reportError(QStringLiteral("setCell: drawing %1 is not in level %2")
                        .arg(drawingNumber)
                        .arg(level));
        return false;
    }
    const DrawingId id = drawing->id;
    return commitEdit(QStringLiteral("Set Cell"), [&](Scene& scene, hist::Txn& txn) {
        return koma::anim::setCell(scene, txn, row, level,
                             Exposure::ref(static_cast<std::uint16_t>(level), id));
    });
}

bool SheetController::eraseSelection() {
    const CellRange range = m_engine.selection().range();
    return commitEdit(QStringLiteral("Erase"), [&](Scene& scene, hist::Txn& txn) {
        ChangeSet total;
        for (int level = range.from.level; level <= range.to.level; ++level) {
            const ChangeSet part = koma::anim::clearFrames(scene, txn, range.from.row, level,
                                                     range.rowCount());
            part.forEach([&](Change change) {
                if (change.kind == Change::Kind::CellsChanged)
                    total.addCells(change.level, change.rowBegin, change.rowEnd);
            });
        }
        return total;
    });
}

// --- exposure: one validated operation behind two doors (D-3) --------------

QVariantMap SheetController::holdAt(int row, int level) const {
    QVariantMap map;
    map.insert(QStringLiteral("valid"), false);
    map.insert(QStringLiteral("runStart"), row);
    map.insert(QStringLiteral("runLength"), 0);
    map.insert(QStringLiteral("number"), 0);
    const Level* column = m_engine.scene().levelAt(level);
    if (!column || row < 0) return map;
    const Exposure cell = column->cell(row);
    if (cell.empty()) return map;
    int first = row;
    while (first > 0 && column->cell(first - 1) == cell) --first;
    int last = row;
    while (column->cell(last + 1) == cell) ++last;
    const Drawing* drawing = column->findDrawing(cell.drawingId());
    map.insert(QStringLiteral("valid"), true);
    map.insert(QStringLiteral("runStart"), first);
    map.insert(QStringLiteral("runLength"), last - first + 1);
    map.insert(QStringLiteral("lastRow"), last);
    map.insert(QStringLiteral("number"), drawing ? drawing->number.value : 0);
    // The drawing the hold stands for — without this the view's `identityDrawing`
    // (which every frame exposing the same artwork is highlighted by) was always 0,
    // so selecting a drawing highlighted nothing.
    map.insert(QStringLiteral("drawing"), cell.drawingId());
    return map;
}

bool SheetController::extendExposure(int level, int row, int frames) {
    if (frames == 0) return false;
    const Level* column = m_engine.scene().levelAt(level);
    if (!column) {
        reportError(QStringLiteral("Extend exposure: no such column"));
        return false;
    }
    const QVariantMap hold = holdAt(row, level);
    if (!hold.value(QStringLiteral("valid")).toBool()) {
        reportError(QStringLiteral("Extend exposure: that frame is empty"));
        return false;
    }
    const int newEnd = hold.value(QStringLiteral("lastRow")).toInt() + frames;
    return extendTo(level, row, newEnd);
}

bool SheetController::extendTo(int level, int row, int newEndRow) {
    const Level* column = m_engine.scene().levelAt(level);
    if (!column) {
        reportError(QStringLiteral("Extend exposure: no such column"));
        return false;
    }
    const QVariantMap hold = holdAt(row, level);
    if (!hold.value(QStringLiteral("valid")).toBool()) {
        reportError(QStringLiteral("Extend exposure: that frame is empty"));
        return false;
    }
    const int first = hold.value(QStringLiteral("runStart")).toInt();
    const int last = hold.value(QStringLiteral("lastRow")).toInt();

    if (newEndRow > last) {
        // D-3: validate *before* writing. Refusing is the default; a ripple would
        // destroy someone else's timing without being asked.
        const Exposure cell = column->cell(row);
        for (int probe = last + 1; probe <= newEndRow; ++probe) {
            const Exposure& there = column->cell(probe);
            if (there.empty() || there == cell) continue;
            const Drawing* other = column->findDrawing(there.drawingId());
            reportError(QStringLiteral("Frame %1 holds drawing %2 — nothing was changed. "
                                       "Insert frames instead, or clear that frame first.")
                            .arg(probe + 1)
                            .arg(other ? other->number.value : 0));
            return false;
        }
    }

    // holdAt reports inclusive rows; extendHold takes an exclusive end. Passing
    // inclusive values here would stop the hold one frame short of the drag.
    const int target = std::max(first, newEndRow);
    return commitEdit(QStringLiteral("Extend exposure"), [&](Scene& scene, hist::Txn& txn) {
        return koma::anim::extendHold(scene, txn, level, first, last + 1, target + 1);
    });
}

bool SheetController::insertInsteadOfExtend(int level, int row, int frames) {
    if (frames <= 0) return false;
    const QVariantMap hold = holdAt(row, level);
    if (!hold.value(QStringLiteral("valid")).toBool()) {
        reportError(QStringLiteral("Insert frames: that frame is empty"));
        return false;
    }
    const int afterHold = hold.value(QStringLiteral("lastRow")).toInt() + 1;
    return insertFrames(level, afterHold, frames);
}

bool SheetController::addLevel(const QString& name) {
    const QString trimmed = name.trimmed();
    // Through ops::insertLevel, not scene.addLevel: the operation is what records the
    // undo primitive, so the engine's own stack and the document history both see a
    // single step. A level added behind the transaction's back would be un-undoable.
    return commitEdit(QStringLiteral("Add Column"), [&](Scene& scene, hist::Txn& txn) {
        Level level;
        level.name = trimmed.isEmpty()
                         ? QStringLiteral("Level %1").arg(scene.levelCount() + 1).toStdString()
                         : trimmed.toStdString();
        return koma::anim::insertLevel(scene, txn, scene.levelCount(), std::move(level));
    });
}

bool SheetController::removeLevel(int index) {
    const int count = levelCount();
    if (index < 0 || index >= count) {
        reportError(QStringLiteral("removeLevel: there is no column %1").arg(index + 1));
        return false;
    }
    if (count <= 1) {
        reportError(QStringLiteral("removeLevel: a sheet keeps at least one column"));
        return false;
    }
    const Level* level = m_engine.scene().levelAt(index);
    if (level == nullptr) {
        reportError(QStringLiteral("removeLevel: there is no column %1").arg(index + 1));
        return false;
    }
    if (level->lastDrawnRow() >= 0) {
        reportError(
            QStringLiteral("removeLevel: column %1 still holds drawings; clear it first")
                .arg(index + 1));
        return false;
    }
    return commitEdit(QStringLiteral("Remove Column"), [&](Scene& scene, hist::Txn& txn) {
        return koma::anim::removeLevel(scene, txn, index);
    });
}

bool SheetController::insertFrames(int level, int row, int count) {
    if (count <= 0) {
        reportError(QStringLiteral("insertFrames: count must be positive"));
        return false;
    }
    return commitEdit(QStringLiteral("Insert Frames"), [&](Scene& scene, hist::Txn& txn) {
        return koma::anim::insertFrames(scene, txn, row, level, count);
    });
}

bool SheetController::removeFrames(int level, int row, int count) {
    if (count <= 0) {
        reportError(QStringLiteral("removeFrames: count must be positive"));
        return false;
    }
    return commitEdit(QStringLiteral("Remove Frames"), [&](Scene& scene, hist::Txn& txn) {
        return koma::anim::removeFrames(scene, txn, row, level, count);
    });
}

bool SheetController::moveSelection(int toLevel, int toRow, bool insert) {
    const CellRange range = m_engine.selection().range();
    return commitEdit(QStringLiteral("Move Cells"), [&](Scene& scene, hist::Txn& txn) {
        ChangeSet total;
        for (int level = range.from.level; level <= range.to.level; ++level) {
            const ChangeSet part =
                koma::anim::moveCells(scene, txn, level, range.from.row, range.rowCount(),
                                std::clamp(toLevel, 0, std::max(0, levelCount() - 1)),
                                toRow, insert);
            part.forEach([&](Change change) { total.add(change); });
        }
        return total;
    });
}

bool SheetController::copySelection() {
    m_clipboard = koma::anim::copy(m_engine.scene(), m_engine.selection().range());
    if (m_clipboard.empty()) {
        reportError(QStringLiteral("copySelection: nothing to copy"));
        return false;
    }
    m_lastError.clear();
    return true;
}

bool SheetController::cutSelection() {
    if (!copySelection()) return false;
    return eraseSelection();
}

bool SheetController::paste(int level, int row, int mode) {
    if (m_clipboard.empty()) {
        reportError(QStringLiteral("paste: clipboard is empty"));
        return false;
    }
    const PasteMode pasteMode = mode == 1 ? PasteMode::Overwrite
                                : mode == 2 ? PasteMode::NumbersOnly
                                            : PasteMode::Insert;
    return commitEdit(QStringLiteral("Paste"), [&](Scene& scene, hist::Txn& txn) {
        return koma::anim::paste(scene, txn, level, row, m_clipboard, pasteMode);
    });
}

bool SheetController::applyPattern(const QString& name, int arg, int arg2) {
    const CellRange range = m_engine.selection().range();
    return commitEdit(name, [&](Scene& scene, hist::Txn& txn) {
        if (name == QStringLiteral("reverse")) return koma::anim::reverse(scene, txn, range);
        if (name == QStringLiteral("swing")) return koma::anim::swing(scene, txn, range);
        if (name == QStringLiteral("step")) return koma::anim::step(scene, txn, range, arg);
        if (name == QStringLiteral("each")) return koma::anim::each(scene, txn, range, arg);
        if (name == QStringLiteral("rollup")) return koma::anim::rollUp(scene, txn, range);
        if (name == QStringLiteral("rolldown")) return koma::anim::rollDown(scene, txn, range);
        if (name == QStringLiteral("resetstep")) return koma::anim::resetStep(scene, txn, range);
        if (name == QStringLiteral("reframe"))
            return koma::anim::reframe(scene, txn, range, arg, arg2);
        if (name == QStringLiteral("timestretch"))
            return koma::anim::timeStretch(scene, txn, range, arg);
        if (name == QStringLiteral("autoexpose"))
            return koma::anim::autoExpose(scene, txn, range);
        if (name == QStringLiteral("increasestep"))
            return koma::anim::increaseStep(scene, txn, range);
        if (name == QStringLiteral("decreasestep"))
            return koma::anim::decreaseStep(scene, txn, range);
        return ChangeSet{};
    });
}

bool SheetController::undo() {
    if (bound()) {
        if (!m_history || !m_document || !m_history->undo(*m_document)) {
            reportError(m_history ? QString::fromStdString(m_history->lastApplyError())
                                  : QStringLiteral("undo: nothing to undo"));
            return false;
        }
        rebindKeepingSelection();
        emit changed(QVariantMap{{QStringLiteral("firstRow"), 0},
                                 {QStringLiteral("lastRow"), std::max(0, rowCount() - 1)},
                                 {QStringLiteral("needsFullReload"), true}});
        emit documentChanged();
        emit selectionChanged();
        m_lastError.clear();
        return true;
    }
    const ChangeSet changes = m_engine.undo();
    if (changes.empty()) {
        reportError(QStringLiteral("undo: nothing to undo"));
        return false;
    }
    m_playback.frame = std::clamp(m_playback.frame, 0, std::max(0, rowCount() - 1));
    clampSelection();
    emit changed(QVariantMap{{QStringLiteral("firstRow"), 0},
                             {QStringLiteral("lastRow"), std::max(0, rowCount() - 1)},
                             {QStringLiteral("needsFullReload"), true}});
    emit documentChanged();
    emit selectionChanged();
    m_lastError.clear();
    return true;
}

bool SheetController::redo() {
    if (bound()) {
        if (!m_history || !m_document || !m_history->redo(*m_document)) {
            reportError(m_history ? QString::fromStdString(m_history->lastApplyError())
                                  : QStringLiteral("redo: nothing to redo"));
            return false;
        }
        rebindKeepingSelection();
        emit changed(QVariantMap{{QStringLiteral("firstRow"), 0},
                                 {QStringLiteral("lastRow"), std::max(0, rowCount() - 1)},
                                 {QStringLiteral("needsFullReload"), true}});
        emit documentChanged();
        emit selectionChanged();
        m_lastError.clear();
        return true;
    }
    const ChangeSet changes = m_engine.redo();
    if (changes.empty()) {
        reportError(QStringLiteral("redo: nothing to redo"));
        return false;
    }
    m_playback.frame = std::clamp(m_playback.frame, 0, std::max(0, rowCount() - 1));
    clampSelection();
    emit changed(QVariantMap{{QStringLiteral("firstRow"), 0},
                             {QStringLiteral("lastRow"), std::max(0, rowCount() - 1)},
                             {QStringLiteral("needsFullReload"), true}});
    emit documentChanged();
    m_lastError.clear();
    return true;
}

// ----------------------------------------------------------------- playback

void SheetController::refreshPlayRange() {
    m_playback.rangeStart = 0;
    m_playback.rangeEnd = std::max(0, rowCount() - 1);
    m_playback.frame = std::clamp(m_playback.frame, m_playback.rangeStart,
                                  m_playback.rangeEnd);
}

void SheetController::setPlayRange(int first, int last) {
    const int rows = std::max(1, rowCount());
    m_playback.rangeStart = std::clamp(std::min(first, last), 0, rows - 1);
    m_playback.rangeEnd = std::clamp(std::max(first, last), 0, rows - 1);
}

void SheetController::stepFrame(int delta) {
    setFrame(m_playback.frame + delta);
}

// --- animation → artwork ------------------------------------------------

SheetController::Spot SheetController::selectionSpot() const {
    Spot spot;
    if (!m_document || m_pageId == 0) return spot;
    const anim::SelectionState& selection = m_engine.selection();
    if (selection.empty()) return spot;
    const anim::CellRange range = selection.range();
    spot.valid = true;
    spot.row = range.from.row;
    spot.level = range.from.level;
    return spot;
}

QVariantMap SheetController::selectedDrawing() const {
    QVariantMap map;
    map.insert(QStringLiteral("valid"), false);
    map.insert(QStringLiteral("state"), QStringLiteral("unbound"));
    map.insert(QStringLiteral("label"), QString());

    const koma::doc::Page* page =
        (m_document && m_pageId != 0) ? m_document->pageById(m_pageId) : nullptr;
    if (page == nullptr || !page->scene) return map;
    const Spot spot = selectionSpot();
    if (!spot.valid) return map;
    const anim::Level* level = page->scene->levelAt(spot.level);
    if (level == nullptr) return map;

    map.insert(QStringLiteral("valid"), true);
    map.insert(QStringLiteral("row"), spot.row);
    map.insert(QStringLiteral("level"), spot.level);
    map.insert(QStringLiteral("state"), QStringLiteral("blank"));
    map.insert(QStringLiteral("artworkPage"), 0u);
    map.insert(QStringLiteral("number"), QString());

    const anim::Exposure exposure = level->cell(spot.row);
    if (exposure.empty()) return map;  // blank: no drawing, and that is the answer

    const DrawingId drawing = exposure.drawingId();
    map.insert(QStringLiteral("drawing"), static_cast<uint>(drawing));
    const anim::Drawing* entry = level->findDrawing(drawing);
    if (entry == nullptr) {
        map.insert(QStringLiteral("state"), QStringLiteral("missing"));
        map.insert(QStringLiteral("label"),
                   tr("Missing drawing %1").arg(static_cast<uint>(drawing)));
        return map;
    }
    const std::uint32_t artwork = page->artworkPageFor(drawing);
    map.insert(QStringLiteral("artworkPage"), artwork);
    const QString number = QString::fromStdString(entry->number.str());
    map.insert(QStringLiteral("number"), number);
    // A held frame is the same drawing as the row above it: same artwork, and the
    // caller is told so rather than being handed a different page.
    const anim::Exposure above = level->cell(spot.row - 1);
    const bool held = spot.row > 0 && !above.empty() && above.drawingId() == drawing;
    if (artwork == 0) {
        map.insert(QStringLiteral("state"), QStringLiteral("undrawn"));
        map.insert(QStringLiteral("label"), tr("Drawing %1 has no artwork yet").arg(number));
    } else {
        map.insert(QStringLiteral("state"),
                   held ? QStringLiteral("held") : QStringLiteral("drawn"));
        map.insert(QStringLiteral("label"), tr("Drawing %1").arg(number));
    }
    return map;
}

void SheetController::rememberSheetPosition() {
    const Spot spot = selectionSpot();
    if (!spot.valid) {
        m_hasRemembered = false;
        return;
    }
    m_hasRemembered = true;
    m_rememberRow = spot.row;
    m_rememberLevel = spot.level;
    m_rememberFrame = m_playback.frame;
    m_rememberPlaying = playing();
    const QVariant firstRow = m_geometryMap.value(QStringLiteral("firstRow"));
    m_rememberFirstRow = firstRow.isValid() ? firstRow.toInt() : 0;
}

bool SheetController::returnToRememberedPosition() {
    if (!m_hasRemembered) return false;
    const int rows = std::max(1, rowCount());
    const int levels = std::max(1, levelCount());
    // Frame first: `setFrame` moves the caret's active row, and the selection must
    // be the one that was remembered when the artist left the sheet.
    setFrame(std::clamp(m_rememberFrame, 0, std::max(0, rows - 1)));
    m_engine.selection().begin(CellPos{std::clamp(m_rememberRow, 0, rows - 1),
                                       std::clamp(m_rememberLevel, 0, levels - 1)});
    emit selectionChanged();
    emit changed(QVariantMap{{QStringLiteral("firstRow"), 0},
                             {QStringLiteral("lastRow"), rows - 1},
                             {QStringLiteral("needsFullReload"), true}});
    emit scrollToRow(std::max(0, m_rememberFirstRow));
    if (m_rememberPlaying && !playing()) togglePlayback();
    return true;
}

bool SheetController::selectPreviousDrawing() { return selectAdjacentDrawing(-1); }

bool SheetController::selectNextDrawing() { return selectAdjacentDrawing(1); }

bool SheetController::selectAdjacentDrawing(int direction) {
    const koma::doc::Page* page =
        (m_document && m_pageId != 0) ? m_document->pageById(m_pageId) : nullptr;
    if (page == nullptr || !page->scene) return false;
    const Spot spot = selectionSpot();
    if (!spot.valid) return false;
    const anim::Level* level = page->scene->levelAt(spot.level);
    if (level == nullptr) return false;

    const DrawingId current = level->cell(spot.row).drawingId();
    int row = spot.row + direction;
    while (row >= 0 && row < level->rowCount()) {
        const DrawingId drawing = level->cell(row).drawingId();
        // Skip blanks (no drawing) and the current drawing's own held frames: a
        // hold is not another drawing.
        if (drawing != 0 && drawing != current) {
            m_engine.selection().begin(CellPos{row, spot.level});
            if (row != m_playback.frame) setFrame(row);
            emit selectionChanged();
            emit changed(QVariantMap{{QStringLiteral("firstRow"), std::min(spot.row, row)},
                                     {QStringLiteral("lastRow"), std::max(spot.row, row)},
                                     {QStringLiteral("needsFullReload"), false}});
            emit scrollToRow(row);
            return true;
        }
        row += direction;
    }
    return false;
}

int SheetController::copySelectedDrawing() {
    if (!m_document || !m_history || m_pageId == 0) return 0;
    const int pageIndex = m_document->pageIndexById(m_pageId);
    const Spot spot = selectionSpot();
    if (pageIndex < 0 || !spot.valid) {
        reportError(tr("Select a cell that exposes a drawing to copy"));
        return 0;
    }
    const koma::doc::Page* page = m_document->pageAt(pageIndex);
    const DrawingId copied = koma::doc::ops::copyDrawing(*m_document, *m_history, pageIndex,
                                                         spot.row, spot.level, page->width,
                                                         page->height);
    if (copied == 0) {
        reportError(tr("That cell exposes no drawing to copy"));
        return 0;
    }
    // The copy inserted a page, so the engine's scene pointer may have moved.
    reloadEverything();
    const koma::doc::Page* sheetPage = m_document->pageById(m_pageId);
    const anim::Level* level = sheetPage && sheetPage->scene ? sheetPage->scene->levelAt(spot.level)
                                                             : nullptr;
    const anim::Drawing* entry = level ? level->findDrawing(copied) : nullptr;
    return entry ? entry->number.value : 0;
}

QVariantList SheetController::drawingChoices() const {
    QVariantList list;
    if (!m_document || m_pageId == 0) return list;
    const koma::doc::Page* page = m_document->pageById(m_pageId);
    if (page == nullptr || !page->scene) return list;
    const Spot spot = selectionSpot();
    const int level = spot.valid ? spot.level : 0;
    const anim::Level* column = page->scene->levelAt(level);
    if (column == nullptr) return list;
    const anim::Exposure current = spot.valid ? column->cell(spot.row) : anim::Exposure::blank();
    const DrawingId exposed = current.empty() ? 0 : current.drawingId();
    for (const anim::Drawing& drawing : column->drawings) {
        const std::uint32_t artwork = page->artworkPageFor(drawing.id);
        QVariantMap entry;
        entry.insert(QStringLiteral("number"), drawing.number.value);
        entry.insert(QStringLiteral("id"), static_cast<uint>(drawing.id));
        entry.insert(QStringLiteral("artworkPage"), artwork);
        entry.insert(QStringLiteral("exposed"), exposed != 0 && exposed == drawing.id);
        // The label says whether the drawing has artwork at all: assigning a
        // drawing that was never drawn is allowed (the cell then reads "undrawn"),
        // but it must not look like the others.
        entry.insert(QStringLiteral("label"),
                     artwork != 0
                         ? QString::fromStdString(drawing.number.str())
                         : tr("%1 (no artwork)").arg(QString::fromStdString(drawing.number.str())));
        list.push_back(entry);
    }
    return list;
}

bool SheetController::assignSelectedDrawing(int number) {
    if (!m_document || !m_history || m_pageId == 0) {
        reportError(tr("Open the X-sheet of a document before assigning drawings"));
        return false;
    }
    const Spot spot = selectionSpot();
    if (!spot.valid) {
        reportError(tr("Select a cell to assign a drawing to"));
        return false;
    }
    const int pageIndex = m_document->pageIndexById(m_pageId);
    const koma::doc::Page* page = pageIndex >= 0 ? m_document->pageAt(pageIndex) : nullptr;
    const anim::Level* column = page && page->scene ? page->scene->levelAt(spot.level) : nullptr;
    if (column == nullptr) {
        reportError(tr("This cell has no column to assign a drawing from"));
        return false;
    }
    const anim::Drawing* drawing =
        column->findDrawingByNumber(anim::DrawingNumber{number, {}});
    if (drawing == nullptr) {
        reportError(tr("Drawing %1 is not registered in column %2")
                        .arg(number)
                        .arg(spot.level + 1));
        return false;
    }
    const DrawingId id = drawing->id;  // the edit below moves the registry
    const anim::Exposure current = column->cell(spot.row);
    if (!current.empty() && current.drawingId() == id) {
        reportError(tr("Drawing %1 is already in this cell").arg(number));
        return false;
    }
    // Assignment is one cell edit on the artist's own undo stack. It creates no
    // page, copies no pixels and touches no animation link: the drawing being
    // assigned keeps its own artwork wherever else it is exposed.
    if (!commitEdit(tr("Assign drawing %1").arg(number),
                    [&](anim::Scene& scene, anim::hist::Txn& txn) {
                        return koma::anim::setCell(
                            scene, txn, spot.row, spot.level,
                            anim::Exposure::ref(static_cast<std::uint16_t>(spot.level), id));
                    })) {
        return false;
    }
    // The selection is the cell that now exposes the drawing: the view must
    // re-read it, so it can show the assigned number and preview at once.
    emit selectionChanged();
    return true;
}

bool SheetController::renumberSelectedDrawing(int number) {
    if (!m_document || !m_history || m_pageId == 0) return false;
    const int pageIndex = m_document->pageIndexById(m_pageId);
    const Spot spot = selectionSpot();
    if (pageIndex < 0 || !spot.valid) {
        reportError(tr("Select a drawing to renumber"));
        return false;
    }
    if (number <= 0) {
        reportError(tr("A drawing number is a positive whole number"));
        return false;
    }
    const koma::doc::Page* page = m_document->pageAt(pageIndex);
    const anim::Level* level = page && page->scene ? page->scene->levelAt(spot.level) : nullptr;
    if (level == nullptr) return false;
    const DrawingId drawing = level->cell(spot.row).drawingId();
    if (drawing == 0) {
        reportError(tr("That cell exposes no drawing"));
        return false;
    }
    const anim::DrawingNumber wanted{number, {}};
    if (!koma::doc::ops::drawingNumberAvailable(*level, drawing, wanted)) {
        reportError(tr("Drawing %1 already exists in this column").arg(number));
        return false;
    }
    if (!koma::doc::ops::renumberDrawing(*m_document, *m_history, pageIndex, spot.level, drawing,
                                         wanted)) {
        reportError(tr("The drawing could not be renumbered"));
        return false;
    }
    reloadEverything();
    return true;
}

void SheetController::restoreSpot(const Spot& spot, int frame) {
    if (m_document == nullptr || !spot.valid) return;
    const int rows = std::max(1, rowCount());
    const int levels = std::max(1, levelCount());
    m_playback.frame = std::clamp(frame, 0, std::max(0, rows - 1));
    m_engine.selection().begin(CellPos{std::clamp(spot.row, 0, rows - 1),
                                       std::clamp(spot.level, 0, levels - 1)});
    emit selectionChanged();
    emit frameChanged(m_playback.frame);
}

void SheetController::rebindKeepingSelection() {
    // `resync` re-binds the engine, and binding clears the selection and the
    // playback state. On the same page that is view state the artist chose, so an
    // edit, an undo or a redo hands it back instead of taking it away.
    const Spot spot = selectionSpot();
    const int frame = m_playback.frame;
    resync();
    restoreSpot(spot, frame);
}

void SheetController::reloadEverything() { rebindKeepingSelection(); }


int SheetController::fps() const {
    const Rational& rate = m_engine.scene().fps;
    if (rate.denominator > 0)
        return std::max(1, rate.numerator / rate.denominator);
    return 24;
}

void SheetController::togglePlayback() {
    if (m_playTimer.isActive()) {
        stopPlayback();
return;
    }
    if (rowCount() <= 0) {
        reportError(QStringLiteral("playback: the document is empty"));
        return;
    }
    const double ms = frameDurationMs(m_engine.scene());
    m_playTimer.setInterval(std::max(1, static_cast<int>(ms > 0 ? ms : 42.0)));
    m_playTimer.start();
    emit playingChanged();
}

void SheetController::stopPlayback() {
    if (!m_playTimer.isActive()) return;
    m_playTimer.stop();
    emit playingChanged();
}

void SheetController::onPlaybackTick() {
    const int next = advanceFrame(m_engine.scene(), m_playback, m_playback.frame);
    setFrame(next);
}

}  // namespace koma::ui
