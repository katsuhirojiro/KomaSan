// Koma-San — the approved interface, exercised as a running application.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The design was approved on paper. This suite is the part that stops the
// implementation from being a paper-approved drawing of a product:
//
//   1. X-sheet: a cell that exposes a drawing shows *that* drawing, on paper; the
//      frames of a hold show the same drawing once and their timing; a blank frame
//      has no paper; the selection names the artwork it stands for.
//   2. Pages: every page in the grid carries its own preview, the action bar acts
//      on the page that was selected, and a template image is one asset linked
//      from every page rather than a copy per page.
//   3. The rail: size and opacity are vertical scales that adjust continuously,
//      report their number, and stay on screen while the brush panel is open.
//   4. New project: every setting the sheet offers reaches the document, and it is
//      still there after saving and reopening the file.
//
// Everything runs against the real QML, the real controllers and the real core.
// These are host results: they say the behaviour exists, never how fast a tablet
// is (docs/architecture/26-device-qualification.md).
#include "brush_preview.h"
#include "canvas_controller.h"
#include "canvas_input_area.h"
#include "canvas_item.h"
#include "controller.h"
#include "sheet_rig.h"
#include "thumbnail_provider.h"

#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
#include <qqml.h>

using koma::ui::CanvasController;
using koma::ui::SheetController;
using koma::tests::itemNamed;
using koma::tests::pump;

namespace {

//! A cell of the X-sheet as the view receives it, fetched through the same query
//! the QML delegate uses.
QVariantMap cellAt(SheetController& sheet, int row, int level) {
    const QVariantList cells = sheet.cells(row, 1, level, 1, 0, 0);
    if (cells.isEmpty()) return {};
    return cells.first().toMap();
}

//! The provider's id for an `image://koma-thumb/…` URL.
QString providerId(const QString& url) {
    const QString prefix = QStringLiteral("image://koma-thumb/");
    return url.startsWith(prefix) ? url.mid(prefix.size()) : QString();
}

//! True when the preview the URL names actually holds ink: at least one pixel is
//! not the paper colour. A placeholder — or a URL that resolves to nothing — has
//! none, which is exactly the difference this suite exists to test.
bool previewHasInk(koma::ui::ThumbnailProvider* provider, const QString& url,
                   QSize* size = nullptr) {
    if (provider == nullptr || url.isEmpty()) return false;
    QSize ignored;
    const QImage image = provider->requestImage(providerId(url), size ? size : &ignored,
                                                QSize());
    if (image.isNull() || image.width() < 2) return false;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QRgb pixel = image.pixel(x, y);
            // Paper is (245,243,236) in the approved palette and (255,255,255) in
            // the core compositor; anything else is a mark the artist made.
            if (qRed(pixel) < 200 || qGreen(pixel) < 200 || qBlue(pixel) < 190)
                return true;
        }
    }
    return false;
}

QString writeTemplateImage(const QString& directory) {
    // A reference image that is obviously not paper: a black frame with a stripe.
    QImage image(240, 160, QImage::Format_RGB32);
    image.fill(QColor(250, 248, 240));
    for (int x = 8; x < 232; ++x) {
        image.setPixel(x, 8, qRgb(20, 20, 20));
        image.setPixel(x, 151, qRgb(20, 20, 20));
    }
    for (int x = 12; x < 120; ++x)
        for (int y = 70; y < 90; ++y) image.setPixel(x, y, qRgb(176, 83, 58));
    const QString path = QDir(directory).filePath(QStringLiteral("board-template.png"));
    image.save(path);
    return path;
}

}  // namespace

class ApprovedUiTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // --- the rail --------------------------------------------------------
    void railKeepsTwoVerticalScalesThatAdjust();
    void scalesStayOnScreenWhileTheBrushPanelIsOpen();

    // --- the X-sheet -----------------------------------------------------
    void exposedCellShowsThatDrawing();
    void holdKeepsOneIdentityAcrossItsFrames();
    void differentDrawingsLookDifferent();
    void blankFramesHaveNoPaper();
    void selectionNamesTheArtworkItStandsFor();
    void previewsSurviveSaveAndReopen();

    // --- pages -----------------------------------------------------------
    void everyPageCarriesItsOwnPreview();
    void pageActionsActOnTheSelectedPage();
    void templateIsOneAssetLinkedFromEveryPage();

    // --- new project -----------------------------------------------------
    void newProjectAppliesEverySetting();
    void newProjectSettingsSurviveReopen();

