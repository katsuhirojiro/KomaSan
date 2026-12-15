// Koma-San — canvas controller implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas_controller.h"

#include <QDir>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

namespace {
//! Where the project browser's recent list lives. One key, one place: the reader
//! (the constructor), the writer (rememberRecentProject) and the clear action all
//! use it, so they cannot drift apart.
constexpr char kRecentKey[] = "shell/recentProjects";
constexpr int kRecentLimit = 8;
}  // namespace

#include <QDebug>
#include <QDateTime>
#include <QDir>
#include <QStandardPaths>

#include "animation/xsheet/serialise.h"
#include "doc/koma_file.h"
#include "doc/layer_ops.h"

#include <QFileInfo>
#include <QImage>
#include <QMutexLocker>

#include <cstring>
#include <algorithm>
#include <cmath>

namespace koma::ui {
namespace {

//! Finite numbers only, at every door a touch or a QML binding can knock on.
//!
//! `std::clamp` does not reject NaN: both of its comparisons are false, so it returns
//! the NaN it was handed. A NaN radius then reaches the rasteriser, where `ceil(NaN)`
//! cast to int is undefined — the dab's rectangle becomes arbitrary and one dab turns
//! into a page-sized loop or a write outside the image. Infinities are refused for the
//! same reason: a divide by one gives zero, and a multiply gives infinity again.
bool isFiniteNumber(qreal value) { return std::isfinite(static_cast<double>(value)); }

QString errorText(const std::string& text) { return QString::fromStdString(text); }

}  // namespace

// ---------------------------------------------------------------- layer model

LayerListModel::LayerListModel(CanvasController* controller)
    : QAbstractListModel(controller), m_controller(controller) {}

int LayerListModel::rowCount(const QModelIndex& parent) const {
    if (parent.isValid()) return 0;
    const koma::doc::Page* page = m_controller ? m_controller->document().pageAt(
                                                    m_controller->pageIndex())
                                              : nullptr;
    return page ? page->layerCount() : 0;
}

QVariant LayerListModel::data(const QModelIndex& index, int role) const {
    const koma::doc::Page* page = m_controller->document().pageAt(m_controller->pageIndex());
    if (!page || !index.isValid()) return {};
    // The panel shows the top layer first: painting order is bottom-to-top, but
    // an artist reads a stack from the top down.
    const int row = page->layerCount() - 1 - index.row();
    if (row < 0 || row >= page->layerCount()) return {};
    const koma::doc::Layer& layer = page->layers[static_cast<std::size_t>(row)];
    switch (role) {
    case NameRole:
        return QString::fromStdString(layer.name);
    case KindRole:
        return static_cast<int>(layer.kind);
    case VisibleRole:
        return layer.visible;
    case LockedRole:
        return layer.locked;
    case OpacityRole:
        return layer.opacity;
    case ActiveRole: {
        const koma::doc::Layer* active = m_controller->activeLayer();
        return active != nullptr && layer.id == active->id;
    }
    case LayerIdRole:
        return static_cast<uint>(layer.id);
    default:
        return {};
    }
}

QHash<int, QByteArray> LayerListModel::roleNames() const {
    // Prefixed on purpose: a delegate that declares `required property bool
    // visible` or `real opacity` shadows QQuickItem's FINAL properties and QML
    // refuses to load the file at all.
    return {{NameRole, "layerName"},       {KindRole, "layerKind"},
            {VisibleRole, "layerVisible"}, {LockedRole, "layerLocked"},
            {OpacityRole, "layerOpacity"}, {ActiveRole, "layerActive"},
            {LayerIdRole, "layerId"}};
}

void LayerListModel::refresh() {
    beginResetModel();
    endResetModel();
}

// ------------------------------------------------------------------ controller

CanvasController::CanvasController(QObject* parent)
    : QObject(parent), m_layerModel(this) {
    m_clock.start();
    // The project browser's list is the only thing this class reads from disk at
    // startup, and it reads it here so the first frame of the browser is complete.
    {
        QSettings settings;
        m_recent = settings.value(QLatin1String(kRecentKey)).toList();
    }
    // Every edit reports itself through `historyChanged`, including the ones that
    // do not rebuild the layer list (a stroke, a shape, a vector move). The dirty
    // dot is derived from that one signal instead of from nine call sites.
    connect(this, &CanvasController::historyChanged, this, [this]() {
        // Undo can remove the very page the canvas is showing: undoing the creation
        // of a drawing removes its artwork page. The view must never point at a page
        // that no longer exists, so clamp here — after the history has applied, and
        // before anything reads `activePage()` again.
        if (m_pageIndex >= m_document.pageCount()) {
            m_pageIndex = std::max(0, m_document.pageCount() - 1);
            const koma::doc::Page* page = m_document.pageAt(m_pageIndex);
            m_activeLayerId = (page && !page->layers.empty()) ? page->layers.back().id : 0;
            m_layerModel.refresh();
            emit documentChanged();
            emit layersChanged();
            emit cameraChanged();
        }
        const bool nowDirty = dirty();
        if (nowDirty == m_lastDirty) return;
        m_lastDirty = nowDirty;
        emit dirtyChanged();
    });
    // The recovery journal rides the same signal: every committed edit already
    // announces itself, so the snapshot cannot drift away from the document. It is
    // skipped while the document is clean (nothing to protect) and throttled while
    // the artist is drawing.
    connect(this, &CanvasController::historyChanged, this,
            [this]() { captureRecoveryIfDue(); });
    // One spec per tool, in the UI's canonical order. The pencil starts at 6 px
    // because that is the size the workspace has always opened with; the other
    // tools keep their preset radius, which is what makes them recognisable.
    m_specs.reserve(static_cast<std::size_t>(koma::paint::brushCount()));
    for (int i = 0; i < koma::paint::brushCount(); ++i) {
        koma::paint::BrushSpec spec = koma::paint::brushSpec(koma::paint::brushAt(i));
        if (spec.id == koma::paint::BrushId::Pencil) spec.radiusPx = 6.0f;
        m_specs.push_back(spec);
    }
    newIllustration(1600, 1200);
}

CanvasController::~CanvasController() = default;

// --- document ---------------------------------------------------------------

bool CanvasController::newIllustration(int width, int height, int dpi) {
    if (width <= 0 || height <= 0) {
        reportError(tr("A page needs a positive size"));
        return false;
    }
    QMutexLocker lock(&m_mutex);
    m_stroke.reset();
    m_recorder.reset();
    m_document = koma::doc::Document{};
    m_document.metadata.title = "Untitled";
    m_document.kind = koma::doc::DocumentKind::Illustration;
    m_document.addPage(width, height, "Page 1");
    if (koma::doc::Page* page = m_document.pageAt(0)) page->dpi = std::clamp(dpi, 1, 2400);
    m_history.clear();
    m_history.markClean();
    m_cache.clear();
    m_pageIndex = 0;
    m_activeLayerId = m_document.pageAt(0)->layers.front().id;
    m_camera.setZoom(1.0f);
    fitCamera();
    m_history.markClean();
    lock.unlock();
    m_layerModel.refresh();
    emit documentChanged();
    emit layersChanged();
    emit cameraChanged();
    emit historyChanged();
    emit dirtyChanged();
    return true;
}

bool CanvasController::newStoryboard(int pages, int width, int height, int dpi) {
    if (pages < 1 || width <= 0 || height <= 0) {
        reportError(tr("A storyboard needs at least one page"));
        return false;
    }
    QMutexLocker lock(&m_mutex);
    m_stroke.reset();
    m_recorder.reset();
    m_document = koma::doc::Document{};
    m_document.metadata.title = "Storyboard";
    // A blank storyboard has no imported reference yet, so there is no template
    // layer to add; pages are independent from the start (docs 18 §1).
    m_document.pages.clear();
    for (int i = 0; i < pages; ++i) {
        m_document.addPage(width, height, "Page " + std::to_string(i + 1));
        if (koma::doc::Page* page = m_document.pageAt(i))
            page->dpi = std::clamp(dpi, 1, 2400);
    }
    m_document.kind = koma::doc::DocumentKind::Storyboard;
    m_history.clear();
    m_history.markClean();
    m_cache.clear();
    m_pageIndex = 0;
    m_activeLayerId = m_document.pageAt(0)->layers.front().id;
    fitCamera();
    lock.unlock();
    m_layerModel.refresh();
    emit documentChanged();
    emit layersChanged();
    emit cameraChanged();
    emit historyChanged();
    return true;
}

// ---------------------------------------------------------------------------
// Project creation (the New Project assistant) and the shell's queries.
//
// Three project types, one document model: an illustration is one page, a
// storyboard is N pages of the same kind, an animation is one page that carries
// an X-sheet. Nothing here invents a second document type; the assistant only
// chooses how many pages to make and whether the first one is animated.
// ---------------------------------------------------------------------------

bool CanvasController::newAnimationProject(int width, int height, int fps, int frames,
                                           int dpi) {
    if (width <= 0 || height <= 0) {
        reportError(tr("A page needs a positive size"));
        return false;
    }
    const int clampedFps = std::clamp(fps, 1, 60);
    const int clampedFrames = std::clamp(frames, 2, 10000);
    // Build it as an illustration first (that is the same page the canvas draws
    // on), then give that page its sheet. No history entry is pushed: a new
    // project has nothing to undo yet, and "undo" must not be able to leave an
    // animation project without the sheet it was created with.
    if (!newIllustration(width, height, dpi)) return false;
    {
        QMutexLocker lock(&m_mutex);
        if (!m_document.enableAnimation(0)) {
            lock.unlock();
            reportError(tr("This page could not take an X-sheet"));
            return false;
        }
        koma::doc::Page* page = m_document.pageAt(0);
        if (page && page->scene) {
            page->scene->fps = koma::anim::Rational{clampedFps, 1};
            for (koma::anim::Level& level : page->scene->levels) {
                level.sheet.assign(static_cast<std::size_t>(clampedFrames),
                                   koma::anim::Exposure::blank());
            }
        }
        m_document.kind = koma::doc::DocumentKind::Animation;
        m_frame = 0;
        m_history.markClean();
        lock.unlock();
    }
    emit documentChanged();
    emit frameChanged();
    emit historyChanged();
    emit dirtyChanged();
    return true;
}

// ---------------------------------------------------------------------------
// New project: every setting the sheet offers, applied to one document.
// ---------------------------------------------------------------------------

namespace {

//! The named layer templates the New project sheet offers. The names are the
//! artist's: "Rough and ink" is a stack, not a mode.
QStringList layerTemplateNames(const QString& templateName, int count)
{
    const int wanted = std::max(1, count);
    QStringList names;
    if (templateName == QLatin1String("Line art")) {
        names << QStringLiteral("Line art");
    } else if (templateName == QLatin1String("Rough and ink")) {
        names << QStringLiteral("Ink") << QStringLiteral("Rough");
    } else if (templateName == QLatin1String("Colour and line")) {
        names << QStringLiteral("Colour") << QStringLiteral("Line art");
    }
    if (names.isEmpty()) names << QStringLiteral("Layer 1");
    while (names.size() < wanted)
        names << QStringLiteral("Layer %1").arg(names.size() + 1);
    while (names.size() > wanted) names.removeLast();
    return names;
}

}  // namespace

bool CanvasController::createProject(const QVariantMap& settings) {
    const int type = settings.value(QStringLiteral("type"), 0).toInt();
    const int width = std::max(8, settings.value(QStringLiteral("width"), 1600).toInt());
    const int height = std::max(8, settings.value(QStringLiteral("height"), 1200).toInt());
    const int dpi = std::clamp(settings.value(QStringLiteral("dpi"), 72).toInt(), 1, 2400);
    const int pages = std::max(1, settings.value(QStringLiteral("pages"), 1).toInt());
    const int frameCount = std::clamp(settings.value(QStringLiteral("frames"), 24).toInt(),
                                      2, 10000);
    const int fps = std::clamp(settings.value(QStringLiteral("fps"), 12).toInt(), 1, 60);
    const int levels = std::clamp(settings.value(QStringLiteral("levels"), 1).toInt(), 1, 8);
    const QString title = settings.value(QStringLiteral("title")).toString().trimmed();
    const QString templatePath = settings.value(QStringLiteral("template")).toString();

    bool ok = false;
    if (type == 1) {
        // A multi-page project is one document of N independent pages. A template
        // image is stored once and linked from a locked layer on *every* page, so
        // the pages are not copies of anything (docs 18 §1, design 16).
        if (!templatePath.isEmpty())
            ok = importStoryboardTemplate(templatePath, pages, width, height, dpi);
        else
            ok = newStoryboard(pages, width, height, dpi);
    } else if (type == 2) {
        ok = newAnimationProject(width, height, fps, frameCount, dpi);
        if (ok) {
            QMutexLocker lock(&m_mutex);
            if (koma::doc::Page* page = m_document.pageAt(0); page && page->scene) {
                // The requested column count: the sheet owns one column per level,
                // and a film is not drawn in a single column.
                while (static_cast<int>(page->scene->levels.size()) < levels) {
                    koma::anim::Level level;
                    level.id = page->scene->allocateLevelId();
                    level.name = std::string(1, static_cast<char>('A'
                                         + static_cast<int>(page->scene->levels.size())));
                    level.kind = koma::anim::LevelKind::Drawing;
                    page->scene->levels.push_back(std::move(level));
                }
                for (koma::anim::Level& level : page->scene->levels) {
                    if (level.sheet.size() != static_cast<std::size_t>(frameCount)) {
                        level.sheet.assign(static_cast<std::size_t>(frameCount),
                                           koma::anim::Exposure::blank());
                    }
                }
            }
        }
    } else {
        ok = newIllustration(width, height, dpi);
    }
    if (!ok) return false;

    // Title and layer template are document facts, applied once, before any edit:
    // no history entry exists yet, so undoing cannot unpick the project it was
    // created with.
    {
        QMutexLocker lock(&m_mutex);
        if (!title.isEmpty()) m_document.metadata.title = title.toStdString();
    }
    const QStringList layerNames = layerTemplateNames(
        settings.value(QStringLiteral("layerTemplate")).toString(),
        std::clamp(settings.value(QStringLiteral("layers"), 1).toInt(), 1, 16));
    {
        QMutexLocker lock(&m_mutex);
        for (int index = 0; index < m_document.pageCount(); ++index) {
            koma::doc::Page* page = m_document.pageAt(index);
            if (page == nullptr) continue;
            // Rename the drawing stack the page already has onto the template's
            // names, then add what is missing. A reference image is not part of the
            // drawing stack: it keeps its own name and its link to the one asset, so
            // a renamed template can never look like a copy of it.
            int drawingLayers = 0;
            for (koma::doc::Layer& layer : page->layers) {
                if (layer.kind == koma::doc::LayerKind::Template) continue;
                if (drawingLayers < layerNames.size())
                    layer.name = layerNames.at(drawingLayers).toStdString();
                ++drawingLayers;
            }
            for (int i = drawingLayers; i < layerNames.size(); ++i) {
                m_document.addLayer(index, koma::doc::LayerKind::Raster,
                                    layerNames.at(i).toStdString());
            }
        }
        if (const koma::doc::Page* active = m_document.pageAt(m_pageIndex);
                active != nullptr && !active->layers.empty()) {
            m_activeLayerId = active->layers.front().id;
        }
    }
    ++m_previewRevision;
    m_pageThumbs.clear();
    m_layerModel.refresh();
    emit documentChanged();
    emit layersChanged();
    emit historyChanged();
    emit dirtyChanged();
    return true;
}

QString CanvasController::pageThumbUrl(int pageIndex) const {
    // Read on the GUI thread, from the document, exactly like projectSummary: the
    // document is not shared with the render thread, and the provider is the only
    // place pixels cross over.
    const koma::doc::Page* page = m_document.pageAt(pageIndex);
    if (page == nullptr || page->width <= 0 || page->height <= 0) return QString();
    const std::uint64_t revision = pageArtworkRevision(page->id);
    const koma::canvas::ThumbnailImage* preview =
        m_pageThumbs.get(m_document, *page, revision, 320, 200);
    if (preview == nullptr) return QString();
    const QString key = QStringLiteral("page/%1/%2").arg(page->id).arg(revision);
    if (m_thumbSink) m_thumbSink(key, preview->width, preview->height, preview->rgba);
    return QStringLiteral("image://koma-thumb/") + key;
}

QVariantList CanvasController::pageSummaries() const {
    QVariantList list;
    const int count = m_document.pageCount();
    list.reserve(count);
    for (int index = 0; index < count; ++index) {
        const koma::doc::Page* page = m_document.pageAt(index);
        if (page == nullptr) continue;
        QVariantMap entry;
        entry.insert(QStringLiteral("index"), index);
        entry.insert(QStringLiteral("id"), page->id);
        entry.insert(QStringLiteral("name"), QString::fromStdString(page->name));
        entry.insert(QStringLiteral("width"), page->width);
        entry.insert(QStringLiteral("height"), page->height);
        entry.insert(QStringLiteral("dpi"), page->dpi);
        entry.insert(QStringLiteral("animated"), page->hasAnimation());
        entry.insert(QStringLiteral("current"), index == m_pageIndex);
        // A page that carries the project's reference image says so, so the grid can
        // show the one template every page shares instead of implying a copy.
        bool templated = false;
        for (const koma::doc::Layer& layer : page->layers)
            if (layer.kind == koma::doc::LayerKind::Template) templated = true;
        entry.insert(QStringLiteral("template"), templated);
        // The preview is published here, on the GUI thread, from the document; the
        // image provider only ever reads the pixels it was handed.
        entry.insert(QStringLiteral("thumb"), pageThumbUrl(index));
        list.push_back(entry);
    }
    return list;
}

QVariantMap CanvasController::projectSummary() const {
    QVariantMap summary;
    const koma::doc::Document& document = m_document;
    summary.insert(QStringLiteral("title"),
                   QString::fromStdString(document.metadata.title.empty()
                                              ? std::string("Untitled")
                                              : document.metadata.title));
    summary.insert(QStringLiteral("kind"), int(document.kind));
    summary.insert(QStringLiteral("pages"), document.pageCount());
    summary.insert(QStringLiteral("page"), m_pageIndex + 1);
    const koma::doc::Page* page = document.pageAt(m_pageIndex);
    if (page) {
        summary.insert(QStringLiteral("width"), page->width);
        summary.insert(QStringLiteral("height"), page->height);
        summary.insert(QStringLiteral("dpi"), page->dpi);
        // The physical size is the only thing the dpi is *for*; it is shown rather
        // than silently stored, so a 6000 px page at 72 dpi visibly says 2117 mm.
        const double inch = 25.4;
        summary.insert(QStringLiteral("widthMm"),
                       page->dpi > 0 ? double(page->width) / page->dpi * inch : 0.0);
        summary.insert(QStringLiteral("heightMm"),
                       page->dpi > 0 ? double(page->height) / page->dpi * inch : 0.0);
        summary.insert(QStringLiteral("animated"), page->hasAnimation());
        summary.insert(QStringLiteral("fps"),
                       page->hasAnimation() ? int(page->scene->fps.numerator /
                                                  std::max(1, page->scene->fps.denominator))
                                            : 0);
        summary.insert(QStringLiteral("frames"),
                       page->hasAnimation() ? page->scene->rowCount() : 0);
    }
    summary.insert(QStringLiteral("path"), m_currentPath);
    summary.insert(QStringLiteral("dirty"), dirty());
    return summary;
}

QString CanvasController::suggestedProjectPath() const {
    QString directory = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (directory.isEmpty()) directory = QDir::homePath();
    QString base = QString::fromStdString(m_document.metadata.title);
    if (base.trimmed().isEmpty()) base = QStringLiteral("Untitled");
    // A title is user text; a file name is not. Keep it simple and safe.
    base.replace(QRegularExpression(QStringLiteral("[^\\w \\-]+")), QStringLiteral("_"));
    base = base.trimmed();
    if (base.isEmpty()) base = QStringLiteral("Untitled");
    return QDir(directory).filePath(base + QStringLiteral(".koma"));
}

QVariantList CanvasController::brushCatalog() const {
    QVariantList catalog;
    for (int i = 0; i < koma::paint::brushCount(); ++i) {
        const koma::paint::BrushId id = koma::paint::brushAt(i);
        const koma::paint::BrushSpec spec = koma::paint::brushSpec(id);
        // Categories are the artist's words, not the enum's: they group the menu.
        QString category;
        switch (id) {
        case koma::paint::BrushId::Pencil:
        case koma::paint::BrushId::SketchPencil:
            category = tr("Sketching");
            break;
        case koma::paint::BrushId::InkPen:
        case koma::paint::BrushId::TechnicalPen:
            category = tr("Inking");
            break;
        case koma::paint::BrushId::Marker:
        case koma::paint::BrushId::Shading:
            category = tr("Shading");
            break;
        case koma::paint::BrushId::VectorPen:
            category = tr("Vector");
            break;
        case koma::paint::BrushId::Eraser:
            category = tr("Erasing");
            break;
        }
        // The menu shows the *current* size and opacity for this brush, not the
        // factory default: a size the artist set must survive a trip through the
        // menu and come back the same.
        const koma::paint::BrushSpec* live =
            i < static_cast<int>(m_specs.size()) ? &m_specs[static_cast<std::size_t>(i)]
                                                 : nullptr;
        const double radius = live ? double(live->radiusPx) : double(spec.radiusPx);
        const double alpha = live ? double(live->alpha) : double(spec.alpha);
        catalog.push_back(QVariantMap{{QStringLiteral("index"), i},
                                      {QStringLiteral("name"),
                                       QString::fromUtf8(koma::paint::brushName(id))},
                                      {QStringLiteral("category"), category},
                                      {QStringLiteral("size"), radius},
                                      {QStringLiteral("opacity"), alpha},
                                      {QStringLiteral("hardness"), double(spec.hardness)},
                                      {QStringLiteral("grain"), double(spec.grain)},
                                      {QStringLiteral("eraser"), spec.eraser},
                                      {QStringLiteral("vector"), spec.vector}});
    }
    return catalog;
}

bool CanvasController::selectBrushByName(const QString& name) {
    for (int i = 0; i < koma::paint::brushCount(); ++i) {
        if (QString::fromUtf8(koma::paint::brushName(koma::paint::brushAt(i))) == name) {
            setBrushIndex(i);
            return true;
        }
    }
    reportError(tr("There is no brush called \"%1\"").arg(name));
    return false;
}

// --- recent projects -------------------------------------------------------

void CanvasController::rememberRecentProject(const QString& path) {
    if (path.trimmed().isEmpty()) return;
    QVariantMap entry;
    entry.insert(QStringLiteral("path"), path);
    entry.insert(QStringLiteral("title"),
                 QString::fromStdString(m_document.metadata.title.empty()
                                            ? std::string("Untitled")
                                            : m_document.metadata.title));
    entry.insert(QStringLiteral("kind"), int(m_document.kind));
    QVariantList updated;
    updated.push_back(entry);
    for (const QVariant& item : m_recent) {
        const QVariantMap existing = item.toMap();
        if (existing.value(QStringLiteral("path")).toString() == path) continue;
        // The label follows the document, not the history: reopening a project
        // under a new title must not leave the old one in the list forever.
        updated.push_back(existing);
        if (updated.size() >= kRecentLimit) break;
    }
    m_recent = updated;
    QSettings settings;
    settings.setValue(QLatin1String(kRecentKey), m_recent);
    emit recentProjectsChanged();
}

void CanvasController::clearRecentProjects() {
    if (m_recent.isEmpty()) return;
    m_recent.clear();
    QSettings settings;
    settings.setValue(QLatin1String(kRecentKey), m_recent);
    emit recentProjectsChanged();
}

bool CanvasController::save(const QString& path) {
    QMutexLocker lock(&m_mutex);
    std::string problem;
    if (!koma::doc::saveDocument(m_document, path.toStdString(), &problem)) {
        lock.unlock();
        reportError(errorText(problem));
        return false;
    }
    // Only a file that was actually written makes the document clean; the dirty
    // flag is the history's, so a failed save cannot reset it.
    m_history.markClean();
    m_currentPath = path;
    // The work is in a .koma file now, so the journal's copy is redundant: the
    // snapshot is removed only after the save succeeded, which is why a failed
    // save leaves the artist protected by the previous snapshot.
    m_recovery.discard();
    lock.unlock();
    refreshRecoverable();
    emit dirtyChanged();
    emit documentChanged();
    // Saving is what "recent" means: the file exists and the artist will want it
    // back. This is the only writer besides a successful load.
    rememberRecentProject(path);
    return true;
}

bool CanvasController::saveToCurrentPath() {
    if (m_currentPath.isEmpty()) {
        reportError(tr("This document has no file name yet"));
        return false;
    }
    return save(m_currentPath);
}

void CanvasController::setCurrentPath(const QString& path) { m_currentPath = path; }

// ------------------------------------------------------------- crash recovery

namespace {
//! How often a dirty document is written to the journal. Four seconds keeps a
//! stroke from ever waiting on a save, while still losing at most a few strokes to
//! a process death.
constexpr std::int64_t kRecoveryIntervalMs = 4000;
}  // namespace

void CanvasController::ensureRecoveryTarget() {
    if (m_recoveryScanned) return;
    m_recoveryScanned = true;
    if (!m_recovery.targetPath().empty()) {
        refreshRecoverable();
        return;
    }
    QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty()) directory = QDir::tempPath() + QStringLiteral("/koma-san");
    QDir().mkpath(directory);
    m_recovery.setTargetPath((directory + QStringLiteral("/koma-session.koma")).toStdString());
    refreshRecoverable();
}

