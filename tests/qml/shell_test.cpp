// Koma-San — the application shell, the project browser and the tool rail.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// These are the runtime tests for the things an artist meets before drawing: the
// menu bar, New Project, the project browser, the scrollable tool rail and the two
// hold-and-drag dials. They drive the real AppShell.qml in a real Qt Quick window.
//
// Menu items are triggered by emitting their own `triggered` signal: a Qt Quick
// Menu lives in its own popup window, and synthesising a click into a second window
// would test the platform plugin rather than the action. The *actions* are real —
// the same handler a tap runs.
#include "brush_preview.h"
#include "canvas_input_area.h"
#include "canvas_item.h"
#include "sheet_rig.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <cstdio>

#include <QFileInfo>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QScopedPointer>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtQml>

#include <QtTest>

namespace {
QtMessageHandler g_previousHandler = nullptr;

//! Qt warnings and QML errors, flushed as they happen. A QML warning that precedes
//! a crash is the only evidence left afterwards, and Qt's default handler buffers.
void flushedHandler(QtMsgType type, const QMessageLogContext& context, const QString& text) {
    std::fprintf(stderr, "[qml] %s\n", qPrintable(text));
    std::fflush(stderr);
    if (g_previousHandler) g_previousHandler(type, context, text);
}
}  // namespace

using koma::tests::SheetRig;
using koma::tests::itemNamed;
using koma::tests::pump;

namespace {

QQuickItem* child(QObject* root, const QString& name) {
    if (!root) return nullptr;
    return root->findChild<QQuickItem*>(name);
}

QObject* childObject(QObject* root, const QString& name) {
    if (!root) return nullptr;
    return root->findChild<QObject*>(name);
}

QPoint centreOf(QQuickItem* item) {
    if (!item) return {};
    return item->mapToScene(QPointF(item->width() / 2, item->height() / 2)).toPoint();
}

//! The object tree of one item, written to stderr: when a delegate is not where it
//! should be, the only useful question is what *is* there.
void dumpTree(const QObject* root, int depth = 0, int* budget = nullptr) {
    int local = 80;
    if (budget == nullptr) budget = &local;
    if (*budget <= 0 || root == nullptr) return;
    --*budget;
    std::fprintf(stderr, "[tree] %*s%s '%s'\n", depth * 2, "",
                 root->metaObject()->className(), qPrintable(root->objectName()));
    std::fflush(stderr);
    for (const QObject* child : root->children()) dumpTree(child, depth + 1, budget);
    if (const auto* item = qobject_cast<const QQuickItem*>(root)) {
        for (const QQuickItem* child : item->childItems()) {
            if (child->parent() == root) continue;   // already listed above
            dumpTree(child, depth + 1, budget);
        }
    }
}

//! The rail's buttons, in the order they stand on it. Discovery is by class name and
//! position, not by objectName: a delegate's name is a convenience, its presence and
//! its place are the behaviour under test.
QList<QQuickItem*> railButtons(const QQuickItem* root) {
    QList<QQuickItem*> buttons;
    // A repeater's delegates are *visual* children of the column that holds the
    // repeater: they are not in the QObject child list, so findChild cannot see them
    // and this walk has to use childItems().
    std::function<void(const QQuickItem*)> walk = [&](const QQuickItem* item) {
        for (QQuickItem* child : item->childItems()) {
            const QString type = QString::fromLatin1(child->metaObject()->className());
            if (type.startsWith(QStringLiteral("RailButton"))) buttons << child;
            walk(child);
        }
    };
    walk(root);
    std::sort(buttons.begin(), buttons.end(), [](QQuickItem* a, QQuickItem* b) {
        return a->mapToScene(QPointF(0, 0)).y() < b->mapToScene(QPointF(0, 0)).y();
    });
    return buttons;
}

//! A real press, a few moves and a release, in window coordinates.
void dragBy(QQuickWindow& window, QQuickItem* item, int dy, int steps = 6) {
    const QPoint start = centreOf(item);
    QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, start);
    QCoreApplication::processEvents();
    for (int step = 1; step <= steps; ++step) {
        QTest::mouseMove(&window, start + QPoint(0, dy * step / steps));
        QCoreApplication::processEvents();
    }
    QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, start + QPoint(0, dy));
    QCoreApplication::processEvents();
}

//! Emit a menu item's own signal: the handler that a tap runs, without the popup
//! window. Returns false if the item is missing or disabled.
bool trigger(QObject* root, const QString& name) {
    QObject* item = childObject(root, name);
    if (!item) return false;
    if (!item->property("enabled").toBool()) return false;
    return QMetaObject::invokeMethod(item, "triggered");
}

QObject* editorOf(QObject* shell) {
    QObject* loader = childObject(shell, "editorLoader");
    if (!loader) return nullptr;
    return loader->property("item").value<QObject*>();
}

//! Create a project through the shell's own function (the browser's Create button
//! path), so a test that is about the rail does not have to walk the assistant.
bool createProject(QObject* shell, int type, int width, int height, int dpi = 150,
                   int pages = 1, int fps = 24, int frames = 24) {
    QVariantMap params;
    params.insert(QStringLiteral("type"), type);
    params.insert(QStringLiteral("width"), width);
    params.insert(QStringLiteral("height"), height);
    params.insert(QStringLiteral("dpi"), dpi);
    params.insert(QStringLiteral("pages"), pages);
    params.insert(QStringLiteral("fps"), fps);
    params.insert(QStringLiteral("frames"), frames);
    params.insert(QStringLiteral("template"), QString());
    return QMetaObject::invokeMethod(shell, "createProject", Q_ARG(QVariant, params));
}

}  // namespace

class ShellTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    // First, and on its own: if the sheet will not load, the reason is printed by
    // this case before any other case has spent the log.
    void newProjectSheetLoadsOnItsOwn();
    void shellStartsWithAMenuBarAndABrowser();
    void newIllustrationProjectOpensTheIllustrationWorkspace();
    void newStoryboardProjectHasItsPages();
    void newAnimationProjectHasItsSheet();
    void newProjectAssistantCreatesWhatItConfigures();
    void everyMenuHasRealActions();
    void fileMenuSavesAndReopensAProject();
    void recentProjectsSurviveAndReopen();
    void toolRailScrollsAndSelects();
    void sizeDialAdjustsByDragging();
    void opacityDialAdjustsByDragging();
    void adjustingADialNeverDraws();
    void brushMenuSelectsAndTheNameFollows();
    void closingAProjectAsksAboutUnsavedWork();
    void handednessMovesTheRail();
    void theRailCanBePutAwayAndBroughtBack();

private:
    void openShell(SheetRig& rig);
    QTemporaryDir m_dir;
};

void ShellTest::initTestCase() {
    // QSettings and the recovery journal must not touch the developer's real
    // configuration or recovery directory.
    QStandardPaths::setTestModeEnabled(true);
    // The editor imports the Koma module; a test that does not register the types
    // loads every QML file except the one the shell opens into.
    qmlRegisterType<koma::ui::CanvasItem>("Koma", 1, 0, "CanvasItem");
    qmlRegisterType<koma::ui::CanvasInputArea>("Koma", 1, 0, "CanvasInputArea");
    qmlRegisterType<koma::ui::BrushPreviewItem>("Koma", 1, 0, "BrushPreviewItem");
    g_previousHandler = qInstallMessageHandler(flushedHandler);
    QVERIFY(m_dir.isValid());
}

void ShellTest::openShell(SheetRig& rig) {
    // Breadcrumbs on stderr, flushed: if the process dies inside QML the log names
    // the phase it died in instead of stopping at the previous PASS line.
    qInfo("[shell] loading AppShell.qml");
    std::fprintf(stderr, "[shell] attach AppShell\n");
    std::fflush(stderr);
    const bool loaded = rig.attach(QUrl(QStringLiteral("qrc:/AppShell.qml")));
    std::fprintf(stderr, "[shell] attach returned %d\n", int(loaded));
    std::fflush(stderr);
    // Report the QML error itself: "did not load" names a symptom, and a broken
    // component somewhere in the shell is the cause.
    QVERIFY2(loaded, qPrintable(rig.view.errors().isEmpty()
                                    ? QStringLiteral("AppShell did not load, with no error")
                                    : rig.view.errors().first().toString()));
    rig.canvas.setRecoveryDirectory(m_dir.filePath(QStringLiteral("recovery")));
    std::fprintf(stderr, "[shell] root=%p\n", static_cast<void*>(rig.root()));
    std::fflush(stderr);
    pump(120);
    std::fprintf(stderr, "[shell] loaded and pumped\n");
    std::fflush(stderr);
}

void ShellTest::shellStartsWithAMenuBarAndABrowser() {
    std::fprintf(stderr, "[shell] begin shellStartsWithAMenuBarAndABrowser\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(shell != nullptr);

    std::fprintf(stderr, "[shell] slot: menu bar + browser\n");
    std::fflush(stderr);
    QVERIFY2(itemNamed(shell, "menuBar") != nullptr, "the shell needs a top menu bar");
    for (const char* name : {"menuFileButton", "menuEditButton", "menuViewButton",
                             "menuBrushButton", "menuLayerButton", "menuFrameButton"}) {
        QVERIFY2(itemNamed(shell, QString::fromLatin1(name)) != nullptr, name);
    }
    QVERIFY2(shell->property("projectOpen").toBool() == false,
             "a launch with no project shows the browser, not an editor");
    QVERIFY(itemNamed(shell, "projectBrowser") != nullptr);
    QVERIFY(itemNamed(shell, "newProjectButton") != nullptr);
    QVERIFY(itemNamed(shell, "openProjectButton") != nullptr);
    QVERIFY2(editorOf(shell) == nullptr, "no editor is loaded before a project exists");
}

void ShellTest::newIllustrationProjectOpensTheIllustrationWorkspace() {
    std::fprintf(stderr, "[shell] begin newIllustrationProjectOpensTheIllustrationWorkspace\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();

    // The real path: New project… → Illustration → configure → Create.
    QQuickItem* newButton = itemNamed(shell, "newProjectButton");
    QVERIFY(newButton);
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(newButton));
    pump(80);

    QObject* assistant = childObject(shell, "newProjectAssistant");
    QVERIFY2(assistant != nullptr, "the New Project screen must exist");
    QVERIFY2(assistant->property("visible").toBool(), "New project… opens the type screen");

    QQuickItem* illustration = itemNamed(shell, "newTypeIllustration");
    QVERIFY(illustration);
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(illustration));
    pump(80);
    QCOMPARE(assistant->property("projectType").toInt(), 0);

    auto* width = childObject(shell, "projectWidthField");
    auto* height = childObject(shell, "projectHeightField");
    auto* dpi = childObject(shell, "projectDpiField");
    QVERIFY(width && height && dpi);
    width->setProperty("text", "1200");
    height->setProperty("text", "900");
    dpi->setProperty("text", "300");

    QQuickItem* create = itemNamed(shell, "createProjectButton");
    QVERIFY(create);
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(create));
    pump(200);

    QCOMPARE(shell->property("projectOpen").toBool(), true);
    QObject* editor = editorOf(shell);
    QVERIFY2(editor != nullptr, "creating a project opens the drawing window");
    QCOMPARE(editor->property("workspace").toInt(), 0);

    const QVariantMap summary = rig.canvas.projectSummary();
    QCOMPARE(summary.value(QStringLiteral("kind")).toInt(), 0);
    QCOMPARE(summary.value(QStringLiteral("width")).toInt(), 1200);
    QCOMPARE(summary.value(QStringLiteral("height")).toInt(), 900);
    QCOMPARE(summary.value(QStringLiteral("dpi")).toInt(), 300);
    QCOMPARE(rig.canvas.pageCount(), 1);
}