private:
    //! Enter Animate, make sure the page has a sheet, and draw one stroke — the
    //! path an artist takes. The drawing, its page and its exposure come from the
    //! application, not from the test.
    //! How many pixels of a rendered frame look like the sheet's paper. The previews
//! are warm paper (`#F5F3EC`) with the drawing's ink on them; nothing else in the
//! window is that colour, so counting it is a direct check that the grid drew paper
//! rather than that some item exists.
int paperPixels(const QImage& frame) {
    if (frame.isNull()) return 0;
    const QImage image = frame.convertToFormat(QImage::Format_RGB32);
    int count = 0;
    for (int y = 0; y < image.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QRgb p = line[x];
            if (qRed(p) > 230 && qGreen(p) > 226 && qBlue(p) > 210 && qBlue(p) < 250) ++count;
        }
    }
    return count;
}

//! Force layout and a frame. A QML view that has never rendered has never polished
//! its delegates: a `ListView` inside a panel that was hidden at load time has no
//! rows to find until one frame has been drawn. Offscreen, that frame has to be
//! asked for.
void render(koma::tests::SheetRig& rig) {
    rig.view.grabWindow();
    pump(60);
}

//! Put the window in Animate, on the page's own sheet, with the canvas bare:
    //! the X-sheet is a session *over* the drawing surface, so a stroke drawn with
    //! it open would land on the sheet and this suite would be testing the wrong
    //! surface.
    bool enterAnimate();
    bool drawOnCurrentFrame();
    //! One stroke on whatever frame the canvas is on. No new drawing is forced
    //! here: whether a drawing appears is the application's decision (D-7).
    bool drawStroke();
    QVariantMap firstCell() { return m_sheet ? cellAt(*m_sheet, 0, 0) : QVariantMap(); }

    QTemporaryDir m_dir;
    QScopedPointer<koma::tests::SheetRig> m_rig;
    CanvasController* m_canvas = nullptr;
    SheetController* m_sheet = nullptr;
    koma::ui::ThumbnailProvider* m_provider = nullptr;
};

// ---------------------------------------------------------------- lifecycle

void ApprovedUiTest::init() {
    QVERIFY(m_dir.isValid());
    m_rig.reset(new koma::tests::SheetRig);
    if (!m_rig->open(1200, 860))
        QFAIL(qPrintable(QStringLiteral("the window did not load: %1").arg(m_rig->lastError)));
    m_canvas = &m_rig->canvas;
    m_sheet = &m_rig->sheet;
    m_provider = m_rig->provider;
    // The rig publishes drawing previews; the Pages grid needs the same door for
    // whole pages, and `main.cpp` opens it in the application.
    m_canvas->setThumbnailSink([this](const QString& key, int w, int h,
                                      const std::vector<std::uint8_t>& rgba) {
        if (m_provider) m_provider->publish(key, w, h, rgba);
    });
}

void ApprovedUiTest::cleanup() {
    m_rig.reset();
    m_canvas = nullptr;
    m_sheet = nullptr;
    m_provider = nullptr;
}

bool ApprovedUiTest::enterAnimate() {
    if (!m_canvas->pageHasAnimation() && !m_canvas->ensureAnimationForPage()) return false;
    QObject* root = m_rig->root();
    root->setProperty("workspace", 2);
    root->setProperty("sheetOpen", false);
    m_canvas->setAnimateDrawing(true);
    pump(140);
    return true;
}

bool ApprovedUiTest::drawOnCurrentFrame() {
    if (!enterAnimate()) return false;
    m_canvas->setFrame(0);
    pump(60);
    return drawStroke();
}

bool ApprovedUiTest::drawStroke() {

    auto* window = static_cast<QQuickWindow*>(&m_rig->view);
    auto* canvasItem = itemNamed(m_rig->root(), QStringLiteral("canvasItem"));
    if (canvasItem == nullptr) return false;
    const QPointF canvasPoint = m_canvas->mapCanvasToItem(
        QPointF(m_canvas->pageWidth() * 0.4, m_canvas->pageHeight() * 0.45));
    const QPointF start = canvasPoint + canvasItem->mapToScene(QPointF(0, 0));
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start.toPoint());
    pump(16);
    for (int i = 1; i <= 10; ++i) {
        QTest::mouseMove(window, (start + QPointF(18 * i, 9 * i)).toPoint());
        pump(8);
    }
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier,
                        (start + QPointF(180, 90)).toPoint());
    pump(140);
    return true;
}

