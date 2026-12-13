// Koma-San — animation ↔ artwork workflow runtime tests (real Qt Quick, offscreen).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The gates this file answers (docs 22):
//   G1  select an exposure, open its artwork, edit it, come back — same drawing,
//       same link; and blank / held / missing / undrawn cells are refused or
//       resolved correctly instead of opening an unrelated page;
//   G2  previews in the sheet: shown for drawn cells, absent for holds and blanks,
//       refreshed when the artwork changes, bounded, and one render per revision;
//   G3  dirty state: Save / Discard / Cancel on close, a failed save that keeps the
//       document dirty, and a second close that does not ask twice unnecessarily;
//   G4  drawing operations through the sheet: copy, renumber, previous/next, undo,
//       redo, save/reopen;
//   G5  the complete workflow, end to end, in one window on one document.
//
// The core half of the same gates is tests/unit/workflow_test.cpp. Neither claims
// anything about how the tablet feels: that needs the device.
#include "brush_preview.h"
#include "canvas_controller.h"
#include "canvas_input_area.h"
#include "canvas_item.h"
#include "controller.h"
#include "thumbnail_provider.h"
#include "workspace_binding.h"
#include "workspace_bridge.h"

#include "sheet_rig.h"

#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWindow>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariant>
#include <QtTest>
#include <cstring>
#include <qqml.h>

using koma::anim::Exposure;
using koma::doc::Document;
using koma::doc::Page;
using koma::ui::CanvasController;
using koma::ui::CanvasItem;
using koma::ui::SheetController;
using koma::ui::ThumbnailProvider;
using koma::ui::WorkspaceBridge;

namespace {

void pump(int ms = 40) {
    QTest::qWait(ms);
    QCoreApplication::processEvents();
}

bool clickButton(QQuickView& view, const QString& objectName) {
    QObject* root = view.rootObject();
    auto* button = root ? root->findChild<QQuickItem*>(objectName) : nullptr;
    if (!button) {
        QStringList names;
        if (root)
            for (QObject* child : root->findChildren<QObject*>())
                if (!child->objectName().isEmpty()) names << child->objectName();
        qWarning("no button named %s (window has: %s)", qPrintable(objectName),
                 qPrintable(names.join(QStringLiteral(", "))));
        return false;
    }
    if (!button->isVisible()) {
        qWarning("button %s exists but is not visible", qPrintable(objectName));
        return false;
    }
    const QPoint centre =
        button->mapToScene(QPointF(button->width() / 2.0, button->height() / 2.0)).toPoint();
    QTest::mouseClick(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, centre);
    pump(40);
    return true;
}

QQuickItem* canvasItemOf(QObject* root) {
    return root ? root->findChild<QQuickItem*>(QStringLiteral("canvasItem")) : nullptr;
}

QPoint windowPointFor(QQuickView& view, CanvasController& controller, qreal canvasX,
                      qreal canvasY) {
    QQuickItem* item = canvasItemOf(view.rootObject());
    if (!item) return QPoint();
    const QPointF itemPoint = controller.mapCanvasToItem(QPointF(canvasX, canvasY));
    return (itemPoint + item->mapToScene(QPointF(0, 0))).toPoint();
}

void dragStroke(QQuickView& view, QPoint from, QPoint to, int steps = 8) {
    auto* window = static_cast<QQuickWindow*>(&view);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from);
    pump(16);
    for (int i = 1; i <= steps; ++i) {
        QTest::mouseMove(window, from + (to - from) * i / steps);
        pump(8);
    }
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, to);
    pump(80);
}

//! Does the preview carry ink, or is it the blank paper it started as?
bool hasInk(const QImage& image) {
    for (int y = 0; y < image.height(); ++y)
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            if (pixel.red() < 245 || pixel.green() < 245 || pixel.blue() < 245) return true;
        }
    return false;
}

QString providerKey(const QString& url) {
    return url.startsWith(QStringLiteral("image://koma-thumb/"))
               ? url.mid(int(std::strlen("image://koma-thumb/")))
               : QString();
}

}  // namespace

class WorkflowTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void openArtworkFromExposure();
    void refusesBlankHeldMissingAndUndrawn();
    void thumbnailsAppearAndInvalidate();
    void unsavedWorkSaveDiscardCancel();
    void replacingTheDocumentAsksOnce();
    void assignDrawingThroughTheSheet();
    void drawingOperationsThroughTheSheet();
    void fullWorkflow();
    void cleanupTestCase();