void CanvasController::setRecoveryDirectory(const QString& directory) {
    QDir().mkpath(directory);
    m_recovery.setTargetPath(
        (directory + QStringLiteral("/koma-session.koma")).toStdString());
    m_recoveryScanned = true;
    m_recoveryDeclined = false;
    refreshRecoverable();
}

void CanvasController::refreshRecoverable() {
    m_recoveryInfo = m_recovery.info();
    // A snapshot this session wrote is *this* session's work in progress, not a
    // crashed session's: it is offered only once it is older than the moment the
    // application started.
    const bool fromEarlierSession = m_recoveryInfo.takenAtMs < m_sessionStartedAtMs;
    const bool available = m_recoveryInfo.exists && m_recoveryInfo.payloadValid
                           && !m_recoveryDeclined && fromEarlierSession;
    if (available == m_recoveryAvailable) return;
    m_recoveryAvailable = available;
    // Queued, not synchronous. The first read of this happens inside the very QML
    // binding that draws the recovery bar, and `hasRecoverableWork` scans the journal
    // lazily on that read: an immediate emit re-enters the binding that is evaluating,
    // which Qt reports as a binding loop on `visible` (and which can spin a device).
    // Deferring the notification breaks the cycle and costs one event-loop turn.
    QMetaObject::invokeMethod(this, "recoverableChanged", Qt::QueuedConnection);
}

bool CanvasController::hasRecoverableWork() {
    ensureRecoveryTarget();
    return m_recoveryAvailable;
}

QString CanvasController::recoverableSummary() const {
    if (!m_recoveryAvailable) return {};
    const QDateTime taken = QDateTime::fromMSecsSinceEpoch(m_recoveryInfo.takenAtMs);
    const QString when = taken.isValid()
                             ? taken.toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                             : QStringLiteral("an earlier session");
    const double megabytes = static_cast<double>(m_recoveryInfo.bytes) / (1024.0 * 1024.0);
    return QStringLiteral("Unsaved work from %1 (%2 MB)")
        .arg(when)
        .arg(megabytes, 0, 'f', megabytes < 10.0 ? 1 : 0);
}

void CanvasController::captureRecoveryIfDue() {
    if (!m_recoveryScanned) return;  // no journal location was ever chosen
    QMutexLocker lock(&m_mutex);
    if (m_history.isClean() || m_document.pageCount() == 0) return;
    std::string error;
    m_recovery.captureIfDue(m_document, QDateTime::currentMSecsSinceEpoch(),
                            kRecoveryIntervalMs, false, &error);
    // A capture that fails is not reported here: the artist did not ask for it, and
    // a failed snapshot must not interrupt a stroke. `captureRecoveryNow` does.
}

bool CanvasController::captureRecoveryNow() {
    ensureRecoveryTarget();
    QMutexLocker lock(&m_mutex);
    if (m_document.pageCount() == 0) {
        lock.unlock();
        reportError(tr("There is nothing to keep yet"));
        return false;
    }
    std::string error;
    const bool ok = m_recovery.capture(m_document, QDateTime::currentMSecsSinceEpoch(), &error);
    lock.unlock();
    if (!ok) {
        reportError(errorText(error));
        return false;
    }
    refreshRecoverable();
    return true;
}

bool CanvasController::recoverLastSnapshot() {
    ensureRecoveryTarget();
    QString problem;
    koma::doc::Document recovered;
    {
        QMutexLocker lock(&m_mutex);
        const koma::doc::LoadResult result = m_recovery.restore();
        if (!result.ok) {
            problem = QString::fromStdString(result.error);
        } else {
            recovered = result.document;
        }
    }
    if (!problem.isEmpty()) {
        // The snapshot is *not* deleted: a file we could not read is evidence, and
        // the artist may still want it. It simply stops being offered by this build.
        m_recoveryDeclined = true;
        refreshRecoverable();
        reportError(errorText(problem.toStdString()));
        return false;
    }

    QMutexLocker lock(&m_mutex);
    m_stroke.reset();
    m_recorder.reset();
    m_document = recovered;
    m_history.clear();
    // Recovered work is the artist's work and it is *not* in a .koma file: the
    // document must read as dirty so the shell asks where to save it.
    m_history.markDirty();
    m_currentPath.clear();
    m_cache.clear();
    m_pageRevisions.clear();
    m_pageIndex = 0;
    m_activeLayerId = m_document.pageAt(0) && !m_document.pageAt(0)->layers.empty()
                          ? m_document.pageAt(0)->layers.back().id
                          : 0;
    fitCamera();
    lock.unlock();

    m_recoveryDeclined = true;  // the offer is taken; the snapshot stays as a net
    refreshRecoverable();
    m_layerModel.refresh();
    emit documentChanged();
    emit layersChanged();
    emit cameraChanged();
    emit historyChanged();
    emit dirtyChanged();
    return true;
}

void CanvasController::discardRecoverableWork() {
    ensureRecoveryTarget();
    m_recovery.discard();
    m_recoveryDeclined = true;
    refreshRecoverable();
}

void CanvasController::discardChanges() {
    QMutexLocker lock(&m_mutex);
    m_history.clear();  // the stack is thrown away: nothing to undo back to
    m_history.markClean();
    lock.unlock();
    emit dirtyChanged();
    emit historyChanged();
}

bool CanvasController::load(const QString& path) {
    QMutexLocker lock(&m_mutex);
    const koma::doc::LoadResult result = koma::doc::loadDocument(path.toStdString());
    if (!result.ok) {
        lock.unlock();
        reportError(errorText(result.error));
        return false;
    }
    m_stroke.reset();
    m_recorder.reset();
    // The decoded document is copied once here; `LoadResult` is the owner.
    m_document = result.document;
    m_history.clear();
    m_history.markClean();
    m_currentPath = path;
    m_recovery.discard();  // the journal described the document we just replaced
    m_cache.clear();
    m_pageRevisions.clear();
    m_pageIndex = 0;
    m_activeLayerId = m_document.pageAt(0) ? m_document.pageAt(0)->layers.front().id : 0;
    fitCamera();
    lock.unlock();
    // `m_document = result.document` copies; LoadResult is const here, so the
    // document is deep-copied once, which is the honest cost of loading.
    m_layerModel.refresh();
    emit documentChanged();
    emit layersChanged();
    emit cameraChanged();
    emit historyChanged();
    emit dirtyChanged();
    // Opening a project puts it at the top of the browser's list.
    rememberRecentProject(path);
    return true;
}

int CanvasController::pageCount() const { return m_document.pageCount(); }

QString CanvasController::pageName() const {
    const koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    return page ? QString::fromStdString(page->name) : QString{};
}