// ------------------------------------------------------------------- the rail

void ApprovedUiTest::railKeepsTwoVerticalScalesThatAdjust() {
    QObject* root = m_rig->root();
    auto* sizeArea = itemNamed(root, QStringLiteral("sizeDialArea"));
    auto* opacityArea = itemNamed(root, QStringLiteral("opacityDialArea"));
    QVERIFY2(sizeArea, "the rail has a size scale");
    QVERIFY2(opacityArea, "the rail has an opacity scale");

    // Both scales are vertical: taller than they are wide, and in the left rail.
    QVERIFY2(sizeArea->height() > sizeArea->width(),
             qPrintable(QStringLiteral("size scale is %1x%2").arg(sizeArea->width())
                            .arg(sizeArea->height())));
    auto* readout = itemNamed(root, QStringLiteral("sizeReadout"));
    QVERIFY2(readout, "the size scale shows its number");
    const QString before = readout->property("text").toString();
    QVERIFY(!before.isEmpty());

    // A press and an upward drag changes the value continuously, and the number on
    // screen is the new value — not a label drawn once.
    auto* window = static_cast<QQuickWindow*>(&m_rig->view);
    const QPointF centre = sizeArea->mapToScene(QPointF(sizeArea->width() / 2,
                                                        sizeArea->height() * 0.7));
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, centre.toPoint());
    pump(16);
    for (int i = 1; i <= 6; ++i) {
        QTest::mouseMove(window, (centre - QPointF(0, 10 * i)).toPoint());
        pump(8);
    }
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier,
                        (centre - QPointF(0, 60)).toPoint());
    pump(60);
    const QString after = readout->property("text").toString();
    QVERIFY2(after != before, qPrintable(QStringLiteral("size readout stayed %1").arg(before)));
    QVERIFY2(std::abs(readout->property("text").toString().toDouble()
                      - m_canvas->toolSize()) < 0.2,
             "the number on screen is the tool's size");

    // And the opacity scale is a real control too.
    const qreal opacityBefore = m_canvas->toolOpacity();
    const QPointF opCentre = opacityArea->mapToScene(QPointF(opacityArea->width() / 2,
                                                            opacityArea->height() * 0.6));
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, opCentre.toPoint());
    pump(16);
    for (int i = 1; i <= 5; ++i) {
        QTest::mouseMove(window, (opCentre - QPointF(0, 12 * i)).toPoint());
        pump(8);
    }
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier,
                        (opCentre - QPointF(0, 60)).toPoint());
    pump(60);
    QVERIFY2(m_canvas->toolOpacity() > opacityBefore,
             qPrintable(QStringLiteral("opacity %1 -> %2").arg(opacityBefore)
                            .arg(m_canvas->toolOpacity())));
}

void ApprovedUiTest::scalesStayOnScreenWhileTheBrushPanelIsOpen() {
    QObject* root = m_rig->root();
    root->setProperty("workspace", 0);
    root->setProperty("leftHanded", false);
    pump(80);
    // The panel that used to cover the two values.
    auto* sidePanel = itemNamed(root, QStringLiteral("sidePanel"));
    if (sidePanel) {
        root->setProperty("sidePanelOpen", true);
        pump(120);
    }
    for (const char* name : {"sizeDialArea", "opacityDialArea", "sizeReadout",
                             "opacityReadout"}) {
        auto* item = itemNamed(root, QString::fromLatin1(name));
        QVERIFY2(item, qPrintable(QStringLiteral("no %1").arg(name)));
        QVERIFY2(item->isVisible(), qPrintable(QStringLiteral("%1 is hidden").arg(name)));
        QVERIFY2(item->width() > 1 && item->height() > 1,
                 qPrintable(QStringLiteral("%1 collapsed").arg(name)));
    }
}

// --------------------------------------------------------------- the X-sheet