private:
    //! The shared wiring (tests/qml/sheet_rig.h) plus the helpers only this
    //! suite needs: a drawing on the sheet, and a stroke on the open artwork.
    struct Rig : koma::tests::SheetRig {
        //! Enter Animate on the current page and give it one drawing exposed, held
        //! `hold` rows from `row`. Returns the drawing number, or 0.
        //! Open the X-sheet over the canvas, the way the Animate bar does.
        bool openSheet() {
            if (!clickButton(view, QStringLiteral("animateSheetButton"))) return false;
            pump(60);
            return true;
        }

        int animateWithDrawing(int row = 0, int hold = 1) {
            if (!clickButton(view, QStringLiteral("workspaceAnimate"))) return 0;
            if (!openSheet()) return 0;
            const int number = canvas.newDrawingOnSheet(0);
            if (number <= 0) return 0;
            for (int i = 0; i < hold; ++i)
                if (!sheet.setCell(row + i, 0, number)) return 0;
            sheet.selectCell(row, 0);
            pump(30);
            return number;
        }

        void drawOnActivePage() {
            const QPoint from = windowPointFor(view, canvas, 200, 200);
            const QPoint to = windowPointFor(view, canvas, 700, 500);
            dragStroke(view, from, to);
        }
    };
};

void WorkflowTest::initTestCase() {
    qmlRegisterType<CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
    qRegisterMetaType<QPointF>("QPointF");
}

void WorkflowTest::cleanupTestCase() {}

// ------------------------------------------------------------ G1: navigation

void WorkflowTest::openArtworkFromExposure() {
    Rig rig;
    QVERIFY(rig.open());
    const int number = rig.animateWithDrawing(0, 2);
    QVERIFY2(number > 0, qPrintable(QStringLiteral("could not create a drawing: %1")
                                        .arg(rig.sheet.lastError())));

    const int sheetPage = rig.canvas.pageId();
    const QVariantMap selected = rig.sheet.selectedDrawing();
    QVERIFY2(selected.value(QStringLiteral("valid")).toBool(), "the cell must resolve");
    QCOMPARE(selected.value(QStringLiteral("state")).toString(), QStringLiteral("drawn"));
    const int artworkPage = selected.value(QStringLiteral("artworkPage")).toInt();
    QVERIFY(artworkPage != 0);
    QVERIFY(rig.bridge.canOpenArtwork());

    // Open the drawing's artwork through the button the artist uses.
    QVERIFY(clickButton(rig.window(), QStringLiteral("openArtworkButton")));
    // Opening a drawing stays in Animate: the sheet closes and the canvas shows
    // the drawing, instead of throwing the artist into another workspace.
    QCOMPARE(rig.root()->property("workspace").toInt(), 2);
    QVERIFY2(!rig.root()->property("sheetOpen").toBool(),
             "opening the artwork must close the sheet so the canvas is drawable");
    QCOMPARE(rig.canvas.pageId(), artworkPage);
    QVERIFY(rig.bridge.showingArtwork());
    QVERIFY(!rig.bridge.openedDrawingLabel().isEmpty());
    auto* banner = rig.root()->findChild<QObject*>(QStringLiteral("openedDrawingLabel"));
    QVERIFY(banner != nullptr);
    QVERIFY(!banner->property("text").toString().isEmpty());

    // Draw on it, then come back.
    const std::uint64_t before =
        rig.canvas.activePage()->layers.front().raster.contentHash();
    rig.drawOnActivePage();
    QVERIFY2(rig.canvas.activePage()->layers.front().raster.contentHash() != before,
             "the stroke must land on the drawing's page");
    QVERIFY(rig.canvas.history().canUndo());

    QVERIFY(clickButton(rig.window(), QStringLiteral("returnToSheetButton")));
    QCOMPARE(rig.root()->property("workspace").toInt(), 2);
    QCOMPARE(rig.canvas.pageId(), sheetPage);
    QVERIFY(rig.sheet.bound());
    QCOMPARE(static_cast<int>(rig.sheet.boundPageId()), sheetPage);

    // The selection came back where it was, and the relationship is untouched.
    const QVariantMap again = rig.sheet.selectedDrawing();
    QCOMPARE(again.value(QStringLiteral("row")).toInt(), 0);
    QCOMPARE(again.value(QStringLiteral("artworkPage")).toInt(), artworkPage);
    const Page* page = rig.canvas.document().pageById(std::uint32_t(sheetPage));
    QVERIFY(page && page->scene);
    const std::uint32_t drawing = page->scene->levelAt(0)->cell(0).drawingId();
    QCOMPARE(int(page->artworkPageFor(drawing)), artworkPage);
    // The stroke is still on the artwork page, and undoable from the sheet side.
    QVERIFY(rig.canvas.document().pageById(std::uint32_t(artworkPage))
                ->layers.front().raster.contentHash() != before);
    QCOMPARE(rig.sheet.undoLabel(), QStringLiteral("Stroke"));
    qInfo().noquote() << "workflow: exposure row 0 (drawing" << number << ") -> artwork page"
                      << artworkPage << "-> one stroke -> back to sheet page" << sheetPage;
}

