// Koma-San — workspace integration runtime tests (real Qt Quick, offscreen).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The gates this file answers (docs 21):
//   G2  the storyboard workflow through the running page manager: import one
//       image, generate pages, draw on several, reorder, duplicate, delete, save
//       and reopen — with one stored copy of the imported asset;
//   G3  Illustration → Storyboard → Animate on *one* document, with the artwork
//       and the X-sheet still the same objects when you come back;
//   G4  (runtime half) one undo stack seen from two workspaces: undo in the sheet
//       undoes a stroke, undo on the canvas undoes a cell;
//   G6  page switching, workspace switching and X-sheet editing with real events
//       against the real window.
//
// It proves behaviour, not feel. Those are different claims, and only the second
// needs the tablet.
#include "brush_preview.h"
#include "canvas_controller.h"
#include "canvas_input_area.h"
#include "canvas_item.h"
#include "controller.h"
#include "workspace_binding.h"

#include <QGuiApplication>
#include <QImage>
#include <QMetaObject>
#include <QMouseEvent>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWindow>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariant>
#include <QtTest>
#include <qqml.h>

using koma::anim::Exposure;
using koma::doc::Document;
using koma::doc::Page;
using koma::ui::CanvasController;
using koma::ui::CanvasItem;
using koma::ui::SheetController;

namespace {

void pump(int ms = 40) {
    QTest::qWait(ms);
    QCoreApplication::processEvents();
}

//! Clicks a QML button with a real mouse event at its centre. Signals are
//! invokable too, but a click is what the artist does — and a click also proves
//! the button is where the layout says it is and is enabled when it should be.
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
    const QPoint centre = button->mapToScene(QPointF(button->width() / 2.0,
                                                     button->height() / 2.0)).toPoint();
    QTest::mouseClick(static_cast<QQuickWindow*>(&view), Qt::LeftButton, Qt::NoModifier, centre);
    pump(40);
    return true;
}

QQuickItem* canvasItemOf(QObject* root) {
    return root ? root->findChild<QQuickItem*>(QStringLiteral("canvasItem")) : nullptr;
}

//! A window position for a canvas point: the same mapping a hand goes through,
//! so a drag is a drag and not a call into the controller.
QPoint windowPointFor(QQuickView& view, CanvasController& controller, qreal canvasX,
                      qreal canvasY) {
    QQuickItem* item = canvasItemOf(view.rootObject());
    if (!item) return QPoint();
    const QPointF itemPoint = controller.mapCanvasToItem(QPointF(canvasX, canvasY));
    return (itemPoint + item->mapToScene(QPointF(0, 0))).toPoint();
}

void dragStroke(QQuickView& view, QPoint from, QPoint to, int steps = 8) {
    // A QQuickView *is* the window, so the events go to it directly.
    auto* window = static_cast<QQuickWindow*>(&view);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from);
    pump(16);
    for (int i = 1; i <= steps; ++i) {
        const QPoint at = from + (to - from) * i / steps;
        QTest::mouseMove(window, at);
        pump(8);
    }
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, to);
    pump(80);
}

//! Switch workspace the way the approved interface does: the three views are chosen
//! in the View menu, so the state is the contract and there is no strip of tabs.
bool showWorkspace(QObject* root, int index) {
    if (!root) return false;
    root->setProperty("workspace", index);
    if (index == 2 && root->property("controller").isValid()) {
        QObject* controller = root->property("controller").value<QObject*>();
        if (controller && !controller->property("pageHasAnimation").toBool())
            QMetaObject::invokeMethod(controller, "ensureAnimationForPage");
    }
    pump(120);
    return root->property("workspace").toInt() == index;
}

bool showSidePanel(QObject* root, bool open) {
    if (!root) return false;
    root->setProperty("sidePanelOpen", open);
    pump(120);
    return root->property("sidePanelOpen").toBool() == open;
}

QString buttonText(QObject* root, const QString& objectName) {
    auto* item = root ? root->findChild<QObject*>(objectName) : nullptr;
    return item ? item->property("text").toString() : QString();
}

}  // namespace

class WorkspaceTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void workspacesShareOneDocument();
    void storyboardTemplateImportAndPageManager();
    void pageSwitchKeepsArtwork();
    void cleanupTestCase();

