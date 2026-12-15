// Koma-San — the application shell.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One application: a menu bar that is always there, a project browser, and the
// drawing window that hosts all three workspaces. Illustration, Multi page and
// Animation are project types and workspaces *inside* this shell — never three
// applications, never three packages.
//
// Every menu item calls something that already exists. There is no placeholder
// entry: an item that cannot act is disabled, and a disabled item says why through
// the same status line the rest of the application uses.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: shell
    objectName: "appShell"
    color: "#232323"

    property var controller: null
    //! The session log, when the application supplied one (the tests do not, and every
    //! call is guarded). It is what turns "it froze" into a sentence naming the phase.
    property var diag: null
    property var sheet: null
    property var bridge: null

    //! True while the drawing window is open. The browser is what the application
    //! shows when nothing is open.
    property bool projectOpen: false
    //! Workspace the editor must show once it has loaded (0/1/2).
    property int pendingWorkspace: 0
    //! Tests (and `main.cpp` with a document pre-created on the command line) start
    //! with the editor already open.
    property bool openEditorOnStart: false

    property string message: ""

    //! The artist answered the unsaved-work question and the *window* may close.
    //! Emitted by the editor, re-emitted here so `main.cpp` has one thing to connect.
    signal windowCloseAccepted()

    function say(text) {
        message = text;
        messageTimer.restart();
    }

    Timer {
        id: messageTimer
        interval: 4000
        onTriggered: shell.message = ""
    }

    function editorItem() {
        return editorLoader.status === Loader.Ready ? editorLoader.item : null;
    }

    function workspaceForKind(kind) {
        return kind === 2 ? 2 : kind === 1 ? 1 : 0;
    }

    // --- project lifecycle --------------------------------------------------
    //! New project, in one call. The assistant collects every setting the type
    //! has; `createProject` applies them to one document and reports exactly one
    //! failure reason. Nothing here re-implements project creation.
    function createProject(params) {
        if (!controller) return;
        if (!controller.createProject(params)) {
            say(controller.lastError.length > 0 ? controller.lastError
                                                : qsTr("The project could not be created"));
            return;
        }
        if (diag) diag.note("creating a project");
        console.log("[shell] created type", params.type, "— loading the editor");
        browser.page = 0;
        pendingWorkspace = params.type;
        projectOpen = true;
    }

    function openProjectPath(path) {
        if (path.length === 0) return;
        // With a project already open the editor owns the unsaved-work question,
        // because it is the same dialog the close and replace paths use.
        const editor = editorItem();
        if (projectOpen && editor) {
            editor.requestOpenPath(path);
            return;
        }
        if (!controller.load(path)) {
            say(qsTr("Could not open %1: %2").arg(path).arg(controller.lastError));
            return;
        }
        pendingWorkspace = workspaceForKind(controller.projectSummary().kind);
        projectOpen = true;
    }

    function closeProject() {
        const editor = editorItem();
        if (projectOpen && editor) {
            editor.requestCloseProject();   // asks about unsaved work first
            return;
        }
        projectOpen = false;
        browser.page = 0;
    }

    function saveProject() {
        if (!controller || !projectOpen) return false;
        if (controller.currentPath.length === 0) {
            saveAsDialog.open();
            return false;
        }
        if (controller.saveToCurrentPath()) {
            say(qsTr("Saved %1").arg(controller.currentPath));
            return true;
        }
        say(controller.lastError);
        return false;
    }

    //! Everything the Project info dialog states, from the document itself.
    function describeProject() {
        if (!controller) return "";
        const s = controller.projectSummary();
        const kind = s.kind === 2 ? qsTr("Animation")
                   : s.kind === 1 ? qsTr("Multi page") : qsTr("Illustration");
        let text = qsTr("%1\n%2 — page %3 of %4\n%5 × %6 px at %7 dpi (%8 × %9 mm)")
                   .arg(s.title).arg(kind).arg(s.page).arg(s.pages)
                   .arg(s.width).arg(s.height).arg(s.dpi)
                   .arg(Math.round(s.widthMm)).arg(Math.round(s.heightMm));
        if (s.animated)
            text += qsTr("\nX-sheet: %1 frames at %2 fps").arg(s.frames).arg(s.fps);
        text += "\n" + (s.path.length > 0 ? s.path : qsTr("not saved yet"));
        if (s.dirty) text += qsTr("\nunsaved changes");
        return text;
    }

    function setWorkspace(index) {
        if (!projectOpen) {
            say(qsTr("Open or create a project to switch workspaces"));
            return;
        }
        const editor = editorItem();
        if (editor) {
            editor.workspace = index;
            if (index === 2 && controller && !controller.projectSummary().animated) {
                // Animate needs a sheet; the same one undoable step the workspace
                // button uses.
                controller.ensureAnimationForPage();
            }
        } else {
            pendingWorkspace = index;
        }
    }

    Connections {
        target: shell.controller
        function onDocumentChanged() {
            // A document created from the command line opens the editor.
            if (shell.openEditorOnStart && !shell.projectOpen && shell.controller
                    && shell.controller.pageCount > 0) {
                shell.pendingWorkspace = shell.workspaceForKind(
                    shell.controller.projectSummary().kind);
                shell.projectOpen = true;
            }
        }
    }

    Component.onCompleted: {
        if (openEditorOnStart && controller && controller.pageCount > 0) {
            pendingWorkspace = workspaceForKind(controller.projectSummary().kind);
            projectOpen = true;
        }
    }

    // A dialog: the same #1C1C1C surface as a menu, a hairline, a title in ink, and
    // its verbs at the bottom right. Qt's default dialog is a white sheet with a
    // title bar, which is not this application.
    component ShellDialog: Dialog {
        modal: true
        anchors.centerIn: parent
        padding: 0
        background: Rectangle {
            color: "#1C1C1C"
            radius: 2
            border.width: 1
            border.color: "#3E3E3E"
        }
        header: Item {
            implicitHeight: 46
            Label {
                anchors { left: parent.left; leftMargin: 18; verticalCenter: parent.verticalCenter }
                text: parent.parent.title
                color: "#EFEDE7"
                font.pixelSize: 15
            }
            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: 1
                color: "#3E3E3E"
            }
        }
        footer: Item {}
    }

    // A menu row, in the approved language: 30 px, 13 px text, a clay wash when
    // chosen. Declared once and used by every menu, so no menu can drift.
    component MenuRow: MenuItem {
        id: row
        implicitHeight: 30
        implicitWidth: Math.max(228, contentItem.implicitWidth + 40)
        leftPadding: 12
        rightPadding: 12
        font.pixelSize: 13
        contentItem: Label {
            text: row.text
            font: row.font
            color: !row.enabled ? "#6B6862"
                 : row.down ? "#F5F3EC" : (row.hovered ? "#EFEDE7" : "#C4C1BA")
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        indicator: Item {}
        background: Rectangle {
            radius: 2
            color: row.down ? "#3A2A24" : (row.hovered ? "#2A2A2A" : "transparent")
        }
    }

    // The hairline between groups of commands.
    component MenuRule: MenuSeparator {
        implicitHeight: 9
        contentItem: Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            height: 1
            color: "#3E3E3E"
        }
        background: Item {}
    }

    // A menu panel: #1C1C1C, one hairline, 2 px radius — the same surface as a
    // dialog, because a menu is a small dialog.
    component MenuPanel: Menu {
        padding: 4
        margins: 0
        background: Rectangle {
            implicitWidth: 240
            color: "#1C1C1C"
            radius: 2
            border.width: 1
            border.color: "#3E3E3E"
        }
    }

    // A menu button: large enough for a finger, flat until it is touched.
    component MenuButton: UiButton {
        id: menuButton
        flat: true
        height: 34
        implicitWidth: Math.max(58, implicitContentWidth + 22)
        property bool popupVisible: false
        contentItem: Label {
            text: menuButton.text
            color: menuButton.hovered || menuButton.down ? "#EFEDE7" : "#C4C1BA"
            font.pixelSize: 13
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: 2
            color: menuButton.down || menuButton.popupVisible ? "#2E2E2E"
                 : menuButton.hovered ? "#282828" : "transparent"
        }
    }

    // --- layout -------------------------------------------------------------
    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // =========================================================== menu bar
        //
        // The approved bar (docs/design/14-first-interface.md, 15-new-project.md):
        // six words at the left, the document and its zoom at the right, one 40 px
        // rule under it. There are no workspace tabs and there is no second row of
        // controls: the workspaces are three views of one document and they live in
        // the View menu, where a mode belongs. Everything a row of buttons used to
        // repeat — save, open, zoom, layers, handedness — is a command in here.
        Rectangle {
            objectName: "menuBar"
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            color: "#232323"

            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: 1
                color: "#3E3E3E"
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 16
                spacing: 0

                MenuButton {
                    objectName: "menuFileButton"
                    text: qsTr("File")
                    onClicked: fileMenu.popup(this)
                }
                MenuButton {
                    objectName: "menuEditButton"
                    text: qsTr("Edit")
                    onClicked: editMenu.popup(this)
                }
                MenuButton {
                    objectName: "menuViewButton"
                    text: qsTr("View")
                    onClicked: viewMenu.popup(this)
                }
                MenuButton {
                    objectName: "menuBrushButton"
                    text: qsTr("Brush")
                    onClicked: brushMenu.popup(this)
                }
                MenuButton {
                    objectName: "menuLayerButton"
                    text: qsTr("Layer")
                    onClicked: layerMenu.popup(this)
                }
                MenuButton {
                    objectName: "menuFrameButton"
                    text: qsTr("Frame")
                    onClicked: frameMenu.popup(this)
                }

                Item { Layout.fillWidth: true }

                // The artist's place: the project, and how much of it is on screen.
                Label {
                    objectName: "menuTitleLabel"
                    color: "#C4C1BA"
                    font.pixelSize: 12
                    elide: Text.ElideRight
                    Layout.maximumWidth: 320
                    text: !shell.controller ? qsTr("Koma-San")
                          : (shell.controller.projectSummary().title
                             + (shell.projectOpen ? "" : qsTr(" — no project open")))
                }
                Label {
                    objectName: "menuDirtyLabel"
                    visible: shell.controller !== null && shell.controller.dirty
                    text: "\u25CF"
                    color: "#B0533A"
                    font.pixelSize: 9
                    Layout.leftMargin: 6
                }
                Rectangle {
                    visible: shell.projectOpen
                    Layout.leftMargin: 14
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 16
                    color: "#3E3E3E"
                }
                Label {
                    objectName: "menuZoomLabel"
                    visible: shell.projectOpen && shell.editorItem() !== null
                    Layout.leftMargin: 14
                    color: "#8B8882"
                    font.pixelSize: 12
                    // The zoom is a factor: 0.71 is 71 %, not 1 %.
                    text: shell.editorItem() && shell.controller
                          ? Math.round(shell.controller.zoom * 100) + " %" : ""
                }
            }
        }

        // ============================================================ content
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: shell.projectOpen ? 1 : 0

            ProjectBrowser {
                id: browser
                controller: shell.controller
                diag: shell.diag
                onOpenRequested: (path) => shell.openProjectPath(path)
                onProjectCreated: (params) => shell.createProject(params)
                onRecoverRequested: {
                    if (!shell.controller) return;
                    if (shell.controller.recoverLastSnapshot()) {
                        shell.pendingWorkspace = shell.workspaceForKind(
                            shell.controller.projectSummary().kind);
                        shell.projectOpen = true;
                        shell.say(qsTr("Recovered the unsaved work"));
                    } else {
                        browser.say(shell.controller.lastError);
                    }
                }
            }

            Loader {
                id: editorLoader
                objectName: "editorLoader"
                active: shell.projectOpen
                source: shell.projectOpen ? "qrc:/IllustrationWindow.qml" : ""

                onLoaded: {
                    if (!item) return;
                    if (shell.diag) shell.diag.note("the editor is loaded");
                    console.log("[shell] editor loaded");
                    item.controller = shell.controller;
                    item.diag = shell.diag;
                    item.sheet = shell.sheet;
                    item.bridge = shell.bridge;
                    item.workspace = shell.pendingWorkspace;
                    item.closeAccepted.connect(shell.windowCloseAccepted);
                    item.projectNewRequested.connect(shell.backToBrowser);
                    item.projectClosed.connect(shell.backToBrowser);
                }
            }
        }

        // ============================================================ status
        Rectangle {
            objectName: "shellStatusBar"
            Layout.fillWidth: true
            // A layout child must not bind its own height: the layout writes the
            // height, the binding writes it back, and the two spin. The condition
            // drives both the visibility and the preferred height instead.
            visible: shell.message.length > 0
            Layout.preferredHeight: visible ? 28 : 0
            color: "#1d222b"

            Label {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                verticalAlignment: Text.AlignVCenter
                color: "#d7c58c"
                font.pixelSize: 11
                elide: Text.ElideRight
                text: shell.message
            }
        }
    }

    function backToBrowser() {
        projectOpen = false;
        browser.page = 0;
    }

    // A beat every half second. A freeze is the absence of these, and the next launch
    // reads the gap: the log names what the application was doing when it stopped.
    Timer {
        interval: 500
        running: true
        repeat: true
        onTriggered: if (shell.diag) shell.diag.beat()
    }

    // ================================================================ menus
    MenuPanel {
        id: fileMenu
        objectName: "fileMenu"
        // Touch: a menu row is a fingertip, not a mouse row.

        MenuRow {
            objectName: "fileNewProject"
            text: qsTr("New Project…")
            onTriggered: shell.projectOpen && shell.editorItem()
                         ? shell.editorItem().requestNewProject()
                         : browser.startNewProject()
        }
        MenuRow {
            objectName: "fileOpenProject"
            text: qsTr("Open Project…")
            onTriggered: openProjectDialog.open()
        }
        MenuRule {}
        MenuRow {
            objectName: "fileSave"
            text: qsTr("Save")
            enabled: shell.projectOpen && shell.controller
            onTriggered: shell.saveProject()
        }
        MenuRow {
            objectName: "fileSaveAs"
            text: qsTr("Save As…")
            enabled: shell.projectOpen && shell.controller
            onTriggered: {
                saveAsField.text = shell.controller.currentPath.length > 0
                                   ? shell.controller.currentPath
                                   : shell.controller.suggestedProjectPath();
                saveAsDialog.open();
            }
        }
        MenuRule {}
        MenuRow {
            objectName: "fileCloseProject"
            text: qsTr("Close Project")
            enabled: shell.projectOpen
            onTriggered: shell.closeProject()
        }
        MenuRule {}
        MenuRow {
            objectName: "fileRecentHeader"
            text: qsTr("Recent Projects")
            enabled: false
            visible: shell.controller && shell.controller.recentProjects.length > 0
        }
        // Four fixed slots, filled from the list: a menu is not a place for a
        // delegate factory, and four entries is what a tablet shows without
        // scrolling a menu.
        MenuRow {
            objectName: "fileRecent0"
            visible: shell.controller && shell.controller.recentProjects.length > 0
            text: shell.controller && shell.controller.recentProjects.length > 0
                  ? "    " + shell.controller.recentProjects[0].title : ""
            onTriggered: shell.openProjectPath(shell.controller.recentProjects[0].path)
        }
        MenuRow {
            objectName: "fileRecent1"
            visible: shell.controller && shell.controller.recentProjects.length > 1
            text: shell.controller && shell.controller.recentProjects.length > 1
                  ? "    " + shell.controller.recentProjects[1].title : ""
            onTriggered: shell.openProjectPath(shell.controller.recentProjects[1].path)
        }
        MenuRow {
            objectName: "fileRecent2"
            visible: shell.controller && shell.controller.recentProjects.length > 2
            text: shell.controller && shell.controller.recentProjects.length > 2
                  ? "    " + shell.controller.recentProjects[2].title : ""
            onTriggered: shell.openProjectPath(shell.controller.recentProjects[2].path)
        }
        MenuRow {
            objectName: "fileRecent3"
            visible: shell.controller && shell.controller.recentProjects.length > 3
            text: shell.controller && shell.controller.recentProjects.length > 3
                  ? "    " + shell.controller.recentProjects[3].title : ""
            onTriggered: shell.openProjectPath(shell.controller.recentProjects[3].path)
        }
        MenuRow {
            objectName: "fileRecentClear"
            text: qsTr("Clear recent list")
            enabled: shell.controller && shell.controller.recentProjects.length > 0
            onTriggered: shell.controller.clearRecentProjects()
        }
        MenuRule {}
        MenuRow {
            implicitHeight: 30
            objectName: "helpShortcuts"
            text: qsTr("Gestures and controls…")
            onTriggered: gesturesDialog.open()
        }
        MenuRow {
            implicitHeight: 30
            objectName: "helpAbout"
            text: qsTr("About Koma-San")
            onTriggered: aboutDialog.open()
        }
    }

    MenuPanel {
        id: editMenu
        objectName: "editMenu"

        MenuRow {
            objectName: "editUndo"
            text: shell.controller && shell.controller.undoLabel.length > 0
                  ? qsTr("Undo %1").arg(shell.controller.undoLabel) : qsTr("Undo")
            enabled: shell.projectOpen && shell.controller && shell.controller.canUndo
            onTriggered: shell.controller.undo()
        }
        MenuRow {
            objectName: "editRedo"
            text: shell.controller && shell.controller.redoLabel.length > 0
                  ? qsTr("Redo %1").arg(shell.controller.redoLabel) : qsTr("Redo")
            enabled: shell.projectOpen && shell.controller && shell.controller.canRedo
            onTriggered: shell.controller.redo()
        }
        MenuRule {}
        MenuRow {
            objectName: "editBrushMenu"
            text: qsTr("Brushes…")
            enabled: shell.projectOpen && shell.editorItem() !== null
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) editor.openBrushMenu();
            }
        }
        MenuRow {
            objectName: "editAddRasterLayer"
            text: qsTr("Add raster layer")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.addRasterLayer()
        }
        MenuRow {
            objectName: "editAddVectorLayer"
            text: qsTr("Add vector layer")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.addVectorLayer()
        }
    }

    MenuPanel {
        id: viewMenu
        objectName: "viewMenu"

        MenuRow {
            objectName: "viewIllustration"
            text: qsTr("Illustration")
            enabled: shell.projectOpen
            onTriggered: shell.setWorkspace(0)
        }
        MenuRow {
            objectName: "viewStoryboard"
            text: qsTr("Multi page")
            enabled: shell.projectOpen
            onTriggered: shell.setWorkspace(1)
        }
        MenuRow {
            objectName: "viewAnimate"
            text: qsTr("Animate")
            enabled: shell.projectOpen
            onTriggered: shell.setWorkspace(2)
        }
        MenuRule {}
        MenuRow {
            objectName: "viewToolRail"
            text: shell.editorItem() && !shell.editorItem().toolRailVisible
                  ? qsTr("Show tool rail") : qsTr("Hide tool rail")
            enabled: shell.projectOpen && shell.editorItem() !== null
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) editor.toolRailVisible = !editor.toolRailVisible;
            }
        }
        MenuRow {
            objectName: "viewTogglePanel"
            text: shell.editorItem() && shell.editorItem().sidePanelOpen
                  ? qsTr("Hide inspector") : qsTr("Show inspector")
            enabled: shell.projectOpen
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) editor.sidePanelOpen = !editor.sidePanelOpen;
            }
        }
        MenuRow {
            objectName: "viewFit"
            text: qsTr("Fit to window")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.zoomToFit()
        }
        MenuRow {
            objectName: "viewZoomIn"
            text: qsTr("Zoom in")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.zoomAt(0, 0, 1.25)
        }
        MenuRow {
            objectName: "viewZoomOut"
            text: qsTr("Zoom out")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.zoomAt(0, 0, 1 / 1.25)
        }
        MenuRow {
            objectName: "viewRotate"
            text: qsTr("Rotate 90°")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.rotateBy(90)
        }
        MenuRule {}
        MenuRow {
            objectName: "viewLeftHanded"
            text: qsTr("Left-handed layout")
            checkable: true
            checked: shell.editorItem() !== null && shell.editorItem().leftHanded
            enabled: shell.projectOpen
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) editor.leftHanded = !editor.leftHanded;
            }
        }
    }

    // ================================================== Brush / Layer / Frame
    //
    // Three menus named after the three things a drawing is made of. They carry
    // commands, not copies of the rail: the rail holds the tools, these hold the
    // verbs that have nowhere else to live.
    MenuPanel {
        id: brushMenu
        objectName: "brushMenu"

        MenuRow {
            implicitHeight: 30
            objectName: "brushStudioItem"
            text: qsTr("Brush studio…")
            enabled: shell.projectOpen && shell.editorItem() !== null
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) editor.sidePanelOpen = true;
            }
        }
        MenuRow {
            implicitHeight: 30
            objectName: "brushPreviousItem"
            text: qsTr("Previous brush")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller)
                             shell.controller.brushIndex = Math.max(0, shell.controller.brushIndex - 1)
        }
        MenuRow {
            implicitHeight: 30
            objectName: "brushNextItem"
            text: qsTr("Next brush")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) {
                             const count = shell.controller.brushCatalog().length;
                             shell.controller.brushIndex = Math.min(count - 1,
                                                                    shell.controller.brushIndex + 1);
                         }
        }
        MenuRule {}
        MenuRow {
            implicitHeight: 30
            objectName: "brushResetItem"
            text: qsTr("Reset size and opacity")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.resetToolDefaults()
        }
    }

    MenuPanel {
        id: layerMenu
        objectName: "layerMenu"

        MenuRow {
            implicitHeight: 30
            objectName: "layerPanelItem"
            text: qsTr("Layers…")
            enabled: shell.projectOpen && shell.editorItem() !== null
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) editor.sidePanelOpen = true;
            }
        }
        MenuRule {}
        MenuRow {
            implicitHeight: 30
            objectName: "layerAddRasterItem"
            text: qsTr("Add raster layer")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.addRasterLayer()
        }
        MenuRow {
            implicitHeight: 30
            objectName: "layerAddVectorItem"
            text: qsTr("Add vector layer")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.addVectorLayer()
        }
        MenuRow {
            implicitHeight: 30
            objectName: "layerDuplicateItem"
            text: qsTr("Duplicate layer")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.duplicateActiveLayer()
        }
        MenuRow {
            implicitHeight: 30
            objectName: "layerDeleteItem"
            text: qsTr("Delete layer")
            enabled: shell.projectOpen && shell.controller && shell.controller.layerModel.length > 1
            onTriggered: if (shell.controller) shell.controller.deleteActiveLayer()
        }
    }

    MenuPanel {
        id: frameMenu
        objectName: "frameMenu"

        MenuRow {
            objectName: "projectInfo"
            text: qsTr("Project info…")
            enabled: shell.projectOpen && shell.controller
            onTriggered: projectInfoDialog.open()
        }
        MenuRule {}
        MenuRow {
            objectName: "projectAddPage"
            text: qsTr("Add page")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.addPage()
        }
        MenuRow {
            objectName: "projectDuplicatePage"
            text: qsTr("Duplicate page")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.duplicatePage()
        }
        MenuRow {
            objectName: "projectDeletePage"
            text: qsTr("Delete page")
            enabled: shell.projectOpen && shell.controller && shell.controller.pageCount > 1
            onTriggered: if (shell.controller) shell.controller.deletePage()
        }
        MenuRow {
            objectName: "projectPageManager"
            text: qsTr("Page manager…")
            enabled: shell.projectOpen && shell.editorItem() !== null
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) { editor.workspace = 1; editor.pageManagerOpen = true; }
            }
        }
        MenuRule {}
        MenuRow {
            objectName: "projectXSheet"
            text: qsTr("X-sheet")
            enabled: shell.projectOpen && shell.editorItem() !== null
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) { editor.workspace = 2; editor.sheetOpen = true; }
            }
        }
    }

    // --- dialogs ------------------------------------------------------------
    ShellDialog {
        id: openProjectDialog
        objectName: "shellOpenProjectDialog"
        modal: true
        focus: true
        anchors.centerIn: parent
        title: qsTr("Open project")
        standardButtons: Dialog.NoButton
        implicitWidth: 460

        contentItem: ColumnLayout {
            spacing: 10
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#C4C1BA"
                text: qsTr("Path to a .koma project. Recent projects are listed in the "
                         + "File menu and on the start screen.")
            }
            UiField {
                objectName: "shellOpenPathField"
                id: openPathField
                Layout.fillWidth: true
                placeholderText: qsTr("/path/to/project.koma")
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                UiButton {
                    objectName: "shellOpenCancelButton"
                    text: qsTr("Cancel")
                    onClicked: openProjectDialog.close()
                }
                UiButton {
                    objectName: "shellOpenConfirmButton"
                    text: qsTr("Open")
                    highlighted: true
                    onClicked: {
                        const path = openPathField.text.trim();
                        openProjectDialog.close();
                        shell.openProjectPath(path);
                    }
                }
            }
        }
    }

    ShellDialog {
        id: saveAsDialog
        objectName: "saveAsDialog"
        modal: true
        focus: true
        anchors.centerIn: parent
        title: qsTr("Save project as")
        standardButtons: Dialog.NoButton
        implicitWidth: 480

        contentItem: ColumnLayout {
            spacing: 10
            UiField {
                objectName: "saveAsPathField"
                id: saveAsField
                Layout.fillWidth: true
                placeholderText: qsTr("/path/to/project.koma")
            }
            Label {
                objectName: "saveAsHelp"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#8B8882"
                font.pixelSize: 11
                text: qsTr("A project is one .koma file: its pages, layers, artwork and "
                         + "X-sheets. Saving replaces the recovery snapshot for this session.")
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                UiButton {
                    objectName: "saveAsCancelButton"
                    text: qsTr("Cancel")
                    onClicked: saveAsDialog.close()
                }
                UiButton {
                    objectName: "saveAsConfirmButton"
                    text: qsTr("Save")
                    highlighted: true
                    onClicked: {
                        const path = saveAsField.text.trim();
                        if (path.length === 0) return;
                        if (shell.controller.save(path)) {
                            saveAsDialog.close();
                            shell.say(qsTr("Saved %1").arg(path));
                        } else {
                            shell.say(shell.controller.lastError);
                        }
                    }
                }
            }
        }
    }

    ShellDialog {
        id: projectInfoDialog
        objectName: "projectInfoDialog"
        modal: true
        focus: true
        anchors.centerIn: parent
        title: qsTr("Project info")
        standardButtons: Dialog.Close
        implicitWidth: 420
        // A binding that calls a function has no dependency to re-evaluate: the text
        // is computed when the dialog opens, from the document as it is then.
        property string summary: ""
        onOpened: summary = shell.describeProject()
        onClosed: summary = ""

        contentItem: ColumnLayout {
            spacing: 6
            Label {
                objectName: "projectInfoText"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#DCD9D1"
                font.pixelSize: 12
                text: projectInfoDialog.summary
            }
        }
    }

    ShellDialog {
        id: aboutDialog
        objectName: "aboutDialog"
        modal: true
        focus: true
        anchors.centerIn: parent
        title: qsTr("About Koma-San")
        standardButtons: Dialog.Close
        implicitWidth: 460

        contentItem: ColumnLayout {
            spacing: 8
            Label {
                text: qsTr("Koma-San")
                color: "#EFEDE7"
                font.pixelSize: 20
                font.bold: true
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#C4C1BA"
                font.pixelSize: 12
                text: qsTr("One application for illustration, multi-page boards and traditional 2D "
                         + "animation. One document, one history, one project file.\n\n"
                         + "Everything works offline: no account, no cloud, no server.")
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#8B8882"
                font.pixelSize: 11
                text: qsTr("Build %1 · Android package org.komasan.app")
                      .arg(Qt.application.version)
            }
        }
    }

    ShellDialog {
        id: gesturesDialog
        objectName: "gesturesDialog"
        modal: true
        focus: true
        anchors.centerIn: parent
        title: qsTr("Gestures and controls")
        standardButtons: Dialog.Close
        implicitWidth: 520

        contentItem: ColumnLayout {
            spacing: 6
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#C4C1BA"
                font.pixelSize: 12
                text: qsTr("• Draw with the stylus or a finger; a palm resting on the glass is "
                         + "refused while the stylus is near.\n"
                         + "• Scroll the tool rail with a swipe; press a tool to select it, and "
                         + "press the tool already in hand to open the brush menu.\n"
                         + "• Press a size or opacity dial, then slide up or down: the value "
                         + "changes continuously and the number stays on screen while it moves.\n"
                         + "• The eraser end of the pen erases with whatever tool is selected.\n"
                         + "• In the X-sheet, drag a cell to move it; Ctrl-drag inserts instead "
                         + "of overwriting.")
            }
        }
    }
}