void WorkflowTest::refusesBlankHeldMissingAndUndrawn() {
    Rig rig;
    QVERIFY(rig.open());
    const int number = rig.animateWithDrawing(0, 2);
    QVERIFY(number > 0);
    const int sheetPageId = rig.canvas.pageId();
    const int artworkPage =
        rig.sheet.selectedDrawing().value(QStringLiteral("artworkPage")).toInt();

    // Held: row 1 is the same drawing, so it opens the same page.
    rig.sheet.selectCell(1, 0);
    pump(20);
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("state")).toString(),
             QStringLiteral("held"));
    QVariantMap opened = rig.bridge.openSelectedArtwork();
    QVERIFY(opened.value(QStringLiteral("ok")).toBool());
    QCOMPARE(opened.value(QStringLiteral("pageId")).toInt(), artworkPage);
    QVERIFY(rig.bridge.returnToSheet());

    // Blank: nothing to open, and nothing moves. The rows have to exist for a cell
    // to be selectable, so four blank rows are inserted first.
    QVERIFY(rig.sheet.insertFrames(0, 2, 4));
    rig.sheet.selectCell(3, 0);
    pump(20);
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("state")).toString(),
             QStringLiteral("blank"));
    QVERIFY(!rig.bridge.canOpenArtwork());
    opened = rig.bridge.openSelectedArtwork();
    QCOMPARE(opened.value(QStringLiteral("ok")).toBool(), false);
    QVERIFY(opened.value(QStringLiteral("message")).toString().contains(QStringLiteral("empty")));
    QCOMPARE(rig.canvas.pageId(), sheetPageId);

    // Registered but not drawn: refused, with the drawing named.
    Page* sheetPage = rig.canvas.document().pageById(std::uint32_t(sheetPageId));
    QVERIFY(sheetPage && sheetPage->scene);
    const koma::anim::DrawingId undrawn = sheetPage->scene->allocateDrawingId();
    koma::anim::Drawing entry;
    entry.id = undrawn;
    entry.number = koma::anim::DrawingNumber{42, {}};
    sheetPage->scene->levelAt(0)->addDrawing(entry);
    QVERIFY(rig.sheet.setCell(4, 0, 42));
    rig.sheet.selectCell(4, 0);
    pump(20);
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("state")).toString(),
             QStringLiteral("undrawn"));
    opened = rig.bridge.openSelectedArtwork();
    QCOMPARE(opened.value(QStringLiteral("ok")).toBool(), false);
    QVERIFY(opened.value(QStringLiteral("message")).toString().contains(QStringLiteral("42")));
    QCOMPARE(rig.canvas.pageId(), sheetPageId);

    // Missing: an exposure naming a drawing the column does not have. It is
    // reported, refused, and can be repaired: the document is never corrupted.
    sheetPage = rig.canvas.document().pageById(std::uint32_t(sheetPageId));
    koma::anim::Level* level = sheetPage->scene->levelAt(0);
    const Exposure original = level->cell(5);
    level->sheet[5] = Exposure::ref(0, 999u);
    rig.sheet.selectCell(5, 0);
    pump(20);
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("state")).toString(),
             QStringLiteral("missing"));
    opened = rig.bridge.openSelectedArtwork();
    QCOMPARE(opened.value(QStringLiteral("ok")).toBool(), false);
    QCOMPARE(rig.canvas.pageId(), sheetPageId);
    // Repair: put the cell back, and the document validates again.
    level->sheet[5] = original;
    rig.sheet.selectCell(0, 0);
    pump(20);
    std::string problem;
    QVERIFY2(rig.canvas.document().validate(&problem), qPrintable(QString::fromStdString(problem)));
    QCOMPARE(rig.canvas.pageCount(), 2);  // the sheet page and the drawing's artwork
    qInfo().noquote() << "workflow: blank, held, missing and undrawn cells all refused, pages kept:"
                      << rig.canvas.pageCount();
}

// ------------------------------------------------------------ G2: thumbnails