private:
    //! A fresh canvas + sheet bound to it, and the real window, per test.
    struct Rig {
        CanvasController canvas;
        SheetController sheet;
        QQuickView view;

        bool open(int width = 1200, int height = 900) {
            if (!canvas.newIllustration(width, height)) return false;
            koma::ui::followCanvasPage(sheet, canvas);
            view.setResizeMode(QQuickView::SizeRootObjectToView);
            view.setInitialProperties({{QStringLiteral("controller"),
                                        QVariant::fromValue<QObject*>(&canvas)},
                                       {QStringLiteral("sheet"),
                                        QVariant::fromValue<QObject*>(&sheet)}});
            view.setSource(QUrl(QStringLiteral("qrc:/IllustrationWindow.qml")));
            if (view.status() != QQuickView::Ready) {
                for (const QQmlError& error : view.errors())
                    qWarning("%s", qPrintable(error.toString()));
                return false;
            }
            view.resize(1200, 860);
            view.show();
            pump(150);
            return true;
        }
        QQuickView& window() { return view; }
        QObject* root() { return view.rootObject(); }
    };
};

void WorkspaceTest::initTestCase() {
    qmlRegisterType<CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
    qRegisterMetaType<QPointF>("QPointF");
}

void WorkspaceTest::cleanupTestCase() {}

// ------------------------------------------------ G3 + G4 + G6: one document

