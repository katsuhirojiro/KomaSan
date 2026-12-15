// Koma-San — X-sheet drawing preview provider (implementation).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
#include "thumbnail_provider.h"

#include <QMutexLocker>

namespace koma::ui {

ThumbnailProvider::ThumbnailProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

QImage ThumbnailProvider::requestImage(const QString& id, QSize* size, const QSize&) {
    QMutexLocker lock(&m_mutex);
    const auto it = m_images.constFind(id);
    if (it == m_images.constEnd()) {
        ++m_failures;
        // 1x1 transparent: the cell simply has no preview yet. The sheet asks again
        // when the revision in its URL changes.
        QImage empty(1, 1, QImage::Format_ARGB32_Premultiplied);
        empty.fill(Qt::transparent);
        if (size) *size = empty.size();
        return empty;
    }
    if (size) *size = it->size();
    return *it;
}

void ThumbnailProvider::publish(const QString& key, int width, int height,
                                const std::vector<std::uint8_t>& rgba) {
    if (width <= 0 || height <= 0 ||
        rgba.size() < static_cast<std::size_t>(width) * height * 4)
        return;
    QMutexLocker lock(&m_mutex);
    if (m_images.contains(key)) {
        m_age[key] = ++m_clock;  // still in use: keep it fresh for the trim
        return;
    }
    // RGBA8888 from the core → one copy into a QImage this provider owns.
    QImage image(rgba.data(), width, height, width * 4, QImage::Format_RGBA8888);
    m_images.insert(key, image.copy());
    m_age.insert(key, ++m_clock);
    ++m_published;
}

int ThumbnailProvider::published() const {
    QMutexLocker lock(&m_mutex);
    return m_published;
}

std::size_t ThumbnailProvider::byteSize() const {
    QMutexLocker lock(&m_mutex);
    std::size_t total = 0;
    for (auto it = m_images.constBegin(); it != m_images.constEnd(); ++it)
        total += std::size_t(it->sizeInBytes());
    return total;
}

int ThumbnailProvider::entryCount() const {
    QMutexLocker lock(&m_mutex);
    return m_images.size();
}

int ThumbnailProvider::failures() const {
    QMutexLocker lock(&m_mutex);
    return m_failures;
}

void ThumbnailProvider::trim(std::size_t keep) {
    QMutexLocker lock(&m_mutex);
    while (static_cast<std::size_t>(m_images.size()) > keep && !m_images.isEmpty()) {
        auto oldest = m_age.begin();
        for (auto it = m_age.begin(); it != m_age.end(); ++it)
            if (it.value() < oldest.value()) oldest = it;
        m_images.remove(oldest.key());
        m_age.erase(oldest);
    }
}

}  // namespace koma::ui