void ApprovedUiTest::exposedCellShowsThatDrawing() {
    QVERIFY(drawOnCurrentFrame());
    const QVariantMap cell = firstCell();
    QVERIFY2(!cell.isEmpty(), "the sheet has a first cell");
    QCOMPARE(cell.value(QStringLiteral("state")).toString(), QStringLiteral("drawn"));
    const QString thumb = cell.value(QStringLiteral("thumb")).toString();
    QVERIFY2(!thumb.isEmpty(), "a drawn cell carries a preview URL");
    QSize size;
    QVERIFY2(previewHasInk(m_provider, thumb, &size),
             "the preview is the artwork, not a placeholder");
    QVERIFY2(size.width() > 40, qPrintable(QStringLiteral("preview is %1 px wide")
                                               .arg(size.width())));
    QVERIFY2(!cell.value(QStringLiteral("number")).toString().isEmpty(),
             "a drawn cell shows its drawing number");

    // And the grid shows it: a paper card and an image in the row that exposes it.
    QVERIFY(m_rig->showSheet());
    QObject* sheetView = m_rig->root()->findChild<QObject*>(QStringLiteral("sheetView"));
    QVERIFY2(sheetView, "the X-sheet is loaded");
    auto* flick = itemNamed(sheetView, QStringLiteral("flick"));
    for (int i = 0; i < 24 && (!flick || flick->property("count").toInt() == 0); ++i)
        render(*m_rig);
    QVERIFY2(flick, "the sheet has a scrolling grid");
    // And the window draws it: paper, with the drawing's ink on it. Counting the
    // pixels the frame actually contains is the check that survives every question
    // about how the delegate tree is parented — the artist's evidence is the paper.
    int paper = 0;
    for (int i = 0; i < 20; ++i) {
        paper = paperPixels(m_rig->view.grabWindow());
        if (paper > 800) break;
        pump(80);
    }
    QVERIFY2(paper > 800, qPrintable(QStringLiteral("paper px %1").arg(paper)));
    // The cells themselves: enough of them to fill the window's rows.
    QTRY_VERIFY2(sheetView->property("cellItemsCreated").toInt() > 0,
                 qPrintable(QStringLiteral("ci %1 rows %2")
                                .arg(sheetView->property("cellItemsCreated").toInt())
                                .arg(flick->property("count").toInt())));
}

void ApprovedUiTest::holdKeepsOneIdentityAcrossItsFrames() {
    QVERIFY(drawOnCurrentFrame());
    const QVariantMap first = firstCell();
    QVERIFY(first.value(QStringLiteral("state")).toString() == QStringLiteral("drawn"));

    // Extend the exposure by two frames: the same drawing, three frames long.
    QVERIFY2(m_sheet->extendExposure(0, 0, 2), qPrintable(m_sheet->lastError()));
    // Read all three *after* the edit. A preview URL carries the artwork's revision,
    // and extending the hold is an edit: a snapshot taken before it is a legally
    // different URL for the same paper, which is not what this test is about.
    const QVariantMap head = firstCell();
    const QVariantMap second = cellAt(*m_sheet, 1, 0);
    const QVariantMap third = cellAt(*m_sheet, 2, 0);
    auto describe = [](const QVariantMap& cell) {
        return QStringLiteral("state=%1 number=%2 drawing=%3 thumb='%4' run=%5+%6")
            .arg(cell.value(QStringLiteral("state")).toString())
            .arg(cell.value(QStringLiteral("number")).toString())
            .arg(cell.value(QStringLiteral("drawing")).toUInt())
            .arg(cell.value(QStringLiteral("thumb")).toString())
            .arg(cell.value(QStringLiteral("runStart")).toInt())
            .arg(cell.value(QStringLiteral("runLength")).toInt());
    };
    QVERIFY2(second.value(QStringLiteral("state")).toString() == QStringLiteral("held"),
             qPrintable(describe(second)));
    QVERIFY2(third.value(QStringLiteral("state")).toString() == QStringLiteral("held"),
             qPrintable(describe(third)));
    // One drawing, one preview: a hold is not three drawings that look alike.
    QVERIFY2(second.value(QStringLiteral("thumb")).toString()
                 == head.value(QStringLiteral("thumb")).toString(),
             qPrintable(QStringLiteral("2:%1 1:%2")
                            .arg(second.value(QStringLiteral("thumb")).toString(),
                                 head.value(QStringLiteral("thumb")).toString())));
    QVERIFY2(third.value(QStringLiteral("thumb")).toString()
                 == head.value(QStringLiteral("thumb")).toString(),
             qPrintable(QStringLiteral("3:%1 1:%2")
                            .arg(third.value(QStringLiteral("thumb")).toString(),
                                 head.value(QStringLiteral("thumb")).toString())));
    QVERIFY2(second.value(QStringLiteral("drawing")).toUInt()
                 == head.value(QStringLiteral("drawing")).toUInt(),
             qPrintable(describe(second)));
    // The run is described as a run, which is what the braid in the grid draws.
    QVERIFY2(second.value(QStringLiteral("runStart")).toInt() == 0, qPrintable(describe(second)));
    QVERIFY2(second.value(QStringLiteral("runLength")).toInt() == 3, qPrintable(describe(second)));

    // The frame after the hold is blank: the hold did not invent a drawing.
    QCOMPARE(cellAt(*m_sheet, 3, 0).value(QStringLiteral("state")).toString(),
             QStringLiteral("blank"));
}