void WorkflowTest::thumbnailsAppearAndInvalidate() {
    Rig rig;
    QVERIFY(rig.open());
    const int number = rig.animateWithDrawing(0, 2);
    QVERIFY(number > 0);

    // Give the drawing some ink, so a preview has something to show.
    QVERIFY(rig.bridge.openSelectedArtwork().value(QStringLiteral("ok")).toBool());
    pump(60);  // the workspace switch is a QML change: let it happen first
    rig.drawOnActivePage();
    QVERIFY(rig.bridge.returnToSheet());
    pump(40);

    auto cellWithPreview = [&]() -> QVariantMap {
        const QVariantList cells = rig.sheet.cells(0, 8, 0, 1, 0, 0);
        for (const QVariant& value : cells) {
            const QVariantMap cell = value.toMap();
            if (!cell.value(QStringLiteral("thumb")).toString().isEmpty()) return cell;
        }
        return {};
    };
    const QVariantMap drawnCell = cellWithPreview();
    QVERIFY2(!drawnCell.isEmpty(), "a drawn cell must carry a preview");
    QCOMPARE(drawnCell.value(QStringLiteral("state")).toString(), QStringLiteral("drawn"));

    // The held row is the same drawing, so it carries no second preview.
    QVariantMap heldCell;
    for (const QVariant& value : rig.sheet.cells(0, 8, 0, 1, 0, 0)) {
        const QVariantMap cell = value.toMap();
        if (cell.value(QStringLiteral("state")).toString() == QStringLiteral("held"))
            heldCell = cell;
    }
    QVERIFY(!heldCell.isEmpty());
    // A hold is the same drawing on a later frame: it carries the same preview and
    // the same identity, and only its state says it is a hold. (This assertion used
    // to require an empty preview, which is what made a held frame look like an
    // empty one in the grid — the design call is the opposite: the paper stays.)
    QCOMPARE(heldCell.value(QStringLiteral("state")).toString(), QStringLiteral("held"));
    QCOMPARE(heldCell.value(QStringLiteral("thumb")).toString(),
             drawnCell.value(QStringLiteral("thumb")).toString());

    // The provider actually serves the pixels, and they are the artwork's.
    const QString key = providerKey(drawnCell.value(QStringLiteral("thumb")).toString());
    QVERIFY(!key.isEmpty());
    QSize size;
    const QImage preview = rig.provider->requestImage(key, &size, QSize());
    QVERIFY2(size.width() > 1 && size.height() > 1, "the preview must be a real image");
    QVERIFY2(hasInk(preview), "the preview must show the ink, not blank paper");
    QVERIFY(rig.provider->published() > 0);

    // Editing the drawing changes the URL (a new revision), so the sheet reloads
    // that one preview and no other.
    QVERIFY(rig.bridge.openSelectedArtwork().value(QStringLiteral("ok")).toBool());
    pump(60);
    rig.drawOnActivePage();
    QVERIFY(rig.bridge.returnToSheet());
    pump(40);
    const QVariantMap editedCell = cellWithPreview();
    QVERIFY(!editedCell.isEmpty());
    QVERIFY2(editedCell.value(QStringLiteral("thumb")).toString() !=
                 drawnCell.value(QStringLiteral("thumb")).toString(),
             "an edited drawing must get a new preview URL");

    // Bounded memory: the cache never exceeds its budget, and one revision is one
    // render.
    QVERIFY(rig.sheet.thumbnailCache().byteSize() <= rig.sheet.thumbnailCache().budget());
    const std::size_t rendersAfterEdit = rig.sheet.thumbnailCache().renders();
    for (int i = 0; i < 5; ++i) pump(10);
    rig.sheet.cells(0, 8, 0, 1, 0, 0);
    QCOMPARE(rig.sheet.thumbnailCache().renders(), rendersAfterEdit);
    qInfo().noquote() << "workflow: preview" << preview.width() << "x" << preview.height()
                      << "px," << rig.sheet.thumbnailCache().byteSize() << "of"
                      << rig.sheet.thumbnailCache().budget() << "bytes cached,"
                      << rendersAfterEdit << "renders in total, none for the scroll";
}

// ------------------------------------------------------------ G3: dirty state