qreal CanvasController::pageWidth() const {
    const koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    return page ? page->width : 0;
}

qreal CanvasController::pageHeight() const {
    const koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    return page ? page->height : 0;
}

koma::doc::Page* CanvasController::activePage() { return m_document.pageAt(m_pageIndex); }

koma::doc::Layer* CanvasController::activeLayer() {
    koma::doc::Page* page = activePage();
    if (!page) return nullptr;
    koma::doc::Layer* layer = page->layerById(m_activeLayerId);
    if (layer) return layer;
    if (page->layers.empty()) return nullptr;
    return &page->layers.back();
}

// --- layers -----------------------------------------------------------------

QObject* CanvasController::layerModel() { return &m_layerModel; }

int CanvasController::activeLayerRow() const {
    const koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    if (!page || page->layers.empty()) return -1;
    const int index = page->layerIndex(m_activeLayerId);
    return index < 0 ? -1 : page->layerCount() - 1 - index;
}

void CanvasController::selectLayerRow(int row) {
    koma::doc::Page* page = activePage();
    if (!page) return;
    const int index = page->layerCount() - 1 - row;
    if (index < 0 || index >= page->layerCount()) return;
    m_activeLayerId = page->layers[static_cast<std::size_t>(index)].id;
    m_layerModel.refresh();
    emit layersChanged();
}

bool CanvasController::addRasterLayer() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    std::uint32_t id = 0;
    if (!koma::doc::ops::addLayer(m_document, m_history, page->id, koma::doc::LayerKind::Raster,
                                  "Layer", &id)) {
        lock.unlock();
        reportError(tr("Could not add a layer"));
        return false;
    }
    m_activeLayerId = id;
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

bool CanvasController::addVectorLayer() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    std::uint32_t id = 0;
    if (!koma::doc::ops::addLayer(m_document, m_history, page->id, koma::doc::LayerKind::Vector,
                                  "Vector Layer", &id)) {
        lock.unlock();
        reportError(tr("Could not add a vector layer"));
        return false;
    }
    m_activeLayerId = id;
    lock.unlock();
    notifyDocumentChanged();
    // A vector layer is only useful with a vector tool, so adding one puts the
    // workspace into the mode it was added for instead of leaving the artist to
    // discover that the brush now refuses to draw.
    setToolMode(static_cast<int>(ToolMode::VectorPen));
    return true;
}

bool CanvasController::deleteActiveLayer() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    koma::doc::Layer* layer = activeLayer();
    if (!page || !layer) return false;
    // A page keeps one layer, the same way a document keeps one page. Removing the
    // last one leaves a page that draws nothing and says nothing: every stroke is
    // refused with no reason on screen, which is a dead end dressed as an empty page.
    if (page->layerCount() < 2) {
        lock.unlock();
        reportError(tr("A page keeps at least one layer"));
        return false;
    }
    if (!koma::doc::ops::removeLayer(m_document, m_history, page->id, layer->id)) {
        lock.unlock();
        reportError(tr("Could not delete the layer"));
        return false;
    }
    if (page->layers.empty()) {
        m_activeLayerId = 0;
    } else {
        m_activeLayerId = page->layers.back().id;
    }
    invalidateLocked({-1000000, -1000000, 2000000, 2000000});
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

bool CanvasController::duplicateActiveLayer() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    koma::doc::Layer* layer = activeLayer();
    if (!page || !layer) return false;
    std::uint32_t id = 0;
    if (!koma::doc::ops::duplicateLayer(m_document, m_history, page->id, layer->id, &id)) {
        lock.unlock();
        reportError(tr("Could not duplicate the layer"));
        return false;
    }
    m_activeLayerId = id;
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

bool CanvasController::renameLayerRow(int row, const QString& name) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    const int index = page->layerCount() - 1 - row;
    if (index < 0 || index >= page->layerCount()) return false;
    if (!koma::doc::ops::renameLayer(m_document, m_history, page->id,
                                     page->layers[static_cast<std::size_t>(index)].id,
                                     name.toStdString())) {
        lock.unlock();
        reportError(tr("A layer name cannot be empty"));
        return false;
    }
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

bool CanvasController::moveLayerRowUp(int row) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    const int index = page->layerCount() - 1 - row;
    if (index < 0 || index >= page->layerCount()) return false;
    if (!koma::doc::ops::moveLayerUp(m_document, m_history, page->id,
                                     page->layers[static_cast<std::size_t>(index)].id)) {
        lock.unlock();
        reportError(tr("The layer is already at the top"));
        return false;
    }
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

bool CanvasController::moveLayerRowDown(int row) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    const int index = page->layerCount() - 1 - row;
    if (index < 0 || index >= page->layerCount()) return false;
    if (!koma::doc::ops::moveLayerDown(m_document, m_history, page->id,
                                       page->layers[static_cast<std::size_t>(index)].id)) {
        lock.unlock();
        reportError(tr("The layer is already at the bottom"));
        return false;
    }
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

bool CanvasController::setLayerVisible(int row, bool visible) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    const int index = page->layerCount() - 1 - row;
    if (index < 0 || index >= page->layerCount()) return false;
    const std::uint32_t id = page->layers[static_cast<std::size_t>(index)].id;
    if (koma::doc::ops::setLayerVisible(m_document, m_history, page->id, id, visible)) {
        invalidateLocked({-1000000, -1000000, 2000000, 2000000});
    }
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

bool CanvasController::setLayerLocked(int row, bool locked) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    const int index = page->layerCount() - 1 - row;
    if (index < 0 || index >= page->layerCount()) return false;
    const koma::doc::Layer& layer = page->layers[static_cast<std::size_t>(index)];
    if (layer.isTemplate() && !locked) {
        lock.unlock();
        reportError(tr("A reference template stays locked"));
        return false;
    }
    koma::doc::ops::setLayerLocked(m_document, m_history, page->id, layer.id, locked);
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

bool CanvasController::setLayerOpacity(int row, qreal opacity) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    const int index = page->layerCount() - 1 - row;
    if (index < 0 || index >= page->layerCount()) return false;
    const std::uint32_t id = page->layers[static_cast<std::size_t>(index)].id;
    if (koma::doc::ops::setLayerOpacity(m_document, m_history, page->id, id,
                                        static_cast<float>(opacity))) {
        invalidateLocked({-1000000, -1000000, 2000000, 2000000});
    }
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

// --- pages ------------------------------------------------------------------

bool CanvasController::addPage() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    std::uint32_t id = 0;
    if (!koma::doc::ops::addPage(m_document, m_history, page->width, page->height,
                                 "Page " + std::to_string(m_document.pageCount() + 1), &id)) {
        lock.unlock();
        reportError(tr("Could not add a page"));
        return false;
    }
    m_pageIndex = m_document.pageIndexById(id);
    m_activeLayerId = m_document.pageAt(m_pageIndex)->layers.front().id;
    m_cache.invalidatePage(id);
    fitCamera();
    lock.unlock();
    notifyDocumentChanged();
    emit cameraChanged();
    return true;
}

bool CanvasController::deletePage() {
    QMutexLocker lock(&m_mutex);
    if (m_document.pageCount() < 2) {
        lock.unlock();
        reportError(tr("A document keeps at least one page"));
        return false;
    }
    koma::doc::Page* page = activePage();
    if (!page) return false;
    const std::uint32_t id = page->id;
    if (m_document.pageIsLinked(id)) {
        lock.unlock();
        reportError(tr("This page is a drawing an X-sheet uses; remove the exposure "
                       "or the drawing first"));
        return false;
    }
    if (!koma::doc::ops::removePage(m_document, m_history, id)) {
        lock.unlock();
        reportError(tr("Could not delete the page"));
        return false;
    }
    m_cache.invalidatePage(id);
    m_pageIndex = std::min(m_pageIndex, m_document.pageCount() - 1);
    m_activeLayerId = m_document.pageAt(m_pageIndex)->layers.empty()
                          ? 0
                          : m_document.pageAt(m_pageIndex)->layers.back().id;
    fitCamera();
    lock.unlock();
    notifyDocumentChanged();
    emit cameraChanged();
    return true;
}

bool CanvasController::duplicatePage() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    std::uint32_t id = 0;
    if (!koma::doc::ops::duplicatePage(m_document, m_history, page->id, &id)) {
        lock.unlock();
        reportError(tr("Could not duplicate the page"));
        return false;
    }
    m_pageIndex = m_document.pageIndexById(id);
    m_activeLayerId = m_document.pageAt(m_pageIndex)->layers.empty()
                          ? 0
                          : m_document.pageAt(m_pageIndex)->layers.back().id;
    fitCamera();
    lock.unlock();
    notifyDocumentChanged();
    emit cameraChanged();
    return true;
}

bool CanvasController::movePageUp() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page || m_pageIndex <= 0) return false;
    if (!koma::doc::ops::movePageTo(m_document, m_history, page->id, m_pageIndex - 1)) {
        lock.unlock();
        reportError(tr("The page is already first"));
        return false;
    }
    --m_pageIndex;
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

bool CanvasController::movePageDown() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page || m_pageIndex + 1 >= m_document.pageCount()) return false;
    if (!koma::doc::ops::movePageTo(m_document, m_history, page->id, m_pageIndex + 1)) {
        lock.unlock();
        reportError(tr("The page is already last"));
        return false;
    }
    ++m_pageIndex;
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

bool CanvasController::importStoryboardTemplate(const QString& path, int pages, int width,
                                                int height, int dpi) {
    if (pages < 1 || width <= 0 || height <= 0) {
        reportError(tr("A storyboard needs at least one page"));
        return false;
    }
    QImage image(path);
    if (image.isNull()) {
        reportError(tr("Cannot read the image at %1").arg(path));
        return false;
    }
    // One decode, one copy in the document: the pages reference this asset.
    image = image.convertToFormat(QImage::Format_RGBA8888);
    koma::doc::RasterImage raster(image.width(), image.height());
    for (int y = 0; y < image.height(); ++y) {
        const uchar* line = image.constScanLine(y);
        for (int x = 0; x < image.width(); ++x) {
            const uchar* pixel = line + x * 4;
            raster.setPixel(x, y, koma::doc::Rgba{pixel[0], pixel[1], pixel[2], pixel[3]});
        }
    }
    if (raster.empty()) {
        reportError(tr("The image at %1 has no pixels").arg(path));
        return false;
    }

    QMutexLocker lock(&m_mutex);
    m_stroke.reset();
    m_recorder.reset();
    const std::uint32_t asset =
        m_document.addAsset(std::move(raster), QFileInfo(path).baseName().toStdString());
    if (!m_document.createStoryboard(pages, width, height, asset)) {
        lock.unlock();
        reportError(tr("Could not create a %1-page board").arg(pages));
        return false;
    }
    m_document.metadata.title = QFileInfo(path).baseName().toStdString();
    for (int i = 0; i < m_document.pageCount(); ++i) {
        if (koma::doc::Page* page = m_document.pageAt(i)) page->dpi = std::clamp(dpi, 1, 2400);
    }
    m_history.clear();
    m_cache.clear();
    m_pageIndex = 0;
    m_activeLayerId = m_document.pageAt(0)->layers.front().id;
    fitCamera();
    lock.unlock();
    m_layerModel.refresh();
    emit documentChanged();
    emit layersChanged();
    emit cameraChanged();
    emit historyChanged();
    return true;
}

bool CanvasController::pageHasAnimation() const {
    const koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    return page && page->scene.has_value();
}

bool CanvasController::ensureAnimationForPage() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    if (!page) return false;
    if (page->scene) return false;  // already animated: not an error, a no-op
    if (!m_document.enableAnimation(m_pageIndex)) return false;
    page = m_document.pageAt(m_pageIndex);
    // A new X-sheet opens on a working length, not on nothing: the playhead cannot
    // step onto a frame that does not exist, so without this the artist could not
    // draw the second drawing of their own animation. One second at 24 fps is the
    // OpenToonz working area; the rows are blank and cost 8 bytes each, and the
    // first stroke still creates the drawing (D-7).
    constexpr int kNewSheetRows = 24;
    if (page && page->scene) {
        for (koma::anim::Level& level : page->scene->levels) {
            if (level.rowCount() < kNewSheetRows)
                level.sheet.resize(static_cast<std::size_t>(kNewSheetRows),
                                   koma::anim::Exposure::blank());
        }
    }
    koma::doc::Edit edit;
    edit.kind = koma::doc::EditKind::SheetScene;
    edit.pageId = page->id;
    edit.label = "Add X-sheet";
    edit.sheetBefore.clear();  // before: no sheet, and undo removes it again
    edit.sheetAfter = koma::anim::serialiseScene(*page->scene);
    m_history.push(std::move(edit));
    lock.unlock();
    notifyDocumentChanged();
    // The sheet that just appeared has columns, and the compact bar binds to them:
    // without this the bar's column strip was created before the sheet existed and
    // never re-evaluated its binding ("no column" on a page with one).
    emit animateLevelChanged();
    return true;
}

int CanvasController::newDrawingOnSheet(int level) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page || !page->scene) {
        lock.unlock();
        reportError(tr("This page has no X-sheet yet"));
        return 0;
    }
    const int levelIndex = std::clamp(level, 0, page->scene->levelCount() - 1);
    if (!page->scene->levelAt(levelIndex)) {
        lock.unlock();
        reportError(tr("Could not add a drawing to column %1").arg(level + 1));
        return 0;
    }
    const std::uint32_t sheetPageId = page->id;
    const std::vector<std::uint8_t> before = koma::anim::serialiseScene(*page->scene);
    const koma::anim::DrawingId drawing =
        m_document.addAnimationDrawing(m_pageIndex, page->width, page->height, {}, levelIndex);
    if (drawing == 0) {
        lock.unlock();
        reportError(tr("Could not add a drawing to column %1").arg(level + 1));
        return 0;
    }
    koma::doc::Page* sheet = m_document.pageById(sheetPageId);
    const std::uint32_t artworkId = sheet ? sheet->artworkPageFor(drawing) : 0;
    const koma::anim::Level* column = sheet && sheet->scene
                                          ? sheet->scene->levelAt(levelIndex)
                                          : nullptr;
    const koma::anim::Drawing* entry = column ? column->findDrawing(drawing) : nullptr;
    const int number = entry ? entry->number.value : 0;
    if (sheet && sheet->scene && artworkId != 0) {
        // D-7: the same edit a first stroke pushes, so "new drawing" is undoable by
        // the same code and leaves no orphan page behind.
        koma::doc::Edit edit;
        edit.kind = koma::doc::EditKind::DrawingCreate;
        edit.label = "New drawing";
        edit.pageId = sheetPageId;
        edit.drawing = drawing;
        edit.linkAfter = artworkId;
        edit.sheetBefore = before;
        edit.sheetAfter = koma::anim::serialiseScene(*sheet->scene);
        edit.index = m_document.pageIndexById(artworkId);
        if (const koma::doc::Page* artwork = m_document.pageById(artworkId))
            edit.page = *artwork;
        m_history.push(std::move(edit));
    }
    lock.unlock();
    notifyDocumentChanged();
    return number;
}

void CanvasController::selectPage(int index) {
    if (index < 0 || index >= m_document.pageCount()) return;
    m_pageIndex = index;
    koma::doc::Page* page = m_document.pageAt(index);
    m_activeLayerId = page->layers.empty() ? 0 : page->layers.back().id;
    m_stroke.reset();
    m_recorder.reset();
    fitCamera();
    m_layerModel.refresh();
    emit documentChanged();
    emit layersChanged();
    emit cameraChanged();
}

bool CanvasController::selectPageById(int pageId) {
    const int index = m_document.pageIndexById(static_cast<std::uint32_t>(pageId));
    if (index < 0) {
        reportError(tr("That page is not part of this document"));
        return false;
    }
    selectPage(index);
    return true;
}

int CanvasController::pageId() const {
    const doc::Page* page = m_document.pageAt(m_pageIndex);
    return page ? static_cast<int>(page->id) : 0;
}