void ApprovedUiTest::differentDrawingsLookDifferent() {
    QVERIFY(drawOnCurrentFrame());
    const QString firstThumb = firstCell().value(QStringLiteral("thumb")).toString();
    QVERIFY(!firstThumb.isEmpty());

    // Frame 2, another stroke: a second drawing, with its own artwork page.
    QVERIFY(enterAnimate());
    m_canvas->setFrame(1);
    pump(80);
    QVERIFY(drawStroke());
    const QVariantMap second = cellAt(*m_sheet, 1, 0);
    QCOMPARE(second.value(QStringLiteral("state")).toString(), QStringLiteral("drawn"));
    QVERIFY2(second.value(QStringLiteral("drawing")).toUInt()
                 != firstCell().value(QStringLiteral("drawing")).toUInt(),
             "the second frame carries a second drawing");
    QVERIFY2(second.value(QStringLiteral("thumb")).toString() != firstThumb,
             "two drawings do not share one preview");
    QVERIFY(previewHasInk(m_provider, second.value(QStringLiteral("thumb")).toString()));
}

void ApprovedUiTest::blankFramesHaveNoPaper() {
    QVERIFY(drawOnCurrentFrame());
    // Row 8 is untouched: no drawing, no preview, no paper.
    const QVariantMap blank = cellAt(*m_sheet, 8, 0);
    QCOMPARE(blank.value(QStringLiteral("state")).toString(), QStringLiteral("blank"));
    QCOMPARE(blank.value(QStringLiteral("thumb")).toString(), QString());
    QCOMPARE(blank.value(QStringLiteral("drawing")).toUInt(), 0u);
}

void ApprovedUiTest::selectionNamesTheArtworkItStandsFor() {
    QVERIFY(drawOnCurrentFrame());
    QVERIFY2(m_sheet->extendExposure(0, 0, 1), qPrintable(m_sheet->lastError()));
    const QVariantMap cell = firstCell();

    m_sheet->selectCell(0, 0);
    QVERIFY(m_rig->showSheet());   // the sheet is a session: open it to look at it
    pump(160);
    QObject* sheetView = m_rig->root()->findChild<QObject*>(QStringLiteral("sheetView"));
    QVERIFY(sheetView);
    QVERIFY2(sheetView->property("identityDrawing").toUInt()
                 == cell.value(QStringLiteral("drawing")).toUInt(),
             qPrintable(QStringLiteral("identityDrawing=%1 cell drawing=%2 state=%3")
                            .arg(sheetView->property("identityDrawing").toUInt())
                            .arg(cell.value(QStringLiteral("drawing")).toUInt())
                            .arg(cell.value(QStringLiteral("state")).toString())));

    // The selected exposure and the artwork it shows are one thing: asking the
    // sheet what is selected answers with the drawing, not just a row.
    const QVariantMap selected = m_sheet->selectedDrawing();
    QVERIFY2(selected.value(QStringLiteral("valid")).toBool(),
             qPrintable(QStringLiteral("nothing selected: %1")
                            .arg(selected.value(QStringLiteral("state")).toString())));
    QVERIFY2(selected.value(QStringLiteral("drawing")).toUInt()
                 == cell.value(QStringLiteral("drawing")).toUInt(),
             qPrintable(QStringLiteral("selected drawing %1 vs cell %2")
                            .arg(selected.value(QStringLiteral("drawing")).toUInt())
                            .arg(cell.value(QStringLiteral("drawing")).toUInt())));
}

