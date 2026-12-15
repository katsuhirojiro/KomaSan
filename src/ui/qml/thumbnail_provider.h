// Koma-San — the image provider that serves X-sheet drawing previews.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Why a provider at all: a QML `Image` can only take a URL, and the X-sheet has to
// show a preview per visible drawing without loading the drawings. The previews
// themselves are rendered by the *core* thumbnail cache (docs 22 §3) on the GUI
// thread, where the document lives; this class only hands the finished pixels to
// Qt Quick, and it holds no document pointer at all.
//
// That split is the safety property worth stating: `requestImage` may be called
// from the scene graph's render thread, and it can be called concurrently with
// drawing. It therefore only ever touches a mutex-protected hash of `QImage`s.
#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>
#include <QString>
#include <cstdint>
#include <vector>

namespace koma::ui {

class ThumbnailProvider : public QQuickImageProvider {
public:
    ThumbnailProvider();

    //! Thread-safe (render thread): returns the published preview, or a fully
    //! transparent pixel when nothing has been published yet. A missing preview
    //! must never stall the sheet or produce an error state in the UI.
    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override;

    //! GUI thread: publish (or refresh) the preview for `key`. The key carries the
    //! drawing page and its revision, so an updated drawing is a new key and an
    //! unchanged one is a no-op.
    void publish(const QString& key, int width, int height,
                 const std::vector<std::uint8_t>& rgba);

    int published() const;
    int failures() const;
    //! Pixels the provider itself is holding, in bytes. The previews live twice
    //! for a while (the core cache and this map); a benchmark has to be able to
    //! say how much that is.
    std::size_t byteSize() const;
    int entryCount() const;
    //! Drops previews beyond `keep` entries (least recently published first), so a
    //! long session on a big sheet cannot grow without bound.
    void trim(std::size_t keep);

private:
    mutable QMutex m_mutex;
    QHash<QString, QImage> m_images;
    QHash<QString, std::uint64_t> m_age;
    std::uint64_t m_clock = 0;
    int m_published = 0;
    int m_failures = 0;
};

}  // namespace koma::ui