std::uint64_t CanvasController::pageArtworkRevision(std::uint32_t pageId) const {
    // Two ingredients, both cheap: the page's own bump (a structural change to it)
    // and the history's counter (any edit at all — an undo can restore tiles on a
    // page that is not the active one). Never a hash of pixels: a scroll must not
    // pay for the artwork it is not showing (docs 22 §3).
    const auto it = m_pageRevisions.find(pageId);
    const std::uint64_t own = it == m_pageRevisions.end() ? 0 : it->second;
    return m_history.stateRevision() * 1000003ull + own;
}

bool CanvasController::renamePage(const QString& name) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    if (!page) return false;
    if (!koma::doc::ops::renamePage(m_document, m_history, page->id, name.toStdString())) {
        lock.unlock();
        reportError(tr("A page name cannot be empty"));
        return false;
    }
    lock.unlock();
    notifyDocumentChanged();
    return true;
}

// --- camera -----------------------------------------------------------------

qreal CanvasController::zoom() const { return m_camera.zoom; }

// Every camera mutator follows the same shape: change the camera under the lock,
// release it, then emit. Emitting under the lock is how a QML handler that asks
// the controller for a frame turns a pan into a deadlock - `QMutex` is not
// recursive, and the handler runs synchronously inside `emit`. The camera is also
// written with the lock held because `cameraCopy()` and `preparePaintFrame()` read
// it under that same lock.
void CanvasController::setZoom(qreal zoom) {
    if (!isFiniteNumber(zoom)) return;
    {
        QMutexLocker lock(&m_mutex);
        m_viewAdjusted = true;
        m_camera.setZoom(static_cast<float>(zoom));
        m_camera.sanitise();
    }
    // The whole item repaints on a camera change; the tiles themselves are
    // reused, so this is a transform change, not a recomposite.
    emit cameraChanged();
}

qreal CanvasController::rotation() const { return m_camera.rotationDeg; }

void CanvasController::setRotation(qreal degrees) {
    if (!isFiniteNumber(degrees)) return;
    {
        QMutexLocker lock(&m_mutex);
        m_viewAdjusted = true;
        m_camera.setRotation(static_cast<float>(degrees));
        m_camera.sanitise();
    }
    // A camera change is a transform change: cameraChanged repaints the whole
    // item. Emitting a canvas-space rectangle here would have been meaningless,
    // because the item maps canvas rectangles through the very transform that
    // just changed.
    emit cameraChanged();
}

void CanvasController::zoomAt(qreal x, qreal y, qreal zoom) {
    if (!isFiniteNumber(x) || !isFiniteNumber(y) || !isFiniteNumber(zoom)) return;
    {
        QMutexLocker lock(&m_mutex);
        m_viewAdjusted = true;
        m_camera.zoomAt({static_cast<float>(x), static_cast<float>(y)}, static_cast<float>(zoom));
        m_camera.sanitise();
    }
    emit cameraChanged();
}

void CanvasController::panBy(qreal dx, qreal dy) {
    if (!isFiniteNumber(dx) || !isFiniteNumber(dy)) return;
    {
        QMutexLocker lock(&m_mutex);
        m_viewAdjusted = true;
        m_camera.panByScreen(static_cast<float>(dx), static_cast<float>(dy));
        m_camera.sanitise();
    }
    emit cameraChanged();
}

void CanvasController::rotateBy(qreal degrees) {
    if (!isFiniteNumber(degrees)) return;
    {
        QMutexLocker lock(&m_mutex);
        m_viewAdjusted = true;
        m_camera.rotateBy(static_cast<float>(degrees));
        m_camera.sanitise();
    }
    emit cameraChanged();
}

void CanvasController::zoomToFit() {
    {
        QMutexLocker lock(&m_mutex);
        m_viewAdjusted = false;
        fitCamera();
    }
    emit cameraChanged();
}

void CanvasController::setViewport(int width, int height) {
    bool changed = false;
    {
        QMutexLocker lock(&m_mutex);
        if (width == m_camera.viewportWidth && height == m_camera.viewportHeight) return;
        m_camera.setViewport(width, height);
        // A window resize keeps the page fitted until the person zooms or pans. The
        // previous rule guessed from the zoom value, which stops holding as soon as a
        // fitted page happens to be larger than 1:1.
        if (!m_viewAdjusted) fitCamera();
        changed = true;
    }
    if (changed) emit cameraChanged();
}

void CanvasController::fitCamera() {
    const koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    if (!page) return;
    m_camera.fit(page->width, page->height, 0.05f);
}

// --- tools ------------------------------------------------------------------

QStringList CanvasController::brushNames() const {
    // The same canonical order the core and its tests use: one list, so a menu, a
    // shortcut and a test cannot disagree about what tool 3 is.
    QStringList names;
    for (int i = 0; i < koma::paint::brushCount(); ++i) {
        names << QString::fromUtf8(koma::paint::brushName(koma::paint::brushAt(i)));
    }
    return names;
}

void CanvasController::setBrushIndex(int index) {
    if (index < 0 || index >= koma::paint::brushCount() || index == m_brushIndex) return;
    m_brushIndex = index;
    emit toolChanged();
}


koma::paint::BrushSpec CanvasController::currentSpec() const {
    // The eraser end of a stylus erases whatever brush is selected; that is the
    // only override, and it is transient (it ends with the stroke).
    if (m_eraserOverride) {
        koma::paint::BrushSpec eraser = koma::paint::brushSpec(koma::paint::BrushId::Eraser);
        eraser.radiusPx = std::max(1.0f, eraser.radiusPx);
        return eraser;
    }
    if (m_brushIndex < 0 || m_brushIndex >= static_cast<int>(m_specs.size())) {
        return koma::paint::brushSpec(koma::paint::BrushId::Pencil);
    }
    // Per-tool settings, kept per tool: a size set on the pencil must not follow
    // the artist to the shading tool.
    return m_specs[static_cast<std::size_t>(m_brushIndex)];
}

// --- strokes ----------------------------------------------------------------

// ---------------------------------------------------------------------------
// Input: one path from a pointer to the document.
//
// Everything below exists because a canvas that draws has to answer four
// questions at once: what tool is selected, what the device can report, how the
// sample maps into the page, and which undoable operation the sample belongs to.
// Answering them in one place is what keeps stylus pressure, tilt, a line tool
// and a vector edit from each needing their own copy of the input plumbing.
//
// Locking rule, kept deliberately simple: the `*Locked` functions never lock and
// never emit; the public entry points lock, call them, unlock, and only then
// emit. A signal emitted while the document is locked can re-enter QML that
// reads the document, and a second lock on the same thread deadlocks.
// ---------------------------------------------------------------------------

koma::paint::InputSample CanvasController::toInputSample(const PointerState& state) const {
    const koma::geom::Vec2 canvas =
        m_camera.screenToCanvas({static_cast<float>(state.x), static_cast<float>(state.y)});
    koma::paint::InputSample sample;
    sample.x = canvas.x;
    sample.y = canvas.y;
    // Pressure only when the device says it has pressure. A mouse reporting
    // "1.0" is not pressure, it is the absence of it, and a brush must be able to
    // tell the difference: 35 g of stylus and a clicked mouse are different marks.
    sample.pressure =
        state.has(koma::paint::CapPressure) ? std::clamp(state.pressure, 0.0f, 1.0f) : 1.0f;
    sample.tiltX = state.has(koma::paint::CapTilt) ? state.tiltX : 0.0f;
    sample.tiltY = state.has(koma::paint::CapTilt) ? state.tiltY : 0.0f;
    sample.orientation = state.has(koma::paint::CapOrientation) ? state.orientation : 0.0f;
    sample.contactRadius = state.has(koma::paint::CapContactSize) ? state.contactRadius : 0.0f;
    // The pipeline's clock, not the device's: a platform timestamp is whatever the
    // platform chose (Qt reports milliseconds for tablets) and the smoothing and
    // prediction windows need one monotonic microsecond clock inside this process.
    sample.timeUs = m_clock.nsecsElapsed() / 1000;
    sample.phase = state.phase;
    sample.kind = state.kind;
    sample.capabilities = state.capabilities;
    return sample;
}

// --- animate drawing mode (docs/design/07-decision-register, D-7 and D-8) ---

void CanvasController::setFrame(int frame) {
    const int clamped = std::max(0, frame);
    if (clamped == m_frame) return;
    {
        QMutexLocker lock(&m_mutex);
        m_frame = clamped;
    }
    emit frameChanged();
}

void CanvasController::setAnimateLevel(int level) {
    const int clamped = std::max(0, level);
    if (clamped == m_animateLevel) return;
    {
        QMutexLocker lock(&m_mutex);
        m_animateLevel = clamped;
    }
    emit animateLevelChanged();
    emit frameChanged();
}

int CanvasController::animateLevelCount() const {
    const koma::doc::Page* page = animateSheetPage();
    if (!page || !page->scene) return 0;
    return page->scene->levelCount();
}

QString CanvasController::animateLevelName() const {
    const koma::doc::Page* page = animateSheetPage();
    if (!page || !page->scene) return {};
    const auto& levels = page->scene->levels;
    if (m_animateLevel < 0 || m_animateLevel >= static_cast<int>(levels.size())) return {};
    return QString::fromStdString(levels[static_cast<std::size_t>(m_animateLevel)].name);
}

void CanvasController::stepAnimateLevel(int delta) {
    const int count = animateLevelCount();
    if (count <= 0 || delta == 0) return;
    setAnimateLevel(std::clamp(m_animateLevel + delta, 0, count - 1));
}

void CanvasController::setAnimateDrawing(bool on) {
    if (on == m_animateDrawing) return;
    {
        QMutexLocker lock(&m_mutex);
        m_animateDrawing = on;
        if (on) {
            // Entering Animate on a page that owns a sheet: that page is the one
            // the frame queries read, even after the canvas moves to an artwork.
            const koma::doc::Page* page = activePage();
            m_animateSheetPageId = (page && page->scene) ? page->id : 0;
        }
    }
    emit animateDrawingChanged();
    emit frameChanged();
    emit animateLevelChanged();
}

const koma::doc::Page* CanvasController::animateSheetPage() const {
    const koma::doc::Page* active = const_cast<CanvasController*>(this)->activePage();
    // Outside Animate drawing mode the open page *is* the sheet (or there is none).
    if (!m_animateDrawing) return active;
    // Inside it, an open page that owns a sheet wins: switching pages in Animate
    // must switch the frames being read.
    if (active && active->scene) return active;
    if (m_animateSheetPageId != 0) {
        const koma::doc::Page* remembered = m_document.pageById(m_animateSheetPageId);
        if (remembered && remembered->scene) return remembered;
    }
    if (!active) return nullptr;
    // The open page is an artwork page with no remembered sheet: find the sheet
    // that links it, so the frame line never goes blank while the brush is inside
    // a drawing.
    for (int i = 0; i < m_document.pageCount(); ++i) {
        const koma::doc::Page* candidate = m_document.pageAt(i);
        if (!candidate || !candidate->scene) continue;
        for (const koma::doc::AnimationLink& link : candidate->drawingLinks) {
            if (link.artworkPageId == active->id) return candidate;
        }
    }
    return nullptr;
}

bool CanvasController::frameHasDrawing() const {
    const koma::doc::Page* page = animateSheetPage();
    if (!page || !page->scene) return false;
    const koma::anim::Level* level = page->scene->levelAt(m_animateLevel);
    if (!level || m_frame < 0) return false;
    return !level->cell(m_frame).empty();
}

int CanvasController::currentDrawingNumber() const {
    const koma::doc::Page* page = animateSheetPage();
    if (!page || !page->scene) return 0;
    const koma::anim::Level* level = page->scene->levelAt(m_animateLevel);
    if (!level || m_frame < 0) return 0;
    const koma::anim::Exposure& cell = level->cell(m_frame);
    if (cell.empty()) return 0;
    const koma::anim::Drawing* drawing = level->findDrawing(cell.drawingId());
    return drawing ? drawing->number.value : 0;
}

int CanvasController::currentHold() const {
    const koma::doc::Page* page = animateSheetPage();
    if (!page || !page->scene) return 0;
    const koma::anim::Level* level = page->scene->levelAt(m_animateLevel);
    if (!level || m_frame < 0) return 0;
    const koma::anim::Exposure cell = level->cell(m_frame);
    if (cell.empty()) return 0;
    // A hold is a run of consecutive rows exposing the *same drawing*: it is a
    // property of the exposure, not of the drawing, which is why this counts rows
    // and `currentDrawingNumber` does not.
    int first = m_frame;
    while (first > 0 && level->cell(first - 1) == cell) --first;
    int last = m_frame;
    while (level->cell(last + 1) == cell) ++last;
    return last - first + 1;
}

QString CanvasController::drawingIdentity() const {
    const koma::doc::Page* page = animateSheetPage();
    if (!page || !page->scene)
        return tr("frame %1 · no X-sheet on this page").arg(m_frame + 1);
    const int rows = page->scene->rowCount();
    const int number = currentDrawingNumber();
    const int hold = currentHold();
    QString line = tr("%1 / %2 · %3 · level %4")
                       .arg(m_frame + 1)
                       .arg(rows > 0 ? rows : m_frame + 1)
                       .arg(number > 0 ? tr("drawing %1").arg(number) : tr("no drawing"))
                       .arg(m_animateLevel + 1);
    if (number > 0 && hold > 1) line += tr(" · hold %1").arg(hold);
    return line;
}

bool CanvasController::ensureAnimateTargetLocked() {
    if (!m_animateDrawing) return true;  // not in Animate: draw where the canvas is
    koma::doc::Page* sheet = activePage();
    if (!sheet || !sheet->scene) return true;  // no sheet yet: an ordinary page

    m_animateSheetPageId = sheet->id;
    koma::anim::Level* level = sheet->scene->levelAt(m_animateLevel);
    if (!level) return true;
    const koma::anim::Exposure cell = level->cell(m_frame);

    if (!cell.empty()) {
        // The frame already has a drawing: the stroke belongs to *its* artwork, so
        // the canvas goes there. This is the flow the design calls "Animate draws
        // the frame", and it is why the artwork banner is no longer a detour.
        const std::uint32_t artworkPage = sheet->artworkPageFor(cell.drawingId());
        if (artworkPage == 0) return true;
        if (pageId() == static_cast<int>(artworkPage)) return true;
        const int index = m_document.pageIndexById(artworkPage);
        if (index < 0) return true;
        m_pageIndex = index;
        if (const koma::doc::Page* target = m_document.pageAt(index))
            m_activeLayerId = target->layers.empty() ? 0 : target->layers.back().id;
        m_animateTargetSwitched = true;
        return true;
    }

    // Blank frame: build the whole document change now, so the stroke has a page to
    // paint into, but do not push it yet — the pending edit must carry the ink.
    const std::uint32_t sheetPageId = sheet->id;
    const std::vector<std::uint8_t> before = koma::anim::serialiseScene(*sheet->scene);
    const koma::anim::DrawingId drawing =
        m_document.addAnimationDrawing(m_pageIndex, sheet->width, sheet->height, {},
                                       m_animateLevel);
    if (drawing == 0) return true;  // nothing created: draw where we are, honestly

    koma::doc::Page* reread = m_document.pageById(sheetPageId);
    if (!reread || !reread->scene) return true;
    koma::anim::Level* target = reread->scene->levelAt(m_animateLevel);
    if (!target) return true;
    if (target->rowCount() <= m_frame)
        target->sheet.resize(static_cast<std::size_t>(m_frame) + 1,
                             koma::anim::Exposure::blank());
    target->sheet[static_cast<std::size_t>(m_frame)] =
        koma::anim::Exposure::ref(static_cast<std::uint16_t>(m_animateLevel), drawing);

    const std::uint32_t artworkId = reread->artworkPageFor(drawing);
    if (artworkId == 0) return true;

    koma::doc::Edit edit;
    edit.kind = koma::doc::EditKind::DrawingCreate;
    edit.label = "New drawing";
    edit.pageId = sheetPageId;
    edit.drawing = drawing;
    edit.linkAfter = artworkId;
    edit.sheetBefore = before;
    edit.sheetAfter = koma::anim::serialiseScene(*reread->scene);
    edit.index = m_document.pageIndexById(artworkId);

    m_pendingCreate = std::move(edit);
    m_pendingArtworkId = artworkId;
    m_pendingSheetPageId = sheetPageId;
    m_pendingArtworkIndex = m_document.pageIndexById(artworkId);

    // Show the page the stroke is about to fill. No signal here: we are under the
    // document lock and the caller emits once it has let go of it.
    const int artworkIndex = m_document.pageIndexById(artworkId);
    if (artworkIndex >= 0) {
        m_pageIndex = artworkIndex;
        if (koma::doc::Page* target = m_document.pageAt(artworkIndex))
            m_activeLayerId = target->layers.empty() ? 0 : target->layers.back().id;
        m_animateTargetSwitched = true;
    }
    return true;
}

