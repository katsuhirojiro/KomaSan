// Koma-San — illustration canvas workspace.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One window, one canvas, one document. Input is a C++ item (`CanvasInputArea`)
// because a QML MouseArea can only ever produce a mouse: no stylus pressure, no
// tilt, no eraser end. Drawing goes into the shared document through
// CanvasController; the canvas item renders the visible tiles and nothing else.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Koma 1.0

Rectangle {
    id: root
    property var controller: null
    //! The X-sheet controller, bound by the loader to *this* document's active
    //! page (docs 21). Null in tests that only exercise the canvas.
    property var sheet: null
    //! The workflow bridge (docs 22): opening a drawing's artwork from its exposure
    //! and coming back. Null in windows that only show the canvas.
    property var bridge: null
    //! 0 Illustration, 1 Storyboard, 2 Animate: three views of one document,
    //! never three documents (docs 21 §6).
    property int workspace: 0
    color: "#14161a"

    function workspaceName() {
        return workspace === 1 ? qsTr("Storyboard")
             : workspace === 2 ? qsTr("Animate") : qsTr("Illustration");
    }

    function errorText(text) {
        statusLabel.text = text;
        statusTimer.restart();
    }

    Connections {
        target: root.controller
        function onErrorOccurred(message) { root.errorText(message); }
        function onCloseRequested() { root.askToClose() }
    }

    Connections {
        target: root.bridge
        // Opening a drawing's artwork is a workspace change, so the workspace
        // changes — the same window, the same document, a different page.
        function onArtworkOpened() {
            // The artwork opens where the artist already is: Animate *is* the drawing
            // surface now, so opening a drawing no longer throws them into another
            // workspace (design C.5).
            if (root.controller) root.controller.animateDrawing = (root.workspace === 2);
            root.sheetOpen = false;  // the sheet steps aside; the drawing is the subject
            if (root.bridge) root.errorText(root.bridge.openedDrawingLabel)
        }
        function onSheetReturned() {
            root.workspace = 2
        }
    }

    //! Save / discard / cancel, asked once per action and never twice.
    function askToClose() {
        if (!root.controller) return
        if (!root.controller.dirty) { root.closeAccepted(); return }
        pendingAction = "close"
        unsavedDialog.open()
    }

    function requestReplaceDocument(action) {
        if (!root.controller) return
        if (!root.controller.dirty) { runPending(action); return }
        pendingAction = action
        unsavedDialog.open()
    }

    //! The user accepted losing what was not saved *and* the reason for the prompt
    //! is gone. The shell connects this to the window's close (`main.cpp`), so the
    //! dialog can never close the application by itself.
    signal closeAccepted()

    //! The shell owns the project list; the window owns the *question*. Asking for a
    //! new project or for the browser goes through the same dialog as closing, so an
    //! artist cannot lose work through one door that the others guard.
    signal projectNewRequested()
    signal projectClosed()

    //! Path an "open project" action is waiting to use, once the prompt is answered.
    property string pendingPath: ""

    //! Which workspace a document of this kind belongs in.
    function workspaceForDocument() {
        if (!root.controller) return 0
        const kind = root.controller.projectSummary().kind
        return kind === 2 ? 2 : kind === 1 ? 1 : 0
    }

    function openBrushMenu() {
        toolRail.openBrushMenu()
    }

    function doOpenPath() {
        if (!root.controller || root.pendingPath.length === 0) return false
        if (!root.controller.load(root.pendingPath)) {
            root.errorText(root.controller.lastError)
            return false
        }
        root.workspace = root.workspaceForDocument()
        root.errorText(qsTr("Opened %1").arg(root.pendingPath))
        return true
    }

    function requestNewProject() {
        if (!root.controller || !root.controller.dirty) { root.projectNewRequested(); return }
        root.pendingAction = "newproject"
        unsavedDialog.open()
    }

    function requestOpenPath(path) {
        root.pendingPath = path
        if (!root.controller || !root.controller.dirty) { root.doOpenPath(); return }
        root.pendingAction = "openpath"
        unsavedDialog.open()
    }

    function requestCloseProject() {
        if (!root.controller || !root.controller.dirty) { root.projectClosed(); return }
        root.pendingAction = "closeproject"
        unsavedDialog.open()
    }

    function runPending(action) {
        if (action === "close") { root.closeAccepted(); return }
        if (action === "newproject") { root.projectNewRequested(); return }
        if (action === "closeproject") { root.projectClosed(); return }
        if (action === "openpath") { root.doOpenPath(); return }
        if (action === "new") {
            root.workspace = 0
            root.controller.newIllustration(1600, 1200)
            return
        }
        if (action === "open") {
            if (filePathField.text.length === 0) {
                root.errorText(qsTr("Type a file name to open"))
                return
            }
            if (root.controller.load(filePathField.text)) {
                root.workspace = 0
                root.errorText(qsTr("Opened %1").arg(filePathField.text))
            }
        }
    }

    property string pendingAction: ""
    //! The X-sheet is a session, not a workspace (design D.8): it opens over the
    //! canvas and closes back to the exact frame the artist was drawing.
    property bool sheetOpen: false
    //! The storyboard page manager is asked for, not lived in (design C.4).
    property bool pageManagerOpen: false
    property bool onionEnabled: true
    //! Layers are reachable from every workspace, as a sheet over the canvas
    //! rather than a permanent column: Storyboard and Animate are small screens.
    property bool layersOpen: false
    //! Illustration's inspector is retractable too (design E.6): a drawing surface
    //! that cannot be given back to the canvas is not canvas-first.
    property bool sidePanelOpen: true
    //! Handedness swaps reach, never meaning (design E.8).
    property bool leftHanded: false
    //! The tool rail is a tool, not a fixture: an artist who wants the whole width for
    //! the page can put it away and bring it back without leaving the workspace.
    property bool toolRailVisible: true
    property int visibleSheetRows: 24

    function saveNow() {
        if (!root.controller) return false
        if (root.controller.saveToCurrentPath()) {
            root.errorText(qsTr("Saved to %1").arg(root.controller.currentPath))
            return true
        }
        return false
    }

    //! Animate's time is the sheet's time: the canvas borrows the frame so a stroke
    //! knows which cell it is about to fill (decision D-7). One source of truth.
    Connections {
        target: root.sheet
        function onFrameChanged(frame) {
            if (root.controller) root.controller.frame = frame;
        }
        function onPlayingChanged() {
            if (root.workspace !== 2 && root.sheet && root.sheet.playing) root.sheet.stopPlayback();
        }
    }

    onWorkspaceChanged: {
        // Playback belongs to Animate: leaving the workspace stops it rather than
        // letting frames advance behind another screen (design E.7).
        if (root.sheet && root.workspace !== 2) {
            root.sheet.stopPlayback();
            root.sheetOpen = false;
        }
        if (root.workspace !== 1) root.pageManagerOpen = false;
        if (root.controller) root.controller.animateDrawing = (root.workspace === 2);
    }

    Component.onCompleted: {
        if (root.controller) root.controller.animateDrawing = (root.workspace === 2);
    }

    Timer {
        id: statusTimer
        interval: 4000
        onTriggered: statusLabel.text = ""
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // --- workspaces ---------------------------------------------------
        // One window with three environments. Switching never creates a second
        // document: the canvas, the page manager and the X-sheet all read the
        // same `controller.document()`.
        Rectangle {
            Layout.fillWidth: true
            height: 38
            color: "#101216"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 6

                // Three explicit buttons rather than a Repeater: the object names
                // are what the runtime tests click, and an explicit button cannot
                // silently fail to appear because of delegate injection rules.
                Button {
                    objectName: "workspaceIllustration"
                    text: qsTr("Illustration")
                    checkable: true
                    checked: root.workspace === 0
                    onClicked: root.workspace = 0
                }
                Button {
                    objectName: "workspaceStoryboard"
                    text: qsTr("Storyboard")
                    checkable: true
                    checked: root.workspace === 1
                    onClicked: root.workspace = 1
                }
                Button {
                    objectName: "workspaceAnimate"
                    text: qsTr("Animate")
                    checkable: true
                    checked: root.workspace === 2
                    onClicked: {
                        root.workspace = 2
                        // Entering Animate gives this page an X-sheet if it has
                        // none: one undoable step, and still the same document.
                        if (root.controller && !root.controller.pageHasAnimation())
                            root.controller.ensureAnimationForPage()
                    }
                }

                // --- the document: save, open, new, and whether it is dirty ---
                // One dot, one button each: the smallest honest file bar. A full
                // file chooser is still missing, so the path is typed (docs 22 §9).
                TextField {
                    objectName: "filePathField"
                    id: filePathField
                    Layout.preferredWidth: 240
                    height: 30
                    placeholderText: qsTr("/path/to/project.koma")
                    text: root.controller ? root.controller.currentPath : ""
                    selectByMouse: true
                }
                Button {
                    objectName: "saveButton"
                    id: saveButton
                    text: qsTr("Save")
                    enabled: root.controller !== null && (root.controller.dirty ||
                                                          root.controller.currentPath.length > 0)
                    onClicked: {
                        if (!root.controller) return
                        if (filePathField.text.length > 0)
                            root.controller.setCurrentPath(filePathField.text)
                        root.saveNow()
                    }
                }
                Button {
                    objectName: "openButton"
                    id: openButton
                    text: qsTr("Open")
                    onClicked: root.requestReplaceDocument("open")
                }
                Button {
                    objectName: "newDocumentButton"
                    id: newDocumentButton
                    text: qsTr("New")
                    onClicked: root.requestReplaceDocument("new")
                }
                Label {
                    objectName: "dirtyLabel"
                    id: dirtyLabel
                    // ● unsaved, ○ saved: a saved document says so by being quiet.
                    text: root.controller && root.controller.dirty ? "●" : ""
                    color: "#e0a24a"
                    font.pixelSize: 16
                }

                Button {
                    objectName: "layersButton"
                    text: root.sidePanelOpen ? qsTr("Hide panel") : qsTr("Panel")
                    checkable: true
                    checked: root.sidePanelOpen
                    onClicked: root.sidePanelOpen = checked
                    visible: root.workspace === 0
                }
                Label {
                    id: statusLabel
                    objectName: "statusLabel"
                    color: "#e0a04a"
                    Layout.preferredWidth: 260
                    elide: Text.ElideRight
                    text: ""
                }
                // The brush in hand, by name, at the top of the drawing interface.
                // It is also the second door to the brush menu (the rail's tool icon
                // is the first), so a finger that is already up here does not have
                // to travel to the edge.
                Button {
                    objectName: "activeBrushLabel"
                    id: activeBrushLabel
                    flat: true
                    text: root.controller ? root.controller.toolName : ""
                    onClicked: toolRail.openBrushMenu()
                }
                Label {
                    objectName: "workspaceLabel"
                    color: "#9aa0aa"
                    text: root.workspaceName() + qsTr(" — ") +
                          (root.controller ? root.controller.pageName : "")
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
            }
        }

        // --- toolbar -----------------------------------------------------
        Rectangle {
            objectName: "toolbar"
            visible: root.workspace === 0
            Layout.fillWidth: true
            height: 44
            color: "#1b1e24"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 6

                ComboBox {
                    id: toolBox
                    objectName: "toolBox"
                    Layout.preferredWidth: 150
                    model: root.controller ? root.controller.brushNames : []
                    currentIndex: root.controller ? root.controller.brushIndex : 0
                    onActivated: root.controller.brushIndex = currentIndex
                }

                // Tool modes: what a press *means*. Kept as explicit buttons rather
                // than a hidden modifier so a line, a curve and a vector stroke are
                // discoverable.
                Repeater {
                    model: root.controller ? root.controller.toolModeNames : []
                    delegate: Button {
                        objectName: "mode" + index
                        text: modelData
                        checkable: true
                        checked: root.controller ? root.controller.toolMode === index : false
                        onClicked: {
                            if (root.controller)
                                root.controller.toolMode = index
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    objectName: "undoButton"
                    text: qsTr("Undo")
                    enabled: root.controller ? root.controller.canUndo : false
                    onClicked: root.controller.undo()
                }
                Button {
                    objectName: "redoButton"
                    text: qsTr("Redo")
                    enabled: root.controller ? root.controller.canRedo : false
                    onClicked: root.controller.redo()
                }
                Button {
                    objectName: "zoomOutButton"
                    text: "-"
                    onClicked: root.controller.zoomAt(canvasArea.width / 2,
                                                     canvasArea.height / 2,
                                                     root.controller.zoom / 1.25)
                }
                Label {
                    text: root.controller ? Math.round(root.controller.zoom * 100) + "%" : ""
                    color: "#9aa0a6"
                    Layout.preferredWidth: 52
                    horizontalAlignment: Text.AlignHCenter
                }
                Button {
                    objectName: "zoomInButton"
                    text: "+"
                    onClicked: root.controller.zoomAt(canvasArea.width / 2,
                                                     canvasArea.height / 2,
                                                     root.controller.zoom * 1.25)
                }
                Button {
                    objectName: "rotateButton"
                    text: qsTr("Rotate")
                    onClicked: root.controller.rotateBy(90)
                }
                Button {
                    objectName: "fitButton"
                    text: qsTr("Fit")
                    onClicked: root.controller.zoomToFit()
                }
                // Handedness swaps reach, never meaning: the inspector and the
                // transport move to the other side, the tools keep their order.
                Button {
                    objectName: "handedButton"
                    text: qsTr("Left-handed")
                    checkable: true
                    checked: root.leftHanded
                    onClicked: root.leftHanded = checked
                }
            }
        }

        RowLayout {
            objectName: "canvasRow"
            // Left-handed layout mirrors the *row*, not the things in it: the
            // inspector changes side and no control changes meaning.
            LayoutMirroring.enabled: root.leftHanded
            LayoutMirroring.childrenInherit: false
            // The canvas is present in all three workspaces: Storyboard draws on a
            // page and Animate draws on a drawing. Only Illustration keeps the
            // side inspector, which is why it is hidden below for the others.
            visible: true
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // --- the tool rail (reference layout) ------------------------
            // A scrollable column of tools on the edge of the drawing surface and,
            // beside it, the hold-and-drag size/opacity dials. Mirrored by the row
            // above, so a left-handed artist reaches them with the same hand.
            ToolRail {
                id: toolRail
                objectName: "toolRail"
                visible: root.toolRailVisible
                controller: root.controller
                leftHanded: root.leftHanded
                Layout.fillHeight: true
                Layout.preferredWidth: 120
                Layout.minimumWidth: 120
                Layout.maximumWidth: 120
            }

            // --- canvas --------------------------------------------------
            Item {
                id: canvasArea
                objectName: "canvasArea"
                Layout.fillWidth: true
                Layout.fillHeight: true
                // The canvas must never be squeezed to nothing by the side panel:
                // a zero-width canvas is not a small canvas, it is no canvas, and
                // every input coordinate then lands outside it.
                Layout.minimumWidth: 240

                CanvasItem {
                    objectName: "canvasItem"
                    anchors.fill: parent
                    controller: root.controller
                }

                CanvasInputArea {
                    id: inputArea
                    objectName: "inputArea"
                    anchors.fill: parent
                    controller: root.controller
                }

                // Vector transform controls: only shown while selecting, so the
                // canvas is not covered with buttons that cannot do anything.
                Rectangle {
                    objectName: "vectorBar"
                    visible: root.controller && root.controller.toolMode === 4
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: 12
                    height: 38
                    width: vectorRow.implicitWidth + 16
                    radius: 6
                    color: "#1b1e24"

                    RowLayout {
                        id: vectorRow
                        anchors.centerIn: parent
                        spacing: 4

                        Label {
                            objectName: "selectionLabel"
                            text: root.controller
                                  ? qsTr("Selection: ") + root.controller.vectorSelectionLabel
                                  : ""
                            color: "#c9ced6"
                            font.pixelSize: 11
                        }
                        Button {
                            objectName: "vectorLeftButton"
                            text: "←"
                            onClicked: root.controller.nudgeSelectedVector(-10, 0)
                        }
                        Button {
                            objectName: "vectorRightButton"
                            text: "→"
                            onClicked: root.controller.nudgeSelectedVector(10, 0)
                        }
                        Button {
                            objectName: "vectorUpButton"
                            text: "↑"
                            onClicked: root.controller.nudgeSelectedVector(0, -10)
                        }
                        Button {
                            objectName: "vectorDownButton"
                            text: "↓"
                            onClicked: root.controller.nudgeSelectedVector(0, 10)
                        }
                        Button {
                            objectName: "vectorScaleUpButton"
                            text: qsTr("Bigger")
                            onClicked: root.controller.scaleSelectedVectorBy(1.1)
                        }
                        Button {
                            objectName: "vectorScaleDownButton"
                            text: qsTr("Smaller")
                            onClicked: root.controller.scaleSelectedVectorBy(1 / 1.1)
                        }
                        Button {
                            objectName: "vectorRotateButton"
                            text: qsTr("Turn 15°")
                            onClicked: root.controller.rotateSelectedVectorBy(15)
                        }
                        Button {
                            objectName: "vectorDeleteButton"
                            text: qsTr("Delete")
                            onClicked: root.controller.deleteSelectedVector()
                        }
                    }
                }

                // --- layers, on demand, in every workspace --------------------
                Rectangle {
                    objectName: "layerSheet"
                    visible: root.layersOpen && root.workspace !== 0
                    anchors.fill: parent
                    color: "#12141a"
                    z: 9

                    // A Loader, not a second LayerPanel: two live panels would own
                    // the same objectNames and the same layer list.
                    Loader {
                        id: layerSheetLoader
                        anchors.fill: parent
                        active: root.layersOpen && root.workspace !== 0
                        sourceComponent: ColumnLayout {
                            spacing: 6
                            RowLayout {
                                Layout.margins: 8
                                Label {
                                    Layout.fillWidth: true
                                    color: "#dfe3ea"
                                    font.bold: true
                                    text: qsTr("Layers on this page")
                                }
                                Button {
                                    objectName: "closeLayerSheetButton"
                                    text: qsTr("Done")
                                    onClicked: root.layersOpen = false
                                }
                            }
                            LayerPanel {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                controller: root.controller
                            }
                        }
                    }
                }

                // --- the X-sheet, as a session over the canvas (design D.8) ----
                // It is never permanent: it covers the drawing only while the artist
                // is reading or editing timing, and Done returns to the same frame.
                Rectangle {
                    objectName: "sheetOverlay"
                    visible: root.workspace === 2 && root.sheetOpen
                    anchors.fill: parent
                    color: "#0e1013"
                    z: 10

                    Loader {
                        id: sheetLoader
                        objectName: "sheetLoader"
                        anchors { fill: parent; topMargin: 44 }
                        source: root.sheet ? "qrc:/XSheetView.qml" : ""
                        onLoaded: {
                            if (!item) return;
                            item.sheet = root.sheet;
                            item.bridge = root.bridge;
                            item.objectName = "sheetView";
                        }
                    }

                    Rectangle {
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        height: 44
                        color: "#1c1c1e"

                        Label {
                            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                            color: "#dfe3ea"
                            text: root.controller
                                  ? qsTr("X-sheet of %1").arg(root.controller.pageName) : ""
                        }
                        Button {
                            objectName: "closeSheetButton"
                            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                            text: qsTr("Back to drawing")
                            onClicked: root.sheetOpen = false
                        }
                    }
                }

                // --- the storyboard page manager, on demand (design C.4) -------
                Rectangle {
                    objectName: "pageManager"
                    visible: root.workspace === 1 && root.pageManagerOpen
                    anchors.fill: parent
                    color: "#12141a"
                    z: 10

                    RowLayout {
                        anchors { fill: parent; margins: 8 }
                        spacing: 8

                        ListView {
                            id: pageList
                            objectName: "pageList"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            spacing: 4
                            clip: true
                            model: root.controller ? root.controller.pageCount : 0
                            currentIndex: root.controller ? root.controller.pageIndex : -1
                            delegate: Rectangle {
                                required property int index
                                width: pageList.width
                                height: 48
                                radius: 3
                                color: index === (root.controller ? root.controller.pageIndex : -1)
                                       ? "#2b3644" : "#1d2027"
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    Label {
                                        Layout.fillWidth: true
                                        color: "#dfe3ea"
                                        text: qsTr("Page %1").arg(index + 1)
                                    }
                                    Button {
                                        text: qsTr("Open")
                                        onClicked: root.controller.selectPage(index)
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.preferredWidth: 260
                            Layout.fillHeight: true
                            spacing: 8

                            Label {
                                text: qsTr("Pages")
                                color: "#dfe3ea"
                                font.bold: true
                            }
                            RowLayout {
                                spacing: 6
                                Button {
                                    objectName: "pageManagerAddButton"
                                    text: qsTr("Add")
                                    onClicked: root.controller.addPage()
                                }
                                Button {
                                    objectName: "pageManagerDuplicateButton"
                                    text: qsTr("Duplicate")
                                    onClicked: root.controller.duplicatePage()
                                }
                                Button {
                                    objectName: "pageManagerDeleteButton"
                                    text: qsTr("Delete")
                                    onClicked: root.controller.deletePage()
                                }
                            }
                            RowLayout {
                                spacing: 6
                                Button {
                                    objectName: "pageManagerUpButton"
                                    text: qsTr("Move up")
                                    onClicked: root.controller.movePageUp()
                                }
                                Button {
                                    objectName: "pageManagerDownButton"
                                    text: qsTr("Move down")
                                    onClicked: root.controller.movePageDown()
                                }
                            }

                            Label {
                                text: qsTr("Import a reference image")
                                color: "#dfe3ea"
                                Layout.topMargin: 8
                            }
                            TextField {
                                id: templatePathField
                                objectName: "templatePathField"
                                Layout.fillWidth: true
                                placeholderText: qsTr("image path on this device")
                                text: ""
                            }
                            SpinBox {
                                id: templatePageCount
                                objectName: "templatePageCount"
                                from: 1
                                to: 64
                                value: 6
                                editable: true
                            }
                            Button {
                                objectName: "importTemplateButton"
                                text: qsTr("Import and make pages")
                                enabled: templatePathField.text.length > 0
                                onClicked: {
                                    const ok = root.controller.importStoryboardTemplate(
                                                    templatePathField.text, templatePageCount.value,
                                                    Math.round(root.controller.pageWidth),
                                                    Math.round(root.controller.pageHeight));
                                    if (!ok) root.errorText(qsTr("Import failed"));
                                    else root.errorText(qsTr("Imported %1 pages").arg(templatePageCount.value));
                                }
                            }

                            Item { Layout.fillHeight: true }

                            Button {
                                objectName: "closePageManagerButton"
                                text: qsTr("Done")
                                onClicked: root.pageManagerOpen = false
                            }
                        }
                    }
                }
            }

            // --- right panel: brush, input, layers ------------------------
            ColumnLayout {
                objectName: "sidePanel"
                visible: root.workspace === 0 && root.sidePanelOpen
                Layout.preferredWidth: visible ? 300 : 0
                Layout.maximumWidth: 340
                Layout.fillHeight: true
                spacing: 0

                BrushStudio {
                    objectName: "brushStudio"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 300
                    controller: root.controller
                }

                InputInspector {
                    objectName: "inputInspector"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 120
                    controller: root.controller
                }

                LayerPanel {
                    objectName: "layerPanel"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    controller: root.controller
                }
            }
        }

        // --- work that survived a process death (docs 25) -------------------
        //
        // Only when a snapshot exists does this occupy anything. It is a bar, not a
        // dialog: the artist may be opening the app to start something new, so the
        // offer must not block the canvas.
        Rectangle {
            objectName: "recoveryBar"
            Layout.fillWidth: true
            visible: root.controller && root.controller.hasRecoverableWork
            height: visible ? 40 : 0
            color: "#3a2f16"
            border.color: "#7a6220"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 8
                Label {
                    objectName: "recoveryLabel"
                    color: "#f0dfae"
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: root.controller ? root.controller.recoverableSummary : ""
                }
                Button {
                    objectName: "recoveryAcceptButton"
                    text: qsTr("Recover")
                    onClicked: if (root.controller) root.controller.recoverLastSnapshot()
                }
                Button {
                    objectName: "recoveryDiscardButton"
                    text: qsTr("Discard")
                    onClicked: if (root.controller) root.controller.discardRecoverableWork()
                }
            }
        }

        // --- the drawing that is open, and the way back (docs 22 §2) ------
        Rectangle {
            objectName: "artworkBanner"
            Layout.fillWidth: true
            height: root.bridge && root.bridge.showingArtwork ? 34 : 0
            visible: height > 0
            color: "#1d2634"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 8
                Label {
                    objectName: "openedDrawingLabel"
                    color: "#bcd2ee"
                    text: root.bridge ? root.bridge.openedDrawingLabel : ""
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Button {
                    objectName: "returnToSheetButton"
                    id: returnToSheetButton
                    text: qsTr("◂ Back to X-sheet")
                    onClicked: if (root.bridge) root.bridge.returnToSheet()
                }
            }
        }

        // --- storyboard: the page strip, inside the thumb arc -----------------
        Rectangle {
            objectName: "pageStrip"
            visible: root.workspace === 1
            Layout.fillWidth: true
            height: 56
            color: "#1b1e24"

            RowLayout {
                anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                spacing: 6
                Button {
                    objectName: "pagePrevButton"
                    text: "◀"
                    enabled: root.controller && root.controller.pageIndex > 0
                    onClicked: root.controller.selectPage(root.controller.pageIndex - 1)
                }
                Label {
                    objectName: "pageLabel"
                    color: "#c9ced6"
                    Layout.preferredWidth: 220
                    text: root.controller
                          ? qsTr("%1 — page %2 of %3").arg(root.controller.pageName)
                                .arg(root.controller.pageIndex + 1).arg(root.controller.pageCount)
                          : ""
                }
                Button {
                    objectName: "pageNextButton"
                    text: "▶"
                    enabled: root.controller
                             && root.controller.pageIndex + 1 < root.controller.pageCount
                    onClicked: root.controller.selectPage(root.controller.pageIndex + 1)
                }
                Item { Layout.fillWidth: true }
                Button {
                    objectName: "storyboardLayersButton"
                    text: qsTr("Layers")
                    onClicked: root.layersOpen = true
                }
                Button {
                    objectName: "storyboardPagesButton"
                    text: qsTr("Pages\u2026")
                    onClicked: root.pageManagerOpen = true
                }
                Label {
                    id: storyboardStatus
                    color: "#e0a04a"
                    Layout.preferredWidth: 240
                    elide: Text.ElideRight
                    text: ""
                }
            }
        }

        // --- animate: the drawing bar (design C.5) ---------------------------
        // Animate opens in drawing mode. Prev / play / next and one line that says
        // which frame, which drawing and how long it holds. The X-sheet is a door on
        // the right, not a tenant (docs/design/02 section C.5, decision D.8).
        Rectangle {
            objectName: "animationBar"
            visible: root.workspace === 2
            Layout.fillWidth: true
            height: 72
            color: "#1b1e24"

            RowLayout {
                anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                spacing: 6
                LayoutMirroring.enabled: root.leftHanded
                LayoutMirroring.childrenInherit: false

                Button {
                    objectName: "animatePrevButton"
                    text: "◀"
                    onClicked: if (root.sheet) root.sheet.stepFrame(-1)
                }
                Button {
                    objectName: "animatePlayButton"
                    text: root.sheet && root.sheet.playing ? qsTr("Pause") : qsTr("Play")
                    highlighted: root.sheet && root.sheet.playing
                    onClicked: {
                        if (!root.sheet) return;
                        if (root.sheet.rowCount <= 0) {
                            root.errorText(qsTr("This page has no X-sheet yet"));
                            return;
                        }
                        root.sheet.togglePlayback();
                    }
                }
                Button {
                    objectName: "animateNextButton"
                    text: "▶"
                    onClicked: if (root.sheet) root.sheet.stepFrame(1)
                }

                ColumnLayout {
                    spacing: 2
                    Label {
                        objectName: "animateIdentityLabel"
                        color: "#dfe3ea"
                        font.pixelSize: 14
                        text: root.controller ? root.controller.drawingIdentity : ""
                    }
                    Label {
                        objectName: "animateStatusLabel"
                        color: root.sheet && root.sheet.playing ? "#cfe3b8" : "#9aa0aa"
                        font.pixelSize: 11
                        text: root.sheet
                              ? (root.sheet.playing ? qsTr("playing at %1 fps")
                                                        .arg(Math.round(root.sheet.fps || 24))
                                                    : qsTr("drawing mode"))
                              : qsTr("no X-sheet on this page")
                    }
                }

                Item { Layout.fillWidth: true }

                Button {
                    objectName: "drawingPrevButton"
                    text: qsTr("\u25C0 drawing")
                    onClicked: if (root.sheet) root.sheet.selectPreviousDrawing()
                }
                Button {
                    objectName: "drawingNextButton"
                    text: qsTr("drawing \u25B6")
                    onClicked: if (root.sheet) root.sheet.selectNextDrawing()
                }
                Button {
                    objectName: "onionButton"
                    text: qsTr("Onion")
                    checkable: true
                    checked: root.onionEnabled
                    onClicked: root.onionEnabled = checked
                }
                Button {
                    objectName: "animateLayersButton"
                    text: qsTr("Layers")
                    onClicked: root.layersOpen = true
                }
                Button {
                    objectName: "animateSheetButton"
                    text: qsTr("X-sheet")
                    onClicked: root.sheetOpen = true
                }
                // Column navigation: the sheet's other axis. A frame step is time;
                // this is which column the pen is on, and it does not move time.
                RowLayout {
                    spacing: 2
                    Button {
                        objectName: "animateLevelPrevButton"
                        text: "\u25C0"
                        enabled: root.controller && root.controller.animateLevelCount > 1
                        onClicked: if (root.controller) root.controller.stepAnimateLevel(-1)
                    }
                    Label {
                        objectName: "animateLevelLabel"
                        color: "#bcd2ee"
                        font.pixelSize: 12
                        text: !root.controller ? ""
                              : (root.controller.animateLevelCount <= 0
                                     ? qsTr("no column")
                                     : (root.controller.animateLevelName.length > 0
                                            ? root.controller.animateLevelName
                                            : qsTr("Column %1")
                                                  .arg(root.controller.animateLevel + 1)))
                    }
                    Button {
                        objectName: "animateLevelNextButton"
                        text: "\u25B6"
                        enabled: root.controller && root.controller.animateLevelCount > 1
                        onClicked: if (root.controller) root.controller.stepAnimateLevel(1)
                    }
                }
                Button {
                    objectName: "animateMoreButton"
                    text: qsTr("\u22EF")
                    onClicked: moreMenu.popup()

                    Menu {
                        id: moreMenu
                        MenuItem {
                            objectName: "extendExposureMenu"
                            text: qsTr("Extend exposure by 1 frame")
                            onTriggered: {
                                if (!root.sheet) return;
                                const row = root.sheet.frame;
                                // The doorway the artist is looking through: the
                                // column the pen is on, not a hard-coded first one.
                                const level = root.controller ? root.controller.animateLevel : 0;
                                if (!root.sheet.extendExposure(level, row, 1))
                                    root.errorText(root.sheet.lastError);
                                else
                                    root.errorText(qsTr("Hold extended"));
                            }
                        }
                        MenuItem {
                            objectName: "insertFramesMenu"
                            text: qsTr("Insert a frame instead")
                            onTriggered: {
                                if (!root.sheet) return;
                                const level = root.controller ? root.controller.animateLevel : 0;
                                if (!root.sheet.insertInsteadOfExtend(level, root.sheet.frame, 1))
                                    root.errorText(root.sheet.lastError);
                            }
                        }
                        MenuItem {
                            objectName: "copyDrawingMenu"
                            text: qsTr("Copy this drawing")
                            onTriggered: if (root.sheet) root.sheet.copySelectedDrawing()
                        }
                    }
                }
            }
        }
    }

    // --- unsaved work (docs 22 §4) -----------------------------------------
    // One dialog, shown once per action. Save only closes when the file was
    // written; Discard is explicit; Cancel changes nothing at all.
    Dialog {
        id: unsavedDialog
        objectName: "unsavedDialog"
        modal: true
        focus: true
        anchors.centerIn: parent
        title: qsTr("Save your changes?")
        standardButtons: Dialog.NoButton
        closePolicy: Popup.NoAutoClose
        implicitWidth: 420

        contentItem: ColumnLayout {
            spacing: 10

            Label {
                objectName: "unsavedMessage"
                Layout.fillWidth: true
                text: qsTr("This project has changes that are not saved.")
                color: "#e8e8ea"
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Item { Layout.fillWidth: true }
                Button {
                    objectName: "unsavedSaveButton"
                    id: unsavedSaveButton
                    text: qsTr("Save")
                    onClicked: {
                        if (root.saveNow()) {
                            unsavedDialog.close()
                            root.runPending(root.pendingAction)
                        }
                        // A failed save keeps the dialog open and the document as
                        // unsaved as it was: nothing is quietly marked clean.
                    }
                }
                Button {
                    objectName: "unsavedDiscardButton"
                    id: unsavedDiscardButton
                    text: qsTr("Discard")
                    onClicked: {
                        if (root.controller) root.controller.discardChanges()
                        unsavedDialog.close()
                        root.runPending(root.pendingAction)
                    }
                }
                Button {
                    objectName: "unsavedCancelButton"
                    id: unsavedCancelButton
                    text: qsTr("Cancel")
                    onClicked: unsavedDialog.close()
                }
            }
        }
    }
}