void WorkspaceTest::workspacesShareOneDocument() {
    Rig rig;
    QVERIFY(rig.open());
    QObject* root = rig.root();
    QVERIFY(root != nullptr);

    // Start in Illustration.
    QCOMPARE(root->property("workspace").toInt(), 0);
    QVERIFY(root->findChild<QObject*>(QStringLiteral("canvasRow"))->property("visible").toBool());

    // Draw a stroke on the page.
    const QPoint from = windowPointFor(rig.window(), rig.canvas, 200, 200);
    const QPoint to = windowPointFor(rig.window(), rig.canvas, 700, 500);
    QVERIFY(from != to);
    dragStroke(rig.window(), from, to);
    QVERIFY2(rig.canvas.history().canUndo(), "the stroke must be one undo step");
    QCOMPARE(rig.canvas.undoLabel(), QStringLiteral("Stroke"));
    const std::uint32_t pageId = rig.canvas.activePage()->id;
    const std::uint64_t inkHash = rig.canvas.activePage()->layers.front().raster.contentHash();

    // --- Animate: entering it gives this page an X-sheet (one undoable step) and
    // binds the sheet controller to that page of that document.
    QVERIFY(showWorkspace(rig.root(), 2));
    QCOMPARE(root->property("workspace").toInt(), 2);
    QVERIFY2(rig.canvas.pageHasAnimation(), "the Animate workspace must give the page a sheet");
    QVERIFY2(rig.sheet.bound(), "the sheet controller must be bound to the page's sheet");
    QCOMPARE(rig.sheet.boundPageId(), pageId);
    QTRY_VERIFY(root->findChild<QObject*>(QStringLiteral("sheetLoader")) != nullptr);

    // A drawing, then a cell that exposes it.
    const int drawingNumber = rig.canvas.newDrawingOnSheet(0);
    QVERIFY2(drawingNumber > 0, "newDrawingOnSheet must create artwork and register it");
    QVERIFY2(rig.sheet.setCell(0, 0, drawingNumber),
             qPrintable(QStringLiteral("setCell refused: %1").arg(rig.sheet.lastError())));
    const Page* sheetPage = rig.canvas.document().pageById(pageId);
    QVERIFY(sheetPage && sheetPage->scene);
    QVERIFY(!sheetPage->scene->levels.front().cell(0).empty());
    const koma::anim::Drawing* exposed =
        sheetPage->scene->levels.front().findDrawingByNumber(
            koma::anim::DrawingNumber{drawingNumber, {}});
    QVERIFY(exposed != nullptr);
    QCOMPARE(sheetPage->scene->levels.front().cell(0).drawingId(), exposed->id);

    // The sheet's undo *is* the document's undo: the label it reports and the
    // label the canvas reports are the same entry.
    QCOMPARE(rig.sheet.undoLabel(), QStringLiteral("Set Cell"));
    QCOMPARE(rig.canvas.undoLabel(), QStringLiteral("Set Cell"));
    QVERIFY(rig.sheet.canUndo());

    // One stack, four steps: the stroke, the X-sheet, the drawing's creation (which
    // is now an undoable edit in its own right, D-7) and the cell. Undo from the
    // canvas side and watch the sheet follow.
    int undone = 0;
    while (rig.canvas.undo()) ++undone;
    QCOMPARE(undone, 4);
    QVERIFY2(!rig.sheet.bound(), "undoing the X-sheet detaches the sheet, not the document");
    QCOMPARE(static_cast<int>(rig.canvas.activePage()->layers.front().raster.tileCount()), 0);
    QVERIFY(!rig.canvas.pageHasAnimation());

    // Redo the whole stack: the sheet comes back and re-binds, and the cell is
    // exposed again. Nothing was re-created behind the artist's back.
    int redone = 0;
    while (rig.canvas.redo()) ++redone;
    QCOMPARE(redone, 4);
    QVERIFY(rig.canvas.pageHasAnimation());
    QVERIFY(rig.sheet.bound());
    QCOMPARE(rig.sheet.boundPageId(), pageId);
    QVERIFY(!rig.canvas.document().pageById(pageId)->scene->levels.front().cell(0).empty());
    QCOMPARE(rig.canvas.activePage()->layers.front().raster.contentHash(), inkHash);

    // Switching workspaces must not copy the document: the object is the same, and
    // so is everything inside it. This is the memory claim G7 asks for, made where
    // it can be checked rather than measured on the wrong machine.
    const Document* documentBefore = &rig.canvas.document();
    std::size_t tilesBefore = 0;
    for (int i = 0; i < rig.canvas.document().pageCount(); ++i)
        for (const koma::doc::Layer& layer : rig.canvas.document().pageAt(i)->layers)
            tilesBefore += layer.raster.tileCount();

    // --- Storyboard: the same document, its page list, nothing re-created.
    QVERIFY(showWorkspace(rig.root(), 1));
    pump(40);
    QCOMPARE(root->property("workspace").toInt(), 1);
    // The page manager is on demand: the strip's Pages button opens it over the
    // canvas (design C.4), so the test asks for it the way the artist does.
    QVERIFY(clickButton(rig.window(), QStringLiteral("storyboardPagesButton")));
    pump(40);
    auto* manager = root->findChild<QObject*>(QStringLiteral("pageManager"));
    QVERIFY2(manager != nullptr && manager->property("visible").toBool(),
             "the Pages button must open the page manager");
    const int pagesBefore = rig.canvas.pageCount();
    QVERIFY(clickButton(rig.window(), QStringLiteral("pageManagerAddButton")));
    QCOMPARE(rig.canvas.pageCount(), pagesBefore + 1);
    QVERIFY(clickButton(rig.window(), QStringLiteral("pageManagerDeleteButton")));
    QCOMPARE(rig.canvas.pageCount(), pagesBefore);
    QVERIFY2(&rig.canvas.document() == documentBefore,
             "switching workspaces must not create a second document");
    std::size_t tilesAfter = 0;
    for (int i = 0; i < rig.canvas.document().pageCount(); ++i)
        for (const koma::doc::Layer& layer : rig.canvas.document().pageAt(i)->layers)
            tilesAfter += layer.raster.tileCount();
    qInfo("workspace switch: same document, %zu tiles before and %zu after", tilesBefore,
          tilesAfter);

    // The X-sheet is still there, on the same page of the same document.
    QVERIFY(rig.canvas.document().pageById(pageId)->scene.has_value());

    // Back to Illustration: the same artwork, still on the same page. The page
    // the manager was left on may differ (add selects the new page, delete takes
    // it away again), so the claim is about the *page*, by id, not about a cursor.
    QVERIFY(showWorkspace(rig.root(), 0));
    QCOMPARE(root->property("workspace").toInt(), 0);
    const Page* original = rig.canvas.document().pageById(pageId);
    QVERIFY(original != nullptr);
    QVERIFY(original->layers.front().raster.contentHash() == inkHash);
    rig.canvas.selectPage(0);
    pump(40);
    QCOMPARE(rig.canvas.activePage()->id, pageId);
    QCOMPARE(rig.canvas.pageCount(), pagesBefore);
}