void WorkflowTest::unsavedWorkSaveDiscardCancel() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString goodPath = dir.filePath(QStringLiteral("project.koma"));

    Rig rig;
    QVERIFY(rig.open());
    auto* dialog = rig.root()->findChild<QObject*>(QStringLiteral("unsavedDialog"));
    QVERIFY(dialog != nullptr);
    auto dialogVisible = [&]() { return dialog->property("visible").toBool(); };

    // A fresh document is clean, and closing it asks nothing.
    QCOMPARE(rig.canvas.dirty(), false);
    rig.window().close();
    pump(40);
    QCOMPARE(dialogVisible(), false);
    QCOMPARE(rig.window().isVisible(), false);
    rig.window().show();
    pump(80);

    // Draw: dirty. Closing is refused and asks once.
    rig.drawOnActivePage();
    QVERIFY(rig.canvas.dirty());
    rig.window().close();
    pump(60);
    QVERIFY2(rig.window().isVisible(), "a dirty document must not close silently");
    QVERIFY(dialogVisible());

    // Cancel: nothing changes, the document is exactly as unsaved as before.
    QVERIFY(clickButton(rig.window(), QStringLiteral("unsavedCancelButton")));
    QVERIFY(!dialogVisible());
    QVERIFY(rig.canvas.dirty());
    QVERIFY(rig.canvas.history().canUndo());

    // A save that fails must not mark the document clean.
    rig.canvas.setCurrentPath(QStringLiteral("/nonexistent-directory/koma/none.koma"));
    QVERIFY(!rig.canvas.saveToCurrentPath());
    QVERIFY2(rig.canvas.dirty(), "a failed save leaves the changes unsaved");

    // Save through the dialog, at a path that works: clean, dialog gone, file there.
    auto* pathField = rig.root()->findChild<QObject*>(QStringLiteral("filePathField"));
    QVERIFY(pathField != nullptr);
    pathField->setProperty("text", goodPath);
    rig.canvas.setCurrentPath(goodPath);
    rig.window().close();
    pump(60);
    QVERIFY(dialogVisible());
    QVERIFY(clickButton(rig.window(), QStringLiteral("unsavedSaveButton")));
    QVERIFY2(!dialogVisible(), "a successful save answers the prompt");
    QCOMPARE(rig.canvas.dirty(), false);
    QVERIFY(QFileInfo::exists(goodPath));

    // Unsaved again: this time the artist chooses to discard, explicitly.
    rig.drawOnActivePage();
    QVERIFY(rig.canvas.dirty());
    rig.window().close();
    pump(60);
    QVERIFY(dialogVisible());
    QVERIFY(clickButton(rig.window(), QStringLiteral("unsavedDiscardButton")));
    QCOMPARE(rig.canvas.dirty(), false);
    rig.window().close();
    pump(60);
    QVERIFY2(!rig.window().isVisible(), "after discarding, the window closes");

    // Reopening the saved file is clean again, and its artwork is the saved artwork.
    rig.window().show();
    pump(60);
    QVERIFY(rig.canvas.load(goodPath));
    pump(60);
    QCOMPARE(rig.canvas.dirty(), false);
    QVERIFY(rig.canvas.pageCount() >= 1);
    qInfo().noquote() << "workflow: close prompts - save wrote" << QFileInfo(goodPath).size()
                      << "bytes and cleared the dirty state, a failed save kept it, discard closed it";
}

void WorkflowTest::replacingTheDocumentAsksOnce() {
    Rig rig;
    QVERIFY(rig.open());
    auto* dialog = rig.root()->findChild<QObject*>(QStringLiteral("unsavedDialog"));
    QVERIFY(dialog != nullptr);
    auto dialogVisible = [&]() { return dialog->property("visible").toBool(); };
    const std::uint32_t pageId = rig.canvas.pageId();

    // Several changes, one prompt per decision — not one per stroke.
    rig.drawOnActivePage();
    rig.drawOnActivePage();
    rig.window().close();
    pump(60);
    QVERIFY(dialogVisible());
    QVERIFY(clickButton(rig.window(), QStringLiteral("unsavedCancelButton")));
    QVERIFY(!dialogVisible());
    QVERIFY(rig.canvas.dirty());
    QVERIFY(rig.canvas.history().canUndo());

    // Replacing the document asks the same question, and Cancel leaves the
    // artwork, its history and the page exactly as they were.
    QVERIFY(QMetaObject::invokeMethod(rig.root(), "requestReplaceDocument",
                                      Q_ARG(QVariant, QStringLiteral("new"))));
    pump(60);
    QVERIFY2(dialogVisible(), "New with unsaved work must ask before replacing it");
    QVERIFY(clickButton(rig.window(), QStringLiteral("unsavedCancelButton")));
    pump(40);
    QVERIFY(!dialogVisible());
    QCOMPARE(rig.canvas.pageId(), pageId);
    QVERIFY(rig.canvas.document().pageById(pageId) != nullptr);
    QVERIFY2(rig.canvas.dirty(), "Cancel leaves the document untouched, so still unsaved");
    QVERIFY(rig.canvas.history().canUndo());
    qInfo().noquote() << "workflow: two edits, one prompt; New with unsaved work asked and"
                      << "Cancel kept page" << pageId << "and its history";
}

// --------------------------------------------------- G4: assign a drawing