bool CanvasController::commitPendingCreateLocked() {
    if (!m_pendingCreate) return false;
    koma::doc::Page* artwork = m_document.pageById(m_pendingArtworkId);
    if (!artwork) {
        abandonPendingCreateLocked();
        return false;
    }
    // The payload is refreshed here, not at press: this is the whole point of
    // building the edit early and pushing it late — the ink the stroke just made is
    // inside the same undo step as the drawing that owns it.
    m_pendingCreate->page = *artwork;
    m_pendingCreate->index = m_document.pageIndexById(m_pendingArtworkId);
    m_history.push(std::move(*m_pendingCreate));
    m_pendingCreate.reset();
    m_pendingArtworkId = 0;
    m_pendingSheetPageId = 0;
    m_pendingArtworkIndex = 0;
    return true;
}

void CanvasController::abandonPendingCreateLocked() {
    if (!m_pendingCreate) return;
    // Nothing was pushed, so nothing may remain: remove the page the stroke was
    // painting into and put the sheet back exactly as it was. A cancelled stroke
    // must be invisible in the document, not merely absent from the undo stack.
    const int artworkIndex = m_document.pageIndexById(m_pendingArtworkId);
    koma::doc::Page* sheet = m_document.pageById(m_pendingSheetPageId);
    if (sheet && sheet->scene && !m_pendingCreate->sheetBefore.empty()) {
        koma::anim::DeserialiseResult loaded =
            koma::anim::deserialiseScene(m_pendingCreate->sheetBefore);
        if (loaded.ok() && loaded.scene) sheet->scene = std::move(*loaded.scene);
    }
    if (artworkIndex >= 0) m_document.pages.erase(m_document.pages.begin() + artworkIndex);
    m_pendingCreate.reset();
    m_pendingArtworkId = 0;
    m_pendingSheetPageId = 0;
    m_pendingArtworkIndex = 0;
    m_pageIndex = m_document.pageCount() > 0
                      ? std::clamp(m_pageIndex, 0, m_document.pageCount() - 1)
                      : 0;
    if (const koma::doc::Page* page = m_document.pageAt(m_pageIndex))
        m_activeLayerId = page->layers.empty() ? 0 : page->layers.back().id;
    // The document is back to where it was; the caller tells QML once it has
    // released the lock (signalling from under it invites a re-entrant deadlock).
    m_animateTargetSwitched = true;
}

bool CanvasController::ensureDrawable(koma::doc::Layer** outLayer, koma::doc::Page** outPage) {
    koma::doc::Page* page = activePage();
    koma::doc::Layer* layer = activeLayer();
    if (!page || !layer) {
        m_refusal = tr("There is no layer to draw on");
        return false;
    }
    if (layer->isTemplate()) {
        m_refusal = tr("The reference template is locked");
        return false;
    }
    if (layer->locked) {
        m_refusal = tr("The active layer is locked");
        return false;
    }
    *outLayer = layer;
    *outPage = page;
    return true;
}

bool CanvasController::beginStrokeSample(const PointerState& state) {
    // D-7: in Animate the stroke's target is the *frame's* drawing, not whatever
    // page happens to be open. This creates the drawing on an empty frame (one
    // pending edit, pushed with the ink at commit) or moves to the existing one.
    ensureAnimateTargetLocked();
    koma::doc::Layer* layer = nullptr;
    koma::doc::Page* page = nullptr;
    if (!ensureDrawable(&layer, &page)) return false;
    if (layer->isVector()) {
        m_refusal = tr("The brush draws on raster layers; a vector layer takes the vector pen");
        return false;
    }
    if (layer->raster.empty()) layer->raster.resize(page->width, page->height);

    const koma::paint::InputSample sample = toInputSample(state);
    // The eraser end of a stylus erases whatever brush is selected: the hand
    // turned the pen around, it did not open a menu.
    m_eraserOverride = state.kind == koma::paint::PointerKind::Eraser;
    const koma::paint::BrushSpec spec = currentSpec();
    m_recorder = std::make_unique<koma::doc::TileRecorder>(layer->raster);
    m_stroke = std::make_unique<koma::paint::LiveStroke>();
    const koma::doc::Rgba colour{30, 30, 34, 255};
    if (!m_stroke->begin(layer->raster, spec, sample, colour, m_recorder.get())) {
        m_stroke.reset();
        m_recorder.reset();
        m_refusal = tr("The stroke could not start");
        return false;
    }
    m_strokePageId = page->id;
    m_strokeLayerId = layer->id;
    m_strokeStartUs = sample.timeUs;
    m_strokeDirty = {};
    m_lastStrokeDirty = {};
    return true;
}

bool CanvasController::continueStrokeSample(const PointerState& state) {
    if (!m_stroke) return false;
    const koma::paint::InputSample sample = toInputSample(state);
    const koma::paint::LiveStroke::Update update = m_stroke->addSample(sample, sample.timeUs);
    m_lastStrokeDirty = update.dirty;
    if (!update.dirty.empty()) m_strokeDirty = doc::unite(m_strokeDirty, update.dirty);
    invalidateLocked(update.dirty);
    return true;
}

bool CanvasController::endStrokeLocked(doc::Rect* dirty, bool* pushed) {
    if (!m_stroke) return false;
    koma::doc::Layer* layer = activeLayer();
    const koma::paint::LiveStroke::Update update = m_stroke->finish(m_clock.nsecsElapsed() / 1000);
    const koma::doc::Rect unionDirty = doc::unite(m_strokeDirty, update.dirty);
    m_strokeDirty = {};
    invalidateLocked(unionDirty);
    bool committed = false;
    bool hasInk = false;
    if (layer && layer->id == m_strokeLayerId && m_recorder) {
        koma::doc::Edit edit = m_recorder->finish(layer->raster, m_strokePageId, m_strokeLayerId,
                                                  "Stroke");
        hasInk = !edit.tiles.empty();
        if (hasInk && !m_pendingCreate) {
            m_history.push(std::move(edit));
            committed = true;
        }
    }
    if (m_pendingCreate) {
        // The stroke's tiles are already in the page this edit carries, so they must
        // not also become a second undo step: one drawing, one history entry.
        if (hasInk) committed = commitPendingCreateLocked();
        else abandonPendingCreateLocked();
    }
    m_stroke.reset();
    m_recorder.reset();
    m_eraserOverride = false;
    if (dirty) *dirty = unionDirty;
    if (pushed) *pushed = committed;
    if (qEnvironmentVariableIsSet("KOMA_CANVAS_TRACE")) {
        qInfo("endStroke: stroke area (%d,%d %dx%d)", unionDirty.x, unionDirty.y,
              unionDirty.width, unionDirty.height);
    }
    return true;
}

bool CanvasController::beginStroke(qreal x, qreal y, qreal pressure) {
    // The single-sample entry point is exactly the "stylus with pressure" case of
    // the general path, not a second input route: it builds the same sample the
    // input item builds.
    PointerState state;
    state.x = static_cast<float>(x);
    state.y = static_cast<float>(y);
    state.pressure = static_cast<float>(std::clamp<qreal>(pressure, 0.0, 1.0));
    state.kind = koma::paint::PointerKind::Stylus;
    state.capabilities = koma::paint::CapPressure;
    state.phase = koma::paint::Phase::Press;
    return handlePointer(state);
}

bool CanvasController::continueStroke(qreal x, qreal y, qreal pressure) {
    PointerState state;
    state.x = static_cast<float>(x);
    state.y = static_cast<float>(y);
    state.pressure = static_cast<float>(std::clamp<qreal>(pressure, 0.0, 1.0));
    state.kind = koma::paint::PointerKind::Stylus;
    state.capabilities = koma::paint::CapPressure;
    state.phase = koma::paint::Phase::Move;
    return handlePointer(state);
}

bool CanvasController::endStroke() {
    QMutexLocker lock(&m_mutex);
    if (!m_stroke) return false;
    doc::Rect dirty{};
    bool pushed = false;
    endStrokeLocked(&dirty, &pushed);
    const QRect repaint = repaintRectFor(dirty);
    lock.unlock();
    if (!repaint.isEmpty()) emit canvasDirty(repaint);
    if (pushed) emit historyChanged();
    return true;
}

void CanvasController::cancelStroke() {
    QMutexLocker lock(&m_mutex);
    if (!m_stroke) {
        m_eraserOverride = false;
        return;
    }
    const bool removed = m_stroke->cancel();
    // A stroke that was cancelled before committing must leave no drawing behind:
    // the pending creation edit was never pushed, so undo it here, by hand.
    abandonPendingCreateLocked();
    m_stroke.reset();
    m_recorder.reset();
    m_eraserOverride = false;
    m_strokeDirty = {};
    m_lastStrokeDirty = {};
    invalidateLocked({-1000000, -1000000, 2000000, 2000000});
    lock.unlock();
    if (!removed) reportError(tr("The stroke could not be cancelled cleanly"));
    emit canvasDirty(QRect(0, 0, m_camera.viewportWidth, m_camera.viewportHeight));
}

void CanvasController::maybeEmitPointerStats() {
    const std::int64_t now = m_clock.nsecsElapsed() / 1000;
    const bool phaseChanged = m_lastPointer.phase != m_lastStatsPhase;
    // 16 ms: the display's own period. Anything faster is a binding re-evaluation
    // nobody can see, on the thread that also has to hand the sample to the painter.
    if (!phaseChanged && now - m_lastStatsEmitUs < 16000) return;
    m_lastStatsEmitUs = now;
    m_lastStatsPhase = m_lastPointer.phase;
    emit pointerStatsChanged();
}

void CanvasController::noteSample(const PointerState& state) {
    m_lastPointer = state;
    switch (state.kind) {
        case koma::paint::PointerKind::Finger:
            ++m_fingerSamples;
            break;
        case koma::paint::PointerKind::Stylus:
        case koma::paint::PointerKind::Eraser:
            ++m_stylusSamples;
            break;
        case koma::paint::PointerKind::Mouse:
            ++m_mouseSamples;
            break;
        case koma::paint::PointerKind::Unknown:
            break;
    }
    // Sampling rate over a quarter-second window: a stylus at 120 Hz and a mouse
    // at 60 Hz look identical per sample and completely different here, which is
    // how a person can tell their events are being coalesced.
    // Rate over a rolling window: the mean rate since the window opened, which is
    // both readable immediately (a short stroke already produces a number) and
    // settled after a quarter second of drawing. Waiting for a full window meant a
    // twenty-sample stroke reported nothing at all.
    if (m_rateWindowUs == 0) m_rateWindowUs = state.arrivalUs;
    ++m_rateCount;
    const std::int64_t span = state.arrivalUs - m_rateWindowUs;
    if (span > 0) {
        m_samplesPerSecond = static_cast<qreal>(m_rateCount) * 1.0e6 / static_cast<qreal>(span);
    }
    if (span >= 250000) {
        m_rateWindowUs = state.arrivalUs;
        m_rateCount = 0;
    }
    m_lastSampleArrivalUs = state.arrivalUs;
}

bool CanvasController::handlePointer(const PointerState& state) {
    QElapsedTimer timer;
    timer.start();

    // One flag for the whole sample, whatever the tool mode: the canvas only needs
    // to know that a line is being laid down right now.
    const bool drawing = state.phase == koma::paint::Phase::Press ||
                         state.phase == koma::paint::Phase::Move;
    if (drawing != m_drawingActive) {
        m_drawingActive = drawing;
        emit drawingActiveChanged();
    }

    if (state.phase == koma::paint::Phase::Cancel) {
        cancelStroke();
        {
            QMutexLocker lock(&m_mutex);
            cancelShape();
            cancelVectorStroke();
            noteSample(state);
        }
        // A cancelled first stroke may have created (and now rolled back) a drawing:
        // the page the canvas shows and the layer list both have to be re-read.
        m_layerModel.refresh();
        // The camera is *not* re-fitted here. It used to be, and it was wrong: the
        // camera frames the page, a cancelled stroke never changed the page, and a
        // two-finger gesture cancels the stroke it began with - so every pinch snapped
        // the view back to zoom-to-fit before the first finger had moved. The page
        // being re-read is a reason to repaint, not a reason to move the camera.
        emit documentChanged();
        emit layersChanged();
        emit cameraChanged();
        emit frameChanged();
        m_latency.noteArrival(m_clock.nsecsElapsed() / 1000);
        m_latency.noteProcessing(static_cast<double>(timer.nsecsElapsed()) / 1.0e6);
        maybeEmitPointerStats();
        emit overlayChanged();
        return false;
    }

    bool ok = false;
    doc::Rect dirty{};
    bool historyPushed = false;
    bool overlay = false;
    bool refused = false;
    QString refusal;
    int resultingMode = 0;
    bool targetSwitched = false;

    {
        QMutexLocker lock(&m_mutex);
        // Latency is timed on this object's clock: the arrival stamp the input
        // item carries uses the item's own clock, and mixing two monotonic clocks
        // produces a number that looks like a measurement and is not one.
        m_latency.noteArrival(m_clock.nsecsElapsed() / 1000);
        noteSample(state);
        m_refusal.clear();
        resultingMode = m_toolMode;

        if (m_toolMode == static_cast<int>(ToolMode::Line) ||
            m_toolMode == static_cast<int>(ToolMode::Curve)) {
            ok = shapePointer(state);
            dirty = m_shapeDirty;
        } else if (m_toolMode == static_cast<int>(ToolMode::VectorPen)) {
            ok = vectorPenPointer(state);
            dirty = m_vectorDirty;
        } else if (m_toolMode == static_cast<int>(ToolMode::VectorSelect)) {
            ok = vectorSelectPointer(state);
            dirty = m_vectorDirty;
        } else if (m_toolMode == static_cast<int>(ToolMode::VectorErase)) {
            ok = vectorErasePointer(state);
            dirty = m_vectorDirty;
        } else if (state.phase == koma::paint::Phase::Press) {
            ok = beginStrokeSample(state);
        } else if (state.phase == koma::paint::Phase::Move) {
            ok = continueStrokeSample(state);
            dirty = m_lastStrokeDirty;
            m_lastStrokeDirty = {};
        } else if (state.phase == koma::paint::Phase::Release) {
            ok = endStrokeLocked(&dirty, &historyPushed);
        }

        m_shapeDirty = {};
        m_vectorDirty = {};
        if (!ok && !m_refusal.isEmpty()) {
            refused = true;
            refusal = m_refusal;
        }
        historyPushed = historyPushed || m_historyPushedThisUpdate;
        m_historyPushedThisUpdate = false;
        overlay = m_overlayThisUpdate;
        m_overlayThisUpdate = false;
        targetSwitched = m_animateTargetSwitched;
        m_animateTargetSwitched = false;
    }

    if (targetSwitched) {
        // The canvas moved to (or created) the frame's artwork while the lock was
        // held. Everything that depends on "which page is open" is told once, here.
        m_layerModel.refresh();
        fitCamera();
        emit documentChanged();
        emit layersChanged();
        emit cameraChanged();
        emit frameChanged();
    }

    // Processing time: the cost of this call, recorded separately from the
    // input-to-paint latency that `notePaint` closes once the frame is out.
    m_latency.noteProcessing(static_cast<double>(timer.nsecsElapsed()) / 1.0e6);
    maybeEmitPointerStats();
    if (overlay) emit overlayChanged();
    if (!dirty.empty()) {
        const QRect repaint = repaintRectFor(dirty);
        if (!repaint.isEmpty()) emit canvasDirty(repaint);
    }
    if (historyPushed) emit historyChanged();
    // Through reportError, so `lastError` and the error signal cannot disagree:
    // a refusal a person cannot see is indistinguishable from a broken tool.
    if (refused) reportError(refusal);
    (void)resultingMode;
    return ok;
}