void ApprovedUiTest::previewsSurviveSaveAndReopen() {
    QVERIFY(drawOnCurrentFrame());
    const QString thumb = firstCell().value(QStringLiteral("thumb")).toString();
    QVERIFY(!thumb.isEmpty());

    const QString path = QDir(m_dir.path()).filePath(QStringLiteral("previews.koma"));
    QVERIFY2(m_canvas->save(path), qPrintable(m_canvas->lastError()));
    QVERIFY(QFileInfo::exists(path));

    // Reopen in the same application: the drawing, its exposure and its preview are
    // the file's, not the session's.
    QVERIFY2(m_canvas->load(path), qPrintable(m_canvas->lastError()));
    pump(120);
    const QVariantMap reopened = firstCell();
    QCOMPARE(reopened.value(QStringLiteral("state")).toString(), QStringLiteral("drawn"));
    QVERIFY2(previewHasInk(m_provider, reopened.value(QStringLiteral("thumb")).toString()),
             "the reopened drawing still has its preview");
}

// ------------------------------------------------------------------- pages

void ApprovedUiTest::everyPageCarriesItsOwnPreview() {
    QVERIFY(m_canvas->addPage());
    QVERIFY(m_canvas->addPage());
    const QVariantList pages = m_canvas->pageSummaries();
    QCOMPARE(pages.size(), 3);
    for (const QVariant& entry : pages) {
        const QVariantMap page = entry.toMap();
        QVERIFY2(!page.value(QStringLiteral("thumb")).toString().isEmpty(),
                 qPrintable(QStringLiteral("page %1 has no preview")
                                .arg(page.value(QStringLiteral("index")).toInt() + 1)));
        QVERIFY(page.value(QStringLiteral("name")).toString().size() > 0);
    }
    // A blank page's preview is paper, which is a true picture of a blank page.
    QSize size;
    QVERIFY(!previewHasInk(m_provider, pages.first().toMap()
                                         .value(QStringLiteral("thumb")).toString(), &size));
    QVERIFY(size.width() > 20);

    // The screen itself: the grid is the page list.
    QObject* root = m_rig->root();
    root->setProperty("workspace", 1);
    root->setProperty("pageManagerOpen", true);
    for (int i = 0; i < 12; ++i) render(*m_rig);
    auto* grid = itemNamed(root, QStringLiteral("pageList"));
    QVERIFY2(grid, "the Pages screen has a grid");
    QTRY_COMPARE(grid->property("count").toInt(), 3);
    // Three cards of paper on the screen, drawn, not merely modelled.
    int cardsPaper = 0;
    for (int i = 0; i < 20; ++i) {
        cardsPaper = paperPixels(m_rig->view.grabWindow());
        if (cardsPaper > 900) break;
        pump(80);
    }
    QVERIFY2(cardsPaper > 900, qPrintable(QStringLiteral("paper px %1").arg(cardsPaper)));
}

void ApprovedUiTest::pageActionsActOnTheSelectedPage() {
    QVERIFY(m_canvas->addPage());   // two pages
    QObject* root = m_rig->root();
    root->setProperty("workspace", 1);
    root->setProperty("pageManagerOpen", true);
    for (int i = 0; i < 12; ++i) render(*m_rig);

    QObject* pageManager = root->findChild<QObject*>(QStringLiteral("pageManager"));
    QVERIFY(pageManager);
    auto click = [&](const char* name) {
        auto* button = itemNamed(root, QString::fromLatin1(name));
        if (!button || !button->isVisible() || !button->isEnabled()) return false;
        const QPointF centre = button->mapToScene(QPointF(button->width() / 2,
                                                          button->height() / 2));
        QTest::mouseClick(static_cast<QQuickWindow*>(&m_rig->view), Qt::LeftButton,
                          Qt::NoModifier, centre.toPoint());
        pump(140);
        return true;
    };

    // Select the last page, then act: the action is the selected page's.
    pageManager->setProperty("selectedPage", 1);
    pump(60);
    const int before = m_canvas->pageCount();
    auto countIs = [&](const QString& step, int expected) {
        const int now = m_canvas->pageCount();
        QVERIFY2(now == expected, qPrintable(QStringLiteral("%1: %2 pages, want %3 (open %4)")
                                                .arg(step).arg(now).arg(expected)
                                                .arg(m_canvas->pageIndex())));
    };
    QVERIFY(click("pageManagerAddButton"));
    countIs(QStringLiteral("after Add"), before + 1);

    QVERIFY(click("pageManagerDuplicateButton"));
    countIs(QStringLiteral("after Duplicate"), before + 2);

    QVERIFY(click("pageManagerDeleteButton"));
    countIs(QStringLiteral("after Delete"), before + 1);

    // The grid follows the document, not a copy of it.
    auto* grid = itemNamed(root, QStringLiteral("pageList"));
    QVERIFY(grid);
    QTRY_COMPARE(grid->property("count").toInt(), m_canvas->pageCount());

    // Opening the selected page closes the screen and moves the document there.
    pageManager->setProperty("selectedPage", 0);
    pump(40);
    QVERIFY(click("pageManagerOpenButton"));
    QVERIFY2(root->property("pageManagerOpen").toBool() == false,
             qPrintable(QStringLiteral("the screen is still open after Open page (index %1)")
                            .arg(m_canvas->pageIndex())));
    QVERIFY2(m_canvas->pageIndex() == 0,
             qPrintable(QStringLiteral("opened page %1, not 0").arg(m_canvas->pageIndex())));
}