void WorkflowTest::assignDrawingThroughTheSheet() {
    Rig rig;
    QVERIFY(rig.open());
    const int first = rig.animateWithDrawing(0, 1);
    QVERIFY(first > 0);
    const int second = rig.canvas.newDrawingOnSheet(0);
    QVERIFY(second > first);
    QVERIFY(rig.sheet.setCell(1, 0, second));
    rig.sheet.selectCell(1, 0);
    pump(40);
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("number")).toInt(), second);

    // The first drawing's artwork, and the page count: assigning must touch
    // neither.
    const koma::doc::Page* page = rig.canvas.document().pageById(rig.sheet.boundPageId());
    QVERIFY2(page && page->scene, "the sheet must be bound");
    const koma::anim::Drawing* firstEntry = page->scene->levelAt(0)
                                                ->findDrawingByNumber(koma::anim::DrawingNumber{first, {}});
    QVERIFY(firstEntry != nullptr);
    const std::uint32_t firstArtwork = page->artworkPageFor(firstEntry->id);
    QVERIFY(firstArtwork != 0);
    const int pagesBefore = rig.canvas.pageCount();
    const std::size_t depthBefore = rig.canvas.history().undoDepth();

    // The choices are this column's drawings, and the combo shows them.
    auto* combo = rig.root()->findChild<QObject*>(QStringLiteral("assignDrawingCombo"));
    QVERIFY(combo != nullptr);
    QVERIFY2(combo->property("count").toInt() >= 2,
             qPrintable(QStringLiteral("choices: %1").arg(combo->property("count").toInt())));
    const QVariantList choices = rig.sheet.drawingChoices();
    int index = -1;
    for (int i = 0; i < choices.size(); ++i)
        if (choices.at(i).toMap().value(QStringLiteral("number")).toInt() == first) index = i;
    QVERIFY2(index >= 0, "drawing 1 must be one of the choices");
    combo->setProperty("currentIndex", index);
    pump(20);

    QVERIFY(clickButton(rig.window(), QStringLiteral("assignDrawingButton")));
    const QVariantMap assigned = rig.sheet.selectedDrawing();
    QCOMPARE(assigned.value(QStringLiteral("number")).toInt(), first);
    QCOMPARE(assigned.value(QStringLiteral("row")).toInt(), 1);
    QCOMPARE(assigned.value(QStringLiteral("level")).toInt(), 0);
    QCOMPARE(assigned.value(QStringLiteral("artworkPage")).toUInt(), firstArtwork);
    // One cell changed. No page was created, no drawing was registered.
    QCOMPARE(rig.canvas.pageCount(), pagesBefore);
    QCOMPARE(rig.canvas.history().undoDepth(), depthBefore + 1);
    QCOMPARE(rig.sheet.undoLabel(), QStringLiteral("Assign drawing 1"));

    // The drawing kept its identity: it is the same registered drawing, with the
    // same artwork, now exposed in two cells.
    page = rig.canvas.document().pageById(rig.sheet.boundPageId());
    firstEntry = page->scene->levelAt(0)->findDrawingByNumber(koma::anim::DrawingNumber{first, {}});
    QVERIFY(firstEntry != nullptr);
    QCOMPARE(page->artworkPageFor(firstEntry->id), firstArtwork);
    QCOMPARE(page->scene->levelAt(0)->cell(1).drawingId(), firstEntry->id);

    // Undo puts the previous drawing back; redo assigns again.
    QVERIFY(rig.sheet.undo());
    pump(20);
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("number")).toInt(), second);
    QVERIFY(rig.sheet.redo());
    pump(20);
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("number")).toInt(), first);

    // A number the column does not have is refused, and nothing is recorded.
    const std::size_t depth = rig.canvas.history().undoDepth();
    QVERIFY(!rig.sheet.assignSelectedDrawing(999));
    QVERIFY(!rig.sheet.lastError().isEmpty());
    QCOMPARE(rig.canvas.history().undoDepth(), depth);
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("number")).toInt(), first);

    // Assigning the drawing that is already there is a no-op, not a history step.
    rig.sheet.selectCell(0, 0);
    pump(20);
    QVERIFY(!rig.sheet.assignSelectedDrawing(first));
    QVERIFY(rig.sheet.lastError().contains(QStringLiteral("already")));
    QCOMPARE(rig.canvas.history().undoDepth(), depth);

    qInfo().noquote() << "workflow: assigned drawing" << first << "to row 1 (kept artwork page"
                      << firstArtwork << ", one history step, undo/redo, no page created);"
                      << "drawing 999 refused";
}

// -------------------------------------------------- G4: drawing operations

