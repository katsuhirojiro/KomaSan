// Koma-San — the application shell.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One application: a menu bar that is always there, a project browser, and the
// drawing window that hosts all three workspaces. Illustration, Storyboard and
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
    color: "#14161a"

    property var controller: null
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
    function createProject(params) {
        if (!controller) return;
        let ok = false;
        if (params.type === 0) {
            ok = controller.newIllustration(params.width, params.height, params.dpi);
        } else if (params.type === 1) {
            ok = controller.newStoryboard(params.pages, params.width, params.height, params.dpi);
            if (ok && params.template && params.template.length > 0) {
                // A template replaces the blank pages with N independent pages that
                // all show the same stored image (never N copies of it).
                if (!controller.importStoryboardTemplate(params.template, params.pages,
                                                         params.width, params.height, params.dpi)) {
                    say(qsTr("The template could not be imported: %1").arg(controller.lastError));
                }
            }
        } else {
            ok = controller.newAnimationProject(params.width, params.height, params.fps,
                                                params.frames, params.dpi);
        }
        if (!ok) {
            say(controller.lastError.length > 0 ? controller.lastError
                                                : qsTr("The project could not be created"));
            return;
        }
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
                   : s.kind === 1 ? qsTr("Storyboard") : qsTr("Illustration");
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

    // A menu button: large enough for a finger, flat until it is touched.
    component MenuButton: Button {
        id: menuButton
        flat: true
        height: 40
        implicitWidth: Math.max(76, implicitContentWidth + 22)
        contentItem: Label {
            text: menuButton.text
            color: menuButton.hovered || menuButton.down ? "#eef2f8" : "#c6cedb"
            font.pixelSize: 13
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: 8
            color: menuButton.down ? "#232a35"
                 : menuButton.hovered ? "#1c222b" : "transparent"
        }
    }

    // --- layout -------------------------------------------------------------
    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // =========================================================== menu bar
        Rectangle {
            objectName: "menuBar"
            Layout.fillWidth: true
            height: 44
            color: "#0f1217"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 6
                anchors.rightMargin: 8
                spacing: 2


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
                    objectName: "menuProjectButton"
                    text: qsTr("Project")
                    onClicked: projectMenu.popup(this)
                }
                MenuButton {
                    objectName: "menuHelpButton"
                    text: qsTr("Help")
                    onClicked: helpMenu.popup(this)
                }

                Item { Layout.fillWidth: true }

                Label {
                    objectName: "menuTitleLabel"
                    color: "#8d96a6"
                    font.pixelSize: 12
                    elide: Text.ElideRight
                    text: !shell.controller ? ""
                          : (shell.controller.projectSummary().title
                             + (shell.projectOpen ? "" : qsTr(" — no project open"))
                             + (shell.controller.dirty ? " ●" : ""))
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
                    item.controller = shell.controller;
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
            height: shell.message.length > 0 ? 28 : 0
            visible: height > 0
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

    // ================================================================ menus
    Menu {
        id: fileMenu
        objectName: "fileMenu"
        // Touch: a menu row is a fingertip, not a mouse row.

        MenuItem {
            implicitHeight: 44
            objectName: "fileNewProject"
            text: qsTr("New Project…")
            onTriggered: shell.projectOpen && shell.editorItem()
                         ? shell.editorItem().requestNewProject()
                         : browser.startNewProject()
        }
        MenuItem {
            implicitHeight: 44
            objectName: "fileOpenProject"
            text: qsTr("Open Project…")
            onTriggered: openProjectDialog.open()
        }
        MenuSeparator {}
        MenuItem {
            implicitHeight: 44
            objectName: "fileSave"
            text: qsTr("Save")
            enabled: shell.projectOpen && shell.controller
            onTriggered: shell.saveProject()
        }
        MenuItem {
            implicitHeight: 44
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
        MenuSeparator {}
        MenuItem {
            implicitHeight: 44
            objectName: "fileCloseProject"
            text: qsTr("Close Project")
            enabled: shell.projectOpen
            onTriggered: shell.closeProject()
        }
        MenuSeparator {}
        MenuItem {
            implicitHeight: 44
            objectName: "fileRecentHeader"
            text: qsTr("Recent Projects")
            enabled: false
            visible: shell.controller && shell.controller.recentProjects.length > 0
        }
        // Four fixed slots, filled from the list: a menu is not a place for a
        // delegate factory, and four entries is what a tablet shows without
        // scrolling a menu.
        MenuItem {
            implicitHeight: 44
            objectName: "fileRecent0"
            visible: shell.controller && shell.controller.recentProjects.length > 0
            text: shell.controller && shell.controller.recentProjects.length > 0
                  ? "    " + shell.controller.recentProjects[0].title : ""
            onTriggered: shell.openProjectPath(shell.controller.recentProjects[0].path)
        }
        MenuItem {
            implicitHeight: 44
            objectName: "fileRecent1"
            visible: shell.controller && shell.controller.recentProjects.length > 1
            text: shell.controller && shell.controller.recentProjects.length > 1
                  ? "    " + shell.controller.recentProjects[1].title : ""
            onTriggered: shell.openProjectPath(shell.controller.recentProjects[1].path)
        }
        MenuItem {
            implicitHeight: 44
            objectName: "fileRecent2"
            visible: shell.controller && shell.controller.recentProjects.length > 2
            text: shell.controller && shell.controller.recentProjects.length > 2
                  ? "    " + shell.controller.recentProjects[2].title : ""
            onTriggered: shell.openProjectPath(shell.controller.recentProjects[2].path)
        }
        MenuItem {
            implicitHeight: 44
            objectName: "fileRecent3"
            visible: shell.controller && shell.controller.recentProjects.length > 3
            text: shell.controller && shell.controller.recentProjects.length > 3
                  ? "    " + shell.controller.recentProjects[3].title : ""
            onTriggered: shell.openProjectPath(shell.controller.recentProjects[3].path)
        }
        MenuItem {
            implicitHeight: 44
            objectName: "fileRecentClear"
            text: qsTr("Clear recent list")
            enabled: shell.controller && shell.controller.recentProjects.length > 0
            onTriggered: shell.controller.clearRecentProjects()
        }
    }

    Menu {
        id: editMenu
        objectName: "editMenu"

        MenuItem {
            implicitHeight: 44
            objectName: "editUndo"
            text: shell.controller && shell.controller.undoLabel.length > 0
                  ? qsTr("Undo %1").arg(shell.controller.undoLabel) : qsTr("Undo")
            enabled: shell.projectOpen && shell.controller && shell.controller.canUndo
            onTriggered: shell.controller.undo()
        }
        MenuItem {
            implicitHeight: 44
            objectName: "editRedo"
            text: shell.controller && shell.controller.redoLabel.length > 0
                  ? qsTr("Redo %1").arg(shell.controller.redoLabel) : qsTr("Redo")
            enabled: shell.projectOpen && shell.controller && shell.controller.canRedo
            onTriggered: shell.controller.redo()
        }
        MenuSeparator {}
        MenuItem {
            implicitHeight: 44
            objectName: "editBrushMenu"
            text: qsTr("Brushes…")
            enabled: shell.projectOpen && shell.editorItem() !== null
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) editor.openBrushMenu();
            }
        }
        MenuItem {
            implicitHeight: 44
            objectName: "editAddRasterLayer"
            text: qsTr("Add raster layer")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.addRasterLayer()
        }
        MenuItem {
            implicitHeight: 44
            objectName: "editAddVectorLayer"
            text: qsTr("Add vector layer")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.addVectorLayer()
        }
    }

    Menu {
        id: viewMenu
        objectName: "viewMenu"

        MenuItem {
            implicitHeight: 44
            objectName: "viewIllustration"
            text: qsTr("Illustration")
            enabled: shell.projectOpen
            onTriggered: shell.setWorkspace(0)
        }
        MenuItem {
            implicitHeight: 44
            objectName: "viewStoryboard"
            text: qsTr("Storyboard")
            enabled: shell.projectOpen
            onTriggered: shell.setWorkspace(1)
        }
        MenuItem {
            implicitHeight: 44
            objectName: "viewAnimate"
            text: qsTr("Animate")
            enabled: shell.projectOpen
            onTriggered: shell.setWorkspace(2)
        }
        MenuSeparator {}
        MenuItem {
            implicitHeight: 44
            objectName: "viewToolRail"
            text: shell.editorItem() && !shell.editorItem().toolRailVisible
                  ? qsTr("Show tool rail") : qsTr("Hide tool rail")
            enabled: shell.projectOpen && shell.editorItem() !== null
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) editor.toolRailVisible = !editor.toolRailVisible;
            }
        }
        MenuItem {
            implicitHeight: 44
            objectName: "viewTogglePanel"
            text: shell.editorItem() && shell.editorItem().sidePanelOpen
                  ? qsTr("Hide inspector") : qsTr("Show inspector")
            enabled: shell.projectOpen
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) editor.sidePanelOpen = !editor.sidePanelOpen;
            }
        }
        MenuItem {
            implicitHeight: 44
            objectName: "viewFit"
            text: qsTr("Fit to window")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.zoomToFit()
        }
        MenuItem {
            implicitHeight: 44
            objectName: "viewZoomIn"
            text: qsTr("Zoom in")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.zoomAt(0, 0, 1.25)
        }
        MenuItem {
            implicitHeight: 44
            objectName: "viewZoomOut"
            text: qsTr("Zoom out")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.zoomAt(0, 0, 1 / 1.25)
        }
        MenuItem {
            implicitHeight: 44
            objectName: "viewRotate"
            text: qsTr("Rotate 90°")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.rotateBy(90)
        }
        MenuSeparator {}
        MenuItem {
            implicitHeight: 44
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

    Menu {
        id: projectMenu
        objectName: "projectMenu"

        MenuItem {
            implicitHeight: 44
            objectName: "projectInfo"
            text: qsTr("Project info…")
            enabled: shell.projectOpen && shell.controller
            onTriggered: projectInfoDialog.open()
        }
        MenuSeparator {}
        MenuItem {
            implicitHeight: 44
            objectName: "projectAddPage"
            text: qsTr("Add page")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.addPage()
        }
        MenuItem {
            implicitHeight: 44
            objectName: "projectDuplicatePage"
            text: qsTr("Duplicate page")
            enabled: shell.projectOpen && shell.controller
            onTriggered: if (shell.controller) shell.controller.duplicatePage()
        }
        MenuItem {
            implicitHeight: 44
            objectName: "projectDeletePage"
            text: qsTr("Delete page")
            enabled: shell.projectOpen && shell.controller && shell.controller.pageCount > 1
            onTriggered: if (shell.controller) shell.controller.deletePage()
        }
        MenuItem {
            implicitHeight: 44
            objectName: "projectPageManager"
            text: qsTr("Page manager…")
            enabled: shell.projectOpen && shell.editorItem() !== null
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) { editor.workspace = 1; editor.pageManagerOpen = true; }
            }
        }
        MenuSeparator {}
        MenuItem {
            implicitHeight: 44
            objectName: "projectXSheet"
            text: qsTr("X-sheet")
            enabled: shell.projectOpen && shell.editorItem() !== null
            onTriggered: {
                const editor = shell.editorItem();
                if (editor) { editor.workspace = 2; editor.sheetOpen = true; }
            }
        }
    }

    Menu {
        id: helpMenu
        objectName: "helpMenu"

        MenuItem {
            implicitHeight: 44
            objectName: "helpAbout"
            text: qsTr("About Koma-San")
            onTriggered: aboutDialog.open()
        }
        MenuItem {
            implicitHeight: 44
            objectName: "helpShortcuts"
            text: qsTr("Gestures and controls")
            onTriggered: gesturesDialog.open()
        }
    }

    // --- dialogs ------------------------------------------------------------
    Dialog {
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
                color: "#c6cedb"
                text: qsTr("Path to a .koma project. Recent projects are listed in the "
                         + "File menu and on the start screen.")
            }
            TextField {
                objectName: "shellOpenPathField"
                id: openPathField
                Layout.fillWidth: true
                placeholderText: qsTr("/path/to/project.koma")
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                    objectName: "shellOpenCancelButton"
                    text: qsTr("Cancel")
                    onClicked: openProjectDialog.close()
                }
                Button {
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

    Dialog {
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
            TextField {
                objectName: "saveAsPathField"
                id: saveAsField
                Layout.fillWidth: true
                placeholderText: qsTr("/path/to/project.koma")
            }
            Label {
                objectName: "saveAsHelp"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#8d96a6"
                font.pixelSize: 11
                text: qsTr("A project is one .koma file: its pages, layers, artwork and "
                         + "X-sheets. Saving replaces the recovery snapshot for this session.")
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                    objectName: "saveAsCancelButton"
                    text: qsTr("Cancel")
                    onClicked: saveAsDialog.close()
                }
                Button {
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

    Dialog {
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
                color: "#dbe0e8"
                font.pixelSize: 12
                text: projectInfoDialog.summary
            }
        }
    }

    Dialog {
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
                color: "#eef2f8"
                font.pixelSize: 20
                font.bold: true
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#c6cedb"
                font.pixelSize: 12
                text: qsTr("One application for illustration, storyboard and traditional 2D "
                         + "animation. One document, one history, one project file.\n\n"
                         + "Everything works offline: no account, no cloud, no server.")
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#8d96a6"
                font.pixelSize: 11
                text: qsTr("Build %1 · Android package org.komasan.app")
                      .arg(Qt.application.version)
            }
        }
    }

    Dialog {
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
                color: "#c6cedb"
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