bool CanvasController::shapePointer(const PointerState& state) {
    if (state.phase == koma::paint::Phase::Press) return beginShape(state);
    if (state.phase == koma::paint::Phase::Move) return updateShape(state);
    if (state.phase == koma::paint::Phase::Release) return finishShape();
    return false;
}

bool CanvasController::beginShape(const PointerState& state) {
    ensureAnimateTargetLocked();
    koma::doc::Layer* layer = nullptr;
    koma::doc::Page* page = nullptr;
    if (!ensureDrawable(&layer, &page)) return false;
    if (layer->isVector()) {
        m_refusal = tr("Shape tools draw on raster layers");
        return false;
    }
    if (layer->raster.empty()) layer->raster.resize(page->width, page->height);
    const koma::paint::InputSample sample = toInputSample(state);
    m_eraserOverride = state.kind == koma::paint::PointerKind::Eraser;
    m_recorder = std::make_unique<koma::doc::TileRecorder>(layer->raster);
    m_shape = std::make_unique<koma::paint::ShapeTool>();
    const koma::paint::ShapeKind kind = m_toolMode == static_cast<int>(ToolMode::Line)
                                            ? koma::paint::ShapeKind::Line
                                            : koma::paint::ShapeKind::Curve;
    if (!m_shape->begin(layer->raster, currentSpec(), koma::doc::Rgba{30, 30, 34, 255}, kind,
                        sample.x, sample.y, m_recorder.get())) {
        m_shape.reset();
        m_recorder.reset();
        m_refusal = tr("The shape could not start");
        return false;
    }
    m_strokePageId = page->id;
    m_strokeLayerId = layer->id;
    m_shapeDirty = m_shape->bounds();
    return true;
}

bool CanvasController::updateShape(const PointerState& state) {
    if (!m_shape) return false;
    const koma::paint::InputSample sample = toInputSample(state);
    const koma::paint::ShapeUpdate update = m_shape->update(sample.x, sample.y);
    invalidateLocked(update.dirty);
    m_shapeDirty = update.dirty;
    return true;
}

bool CanvasController::finishShape() {
    if (!m_shape) return false;
    const koma::paint::ShapeUpdate update = m_shape->finish();
    koma::doc::Layer* layer = activeLayer();
    invalidateLocked(update.dirty);
    bool pushed = false;
    bool hasInk = false;
    if (layer && layer->id == m_strokeLayerId && m_recorder) {
        const char* label = m_toolMode == static_cast<int>(ToolMode::Line) ? "Line" : "Curve";
        koma::doc::Edit edit =
            m_recorder->finish(layer->raster, m_strokePageId, m_strokeLayerId, label);
        hasInk = !edit.tiles.empty();
        if (hasInk && !m_pendingCreate) {
            m_history.push(std::move(edit));
            pushed = true;
        }
    }
    if (m_pendingCreate) {
        if (hasInk) pushed = commitPendingCreateLocked();
        else abandonPendingCreateLocked();
    }
    m_shape.reset();
    m_recorder.reset();
    m_eraserOverride = false;
    m_shapeDirty = update.dirty;
    m_historyPushedThisUpdate = pushed;
    return true;
}

void CanvasController::cancelShape() {
    if (!m_shape) return;
    abandonPendingCreateLocked();
    m_shape->cancel();
    m_shape.reset();
    m_recorder.reset();
    m_eraserOverride = false;
    m_shapeDirty = {};
    m_overlayThisUpdate = true;
}

// --- vector pen ------------------------------------------------------------

koma::doc::Layer* CanvasController::vectorLayer() {
    koma::doc::Layer* layer = activeLayer();
    if (!layer || !layer->isVector() || layer->locked) return nullptr;
    return layer;
}

const koma::doc::Layer* CanvasController::vectorLayer() const {
    // Const lookup: `activeLayer()` is a mutating accessor (it resolves the active
    // id against the page), and a const reader has no business calling it.
    const koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    if (!page) return nullptr;
    const koma::doc::Layer* layer = page->layerById(m_activeLayerId);
    if (!layer || !layer->isVector()) return nullptr;
    return layer;
}

bool CanvasController::vectorPenPointer(const PointerState& state) {
    koma::doc::Layer* layer = vectorLayer();
    if (!layer) {
        m_refusal = tr("The vector pen needs a vector layer: add one in the layer panel");
        return false;
    }
    const koma::paint::InputSample sample = toInputSample(state);
    const koma::paint::BrushSpec spec = koma::paint::brushSpec(koma::paint::BrushId::VectorPen);
    if (state.phase == koma::paint::Phase::Press) {
        m_vectorPoints.clear();
        koma::doc::VectorPoint point;
        point.x = sample.x;
        point.y = sample.y;
        point.radius = koma::paint::radiusForPressure(spec, sample.pressure);
        point.alpha = koma::paint::alphaForPressure(spec, sample.pressure);
        point.pressure = sample.pressure;
        m_vectorPoints.push_back(point);
        m_drawingVector = true;
        m_overlayThisUpdate = true;
        return true;
    }
    if (state.phase == koma::paint::Phase::Move) {
        if (!m_drawingVector) return false;
        const koma::doc::VectorPoint& last = m_vectorPoints.back();
        const float dx = sample.x - last.x;
        const float dy = sample.y - last.y;
        // Decimate: a vector stroke is an editable path, so one point per pixel
        // buys nothing and doubles the file. A quarter of the radius keeps the
        // curve faithful to the hand.
        const float minimum = std::max(0.75f, last.radius * 0.25f);
        if (dx * dx + dy * dy < minimum * minimum) return true;
        koma::doc::VectorPoint point;
        point.x = sample.x;
        point.y = sample.y;
        point.radius = koma::paint::radiusForPressure(spec, sample.pressure);
        point.alpha = koma::paint::alphaForPressure(spec, sample.pressure);
        point.pressure = sample.pressure;
        m_vectorPoints.push_back(point);
        m_overlayThisUpdate = true;
        return true;
    }
    if (state.phase == koma::paint::Phase::Release) return commitVectorStroke();
    return false;
}

void CanvasController::cancelVectorStroke() {
    if (!m_drawingVector) return;
    m_drawingVector = false;
    m_vectorPoints.clear();
    m_overlayThisUpdate = true;
}

bool CanvasController::commitVectorStroke() {
    if (!m_drawingVector) return false;
    m_drawingVector = false;
    m_overlayThisUpdate = true;
    koma::doc::Layer* layer = vectorLayer();
    koma::doc::Page* page = activePage();
    if (!layer || !page || m_vectorPoints.size() < 2) {
        m_vectorPoints.clear();
        return false;
    }
    koma::doc::VectorStroke stroke;
    stroke.tool = static_cast<std::uint16_t>(koma::paint::BrushId::VectorPen);
    stroke.points = m_vectorPoints;
    const doc::Rect bounds = koma::doc::strokeBounds(stroke);
    std::uint32_t id = 0;
    const bool ok = koma::doc::ops::addVectorStroke(m_document, m_history, page->id, layer->id,
                                                    std::move(stroke), &id);
    m_vectorPoints.clear();
    if (!ok) {
        m_refusal = tr("The vector stroke could not be added");
        return false;
    }
    m_selectedStroke = id;
    m_hasSelection = true;
    invalidateLocked(bounds);
    m_vectorDirty = bounds;
    m_historyPushedThisUpdate = true;
    return true;
}

// --- selection and vector editing -----------------------------------------

koma::doc::VectorStroke* CanvasController::selectedStroke() {
    koma::doc::Layer* layer = vectorLayer();
    koma::doc::Page* page = activePage();
    if (!layer || !page || !m_hasSelection) return nullptr;
    return koma::doc::ops::findStroke(m_document, page->id, layer->id, m_selectedStroke);
}

bool CanvasController::selectVectorAt(qreal x, qreal y) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Layer* layer = vectorLayer();
    if (!layer) {
        m_refusal = tr("Selection needs a vector layer");
        lock.unlock();
        reportError(m_refusal);
        return false;
    }
    bool changed = false;
    const bool ok = selectAtLocked(static_cast<float>(x), static_cast<float>(y), &changed);
    lock.unlock();
    if (changed) emit vectorSelectionChanged();
    emit overlayChanged();
    return ok;
}

bool CanvasController::selectAtLocked(float itemX, float itemY, bool* changed) {
    koma::doc::Layer* layer = vectorLayer();
    if (!layer) return false;
    const koma::geom::Vec2 canvas = m_camera.screenToCanvas({itemX, itemY});
    // Topmost first: the stroke a person sees on top is the one they mean when
    // two strokes overlap.
    const float tolerance = std::max(3.0f, 8.0f / std::max(0.05f, m_camera.zoom));
    std::uint32_t found = 0;
    for (auto it = layer->strokes.rbegin(); it != layer->strokes.rend(); ++it) {
        if (koma::doc::strokeHitTest(*it, canvas.x, canvas.y, tolerance)) {
            found = it->id;
            break;
        }
    }
    if (changed) *changed = (found != m_selectedStroke) || ((found != 0) != m_hasSelection);
    m_selectedStroke = found;
    m_hasSelection = found != 0;
    m_overlayThisUpdate = true;
    return m_hasSelection;
}

bool CanvasController::clearVectorSelection() {
    QMutexLocker lock(&m_mutex);
    if (!m_hasSelection) return false;
    m_hasSelection = false;
    m_selectedStroke = 0;
    lock.unlock();
    emit vectorSelectionChanged();
    emit overlayChanged();
    return true;
}

bool CanvasController::vectorSelectPointer(const PointerState& state) {
    const koma::geom::Vec2 canvas =
        m_camera.screenToCanvas({static_cast<float>(state.x), static_cast<float>(state.y)});
    if (state.phase == koma::paint::Phase::Press) {
        koma::doc::VectorStroke* stroke = selectedStroke();
        const float tolerance = std::max(3.0f, 8.0f / std::max(0.05f, m_camera.zoom));
        if (stroke && koma::doc::strokeHitTest(*stroke, canvas.x, canvas.y, tolerance)) {
            // Pressing inside the selection starts a move of that selection.
            m_draggingVector = true;
            m_dragOriginal = stroke->points;
            m_dragStartX = canvas.x;
            m_dragStartY = canvas.y;
            m_dragDx = 0.0f;
            m_dragDy = 0.0f;
            m_dragBounds = koma::doc::strokeBounds(*stroke);
            return true;
        }
        bool changed = false;
        const bool ok = selectAtLocked(state.x, state.y, &changed);
        m_refusal = ok ? QString() : tr("Nothing under the pointer: click a vector stroke");
        return ok;
    }
    if (state.phase == koma::paint::Phase::Move) {
        if (!m_draggingVector) return false;
        koma::doc::VectorStroke* stroke = selectedStroke();
        if (!stroke) return false;
        const float dx = canvas.x - m_dragStartX;
        const float dy = canvas.y - m_dragStartY;
        if (std::abs(dx - m_dragDx) < 0.01f && std::abs(dy - m_dragDy) < 0.01f) return true;
        // Live, but not yet history: restore the original points and translate the
        // stroke, so the hand sees the artwork move without a stroke-list snapshot
        // per mouse-move.
        stroke->points = m_dragOriginal;
        koma::doc::translateStroke(*stroke, dx, dy);
        const doc::Rect now = koma::doc::strokeBounds(*stroke);
        const doc::Rect changed = doc::unite(m_dragBounds, now);
        m_dragDx = dx;
        m_dragDy = dy;
        invalidateLocked(changed);
        m_vectorDirty = changed;
        m_overlayThisUpdate = true;
        return true;
    }
    if (state.phase == koma::paint::Phase::Release) {
        m_overlayThisUpdate = true;
        if (!m_draggingVector) return true;
        m_draggingVector = false;
        koma::doc::VectorStroke* stroke = selectedStroke();
        koma::doc::Layer* layer = vectorLayer();
        koma::doc::Page* page = activePage();
        if (!stroke || !layer || !page) return false;
        stroke->points = m_dragOriginal;  // the undo entry's "before" state
        const float dx = m_dragDx;
        const float dy = m_dragDy;
        const doc::Rect changed = doc::unite(m_dragBounds, koma::doc::strokeBounds(*stroke));
        invalidateLocked(changed);
        m_vectorDirty = changed;
        if (std::abs(dx) < 0.01f && std::abs(dy) < 0.01f) return true;
        m_historyPushedThisUpdate = koma::doc::ops::editVectorStroke(
            m_document, m_history, page->id, layer->id, m_selectedStroke,
            [dx, dy](koma::doc::VectorStroke& target) {
                if (target.points.empty()) return false;
                koma::doc::translateStroke(target, dx, dy);
                return true;
            },
            "Move stroke");
        return true;
    }
    return false;
}

bool CanvasController::vectorErasePointer(const PointerState& state) {
    if (state.phase != koma::paint::Phase::Press) return false;
    koma::doc::Layer* layer = vectorLayer();
    if (!layer) {
        m_refusal = tr("Vector erasure needs a vector layer");
        return false;
    }
    const koma::geom::Vec2 canvas =
        m_camera.screenToCanvas({static_cast<float>(state.x), static_cast<float>(state.y)});
    const float tolerance = std::max(3.0f, 8.0f / std::max(0.05f, m_camera.zoom));
    std::uint32_t found = 0;
    for (auto it = layer->strokes.rbegin(); it != layer->strokes.rend(); ++it) {
        if (koma::doc::strokeHitTest(*it, canvas.x, canvas.y, tolerance)) {
            found = it->id;
            break;
        }
    }
    if (found == 0) {
        m_refusal = tr("No vector stroke under the eraser");
        return false;
    }
    return eraseStrokeAt(found);
}

bool CanvasController::eraseStrokeAt(std::uint32_t strokeId) {
    koma::doc::Layer* layer = vectorLayer();
    koma::doc::Page* page = activePage();
    if (!layer || !page) {
        m_refusal = tr("Erasure needs a vector layer");
        return false;
    }
    const koma::doc::VectorStroke* stroke =
        koma::doc::ops::findStroke(m_document, page->id, layer->id, strokeId);
    const doc::Rect bounds = stroke ? koma::doc::strokeBounds(*stroke) : doc::Rect{};
    if (!koma::doc::ops::removeVectorStroke(m_document, m_history, page->id, layer->id, strokeId)) {
        m_refusal = tr("Nothing was erased");
        return false;
    }
    if (m_selectedStroke == strokeId) {
        m_selectedStroke = 0;
        m_hasSelection = false;
    }
    invalidateLocked(bounds);
    m_vectorDirty = bounds;
    m_historyPushedThisUpdate = true;
    m_overlayThisUpdate = true;
    return true;
}

bool CanvasController::eraseVectorAt(qreal x, qreal y) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Layer* layer = vectorLayer();
    if (!layer) {
        m_refusal = tr("Vector erasure needs a vector layer");
        lock.unlock();
        reportError(m_refusal);
        return false;
    }
    const koma::geom::Vec2 canvas =
        m_camera.screenToCanvas({static_cast<float>(x), static_cast<float>(y)});
    const float tolerance = std::max(3.0f, 8.0f / std::max(0.05f, m_camera.zoom));
    std::uint32_t found = 0;
    for (auto it = layer->strokes.rbegin(); it != layer->strokes.rend(); ++it) {
        if (koma::doc::strokeHitTest(*it, canvas.x, canvas.y, tolerance)) {
            found = it->id;
            break;
        }
    }
    if (found == 0) {
        m_refusal = tr("No vector stroke under the eraser");
        lock.unlock();
        reportError(m_refusal);
        return false;
    }
    const bool ok = eraseStrokeAt(found);
    const bool pushed = m_historyPushedThisUpdate;
    const bool overlay = m_overlayThisUpdate;
    const QRect repaint = repaintRectFor(m_vectorDirty);
    m_historyPushedThisUpdate = false;
    m_overlayThisUpdate = false;
    m_vectorDirty = {};
    lock.unlock();
    if (pushed) emit historyChanged();
    emit vectorSelectionChanged();
    if (overlay) emit overlayChanged();
    if (!repaint.isEmpty()) emit canvasDirty(repaint);
    return ok;
}