void WorkflowTest::drawingOperationsThroughTheSheet() {
    Rig rig;
    QVERIFY(rig.open());
    const int number = rig.animateWithDrawing(0, 2);
    QVERIFY(number > 0);
    rig.sheet.selectCell(0, 0);
    pump(20);

    const int pagesBefore = rig.canvas.pageCount();
    const int sheetPageId = rig.canvas.pageId();

    // Copy through the toolbar button.
    QVERIFY(clickButton(rig.window(), QStringLiteral("copyDrawingButton")));
    QCOMPARE(rig.canvas.pageCount(), pagesBefore + 1);
    const QVariantMap copied = rig.sheet.selectedDrawing();
    QVERIFY2(copied.value(QStringLiteral("state")).toString() == QStringLiteral("drawn"),
             qPrintable(QStringLiteral("state=%1 bound=%2 boundPage=%3 canvasPage=%4 pages=%5 err=%6")
                            .arg(copied.value(QStringLiteral("state")).toString())
                            .arg(int(rig.sheet.bound()))
                            .arg(rig.sheet.boundPageId())
                            .arg(rig.canvas.pageId())
                            .arg(rig.canvas.pageCount())
                            .arg(rig.sheet.lastError())));
    const int copiedNumber = copied.value(QStringLiteral("number")).toInt();
    QVERIFY(copiedNumber > number);
    QCOMPARE(copied.value(QStringLiteral("row")).toInt(), 0);

    // One undo step, and it takes the page, the registration and the cell with it.
    QCOMPARE(rig.sheet.undoLabel(), QStringLiteral("Copy drawing"));
    QVERIFY(rig.sheet.undo());
    pump(20);
    QCOMPARE(rig.canvas.pageCount(), pagesBefore);
    QVERIFY(rig.sheet.redo());
    pump(20);
    QCOMPARE(rig.canvas.pageCount(), pagesBefore + 1);

    // Renumber through the field and the button.
    auto* field = rig.root()->findChild<QObject*>(QStringLiteral("renumberField"));
    QVERIFY(field != nullptr);
    field->setProperty("text", QStringLiteral("77"));
    QVERIFY(clickButton(rig.window(), QStringLiteral("renumberDrawingButton")));
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("number")).toInt(), 77);
    QVERIFY(rig.sheet.undo());
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("number")).toInt(), copiedNumber);
    QVERIFY(rig.sheet.redo());
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("number")).toInt(), 77);

    // A number already in use is refused, and says why.
    QVERIFY(!rig.sheet.renumberSelectedDrawing(number));
    QVERIFY(!rig.sheet.lastError().isEmpty());

    // Previous/next drawing: a hold is the same drawing, so navigation steps over
    // it to the *next different* drawing rather than landing on the same one.
    rig.sheet.selectCell(0, 0);
    pump(20);
    QVERIFY(rig.sheet.selectNextDrawing());
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("row")).toInt(), 1);
    QVERIFY(rig.sheet.selectPreviousDrawing());
    QCOMPARE(rig.sheet.selectedDrawing().value(QStringLiteral("row")).toInt(), 0);
    QVERIFY(!rig.sheet.selectPreviousDrawing());  // nothing before it

    // Save and reopen: the copied drawing, its number and its link survive.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("drawings.koma"));
    rig.canvas.setCurrentPath(path);
    QVERIFY(rig.canvas.saveToCurrentPath());
    const std::uint32_t artworkPage = rig.sheet.selectedDrawing()
                                          .value(QStringLiteral("artworkPage"))
                                          .toUInt();
    QVERIFY(rig.canvas.load(path));
    pump(40);
    const Page* sheePage = rig.canvas.document().pageById(std::uint32_t(sheetPageId));
    QVERIFY2(sheePage && sheePage->scene, "the sheet page must survive the round trip");
    const koma::anim::Drawing* reopened =
        sheePage->scene->levelAt(0)->findDrawingByNumber(koma::anim::DrawingNumber{77, {}});
    QVERIFY(reopened != nullptr);
    QCOMPARE(int(sheePage->artworkPageFor(reopened->id)), int(artworkPage));
    qInfo().noquote() << "workflow: copied to number" << copiedNumber << "then 77, undo and redo kept"
                      << "every link; reopened from" << QFileInfo(path).size() << "bytes";
}

// ------------------------------------------------------------- G5: the whole