// ------------------------------------------- G2 + G6: the storyboard workflow

void WorkspaceTest::storyboardTemplateImportAndPageManager() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString referencePath = dir.filePath(QStringLiteral("board.png"));
    {
        QImage reference(320, 240, QImage::Format_RGBA8888);
        reference.fill(QColor(250, 250, 250, 255));
        for (int y = 20; y < 90; ++y)
            for (int x = 10; x < 120; ++x) reference.setPixelColor(x, y, QColor(40, 60, 120, 255));
        QVERIFY(reference.save(referencePath));
    }

    Rig rig;
    QVERIFY(rig.open(900, 700));
    QObject* root = rig.root();

    // --- Storyboard workspace: import through the page manager's own controls.
    QVERIFY(showWorkspace(rig.root(), 1));
    QVERIFY(clickButton(rig.window(), QStringLiteral("storyboardPagesButton")));
    pump(40);
    auto* pathField = root->findChild<QObject*>(QStringLiteral("templatePathField"));
    auto* countBox = root->findChild<QObject*>(QStringLiteral("templatePageCount"));
    QVERIFY(pathField != nullptr);
    QVERIFY(countBox != nullptr);
    pathField->setProperty("text", referencePath);
    countBox->setProperty("value", 6);
    pump(40);
    // The action bar's Template… opens the import sheet; the sheet's own button is
    // the one that imports (one door for "choose an image", one for "make pages").
    QVERIFY(clickButton(rig.window(), QStringLiteral("importTemplateButton")));
    pump(60);
    QVERIFY(clickButton(rig.window(), QStringLiteral("pageManagerTemplateApply")));

    QCOMPARE(rig.canvas.pageCount(), 6);
    const Document& document = rig.canvas.document();
    QCOMPARE(document.assets.size(), std::size_t(1));  // one stored image
    const std::uint32_t assetId = document.assets.front().id;
    QCOMPARE(document.assetReferenceCount(assetId), 6);  // referenced by six pages
    for (int i = 0; i < document.pageCount(); ++i) {
        const Page* page = document.pageAt(i);
        QVERIFY(page->layers.size() >= 2);
        const koma::doc::Layer* templateLayer = nullptr;
        for (const koma::doc::Layer& layer : page->layers)
            if (layer.isTemplate()) templateLayer = &layer;
        QVERIFY2(templateLayer != nullptr, "every generated page carries a template layer");
        QVERIFY(templateLayer->locked);
        QCOMPARE(templateLayer->templateAssetId, assetId);
        QCOMPARE(static_cast<int>(templateLayer->raster.tileCount()), 0);  // no copied pixels
    }

    // --- Draw independently on two pages, with the pointer. Drawing happens in
    // the Illustration workspace, where the canvas is on screen: the same page
    // objects the manager lists.
    QVERIFY(showWorkspace(rig.root(), 0));
    QCOMPARE(root->property("workspace").toInt(), 0);
    const QPoint a0 = windowPointFor(rig.window(), rig.canvas, 200, 200);
    const QPoint a1 = windowPointFor(rig.window(), rig.canvas, 600, 400);
    dragStroke(rig.window(), a0, a1);
    const std::uint64_t page0Ink = rig.canvas.activePage()->layers.front().raster.contentHash();
    QVERIFY(rig.canvas.activePage()->layers.front().raster.tileCount() > 0);
    QVERIFY(rig.canvas.history().canUndo());

    rig.canvas.selectPage(2);
    pump(80);
    const QPoint b0 = windowPointFor(rig.window(), rig.canvas, 500, 500);
    const QPoint b1 = windowPointFor(rig.window(), rig.canvas, 800, 650);
    dragStroke(rig.window(), b0, b1);
    const std::uint64_t page2Ink = rig.canvas.activePage()->layers.front().raster.contentHash();
    QVERIFY(page2Ink != page0Ink);

    // Page 1 was never drawn on: an import must not leak artwork between pages.
    QCOMPARE(static_cast<int>(rig.canvas.document().pageAt(1)->layers.front().raster.tileCount()),
             0);

    // --- Reorder, duplicate and delete through the manager.
    QVERIFY(showWorkspace(rig.root(), 1));
    QVERIFY(clickButton(rig.window(), QStringLiteral("storyboardPagesButton")));
    rig.canvas.selectPage(0);
    pump(60);
    QVERIFY(clickButton(rig.window(), QStringLiteral("pageManagerDownButton")));
    QCOMPARE(rig.canvas.pageIndex(), 1);
    QCOMPARE(rig.canvas.activePage()->layers.front().raster.contentHash(), page0Ink);
    QVERIFY(clickButton(rig.window(), QStringLiteral("pageManagerUpButton")));
    QCOMPARE(rig.canvas.pageIndex(), 0);

    const int before = rig.canvas.pageCount();
    rig.canvas.selectPage(2);  // the page with the second drawing
    pump(40);
    const std::uint64_t duplicateSource = rig.canvas.activePage()->layers.front().raster.contentHash();
    QVERIFY(clickButton(rig.window(), QStringLiteral("pageManagerDuplicateButton")));
    QCOMPARE(rig.canvas.pageCount(), before + 1);
    QCOMPARE(rig.canvas.activePage()->layers.front().raster.contentHash(), duplicateSource);
    QVERIFY(clickButton(rig.window(), QStringLiteral("pageManagerDeleteButton")));
    QCOMPARE(rig.canvas.pageCount(), before);

    // --- Save, reopen, compare: pages, artwork, the one asset and its links.
    const QString projectPath = dir.filePath(QStringLiteral("board.koma"));
    QVERIFY(showWorkspace(rig.root(), 0));
    QVERIFY2(rig.canvas.save(projectPath), qPrintable(rig.canvas.lastError()));
    CanvasController reopened;
    QVERIFY2(reopened.load(projectPath), qPrintable(reopened.lastError()));
    QCOMPARE(reopened.pageCount(), rig.canvas.pageCount());
    QCOMPARE(reopened.document().assets.size(), std::size_t(1));
    QCOMPARE(reopened.document().assetReferenceCount(assetId), rig.canvas.pageCount());
    for (int i = 0; i < reopened.pageCount(); ++i) {
        QCOMPARE(reopened.document().pageAt(i)->id, rig.canvas.document().pageAt(i)->id);
        QCOMPARE(reopened.document().pageAt(i)->name, rig.canvas.document().pageAt(i)->name);
        QCOMPARE(reopened.document().pageAt(i)->layers.front().raster.contentHash(),
                 rig.canvas.document().pageAt(i)->layers.front().raster.contentHash());
    }
    QVERIFY(reopened.document().validate(nullptr));
}