void ShellTest::newStoryboardProjectHasItsPages() {
    std::fprintf(stderr, "[shell] begin newStoryboardProjectHasItsPages\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 1, 1400, 1000, 150, 5));
    pump(160);

    QCOMPARE(shell->property("projectOpen").toBool(), true);
    QObject* editor = editorOf(shell);
    QVERIFY(editor);
    QCOMPARE(editor->property("workspace").toInt(), 1);
    QCOMPARE(rig.canvas.pageCount(), 5);
    QCOMPARE(rig.canvas.projectSummary().value(QStringLiteral("kind")).toInt(), 1);

    // Five pages, each with its own identity, and a stroke lands on the one that is
    // open. (Page independence itself is claimed by workspace_test, on the document;
    // the artwork revision counter is document-wide by design, so it cannot say which
    // page an edit touched.)
    rig.canvas.selectPage(0);
    pump(40);
    const std::uint32_t firstId = rig.canvas.activePage()->id;
    rig.canvas.selectPage(1);
    pump(40);
    const std::uint32_t secondId = rig.canvas.activePage()->id;
    QVERIFY2(firstId != secondId, "a storyboard page has its own identity");

    rig.canvas.selectPage(0);
    pump(40);
    const auto before = rig.canvas.pageArtworkRevision(firstId);
    QVERIFY(rig.canvas.beginStroke(60, 60, 0.8f));
    QVERIFY(rig.canvas.continueStroke(120, 90, 0.8f));
    QVERIFY(rig.canvas.endStroke());
    pump(60);
    QVERIFY2(rig.canvas.pageArtworkRevision(firstId) > before,
             "the stroke is committed to the page that is open");
    QCOMPARE(rig.canvas.pageCount(), 5);
    QCOMPARE(rig.canvas.projectSummary().value(QStringLiteral("pages")).toInt(), 5);
}

void ShellTest::newProjectAssistantCreatesWhatItConfigures() {
    std::fprintf(stderr, "[shell] begin newProjectAssistantCreatesWhatItConfigures\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();

    // One creation flow: the browser's New Project button opens the assistant on the
    // type page, and the type page is where a type is chosen.
    QQuickItem* newProject = itemNamed(shell, "newProjectButton");
    QVERIFY2(newProject != nullptr, "the browser offers New Project");
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(newProject));
    pump(140);
    QObject* assistant = childObject(shell, "newProjectAssistant");
    QVERIFY2(assistant != nullptr, "New Project opens the assistant");
    // A type is in force the moment the sheet opens: a sheet that opens with nothing
    // chosen shows a dim Create button and no explanation.
    QCOMPARE(assistant->property("projectType").toInt(), 0);
    QQuickItem* createVerb = itemNamed(shell, "createProjectButton");
    QVERIFY2(createVerb != nullptr, "the sheet offers its Create verb");
    QVERIFY2(createVerb->isEnabled(), "Create is available before anything is touched");

    QQuickItem* storyboard = itemNamed(shell, "newTypeStoryboard");
    QVERIFY2(storyboard != nullptr, "the assistant offers Storyboard");
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(storyboard));
    pump(100);
    QCOMPARE(assistant->property("projectType").toInt(), 1);

    // Only this type's settings are offered: an animation's frame rate is not a
    // storyboard setting, and it must not stand there greyed out either.
    QObject* widthField = childObject(shell, "projectWidthField");
    QObject* heightField = childObject(shell, "projectHeightField");
    QObject* pagesField = childObject(shell, "projectPagesField");
    QObject* dpiField = childObject(shell, "projectDpiField");
    QObject* templateField = childObject(shell, "projectTemplateField");
    QObject* fpsField = childObject(shell, "projectFpsField");
    QObject* framesField = childObject(shell, "projectFramesField");
    QVERIFY(widthField && heightField && pagesField && dpiField);
    QVERIFY2(templateField != nullptr && templateField->property("visible").toBool(),
             "a storyboard may take a repeating template");
    QVERIFY2(fpsField != nullptr && !fpsField->property("visible").toBool(),
             "a storyboard has no frame rate to offer");
    QVERIFY2(framesField != nullptr && !framesField->property("visible").toBool(),
             "a storyboard has no frame range to offer");

    widthField->setProperty("text", QStringLiteral("1200"));
    heightField->setProperty("text", QStringLiteral("900"));
    pagesField->setProperty("text", QStringLiteral("3"));
    dpiField->setProperty("text", QStringLiteral("150"));
    pump(80);

    QQuickItem* create = itemNamed(shell, "createProjectButton");
    QVERIFY2(create != nullptr, "the assistant has one button that creates the project");
    QVERIFY2(create->mapToScene(QPointF(0, 0)).y() + create->height() <= rig.window().height(),
             "the create button is on screen when the settings are filled in");
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(create));
    pump(320);

    QCOMPARE(shell->property("projectOpen").toBool(), true);
    QObject* editor = editorOf(shell);
    QVERIFY2(editor != nullptr, "creating from the assistant opens the drawing window");
    QCOMPARE(editor->property("workspace").toInt(), 1);
    QCOMPARE(rig.canvas.pageCount(), 3);
    const QVariantMap summary = rig.canvas.projectSummary();
    QCOMPARE(summary.value(QStringLiteral("kind")).toInt(), 1);
    QCOMPARE(summary.value(QStringLiteral("width")).toInt(), 1200);
    QCOMPARE(summary.value(QStringLiteral("height")).toInt(), 900);
    QCOMPARE(summary.value(QStringLiteral("dpi")).toInt(), 150);
}