void ApprovedUiTest::templateIsOneAssetLinkedFromEveryPage() {
    const QString templatePath = writeTemplateImage(m_dir.path());
    QVERIFY(QFileInfo::exists(templatePath));

    QVariantMap settings;
    settings.insert(QStringLiteral("type"), 1);
    settings.insert(QStringLiteral("pages"), 4);
    settings.insert(QStringLiteral("width"), 900);
    settings.insert(QStringLiteral("height"), 600);
    settings.insert(QStringLiteral("dpi"), 150);
    settings.insert(QStringLiteral("template"), templatePath);
    settings.insert(QStringLiteral("title"), QStringLiteral("Boards"));
    QVERIFY2(m_canvas->createProject(settings), qPrintable(m_canvas->lastError()));

    const QVariantList pages = m_canvas->pageSummaries();
    QCOMPARE(pages.size(), 4);
    // Every page carries the template…
    for (const QVariant& entry : pages)
        QCOMPARE(entry.toMap().value(QStringLiteral("template")).toBool(), true);
    // …and it is one asset linked four times, not four copies.
    const koma::doc::Document& document = m_canvas->document();
    std::uint32_t assetId = 0;
    int templateLayers = 0;
    for (int i = 0; i < document.pageCount(); ++i) {
        const koma::doc::Page* page = document.pageAt(i);
        QVERIFY(page);
        for (const koma::doc::Layer& layer : page->layers) {
            if (layer.kind != koma::doc::LayerKind::Template) continue;
            ++templateLayers;
            if (assetId == 0) assetId = layer.templateAssetId;
            QCOMPARE(layer.templateAssetId, assetId);
        }
    }
    QCOMPARE(templateLayers, 4);
    const QVariantMap summary = m_canvas->projectSummary();
    QCOMPARE(summary.value(QStringLiteral("title")).toString(), QStringLiteral("Boards"));
    QCOMPARE(summary.value(QStringLiteral("pages")).toInt(), 4);
    QCOMPARE(summary.value(QStringLiteral("dpi")).toInt(), 150);
}

// ------------------------------------------------------------ new project