void WorkflowTest::fullWorkflow() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("workflow.koma"));

    Rig rig;
    QVERIFY(rig.open());
    // A multipage project, saved and reopened: the workflow starts from a file.
    QVERIFY(rig.canvas.newStoryboard(3, 1600, 1200));
    pump(40);
    rig.canvas.setCurrentPath(path);
    QVERIFY(rig.canvas.saveToCurrentPath());
    QVERIFY(rig.canvas.load(path));
    pump(60);
    QCOMPARE(rig.canvas.pageCount(), 3);

    // 1–2: enter Animate on page 1, two drawings with holds.
    QVERIFY(clickButton(rig.window(), QStringLiteral("workspaceAnimate")));
    const int first = rig.canvas.newDrawingOnSheet(0);
    QVERIFY(first > 0);
    QVERIFY(rig.sheet.setCell(0, 0, first));
    QVERIFY(rig.sheet.setCell(1, 0, first));
    const int second = rig.canvas.newDrawingOnSheet(0);
    QVERIFY(second > first);
    QVERIFY(rig.sheet.setCell(2, 0, second));
    QVERIFY(rig.sheet.setCell(3, 0, second));
    const int sheetPage = rig.canvas.pageId();

    // 3–5: select the first exposure, open its artwork, edit it.
    rig.sheet.selectCell(0, 0);
    pump(20);
    const QVariantMap before = rig.sheet.selectedDrawing();
    const int artworkPage = before.value(QStringLiteral("artworkPage")).toInt();
    QVERIFY(artworkPage != 0);
    const QString thumbBefore = [&] {
        for (const QVariant& value : rig.sheet.cells(0, 6, 0, 1, 0, 0)) {
            const QVariantMap cell = value.toMap();
            if (cell.value(QStringLiteral("row")).toInt() == 0)
                return cell.value(QStringLiteral("thumb")).toString();
        }
        return QString();
    }();
    QVERIFY(!thumbBefore.isEmpty());
    QVERIFY(rig.bridge.openSelectedArtwork().value(QStringLiteral("ok")).toBool());
    pump(60);
    rig.drawOnActivePage();
    QVERIFY(rig.canvas.history().canUndo());

    // 6–7: back in Animate, and the preview changed with the drawing.
    QVERIFY(rig.bridge.returnToSheet());
    pump(60);
    QCOMPARE(rig.root()->property("workspace").toInt(), 2);
    QString thumbAfter;
    for (const QVariant& value : rig.sheet.cells(0, 6, 0, 1, 0, 0)) {
        const QVariantMap cell = value.toMap();
        if (cell.value(QStringLiteral("row")).toInt() == 0)
            thumbAfter = cell.value(QStringLiteral("thumb")).toString();
    }
    QVERIFY2(!thumbAfter.isEmpty() && thumbAfter != thumbBefore,
             "the preview must follow the edit");

    // 8: change exposures — the second drawing now starts one row earlier.
    QVERIFY(rig.sheet.setCell(1, 0, second));
    pump(20);
    QCOMPARE(rig.canvas.document()
                 .pageById(std::uint32_t(sheetPage))
                 ->scene->levelAt(0)
                 ->cell(1)
                 .drawingId(),
             rig.canvas.document()
                 .pageById(std::uint32_t(sheetPage))
                 ->scene->levelAt(0)
                 ->findDrawingByNumber(koma::anim::DrawingNumber{second, {}})
                 ->id);

    // 9: undo and redo the exposure change, across the drawing edit.
    QVERIFY(rig.canvas.undo());  // the cell
    pump(20);
    QVERIFY(rig.canvas.undo());  // the stroke (one stack, one order)
    pump(20);
    QVERIFY(rig.canvas.redo());
    QVERIFY(rig.canvas.redo());
    pump(20);

    // 10–11: save, reopen, and check every relationship.
    QVERIFY(rig.canvas.saveToCurrentPath());
    QVERIFY(rig.canvas.load(path));
    pump(80);
    const Page* reopened = rig.canvas.document().pageById(std::uint32_t(sheetPage));
    QVERIFY2(reopened && reopened->scene, "the X-sheet must come back");
    const koma::anim::Level* level = reopened->scene->levelAt(0);
    const koma::anim::Drawing* reopenedFirst =
        level->findDrawingByNumber(koma::anim::DrawingNumber{first, {}});
    const koma::anim::Drawing* reopenedSecond =
        level->findDrawingByNumber(koma::anim::DrawingNumber{second, {}});
    QVERIFY(reopenedFirst && reopenedSecond);
    // What must survive is the relationship the artist reads off the sheet: the
    // first cell exposes drawing `first`, the second exposes `second`. Ids are
    // internal and are checked where they are created, not across a file.
    QCOMPARE(level->cell(0).drawingId(), reopenedFirst->id);
    QVERIFY2(level->cell(1).drawingId() == reopenedSecond->id,
             qPrintable(QStringLiteral("cell 1 exposes %1, drawing %2 has id %3, id of the "
                                       "drawing numbered %4 is %5")
                            .arg(level->cell(1).drawingId())
                            .arg(second)
                            .arg(reopenedSecond->id)
                            .arg(level->drawings.empty() ? 0 : level->drawings.front().number.value)
                            .arg(level->drawings.empty() ? 0 : level->drawings.front().id)));
    const std::uint32_t reopenedArtwork = reopened->artworkPageFor(reopenedFirst->id);
    QVERIFY(reopenedArtwork != 0);
    QCOMPARE(int(reopenedArtwork), artworkPage);
    QVERIFY(!reopened->scene->levelAt(0)->cell(2).empty());
    std::string problem;
    QVERIFY2(rig.canvas.document().validate(&problem), qPrintable(QString::fromStdString(problem)));
    qInfo().noquote() << "workflow: end to end -" << rig.canvas.pageCount() << "pages, drawings"
                      << first << "and" << second << "reopened, artwork page" << artworkPage;
}

QTEST_MAIN(WorkflowTest)
#include "workflow_test.moc"