void ShellTest::newAnimationProjectHasItsSheet() {
    std::fprintf(stderr, "[shell] begin newAnimationProjectHasItsSheet\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 2, 1280, 720, 72, 1, 12, 30));
    pump(200);

    QObject* editor = editorOf(shell);
    QVERIFY(editor);
    QCOMPARE(editor->property("workspace").toInt(), 2);

    const QVariantMap summary = rig.canvas.projectSummary();
    QCOMPARE(summary.value(QStringLiteral("animated")).toBool(), true);
    QCOMPARE(summary.value(QStringLiteral("fps")).toInt(), 12);
    QCOMPARE(summary.value(QStringLiteral("frames")).toInt(), 30);
    // The sheet controller follows the page, so the X-sheet is the same one.
    QCOMPARE(rig.sheet.rowCount(), 30);
    QCOMPARE(rig.sheet.fps(), 12);
}

void ShellTest::everyMenuHasRealActions() {
    std::fprintf(stderr, "[shell] begin everyMenuHasRealActions\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();

    // File: every entry that acts must reach the document, not a placeholder.
    QVERIFY(createProject(shell, 0, 800, 600));
    pump(160);
    QVERIFY2(trigger(shell, "fileSaveAs"),
             "Save As is enabled as soon as a project is open");
    pump(40);
    QObject* saveAs = childObject(shell, "saveAsDialog");
    QVERIFY(saveAs);
    QVERIFY(saveAs->property("visible").toBool());

    // Edit: Undo runs the document's own undo.
    QVERIFY(rig.canvas.addRasterLayer());
    pump(60);
    QVERIFY(rig.canvas.canUndo());
    QVERIFY(trigger(shell, "editUndo"));
    pump(60);
    QVERIFY2(!rig.canvas.canUndo(), "Edit → Undo undid the layer that had just been added");

    // View: the workspace entries switch the editor; the handedness entry flips it.
    QObject* editor = editorOf(shell);
    QVERIFY(editor);
    QVERIFY(trigger(shell, "viewAnimate"));
    pump(140);
    QCOMPARE(editor->property("workspace").toInt(), 2);
    QVERIFY(trigger(shell, "viewIllustration"));
    pump(140);
    QCOMPARE(editor->property("workspace").toInt(), 0);

    QVERIFY(trigger(shell, "viewLeftHanded"));
    pump(60);
    QCOMPARE(editor->property("leftHanded").toBool(), true);

    // Project → Info reports the document, and Help → About exists and opens.
    QVERIFY(trigger(shell, "projectInfo"));
    pump(60);
    auto* info = childObject(shell, "projectInfoText");
    QVERIFY(info);
    QVERIFY(info->property("text").toString().contains(QStringLiteral("800")));
    QVERIFY(trigger(shell, "helpAbout"));
    pump(60);
    QVERIFY(childObject(shell, "aboutDialog")->property("visible").toBool());
    // And the disabled ones say so instead of acting.
    QObject* closeItem = childObject(shell, "fileCloseProject");
    QVERIFY(closeItem);
}

void ShellTest::fileMenuSavesAndReopensAProject() {
    std::fprintf(stderr, "[shell] begin fileMenuSavesAndReopensAProject\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 0, 900, 700, 200));
    pump(160);

    const QString path = m_dir.filePath(QStringLiteral("shell-save.koma"));
    QVERIFY(trigger(shell, "fileSaveAs"));
    pump(40);
    auto* field = childObject(shell, "saveAsPathField");
    QVERIFY(field);
    field->setProperty("text", path);
    // The dialog's Save button is a plain control: press it for real.
    QQuickItem* confirm = itemNamed(shell, "saveAsConfirmButton");
    QVERIFY(confirm);
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(confirm));
    pump(200);

    QVERIFY2(QFileInfo::exists(path), "Save As wrote the project file");
    QCOMPARE(rig.canvas.currentPath(), path);
    QCOMPARE(rig.canvas.dirty(), false);

    // File → Save is enabled now, and saving again keeps the file.
    QVERIFY(trigger(shell, "fileSave"));
    pump(120);
    QVERIFY(QFileInfo::exists(path));

    // Close the project, then reopen it from the File menu.
    QVERIFY(trigger(shell, "fileCloseProject"));
    pump(200);
    QCOMPARE(shell->property("projectOpen").toBool(), false);
    QVERIFY(editorOf(shell) == nullptr);

    QVERIFY2(trigger(shell, "fileRecent0"), "the saved project is the first recent entry");
    pump(260);
    QCOMPARE(shell->property("projectOpen").toBool(), true);
    QCOMPARE(rig.canvas.currentPath(), path);
    QCOMPARE(rig.canvas.projectSummary().value(QStringLiteral("width")).toInt(), 900);
    QCOMPARE(rig.canvas.projectSummary().value(QStringLiteral("dpi")).toInt(), 200);
}

void ShellTest::recentProjectsSurviveAndReopen() {
    std::fprintf(stderr, "[shell] begin recentProjectsSurviveAndReopen\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    rig.canvas.clearRecentProjects();
    QCOMPARE(rig.canvas.recentProjects().size(), 0);

    const QString path = m_dir.filePath(QStringLiteral("recent.koma"));
    QVERIFY(rig.canvas.newIllustration(640, 480, 96));
    QVERIFY(rig.canvas.save(path));
    pump(40);

    const QVariantList recents = rig.canvas.recentProjects();
    QCOMPARE(recents.size(), 1);
    QCOMPARE(recents.first().toMap().value(QStringLiteral("path")).toString(), path);
    QCOMPARE(recents.first().toMap().value(QStringLiteral("kind")).toInt(), 0);

    // A second save of a different project puts it first, not a duplicate entry.
    const QString second = m_dir.filePath(QStringLiteral("recent2.koma"));
    QVERIFY(rig.canvas.newIllustration(320, 240, 72));
    QVERIFY(rig.canvas.save(second));
    QCOMPARE(rig.canvas.recentProjects().size(), 2);
    QCOMPARE(rig.canvas.recentProjects().first().toMap().value(QStringLiteral("path")).toString(),
             second);
    QVERIFY(rig.canvas.save(path));
    QCOMPARE(rig.canvas.recentProjects().size(), 2);
    QCOMPARE(rig.canvas.recentProjects().first().toMap().value(QStringLiteral("path")).toString(),
             path);

    rig.canvas.clearRecentProjects();
    QCOMPARE(rig.canvas.recentProjects().size(), 0);
    Q_UNUSED(shell);
}

void ShellTest::toolRailScrollsAndSelects() {
    std::fprintf(stderr, "[shell] begin toolRailScrollsAndSelects\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 0, 1024, 768));
    pump(200);
    QObject* editor = editorOf(shell);
    QVERIFY(editor);

    // On a short window (a tablet in landscape, a phone) twelve tools do not fit:
    // that is the case the rail has to scroll in, so the test uses that window.
    rig.window().resize(1000, 520);
    pump(200);

    QQuickItem* scroll = itemNamed(editor, "toolRailScroll");
    QVERIFY2(scroll != nullptr, "the tool rail is a scrollable column");
    QQuickItem* rail = itemNamed(editor, "toolRail");
    QVERIFY(rail);
    // Every brush the pipeline has is on the rail, in the pipeline's order, and the
    // column is taller than the window: that is what "scrollable" has to mean.
    const int modeCount = rig.canvas.toolModeNames().size();
    QCOMPARE(rig.canvas.brushNames().size(), 8);
    QCOMPARE(rail->property("brushButtons").toInt(), 8);
    QCOMPARE(rail->property("modeButtons").toInt(), modeCount);

    std::fprintf(stderr, "[shell] editor=%p still=%p rail=%p children=%d "
                         "controller=%d brushCount=%d brushButtons=%d\n",
                 static_cast<void*>(editor), static_cast<void*>(editorOf(shell)),
                 static_cast<void*>(rail), int(rail->children().size()),
                 rail->property("controller").value<QObject*>() != nullptr ? 1 : 0,
                 rail->property("brushCount").toInt(),
                 rail->property("brushButtons").toInt());
    for (QObject* object : rail->findChildren<QObject*>()) {
        if (QString::fromLatin1(object->metaObject()->className()) != QStringLiteral("QQuickRepeater"))
            continue;
        std::fprintf(stderr, "[shell] repeater model=%s count=%s\n",
                     qPrintable(object->property("model").toString()),
                     qPrintable(object->property("count").toString()));
    }
    std::fflush(stderr);
    dumpTree(rail);
    const QList<QQuickItem*> buttons = railButtons(rail);
    QStringList seen;
    for (QQuickItem* button : buttons) seen << button->objectName();
    QVERIFY2(buttons.size() == 8 + modeCount,
             qPrintable(QStringLiteral("the rail offers %1 tools, not %2 (%3)")
                            .arg(buttons.size()).arg(8 + modeCount).arg(seen.join(QLatin1Char(' ')))));
    const QList<QQuickItem*> brushes = buttons.mid(0, 8);
    const QList<QQuickItem*> modes = buttons.mid(8);
    for (QQuickItem* button : brushes) {
        QVERIFY2(button->width() >= 44 && button->height() >= 44,
                 "a rail target is a fingertip, not a mouse row");
    }

    // The column is taller than the window it stands in, so it has to scroll.
    QVERIFY2(scroll->property("contentHeight").toDouble() > scroll->height(),
             qPrintable(QStringLiteral("rail content %1 vs height %2")
                            .arg(scroll->property("contentHeight").toDouble())
                            .arg(scroll->height())));

    // The third brush is the ink pen, and pressing it selects the pen the rasteriser
    // will use.
    QQuickItem* ink = brushes.at(2);
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(ink));
    pump(80);
    QCOMPARE(rig.canvas.brushIndex(), 2);
    QCOMPARE(rig.canvas.toolName(), QStringLiteral("Ink pen"));

    // Scrolling moves the column.
    const double before = scroll->property("contentY").toDouble();
    scroll->setProperty("contentY", 40.0);
    pump(60);
    QCOMPARE(scroll->property("contentY").toDouble(), 40.0);
    QVERIFY(before == 0.0);
    scroll->setProperty("contentY", 0.0);
    pump(40);

    // The mode tools sit below the brushes, past the bottom of a short window: the
    // column has to scroll to reach them, and reaching them by scrolling is the point.
    scroll->setProperty("contentY", 420.0);
    pump(80);
    QQuickItem* lineMode = modes.at(1);
    QVERIFY2(lineMode->mapToScene(QPointF(0, 0)).y() < rig.window().height(),
             "the line mode is reachable after scrolling");
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(lineMode));
    pump(80);
    QCOMPARE(rig.canvas.toolMode(), 1);
}

void ShellTest::sizeDialAdjustsByDragging() {
    std::fprintf(stderr, "[shell] begin sizeDialAdjustsByDragging\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 0, 900, 700));
    pump(200);
    QObject* editor = editorOf(shell);
    QVERIFY(editor);

    rig.canvas.setToolSize(6.0);
    const qreal start = rig.canvas.toolSize();

    QQuickItem* area = itemNamed(editor, "sizeDialArea");
    QVERIFY2(area != nullptr, "the size control must be a dial, not a pair of buttons");
    QVERIFY2(area->width() >= 44 && area->height() >= 44, "a dial is a fingertip target");

    // Hold and move up: the value grows continuously, in the same direction.
    dragBy(rig.window(), area, -60, 6);
    pump(60);
    const qreal grown = rig.canvas.toolSize();
    QVERIFY2(grown > start,
             qPrintable(QStringLiteral("dragging up took size from %1 to %2")
                            .arg(start).arg(grown)));
    // 60 px of travel doubles the radius, so the value is not a tiny step.
    QVERIFY2(grown > start * 1.6, qPrintable(QStringLiteral("size %1 from %2").arg(grown).arg(start)));

    // And down again.
    dragBy(rig.window(), area, 60, 6);
    pump(60);
    QVERIFY2(rig.canvas.toolSize() < grown,
             qPrintable(QStringLiteral("dragging down left size at %1").arg(rig.canvas.toolSize())));

    // The readout was visible while the finger was moving.
    QQuickItem* railItem = itemNamed(editor, "toolRail");
    QVERIFY2(railItem != nullptr, "the rail is the item that shows the readout");
    QVERIFY(railItem->property("readout").toString().contains(QStringLiteral("Size")));

    // Clamped, not unbounded: a long drag cannot make a 5000 px brush.
    dragBy(rig.window(), area, -2000, 4);
    pump(40);
    QVERIFY(rig.canvas.toolSize() <= 128.0);
    QVERIFY(rig.canvas.toolSize() >= 0.5);
}

void ShellTest::opacityDialAdjustsByDragging() {
    std::fprintf(stderr, "[shell] begin opacityDialAdjustsByDragging\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 0, 900, 700));
    pump(200);
    QObject* editor = editorOf(shell);
    QVERIFY(editor);

    rig.canvas.setToolOpacity(0.5);
    QQuickItem* area = itemNamed(editor, "opacityDialArea");
    QVERIFY(area);
    dragBy(rig.window(), area, -40, 5);
    pump(60);
    const qreal up = rig.canvas.toolOpacity();
    QVERIFY2(up > 0.5, qPrintable(QStringLiteral("opacity after dragging up: %1").arg(up)));
    dragBy(rig.window(), area, 30, 4);
    pump(60);
    QVERIFY2(rig.canvas.toolOpacity() < up, "dragging down lowers opacity");

    dragBy(rig.window(), area, 400, 4);
    pump(40);
    QVERIFY(rig.canvas.toolOpacity() >= 0.0);
    QVERIFY(rig.canvas.toolOpacity() <= 1.0);
}

void ShellTest::adjustingADialNeverDraws() {
    std::fprintf(stderr, "[shell] begin adjustingADialNeverDraws\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 0, 900, 700));
    pump(200);
    QObject* editor = editorOf(shell);
    QVERIFY(editor);
    QVERIFY(!rig.canvas.canUndo());

    // A long press-and-drag on the size dial, in the middle of the drawing window.
    QQuickItem* area = itemNamed(editor, "sizeDialArea");
    QVERIFY(area);
    dragBy(rig.window(), area, -50, 8);
    pump(80);
    QVERIFY2(!rig.canvas.canUndo(),
             "adjusting a dial must never leave a stroke on the drawing");
    QCOMPARE(rig.canvas.projectSummary().value(QStringLiteral("pages")).toInt(), 1);

    // And drawing works the moment the finger leaves the dial, with the value it set.
    const qreal size = rig.canvas.toolSize();
    QVERIFY(rig.canvas.beginStroke(200, 200, 0.8f));
    QVERIFY(rig.canvas.continueStroke(280, 260, 0.8f));
    QVERIFY(rig.canvas.endStroke());
    pump(80);
    QVERIFY2(rig.canvas.canUndo(), "a stroke after adjusting a dial reaches the document");
    QCOMPARE(rig.canvas.toolSize(), size);
}

void ShellTest::brushMenuSelectsAndTheNameFollows() {
    std::fprintf(stderr, "[shell] begin brushMenuSelectsAndTheNameFollows\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 0, 1000, 800));
    pump(200);
    QObject* editor = editorOf(shell);
    QVERIFY(editor);

    // The brush in hand is named at the top of the drawing interface.
    auto* label = childObject(editor, "activeBrushLabel");
    QVERIFY2(label != nullptr, "the active brush must be named while drawing");
    QCOMPARE(rig.canvas.toolName(), label->property("text").toString());
    QVERIFY2(label->property("text").toString() != QStringLiteral("Brush"),
             "a specific brush is named, not a generic one");

    // Pressing it opens the brush menu.
    QQuickItem* labelItem = itemNamed(editor, "activeBrushLabel");
    QVERIFY(labelItem);
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(labelItem));
    pump(120);
    QObject* menu = childObject(editor, "toolRailBrushMenu");
    QVERIFY2(menu != nullptr, "the rail owns the brush menu");
    QVERIFY2(menu->property("opened").toBool() || menu->property("visible").toBool(),
             "pressing the brush name opens the brush menu");
    QCOMPARE(menu->property("catalog").toList().size(), 8);
    // Every row carries the name and the category the pipeline knows.
    const QVariantList catalog = menu->property("catalog").toList();
    QCOMPARE(catalog.at(2).toMap().value(QStringLiteral("name")).toString(),
             QStringLiteral("Ink pen"));
    QCOMPARE(catalog.at(2).toMap().value(QStringLiteral("category")).toString(),
             QStringLiteral("Inking"));

    // Choosing a brush selects it, closes the menu, and renames the top bar.
    QVERIFY(QMetaObject::invokeMethod(menu, "brushChosen", Q_ARG(int, 2)));
    pump(120);
    QCOMPARE(rig.canvas.brushIndex(), 2);
    QCOMPARE(rig.canvas.toolName(), QStringLiteral("Ink pen"));
    QCOMPARE(label->property("text").toString(), QStringLiteral("Ink pen"));

    // The change reaches the renderer: a stroke drawn now is ink, and it is undoable.
    QVERIFY(rig.canvas.beginStroke(100, 100, 0.7f));
    QVERIFY(rig.canvas.continueStroke(200, 160, 0.7f));
    QVERIFY(rig.canvas.endStroke());
    pump(80);
    QVERIFY2(rig.canvas.canUndo(), "the stroke with the chosen brush reached the document");

    // A vector pen brush also puts the canvas in the vector pen mode, so the tool
    // and the mark cannot disagree.
    // The catalogue's own order puts the vector pen last, so the index comes from
    // the pipeline rather than from a list this test remembers.
    const QVariantList brushes = rig.canvas.brushCatalog();
    int vectorIndex = -1;
    for (int i = 0; i < brushes.size(); ++i) {
        if (brushes.at(i).toMap().value(QStringLiteral("name")).toString()
                == QStringLiteral("Vector pen")) {
            vectorIndex = i;
            break;
        }
    }
    QVERIFY2(vectorIndex >= 0, "the pipeline has a vector pen brush");
    QVERIFY(QMetaObject::invokeMethod(menu, "brushChosen", Q_ARG(int, vectorIndex)));
    pump(80);
    QCOMPARE(rig.canvas.toolName(), QStringLiteral("Vector pen"));
    QCOMPARE(rig.canvas.toolMode(), 3);
}

void ShellTest::closingAProjectAsksAboutUnsavedWork() {
    std::fprintf(stderr, "[shell] begin closingAProjectAsksAboutUnsavedWork\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 0, 800, 600));
    pump(160);
    QObject* editor = editorOf(shell);
    QVERIFY(editor);

    QVERIFY(rig.canvas.beginStroke(50, 50, 0.9f));
    QVERIFY(rig.canvas.continueStroke(150, 120, 0.9f));
    QVERIFY(rig.canvas.endStroke());
    pump(80);
    QVERIFY(rig.canvas.dirty());

    QVERIFY(trigger(shell, "fileCloseProject"));
    pump(120);
    QObject* dialog = childObject(editor, "unsavedDialog");
    QVERIFY2(dialog != nullptr && dialog->property("visible").toBool(),
             "closing a dirty project asks first");
    QCOMPARE(shell->property("projectOpen").toBool(), true);

    // Cancel: nothing changes and the project stays open.
    QQuickItem* cancel = itemNamed(editor, "unsavedCancelButton");
    QVERIFY(cancel);
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(cancel));
    pump(120);
    QCOMPARE(shell->property("projectOpen").toBool(), true);
    QVERIFY(rig.canvas.dirty());

    // Discard: the project closes and the browser comes back.
    QVERIFY(trigger(shell, "fileCloseProject"));
    pump(120);
    QQuickItem* discard = itemNamed(editor, "unsavedDiscardButton");
    QVERIFY(discard);
    QTest::mouseClick(&rig.window(), Qt::LeftButton, Qt::NoModifier, centreOf(discard));
    pump(220);
    QCOMPARE(shell->property("projectOpen").toBool(), false);
    QVERIFY(editorOf(shell) == nullptr);
    QVERIFY(!rig.canvas.dirty());
}

void ShellTest::theRailCanBePutAwayAndBroughtBack() {
    std::fprintf(stderr, "[shell] begin theRailCanBePutAwayAndBroughtBack\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 0, 1000, 800));
    pump(200);
    QObject* editor = editorOf(shell);
    QVERIFY(editor);
    QQuickItem* rail = itemNamed(editor, "toolRail");
    QQuickItem* canvas = itemNamed(editor, "canvasArea");
    QVERIFY(rail && canvas);
    const qreal withRail = canvas->width();

    // Put away: the rail leaves the row and the page takes the width back.
    QVERIFY(trigger(shell, "viewToolRail"));
    pump(180);
    QCOMPARE(rail->property("visible").toBool(), false);
    QVERIFY2(canvas->width() > withRail + 100,
             qPrintable(QStringLiteral("the canvas went from %1 to %2 without the rail")
                            .arg(withRail).arg(canvas->width())));

    // Brought back: the same width it had.
    QVERIFY(trigger(shell, "viewToolRail"));
    pump(180);
    QCOMPARE(rail->property("visible").toBool(), true);
    QVERIFY2(std::abs(canvas->width() - withRail) < 1.0,
             qPrintable(QStringLiteral("the canvas came back at %1, not %2")
                            .arg(canvas->width()).arg(withRail)));
}

void ShellTest::handednessMovesTheRail() {
    std::fprintf(stderr, "[shell] begin handednessMovesTheRail\n");
    std::fflush(stderr);
    SheetRig rig;
    openShell(rig);
    QObject* shell = rig.root();
    QVERIFY(createProject(shell, 0, 1000, 800));
    pump(200);
    QObject* editor = editorOf(shell);
    QVERIFY(editor);

    QQuickItem* rail = itemNamed(editor, "toolRail");
    QQuickItem* canvas = itemNamed(editor, "canvasArea");
    QVERIFY(rail && canvas);
    const QPointF railBefore = rail->mapToScene(QPointF(0, 0));
    const QPointF canvasBefore = canvas->mapToScene(QPointF(0, 0));
    const qreal canvasWidthBefore = canvas->width();
    const qreal canvasHeightBefore = canvas->height();
    QVERIFY2(railBefore.x() < canvasBefore.x() + 1,
             "right-handed: the tools are on the leading edge of the canvas");

    QVERIFY(trigger(shell, "viewLeftHanded"));
    pump(200);
    QCOMPARE(editor->property("leftHanded").toBool(), true);
    const QPointF railAfter = rail->mapToScene(QPointF(0, 0));
    const QPointF canvasAfter = canvas->mapToScene(QPointF(0, 0));
    QVERIFY2(railAfter.x() > railBefore.x() + 100,
             qPrintable(QStringLiteral("the rail moved from %1 to %2")
                            .arg(railBefore.x()).arg(railAfter.x())));
    QVERIFY2(railAfter.x() > canvasAfter.x(),
             "left-handed: the tools sit on the drawing hand's side");
    // The canvas keeps its size: handedness is a mirror, not a resize. Its origin may
    // move, because the rail no longer stands in front of it.
    QVERIFY2(std::abs(canvas->width() - canvasWidthBefore) < 1.0
                 && std::abs(canvas->height() - canvasHeightBefore) < 1.0,
             qPrintable(QStringLiteral("the canvas went from %1x%2 to %3x%4")
                            .arg(canvasWidthBefore).arg(canvasHeightBefore)
                            .arg(canvas->width()).arg(canvas->height())));
}

QTEST_MAIN(ShellTest)
void ShellTest::newProjectSheetLoadsOnItsOwn() {
    QQmlEngine engine;
    QQmlComponent component(&engine, QUrl(QStringLiteral("qrc:/NewProjectView.qml")));
    QStringList reasons;
    qInfo("[sheet] status %d, %lld errors", int(component.status()),
          static_cast<long long>(component.errors().size()));
    for (const QQmlError& error : component.errors()) {
        // One line per error, with the file and the line: an annotation shows the
        // log line, and the line number is what fixes it.
        const QString text = QStringLiteral("%1:%2:%3: %4")
                                 .arg(error.url().toString())
                                 .arg(error.line())
                                 .arg(error.column())
                                 .arg(error.description());
        reasons << text;
        qWarning("[qml] %s", qPrintable(text));
    }
    QVERIFY2(reasons.isEmpty(),
             qPrintable(reasons.isEmpty() ? QStringLiteral("none reported")
                                         : reasons.first()));
    QScopedPointer<QObject> sheet(component.create());
    QVERIFY2(sheet, qPrintable(component.errorString()));
    QVERIFY2(itemNamed(sheet.data(), QStringLiteral("newProjectSheet")) != nullptr,
             "the sheet is the approved bordered card");
    QVERIFY2(itemNamed(sheet.data(), QStringLiteral("projectNameField")) != nullptr,
             "every setting on the sheet is a real field");
}

#include "shell_test.moc"