bool CanvasController::transformSelected(TransformOp op, float amount) {
    koma::doc::Layer* layer = vectorLayer();
    koma::doc::Page* page = activePage();
    if (!layer || !page || !m_hasSelection) {
        m_refusal = tr("Select a vector stroke first");
        return false;
    }
    const koma::doc::VectorStroke* before =
        koma::doc::ops::findStroke(m_document, page->id, layer->id, m_selectedStroke);
    if (!before) {
        m_refusal = tr("The selected stroke is gone");
        return false;
    }
    const doc::Rect bounds = koma::doc::strokeBounds(*before);
    // About the selection's own centre: scaling or rotating about the page origin
    // would fling the artwork across the page, which is never what "make it
    // bigger" or "turn it" means.
    const float cx = static_cast<float>(bounds.x) + static_cast<float>(bounds.width) * 0.5f;
    const float cy = static_cast<float>(bounds.y) + static_cast<float>(bounds.height) * 0.5f;
    const char* label = op == TransformOp::Move ? "Move stroke"
                                                : (op == TransformOp::Scale ? "Scale stroke"
                                                                            : "Rotate stroke");
    const bool ok = koma::doc::ops::editVectorStroke(
        m_document, m_history, page->id, layer->id, m_selectedStroke,
        [op, amount, cx, cy](koma::doc::VectorStroke& stroke) {
            if (stroke.points.empty()) return false;
            switch (op) {
                case TransformOp::Move:
                    koma::doc::translateStroke(stroke, amount, 0.0f);
                    break;
                case TransformOp::Scale:
                    koma::doc::scaleStroke(stroke, cx, cy, amount);
                    break;
                case TransformOp::Rotate:
                    koma::doc::rotateStroke(stroke, cx, cy, amount);
                    break;
            }
            return true;
        },
        label);
    if (!ok) return false;
    const koma::doc::VectorStroke* after =
        koma::doc::ops::findStroke(m_document, page->id, layer->id, m_selectedStroke);
    const doc::Rect afterBounds = after ? koma::doc::strokeBounds(*after) : doc::Rect{};
    invalidateLocked(doc::unite(bounds, afterBounds));
    m_vectorDirty = doc::unite(bounds, afterBounds);
    m_historyPushedThisUpdate = true;
    m_overlayThisUpdate = true;
    return true;
}

bool CanvasController::nudgeSelectedVector(qreal dx, qreal dy) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Layer* layer = vectorLayer();
    koma::doc::Page* page = activePage();
    bool ok = false;
    doc::Rect dirty{};
    if (!layer || !page || !m_hasSelection) {
        m_refusal = tr("Select a vector stroke first");
        lock.unlock();
        reportError(m_refusal);
        return false;
    }
    const koma::doc::VectorStroke* before =
        koma::doc::ops::findStroke(m_document, page->id, layer->id, m_selectedStroke);
    const doc::Rect bounds = before ? koma::doc::strokeBounds(*before) : doc::Rect{};
    const float fdx = static_cast<float>(dx);
    const float fdy = static_cast<float>(dy);
    ok = koma::doc::ops::editVectorStroke(
        m_document, m_history, page->id, layer->id, m_selectedStroke,
        [fdx, fdy](koma::doc::VectorStroke& stroke) {
            if (stroke.points.empty()) return false;
            koma::doc::translateStroke(stroke, fdx, fdy);
            return true;
        },
        "Move stroke");
    const koma::doc::VectorStroke* after =
        koma::doc::ops::findStroke(m_document, page->id, layer->id, m_selectedStroke);
    const doc::Rect afterBounds = after ? koma::doc::strokeBounds(*after) : doc::Rect{};
    dirty = doc::unite(bounds, afterBounds);
    invalidateLocked(dirty);
    const QRect repaint = repaintRectFor(dirty);
    lock.unlock();
    if (ok) emit historyChanged();
    emit vectorSelectionChanged();
    emit overlayChanged();
    if (!repaint.isEmpty()) emit canvasDirty(repaint);
    return ok;
}

bool CanvasController::scaleSelectedVectorBy(qreal factor) {
    QMutexLocker lock(&m_mutex);
    if (factor <= 0.0) {
        m_refusal = tr("The scale factor must be positive");
        lock.unlock();
        reportError(m_refusal);
        return false;
    }
    const bool ok = transformSelected(TransformOp::Scale, static_cast<float>(factor));
    const QRect repaint = repaintRectFor(m_vectorDirty);
    const bool pushed = m_historyPushedThisUpdate;
    m_historyPushedThisUpdate = false;
    m_vectorDirty = {};
    m_overlayThisUpdate = false;
    lock.unlock();
    if (!ok) {
        reportError(m_refusal);
        return false;
    }
    if (pushed) emit historyChanged();
    emit vectorSelectionChanged();
    emit overlayChanged();
    if (!repaint.isEmpty()) emit canvasDirty(repaint);
    return true;
}

bool CanvasController::rotateSelectedVectorBy(qreal degrees) {
    QMutexLocker lock(&m_mutex);
    const bool ok = transformSelected(TransformOp::Rotate, static_cast<float>(degrees));
    const QRect repaint = repaintRectFor(m_vectorDirty);
    const bool pushed = m_historyPushedThisUpdate;
    m_historyPushedThisUpdate = false;
    m_vectorDirty = {};
    m_overlayThisUpdate = false;
    lock.unlock();
    if (!ok) {
        reportError(m_refusal);
        return false;
    }
    if (pushed) emit historyChanged();
    emit vectorSelectionChanged();
    emit overlayChanged();
    if (!repaint.isEmpty()) emit canvasDirty(repaint);
    return true;
}

bool CanvasController::deleteSelectedVector() {
    QMutexLocker lock(&m_mutex);
    if (!m_hasSelection) {
        m_refusal = tr("Select a vector stroke first");
        lock.unlock();
        reportError(m_refusal);
        return false;
    }
    const bool ok = eraseStrokeAt(m_selectedStroke);
    const bool pushed = m_historyPushedThisUpdate;
    const QRect repaint = repaintRectFor(m_vectorDirty);
    m_historyPushedThisUpdate = false;
    m_vectorDirty = {};
    m_overlayThisUpdate = false;
    lock.unlock();
    if (pushed) emit historyChanged();
    emit vectorSelectionChanged();
    emit overlayChanged();
    if (!repaint.isEmpty()) emit canvasDirty(repaint);
    return ok;
}

std::vector<koma::doc::VectorPoint> CanvasController::vectorPreview() const {
    QMutexLocker lock(&m_mutex);
    return m_vectorPoints;
}

koma::doc::Rect CanvasController::selectedVectorBounds() const {
    QMutexLocker lock(&m_mutex);
    if (!m_hasSelection) return {};
    koma::doc::Document& document = const_cast<koma::doc::Document&>(m_document);
    const koma::doc::Page* page = document.pageAt(m_pageIndex);
    const koma::doc::Layer* layer = vectorLayer();
    if (!page || !layer) return {};
    const koma::doc::VectorStroke* stroke =
        koma::doc::ops::findStroke(document, page->id, layer->id, m_selectedStroke);
    return stroke ? koma::doc::strokeBounds(*stroke) : koma::doc::Rect{};
}

bool CanvasController::isVectorLayer() const {
    QMutexLocker lock(&m_mutex);
    return vectorLayer() != nullptr;
}

int CanvasController::vectorStrokeCount() const {
    QMutexLocker lock(&m_mutex);
    const koma::doc::Layer* layer = vectorLayer();
    return layer ? static_cast<int>(layer->strokes.size()) : 0;
}

QString CanvasController::vectorSelectionLabel() const {
    QMutexLocker lock(&m_mutex);
    if (!m_hasSelection) return QStringLiteral("none");
    koma::doc::Document& document = const_cast<koma::doc::Document&>(m_document);
    const koma::doc::Page* page = document.pageAt(m_pageIndex);
    const koma::doc::Layer* layer = vectorLayer();
    if (!page || !layer) return QStringLiteral("none");
    const koma::doc::VectorStroke* stroke =
        koma::doc::ops::findStroke(document, page->id, layer->id, m_selectedStroke);
    if (!stroke) return QStringLiteral("none");
    return QStringLiteral("#%1 · %2 points").arg(stroke->id).arg(stroke->points.size());
}

QStringList CanvasController::toolModeNames() const {
    return {tr("Brush"), tr("Line"), tr("Curve"), tr("Vector pen"), tr("Select"),
            tr("Vector erase")};
}

void CanvasController::setToolMode(int mode) {
    const int clamped = std::clamp(mode, 0, 5);
    if (clamped == m_toolMode) return;
    // Changing mode mid-stroke would leave half a stroke behind: finish what the
    // hand already committed to before switching tools.
    endStroke();
    {
        QMutexLocker lock(&m_mutex);
        cancelShape();
        cancelVectorStroke();
        m_toolMode = clamped;
        m_hasSelection = clamped == static_cast<int>(ToolMode::VectorSelect) && m_hasSelection;
        if (clamped != static_cast<int>(ToolMode::VectorSelect)) m_hasSelection = false;
    }
    emit toolChanged();
    emit vectorSelectionChanged();
    emit overlayChanged();
}

QString CanvasController::toolName() const {
    QMutexLocker lock(&m_mutex);
    if (m_brushIndex < 0 || m_brushIndex >= static_cast<int>(m_specs.size()))
        return QStringLiteral("Brush");
    return QString::fromUtf8(m_specs[static_cast<std::size_t>(m_brushIndex)].name);
}

qreal CanvasController::brushSize() const {
    QMutexLocker lock(&m_mutex);
    if (m_brushIndex < 0 || m_brushIndex >= static_cast<int>(m_specs.size())) return 6.0;
    return static_cast<qreal>(m_specs[static_cast<std::size_t>(m_brushIndex)].radiusPx);
}
void CanvasController::setBrushSize(qreal size) {
    if (!isFiniteNumber(size)) return;
    {
        QMutexLocker lock(&m_mutex);
        if (m_brushIndex < 0 || m_brushIndex >= static_cast<int>(m_specs.size())) return;
        const qreal clamped = std::clamp<qreal>(size, 0.5, 128.0);
        if (qFuzzyCompare(clamped,
                          static_cast<qreal>(
                              m_specs[static_cast<std::size_t>(m_brushIndex)].radiusPx)))
            return;
        m_specs[static_cast<std::size_t>(m_brushIndex)].radiusPx = static_cast<float>(clamped);
    }
    emit toolChanged();
}

koma::paint::BrushSpec CanvasController::previewSpec() const {
    QMutexLocker lock(&m_mutex);
    return currentSpec();
}

qreal CanvasController::toolSize() const { return brushSize(); }
void CanvasController::setToolSize(qreal size) {
    if (!isFiniteNumber(size)) return; setBrushSize(size); }

namespace {
koma::paint::BrushSpec* specAt(std::vector<koma::paint::BrushSpec>& specs, int index) {
    if (index < 0 || index >= static_cast<int>(specs.size())) return nullptr;
    return &specs[static_cast<std::size_t>(index)];
}
//! The const overload the getters use: they are const members, so they may not
//! hand out a mutable reference to the spec table.
const koma::paint::BrushSpec* constSpecAt(const std::vector<koma::paint::BrushSpec>& specs,
                                           int index) {
    if (index < 0 || index >= static_cast<int>(specs.size())) return nullptr;
    return &specs[static_cast<std::size_t>(index)];
}
}  // namespace

qreal CanvasController::toolOpacity() const {
    QMutexLocker lock(&m_mutex);
    const koma::paint::BrushSpec* spec = constSpecAt(m_specs, m_brushIndex);
    return spec ? static_cast<qreal>(spec->alpha) : 1.0;
}

void CanvasController::setToolOpacity(qreal opacity) {
    if (!isFiniteNumber(opacity)) return;
    {
        QMutexLocker lock(&m_mutex);
        koma::paint::BrushSpec* spec = specAt(m_specs, m_brushIndex);
        if (!spec) return;
        const qreal clamped = std::clamp<qreal>(opacity, 0.01, 1.0);
        if (qFuzzyCompare(clamped, static_cast<qreal>(spec->alpha))) return;
        spec->alpha = static_cast<float>(clamped);
    }
    emit toolChanged();
}

qreal CanvasController::toolHardness() const {
    QMutexLocker lock(&m_mutex);
    const koma::paint::BrushSpec* spec = constSpecAt(m_specs, m_brushIndex);
    return spec ? static_cast<qreal>(spec->hardness) : 0.8;
}

void CanvasController::setToolHardness(qreal hardness) {
    if (!isFiniteNumber(hardness)) return;
    {
        QMutexLocker lock(&m_mutex);
        koma::paint::BrushSpec* spec = specAt(m_specs, m_brushIndex);
        if (!spec) return;
        const qreal clamped = std::clamp<qreal>(hardness, 0.0, 1.0);
        if (qFuzzyCompare(clamped, static_cast<qreal>(spec->hardness))) return;
        spec->hardness = static_cast<float>(clamped);
    }
    emit toolChanged();
}

qreal CanvasController::toolPressureWidth() const {
    QMutexLocker lock(&m_mutex);
    const koma::paint::BrushSpec* spec = constSpecAt(m_specs, m_brushIndex);
    return spec ? static_cast<qreal>(spec->pressureWidth) : 0.5;
}

void CanvasController::setToolPressureWidth(qreal share) {
    if (!isFiniteNumber(share)) return;
    {
        QMutexLocker lock(&m_mutex);
        koma::paint::BrushSpec* spec = specAt(m_specs, m_brushIndex);
        if (!spec) return;
        const qreal clamped = std::clamp<qreal>(share, 0.0, 1.0);
        if (qFuzzyCompare(clamped, static_cast<qreal>(spec->pressureWidth))) return;
        spec->pressureWidth = static_cast<float>(clamped);
    }
    emit toolChanged();
}

qreal CanvasController::toolPressureAlpha() const {
    QMutexLocker lock(&m_mutex);
    const koma::paint::BrushSpec* spec = constSpecAt(m_specs, m_brushIndex);
    return spec ? static_cast<qreal>(spec->pressureAlpha) : 0.4;
}

void CanvasController::setToolPressureAlpha(qreal share) {
    if (!isFiniteNumber(share)) return;
    {
        QMutexLocker lock(&m_mutex);
        koma::paint::BrushSpec* spec = specAt(m_specs, m_brushIndex);
        if (!spec) return;
        const qreal clamped = std::clamp<qreal>(share, 0.0, 1.0);
        if (qFuzzyCompare(clamped, static_cast<qreal>(spec->pressureAlpha))) return;
        spec->pressureAlpha = static_cast<float>(clamped);
    }
    emit toolChanged();
}

qreal CanvasController::toolSpacing() const {
    QMutexLocker lock(&m_mutex);
    const koma::paint::BrushSpec* spec = constSpecAt(m_specs, m_brushIndex);
    return spec ? static_cast<qreal>(spec->spacingRatio) : 0.2;
}

void CanvasController::setToolSpacing(qreal ratio) {
    if (!isFiniteNumber(ratio)) return;
    {
        QMutexLocker lock(&m_mutex);
        koma::paint::BrushSpec* spec = specAt(m_specs, m_brushIndex);
        if (!spec) return;
        const qreal clamped = std::clamp<qreal>(ratio, 0.02, 1.5);
        if (qFuzzyCompare(clamped, static_cast<qreal>(spec->spacingRatio))) return;
        spec->spacingRatio = static_cast<float>(clamped);
    }
    emit toolChanged();
}

qreal CanvasController::toolStabilise() const {
    QMutexLocker lock(&m_mutex);
    const koma::paint::BrushSpec* spec = constSpecAt(m_specs, m_brushIndex);
    return spec ? static_cast<qreal>(spec->stabiliseWeight) : 0.25;
}