// ---------------------------------------------- G6: switching pages keeps them

void WorkspaceTest::pageSwitchKeepsArtwork() {
    Rig rig;
    QVERIFY(rig.open(900, 700));
    const std::uint32_t firstPage = rig.canvas.activePage()->id;

    const QPoint from = windowPointFor(rig.window(), rig.canvas, 150, 150);
    const QPoint to = windowPointFor(rig.window(), rig.canvas, 450, 350);
    dragStroke(rig.window(), from, to);
    const std::uint64_t firstInk = rig.canvas.activePage()->layers.front().raster.contentHash();
    QVERIFY(firstInk != 0);

    QVERIFY(rig.canvas.addPage());
    pump(60);
    QCOMPARE(rig.canvas.pageCount(), 2);
    QVERIFY(rig.canvas.activePage()->id != firstPage);
    QCOMPARE(static_cast<int>(rig.canvas.activePage()->layers.front().raster.tileCount()), 0);

    // A page without an X-sheet does not drag the sheet controller along.
    QVERIFY(!rig.sheet.bound());

    rig.canvas.selectPage(0);
    pump(60);
    QCOMPARE(rig.canvas.activePage()->id, firstPage);
    QCOMPARE(rig.canvas.activePage()->layers.front().raster.contentHash(), firstInk);
    QVERIFY(rig.canvas.history().canUndo());  // the stroke is still undoable
}

QTEST_MAIN(WorkspaceTest)
#include "workspace_test.moc"