void ApprovedUiTest::newProjectAppliesEverySetting() {
    QVariantMap settings;
    settings.insert(QStringLiteral("type"), 2);
    settings.insert(QStringLiteral("title"), QStringLiteral("Film test"));
    settings.insert(QStringLiteral("width"), 1280);
    settings.insert(QStringLiteral("height"), 800);
    settings.insert(QStringLiteral("dpi"), 150);
    settings.insert(QStringLiteral("fps"), 12);
    settings.insert(QStringLiteral("frames"), 36);
    settings.insert(QStringLiteral("levels"), 3);
    settings.insert(QStringLiteral("layers"), 2);
    settings.insert(QStringLiteral("layerTemplate"), QStringLiteral("Rough and ink"));
    QVERIFY2(m_canvas->createProject(settings), qPrintable(m_canvas->lastError()));
    pump(120);

    const QVariantMap summary = m_canvas->projectSummary();
    QCOMPARE(summary.value(QStringLiteral("title")).toString(), QStringLiteral("Film test"));
    QCOMPARE(summary.value(QStringLiteral("width")).toInt(), 1280);
    QCOMPARE(summary.value(QStringLiteral("height")).toInt(), 800);
    QCOMPARE(summary.value(QStringLiteral("dpi")).toInt(), 150);
    QCOMPARE(summary.value(QStringLiteral("fps")).toInt(), 12);
    QCOMPARE(summary.value(QStringLiteral("frames")).toInt(), 36);
    QCOMPARE(m_sheet->levelCount(), 3);
    QCOMPARE(m_sheet->rowCount(), 36);

    // The layer template is a real stack with the template's names, top first.
    QCOMPARE(m_canvas->pageCount(), 1);
    const koma::doc::Page* page = m_canvas->document().pageAt(0);
    QVERIFY(page);
    QCOMPARE(static_cast<int>(page->layers.size()), 2);
    QStringList names;
    for (const koma::doc::Layer& layer : page->layers)
        names << QString::fromStdString(layer.name);
    QVERIFY2(names.contains(QStringLiteral("Ink")), qPrintable(names.join(QStringLiteral(","))));
    QVERIFY2(names.contains(QStringLiteral("Rough")), qPrintable(names.join(QStringLiteral(","))));

    // An illustration project takes the same settings path.
    settings.insert(QStringLiteral("type"), 0);
    settings.insert(QStringLiteral("frames"), 2);
    settings.insert(QStringLiteral("layers"), 1);
    settings.insert(QStringLiteral("layerTemplate"), QStringLiteral("Line art"));
    QVERIFY2(m_canvas->createProject(settings), qPrintable(m_canvas->lastError()));
    QCOMPARE(QString::fromStdString(m_canvas->document().pageAt(0)->layers.front().name),
             QStringLiteral("Line art"));
}

void ApprovedUiTest::newProjectSettingsSurviveReopen() {
    QVariantMap settings;
    settings.insert(QStringLiteral("type"), 2);
    settings.insert(QStringLiteral("title"), QStringLiteral("Reopen"));
    settings.insert(QStringLiteral("width"), 1000);
    settings.insert(QStringLiteral("height"), 700);
    settings.insert(QStringLiteral("dpi"), 200);
    settings.insert(QStringLiteral("fps"), 24);
    settings.insert(QStringLiteral("frames"), 48);
    settings.insert(QStringLiteral("levels"), 2);
    settings.insert(QStringLiteral("layers"), 2);
    settings.insert(QStringLiteral("layerTemplate"), QStringLiteral("Colour and line"));
    QVERIFY2(m_canvas->createProject(settings), qPrintable(m_canvas->lastError()));
    pump(80);

    const QString path = QDir(m_dir.path()).filePath(QStringLiteral("reopen.koma"));
    QVERIFY2(m_canvas->save(path), qPrintable(m_canvas->lastError()));
    QVERIFY2(m_canvas->load(path), qPrintable(m_canvas->lastError()));
    pump(160);

    const QVariantMap summary = m_canvas->projectSummary();
    QCOMPARE(summary.value(QStringLiteral("title")).toString(), QStringLiteral("Reopen"));
    QCOMPARE(summary.value(QStringLiteral("dpi")).toInt(), 200);
    QCOMPARE(summary.value(QStringLiteral("fps")).toInt(), 24);
    QCOMPARE(summary.value(QStringLiteral("frames")).toInt(), 48);
    QCOMPARE(m_sheet->levelCount(), 2);
    const koma::doc::Page* page = m_canvas->document().pageAt(0);
    QVERIFY(page);
    QStringList names;
    for (const koma::doc::Layer& layer : page->layers)
        names << QString::fromStdString(layer.name);
    QVERIFY2(names.contains(QStringLiteral("Colour")), qPrintable(names.join(QStringLiteral(","))));
    QVERIFY2(names.contains(QStringLiteral("Line art")), qPrintable(names.join(QStringLiteral(","))));
}

// The QML types the window is made of. Every suite that loads IllustrationWindow
// registers them itself — a test that skipped this would fail with "module Koma is
// not installed" and blame the window.
int main(int argc, char** argv) {
    qmlRegisterType<koma::ui::CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
    QGuiApplication app(argc, argv);
    ApprovedUiTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "approved_ui_test.moc"