void CanvasController::setToolStabilise(qreal weight) {
    if (!isFiniteNumber(weight)) return;
    {
        QMutexLocker lock(&m_mutex);
        koma::paint::BrushSpec* spec = specAt(m_specs, m_brushIndex);
        if (!spec) return;
        const qreal clamped = std::clamp<qreal>(weight, 0.0, 0.95);
        if (qFuzzyCompare(clamped, static_cast<qreal>(spec->stabiliseWeight))) return;
        spec->stabiliseWeight = static_cast<float>(clamped);
    }
    emit toolChanged();
}

qreal CanvasController::toolPredictMs() const {
    QMutexLocker lock(&m_mutex);
    const koma::paint::BrushSpec* spec = constSpecAt(m_specs, m_brushIndex);
    return spec ? static_cast<qreal>(spec->predictMs) : 0.0;
}

void CanvasController::setToolPredictMs(qreal ms) {
    if (!isFiniteNumber(ms)) return;
    {
        QMutexLocker lock(&m_mutex);
        koma::paint::BrushSpec* spec = specAt(m_specs, m_brushIndex);
        if (!spec) return;
        const qreal clamped = std::clamp<qreal>(ms, 0.0, 30.0);
        if (qFuzzyCompare(clamped, static_cast<qreal>(spec->predictMs))) return;
        spec->predictMs = static_cast<float>(clamped);
    }
    emit toolChanged();
}

qreal CanvasController::toolTaperPx() const {
    QMutexLocker lock(&m_mutex);
    const koma::paint::BrushSpec* spec = constSpecAt(m_specs, m_brushIndex);
    return spec ? static_cast<qreal>(spec->taperEndsPx) : 0.0;
}

void CanvasController::setToolTaperPx(qreal px) {
    if (!isFiniteNumber(px)) return;
    {
        QMutexLocker lock(&m_mutex);
        koma::paint::BrushSpec* spec = specAt(m_specs, m_brushIndex);
        if (!spec) return;
        const qreal clamped = std::clamp<qreal>(px, 0.0, 64.0);
        if (qFuzzyCompare(clamped, static_cast<qreal>(spec->taperEndsPx))) return;
        spec->taperEndsPx = static_cast<float>(clamped);
    }
    emit toolChanged();
}

bool CanvasController::moveSelectedVectorBy(qreal dx, qreal dy) {
    return nudgeSelectedVector(dx, dy);
}

void CanvasController::resetToolDefaults() {
    {
        QMutexLocker lock(&m_mutex);
        koma::paint::BrushSpec* spec = specAt(m_specs, m_brushIndex);
        if (!spec) return;
        *spec = koma::paint::brushSpec(static_cast<koma::paint::BrushId>(m_brushIndex));
    }
    emit toolChanged();
}

// --- latency ---------------------------------------------------------------

void CanvasController::notePaint(double paintMs) {
    // Any thread: the numbers are recorded under the recorder's own lock and read
    // by polling, so the render thread never emits a signal into QML.
    m_latency.notePainted(m_clock.nsecsElapsed() / 1000);
    m_lastPaintMs.store(paintMs, std::memory_order_relaxed);
}

void CanvasController::resetLatency() {
    m_latency.reset();
    maybeEmitPointerStats();
}

qreal CanvasController::latencyLastMs() const {
    return static_cast<qreal>(m_latency.inputToPaint().lastMs);
}
qreal CanvasController::latencyP50Ms() const {
    return static_cast<qreal>(m_latency.inputToPaint().p50Ms);
}
qreal CanvasController::latencyP95Ms() const {
    return static_cast<qreal>(m_latency.inputToPaint().p95Ms);
}
qreal CanvasController::latencyMaxMs() const {
    return static_cast<qreal>(m_latency.inputToPaint().maxMs);
}
int CanvasController::latencyCount() const { return m_latency.inputToPaint().count; }
qreal CanvasController::processingLastMs() const {
    return static_cast<qreal>(m_latency.processing().lastMs);
}
qreal CanvasController::processingP50Ms() const {
    return static_cast<qreal>(m_latency.processing().p50Ms);
}

bool CanvasController::undo() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    const int previousPages = m_document.pageCount();
    if (!m_history.undo(m_document)) {
        const QString why = QString::fromStdString(m_history.lastApplyError());
        lock.unlock();
        reportError(why.isEmpty() ? tr("Nothing to undo") : why);
        return false;
    }
    m_cache.clear();  // undo can change any tile; cheaper than tracking it here
    if (m_document.pageCount() != previousPages) {
        m_pageIndex = std::clamp(m_pageIndex, 0, m_document.pageCount() - 1);
        fitCamera();
    }
    koma::doc::Page* now = m_document.pageAt(m_pageIndex);
    if (now && now->layerById(m_activeLayerId) == nullptr)
        m_activeLayerId = now->layers.empty() ? 0 : now->layers.back().id;
    // A selection can be undone out of existence; the overlay must not point at a
    // stroke that is no longer in the document.
    if (m_hasSelection && !selectedStroke()) {
        m_hasSelection = false;
        m_selectedStroke = 0;
    }
    (void)page;
    lock.unlock();
    notifyDocumentChanged();
    emit historyChanged();
    emit cameraChanged();
    return true;
}

bool CanvasController::redo() {
    QMutexLocker lock(&m_mutex);
    const int previousPages = m_document.pageCount();
    if (!m_history.redo(m_document)) {
        const QString why = QString::fromStdString(m_history.lastApplyError());
        lock.unlock();
        reportError(why.isEmpty() ? tr("Nothing to redo") : why);
        return false;
    }
    m_cache.clear();
    if (m_document.pageCount() != previousPages) {
        m_pageIndex = std::clamp(m_pageIndex, 0, m_document.pageCount() - 1);
        fitCamera();
    }
    koma::doc::Page* now = m_document.pageAt(m_pageIndex);
    if (now && now->layerById(m_activeLayerId) == nullptr)
        m_activeLayerId = now->layers.empty() ? 0 : now->layers.back().id;
    // A selection can be undone out of existence; the overlay must not point at a
    // stroke that is no longer in the document.
    if (m_hasSelection && !selectedStroke()) {
        m_hasSelection = false;
        m_selectedStroke = 0;
    }
    lock.unlock();
    notifyDocumentChanged();
    emit historyChanged();
    emit cameraChanged();
    emit vectorSelectionChanged();
    return true;
}

bool CanvasController::canUndo() const {
    QMutexLocker lock(&m_mutex);
    return m_history.canUndo();
}

bool CanvasController::canRedo() const {
    QMutexLocker lock(&m_mutex);
    return m_history.canRedo();
}

QString CanvasController::undoLabel() const {
    QMutexLocker lock(&m_mutex);
    return QString::fromStdString(m_history.undoLabel());
}

QString CanvasController::redoLabel() const {
    QMutexLocker lock(&m_mutex);
    return QString::fromStdString(m_history.redoLabel());
}

// --- render pass ------------------------------------------------------------

void CanvasController::forEachRenderTile(
    const std::function<void(const doc::TileCoord&, const std::vector<std::uint8_t>&,
                             std::uint64_t)>& fn) {
    // The bytes only, for a caller that wants to measure them: the same
    // `preparePaintFrame` walk, minus the owned copies.
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    if (!page) return;
    const koma::canvas::Frame frame = m_renderer.prepare(m_document, *page, m_camera, m_cache);
    m_lastFrameVisible = static_cast<int>(frame.tilesVisible);
    m_lastFrameRebuilt = static_cast<int>(frame.tilesRebuilt);
    m_lastFrameDrawn = static_cast<int>(frame.tiles.size());
    for (const koma::canvas::VisibleTile& tile : frame.tiles) {
        const koma::canvas::TileKey key{page->id, tile.coord.x, tile.coord.y};
        const std::vector<std::uint8_t>* pixels = nullptr;
        std::uint64_t revision = 0;
        if (!m_cache.get(key, &pixels, &revision) || pixels == nullptr || pixels->empty()) continue;
        fn(tile.coord, *pixels, revision);
    }
}

CanvasController::PaintFrame CanvasController::preparePaintFrame() {
    PaintFrame out;
    QMutexLocker lock(&m_mutex);

    const koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    if (!page) return out;

    // A camera that a gesture has walked off the plane is repaired here rather
    // than trusted: everything below converts canvas coordinates to item
    // coordinates and to tile indices, and both conversions are undefined for a
    // non-finite number.
    m_camera.sanitise();
    const int viewW = m_camera.viewportWidth;
    const int viewH = m_camera.viewportHeight;
    out.itemSize = QSizeF(viewW, viewH);
    out.page = QRectF(0.0, 0.0, page->width, page->height);
    if (viewW > 0 && viewH > 0) {
        QTransform transform;
        transform.translate(viewW * 0.5, viewH * 0.5);
        transform.rotate(m_camera.rotationDeg);
        transform.scale(m_camera.zoom, m_camera.zoom);
        transform.translate(-m_camera.centre.x, -m_camera.centre.y);
        out.canvasToItem = transform;
    }
    // Smooth sampling is the right default when the view is still, and the wrong
    // one while a line is being laid down: the artist is looking at the pen tip,
    // not at the page.
    out.smooth = !m_drawingActive;

    const koma::canvas::Frame frame = m_renderer.prepare(m_document, *page, m_camera, m_cache);
    m_lastFrameVisible = static_cast<int>(frame.tilesVisible);
    m_lastFrameRebuilt = static_cast<int>(frame.tilesRebuilt);
    m_lastFrameDrawn = static_cast<int>(frame.tiles.size());

    ++m_displayStamp;
    out.tiles.reserve(frame.tiles.size());
    for (const koma::canvas::VisibleTile& tile : frame.tiles) {
        const koma::canvas::TileKey key{page->id, tile.coord.x, tile.coord.y};
        const std::vector<std::uint8_t>* pixels = nullptr;
        std::uint64_t revision = 0;
        if (!m_cache.get(key, &pixels, &revision) || pixels == nullptr || pixels->empty()) continue;
        if (pixels->size() != koma::canvas::Compositor::kTileBytes) continue;

        DisplayTileEntry& entry = m_displayTiles[key];
        entry.stamp = m_displayStamp;
        if (entry.revision != revision || entry.image.isNull()) {
            // One allocation and one copy per *changed* tile, on the GUI thread,
            // with the document locked: the painter never copies pixels and never
            // touches a cache entry.
            QImage image(static_cast<int>(koma::doc::RasterImage::kTile),
                         static_cast<int>(koma::doc::RasterImage::kTile),
                         QImage::Format_RGBA8888);
            if (image.isNull()) continue;  // out of memory: draw the rest, never crash
            std::memcpy(image.bits(), pixels->data(), koma::canvas::Compositor::kTileBytes);
            entry.image = std::move(image);
            entry.revision = revision;
        }
        DisplayTile display;
        // The tile as it sits on the page, and which part of the 64x64 image that
        // is: a tile at the page's edge is drawn from its own pixels, not a
        // stretched copy of the whole tile.
        const double originX = static_cast<double>(tile.coord.x) * koma::doc::RasterImage::kTile;
        const double originY = static_cast<double>(tile.coord.y) * koma::doc::RasterImage::kTile;
        display.canvasRect = QRectF(static_cast<double>(tile.canvasRect.x),
                                    static_cast<double>(tile.canvasRect.y),
                                    static_cast<double>(tile.canvasRect.width),
                                    static_cast<double>(tile.canvasRect.height));
        display.sourceRect = QRectF(display.canvasRect.x() - originX,
                                    display.canvasRect.y() - originY,
                                    display.canvasRect.width(),
                                    display.canvasRect.height());
        display.image = entry.image;  // implicitly shared: a refcount, not pixels
        display.revision = entry.revision;
        out.tiles.push_back(std::move(display));
    }
    // Anything not in this frame is off screen: drop the entry, so the display
    // copies are bounded by the viewport rather than by everywhere the artist has
    // been. A frame that is still being painted keeps its own reference, which is
    // what makes the eviction safe.
    for (auto it = m_displayTiles.begin(); it != m_displayTiles.end();) {
        if (it->second.stamp != m_displayStamp)
            it = m_displayTiles.erase(it);
        else
            ++it;
    }
    out.tilesDrawn = static_cast<int>(out.tiles.size());

    // Overlays, in item pixels. Computed now, under the same lock: a selection box
    // or a vector preview must not be re-derived from the live document while the
    // render thread is drawing.
    if (!m_vectorPoints.empty()) {
        const float zoom = std::max(0.02f, m_camera.zoom);
        out.overlayCentres.reserve(m_vectorPoints.size());
        for (const koma::doc::VectorPoint& point : m_vectorPoints) {
            const koma::geom::Vec2 screen = m_camera.canvasToScreen({point.x, point.y});
            out.overlayCentres.emplace_back(screen.x, screen.y);
            out.overlayRadius = std::max(out.overlayRadius,
                                         static_cast<double>(std::max(0.75f, point.radius * zoom)));
        }
    }
    if (m_hasSelection) {
        const koma::doc::Layer* layer = vectorLayer();
        const koma::doc::VectorStroke* stroke =
            layer ? koma::doc::ops::findStroke(m_document, page->id, layer->id, m_selectedStroke)
                  : nullptr;
        if (stroke) {
            const koma::doc::Rect bounds = koma::doc::strokeBounds(*stroke);
            if (bounds.width > 0 && bounds.height > 0) {
                const koma::geom::Vec2 topLeft =
                    m_camera.canvasToScreen({static_cast<float>(bounds.x),
                                             static_cast<float>(bounds.y)});
                const koma::geom::Vec2 bottomRight =
                    m_camera.canvasToScreen({static_cast<float>(bounds.right()),
                                             static_cast<float>(bounds.bottom())});
                out.selection = QRectF(QPointF(topLeft.x, topLeft.y),
                                       QPointF(bottomRight.x, bottomRight.y))
                                    .normalized();
            }
        }
    }
    return out;
}

koma::canvas::Camera CanvasController::cameraCopy() const {
    QMutexLocker lock(&m_mutex);
    return m_camera;
}

QPointF CanvasController::mapCanvasToItem(QPointF canvasPoint) const {
    const koma::geom::Vec2 screen =
        m_camera.canvasToScreen({static_cast<float>(canvasPoint.x()),
                                 static_cast<float>(canvasPoint.y())});
    return QPointF(screen.x, screen.y);
}

QPointF CanvasController::mapItemToCanvas(QPointF itemPoint) const {
    const koma::geom::Vec2 canvas = m_camera.screenToCanvas(
        {static_cast<float>(itemPoint.x()), static_cast<float>(itemPoint.y())});
    return QPointF(canvas.x, canvas.y);
}

// --- helpers ----------------------------------------------------------------

QRect CanvasController::repaintRectFor(const doc::Rect& canvasRect) const {
    if (canvasRect.empty()) return {};
    const int tile = doc::RasterImage::kTile;
    const int x0 = (canvasRect.x / tile) * tile;
    const int y0 = (canvasRect.y / tile) * tile;
    const int x1 = ((canvasRect.right() + tile - 1) / tile) * tile;
    const int y1 = ((canvasRect.bottom() + tile - 1) / tile) * tile;
    return QRect(x0, y0, x1 - x0, y1 - y0);
}

void CanvasController::invalidateLocked(const doc::Rect& canvasRect) {
    koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    if (!page) return;
    m_cache.invalidateRect(page->id, canvasRect);
}

void CanvasController::notifyDocumentChanged() {
    // Whatever happened, the active page may look different now: one bump, no
    // pixel hashing, and thumbnails of other pages keep their cache entries.
    if (const doc::Page* page = m_document.pageAt(m_pageIndex))
        m_pageRevisions[page->id] = ++m_revisionClock;
    m_layerModel.refresh();
    const bool nowDirty = dirty();
    emit documentChanged();
    emit layersChanged();
    emit historyChanged();
    if (nowDirty != m_lastDirty) {
        m_lastDirty = nowDirty;
        emit dirtyChanged();
    }
    emit canvasDirty(QRect(0, 0, m_camera.viewportWidth, m_camera.viewportHeight));
}

void CanvasController::reportError(const QString& message) {
    m_lastError = message;
    emit errorOccurred(message);
}

}  // namespace koma::ui
