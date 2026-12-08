// Koma-San — canvas controller implementation.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "canvas_controller.h"

#include <QDebug>

#include "doc/koma_file.h"
#include "doc/layer_ops.h"

#include <QFileInfo>
#include <QMutexLocker>
#include <algorithm>

namespace koma::ui {
namespace {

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
    newIllustration(1600, 1200);
}

CanvasController::~CanvasController() = default;

// --- document ---------------------------------------------------------------

bool CanvasController::newIllustration(int width, int height) {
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
    m_history.clear();
    m_cache.clear();
    m_pageIndex = 0;
    m_activeLayerId = m_document.pageAt(0)->layers.front().id;
    m_camera.setZoom(1.0f);
    fitCamera();
    lock.unlock();
    m_layerModel.refresh();
    emit documentChanged();
    emit layersChanged();
    emit cameraChanged();
    emit historyChanged();
    return true;
}

bool CanvasController::newStoryboard(int pages, int width, int height) {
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
    for (int i = 0; i < pages; ++i) m_document.addPage(width, height, "Page " + std::to_string(i + 1));
    m_document.kind = koma::doc::DocumentKind::Storyboard;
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

bool CanvasController::save(const QString& path) {
    QMutexLocker lock(&m_mutex);
    std::string problem;
    if (!koma::doc::saveDocument(m_document, path.toStdString(), &problem)) {
        lock.unlock();
        reportError(errorText(problem));
        return false;
    }
    return true;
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
    m_cache.clear();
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
    return true;
}

bool CanvasController::deleteActiveLayer() {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    koma::doc::Layer* layer = activeLayer();
    if (!page || !layer) return false;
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

void CanvasController::setZoom(qreal zoom) {
    m_viewAdjusted = true;
    m_camera.setZoom(static_cast<float>(zoom));
    emit cameraChanged();
    // The whole item repaints on a camera change; the tiles themselves are
    // reused, so this is a transform change, not a recomposite.
}

qreal CanvasController::rotation() const { return m_camera.rotationDeg; }

void CanvasController::setRotation(qreal degrees) {
    m_viewAdjusted = true;
    m_camera.setRotation(static_cast<float>(degrees));
    // A camera change is a transform change: cameraChanged repaints the whole
    // item. Emitting a canvas-space rectangle here would have been meaningless,
    // because the item maps canvas rectangles through the very transform that
    // just changed.
    emit cameraChanged();
}

void CanvasController::zoomAt(qreal x, qreal y, qreal zoom) {
    m_viewAdjusted = true;
    m_camera.zoomAt({static_cast<float>(x), static_cast<float>(y)}, static_cast<float>(zoom));
    emit cameraChanged();
}

void CanvasController::panBy(qreal dx, qreal dy) {
    m_viewAdjusted = true;
    m_camera.panByScreen(static_cast<float>(dx), static_cast<float>(dy));
    emit cameraChanged();
}

void CanvasController::rotateBy(qreal degrees) {
    m_viewAdjusted = true;
    m_camera.rotateBy(static_cast<float>(degrees));
    emit cameraChanged();
}

void CanvasController::zoomToFit() {
    m_viewAdjusted = false;
    fitCamera();
    emit cameraChanged();
}

void CanvasController::setViewport(int width, int height) {
    if (width == m_camera.viewportWidth && height == m_camera.viewportHeight) return;
    m_camera.setViewport(width, height);
    // A window resize keeps the page fitted until the person zooms or pans. The
    // previous rule guessed from the zoom value, which stops holding as soon as a
    // fitted page happens to be larger than 1:1.
    if (!m_viewAdjusted) fitCamera();
    emit cameraChanged();
}

void CanvasController::fitCamera() {
    const koma::doc::Page* page = m_document.pageAt(m_pageIndex);
    if (!page) return;
    m_camera.fit(page->width, page->height, 0.05f);
}

// --- tools ------------------------------------------------------------------

QStringList CanvasController::brushNames() const {
    QStringList names;
    for (std::size_t i = 0; i < 6; ++i) {
        names << QString::fromLatin1(
            koma::paint::brushName(static_cast<koma::paint::BrushId>(i)));
    }
    return names;
}

void CanvasController::setBrushIndex(int index) {
    if (index < 0 || index >= 6 || index == m_brushIndex) return;
    m_brushIndex = index;
    emit toolChanged();
}

void CanvasController::setBrushSize(qreal size) {
    const qreal clamped = std::clamp<qreal>(size, 0.5, 128.0);
    if (qFuzzyCompare(clamped, m_brushSize)) return;
    m_brushSize = clamped;
    emit toolChanged();
}

koma::paint::BrushSpec CanvasController::currentSpec() const {
    koma::paint::BrushSpec spec =
        koma::paint::brushSpec(static_cast<koma::paint::BrushId>(m_brushIndex));
    // The size slider scales the tool's own radius rather than replacing it, so
    // each tool keeps its character (docs 18 §6).
    spec.radiusPx = static_cast<float>(m_brushSize);
    return spec;
}

// --- strokes ----------------------------------------------------------------

bool CanvasController::beginStroke(qreal x, qreal y, qreal pressure) {
    QMutexLocker lock(&m_mutex);
    koma::doc::Page* page = activePage();
    koma::doc::Layer* layer = activeLayer();
    if (!page || !layer) {
        lock.unlock();
        reportError(tr("There is no layer to draw on"));
        return false;
    }
    if (layer->isTemplate()) {
        lock.unlock();
        reportError(tr("The reference template is locked"));
        return false;
    }
    if (layer->locked) {
        lock.unlock();
        reportError(tr("The active layer is locked"));
        return false;
    }
    if (layer->isVector()) {
        lock.unlock();
        reportError(tr("Vector layers take vector tools, not the raster pipeline"));
        return false;
    }
    if (layer->raster.empty()) {
        layer->raster.resize(page->width, page->height);
    }

    const koma::geom::Vec2 canvas = m_camera.screenToCanvas(
        {static_cast<float>(x), static_cast<float>(y)});
    koma::paint::InputSample sample;
    sample.x = canvas.x;
    sample.y = canvas.y;
    sample.pressure = static_cast<float>(std::clamp<qreal>(pressure, 0.0, 1.0));
    sample.timeUs = m_clock.elapsed() * 1000;
    sample.kind = koma::paint::PointerKind::Stylus;
    sample.capabilities = koma::paint::CapPressure;

    m_recorder = std::make_unique<koma::doc::TileRecorder>(layer->raster);
    m_stroke = std::make_unique<koma::paint::LiveStroke>();
    const koma::doc::Rgba colour{30, 30, 34, 255};
    if (!m_stroke->begin(layer->raster, currentSpec(), sample, colour, m_recorder.get())) {
        m_stroke.reset();
        m_recorder.reset();
        lock.unlock();
        reportError(tr("The stroke could not start"));
        return false;
    }
    m_strokePageId = page->id;
    m_strokeLayerId = layer->id;
    m_strokeStartUs = sample.timeUs;
    m_strokeDirty = {};
    lock.unlock();
    return true;
}

bool CanvasController::continueStroke(qreal x, qreal y, qreal pressure) {
    QMutexLocker lock(&m_mutex);
    if (!m_stroke) return false;
    const koma::geom::Vec2 canvas = m_camera.screenToCanvas(
        {static_cast<float>(x), static_cast<float>(y)});
    koma::paint::InputSample sample;
    sample.x = canvas.x;
    sample.y = canvas.y;
    sample.pressure = static_cast<float>(std::clamp<qreal>(pressure, 0.0, 1.0));
    sample.timeUs = m_clock.elapsed() * 1000;
    sample.kind = koma::paint::PointerKind::Stylus;
    sample.capabilities = koma::paint::CapPressure;
    const koma::paint::LiveStroke::Update update = m_stroke->addSample(sample, sample.timeUs);
    const koma::doc::Rect dirty = update.dirty;
    if (!dirty.empty()) m_strokeDirty = doc::unite(m_strokeDirty, dirty);
    invalidateLocked(dirty);
    const QRect repaint = repaintRectFor(dirty);
    lock.unlock();
    if (!repaint.isEmpty()) emit canvasDirty(repaint);
    return true;
}

bool CanvasController::endStroke() {
    QMutexLocker lock(&m_mutex);
    if (!m_stroke) return false;
    koma::doc::Layer* layer = activeLayer();
    const koma::paint::LiveStroke::Update update = m_stroke->finish(m_clock.elapsed() * 1000);
    const koma::doc::Rect dirty = doc::unite(m_strokeDirty, update.dirty);
    m_strokeDirty = {};
    invalidateLocked(dirty);
    if (layer && layer->id == m_strokeLayerId && m_recorder) {
        koma::doc::Edit edit = m_recorder->finish(layer->raster, m_strokePageId, m_strokeLayerId,
                                                  "Stroke");
        if (!edit.tiles.empty()) m_history.push(std::move(edit));
    }
    m_stroke.reset();
    m_recorder.reset();
    const QRect repaint = repaintRectFor(dirty);
    if (qEnvironmentVariableIsSet("KOMA_CANVAS_TRACE")) {
        qInfo("endStroke: stroke area (%d,%d %dx%d) repaint (%d,%d %dx%d)", dirty.x, dirty.y,
              dirty.width, dirty.height, repaint.x(), repaint.y(), repaint.width(),
              repaint.height());
    }
    lock.unlock();
    if (!repaint.isEmpty()) emit canvasDirty(repaint);
    emit historyChanged();
    return true;
}

void CanvasController::cancelStroke() {
    QMutexLocker lock(&m_mutex);
    if (!m_stroke) return;
    const bool removed = m_stroke->cancel();
    koma::doc::Layer* layer = activeLayer();
    if (!removed) reportError(tr("The stroke could not be cancelled cleanly"));
    m_stroke.reset();
    m_recorder.reset();
    invalidateLocked({-1000000, -1000000, 2000000, 2000000});
    m_strokeDirty = {};
    (void)layer;
    lock.unlock();
    emit canvasDirty(QRect(0, 0, m_camera.viewportWidth, m_camera.viewportHeight));
}

// --- history ----------------------------------------------------------------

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
    lock.unlock();
    notifyDocumentChanged();
    emit historyChanged();
    emit cameraChanged();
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
    m_layerModel.refresh();
    emit documentChanged();
    emit layersChanged();
    emit historyChanged();
    emit canvasDirty(QRect(0, 0, m_camera.viewportWidth, m_camera.viewportHeight));
}

void CanvasController::reportError(const QString& message) {
    m_lastError = message;
    emit errorOccurred(message);
}

}  // namespace koma::ui
