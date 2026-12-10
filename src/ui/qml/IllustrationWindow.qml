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
            root.workspace = 0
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

    function runPending(action) {
        if (action === "close") { root.closeAccepted(); return }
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

    function saveNow() {
        if (!root.controller) return false
        if (root.controller.saveToCurrentPath()) {
            root.errorText(qsTr("Saved to %1").arg(root.controller.currentPath))
            return true
        }
        return false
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
            }
        }

        RowLayout {
            objectName: "canvasRow"
            visible: root.workspace === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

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
            }

            // --- right panel: brush, input, layers ------------------------
            ColumnLayout {
                objectName: "sidePanel"
                Layout.preferredWidth: 300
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

        // --- page bar ----------------------------------------------------
        Rectangle {
            objectName: "pageBar"
            visible: root.workspace === 0
            Layout.fillWidth: true
            height: 38
            color: "#1b1e24"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 6

                Button {
                    objectName: "pagePrevButton"
                    text: qsTr("<")
                    enabled: root.controller && root.controller.pageIndex > 0
                    onClicked: root.controller.selectPage(root.controller.pageIndex - 1)
                }
                Label {
                    objectName: "pageLabel"
                    text: root.controller
                          ? qsTr("%1 — page %2 of %3")
                                .arg(root.controller.pageName)
                                .arg(root.controller.pageIndex + 1)
                                .arg(root.controller.pageCount)
                          : ""
                    color: "#c9ced6"
                    Layout.preferredWidth: 220
                }
                Button {
                    objectName: "pageNextButton"
                    text: qsTr(">")
                    enabled: root.controller
                             && root.controller.pageIndex + 1 < root.controller.pageCount
                    onClicked: root.controller.selectPage(root.controller.pageIndex + 1)
                }
                Button {
                    objectName: "addPageButton"
                    text: qsTr("+ Page")
                    onClicked: root.controller.addPage()
                }
                Button {
                    objectName: "duplicatePageButton"
                    text: qsTr("Dup Page")
                    onClicked: root.controller.duplicatePage()
                }
                Button {
                    objectName: "deletePageButton"
                    text: qsTr("- Page")
                    onClicked: root.controller.deletePage()
                }

                Label {
                    id: statusLabel
                    objectName: "statusLabel"
                    color: "#e0a04a"
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
            }
        }

        // --- storyboard: the page manager (workspace 1) --------------------
        // Pages are the document's pages: the same objects the canvas draws on,
        // listed so a board of forty can be navigated without leaving the
        // workspace. No page template here is required to be manga-shaped.
        RowLayout {
            objectName: "pageManager"
            visible: root.workspace === 1
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#16181d"

                ListView {
                    id: pageList
                    objectName: "pageList"
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 4
                    clip: true
                    model: root.controller ? root.controller.pageCount : 0
                    currentIndex: root.controller ? root.controller.pageIndex : -1
                    delegate: Rectangle {
                        required property int index
                        width: pageList.width
                        height: 44
                        color: index === (root.controller ? root.controller.pageIndex : -1)
                               ? "#2b3644" : "#1d2027"
                        radius: 3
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
            }

            Rectangle {
                Layout.preferredWidth: 260
                Layout.fillHeight: true
                color: "#1b1e24"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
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

                    Label {
                        objectName: "pageManagerSummary"
                        color: "#9aa0aa"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                        text: root.controller
                              ? qsTr("%1 pages, page %2").arg(root.controller.pageCount)
                                    .arg(root.controller.pageIndex + 1)
                              : ""
                    }
                }
            }
        }

        // --- animate: the same document's X-sheet (workspace 2) ------------
        ColumnLayout {
            objectName: "animateWorkspace"
            visible: root.workspace === 2
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                height: 42
                color: "#1b1e24"

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    spacing: 6

                    Button {
                        objectName: "newDrawingButton"
                        text: qsTr("+ Drawing")
                        onClicked: {
                            const number = root.controller.newDrawingOnSheet(0);
                            if (number > 0) root.errorText(qsTr("Drawing %1 created").arg(number));
                        }
                    }
                    Label {
                        objectName: "selectedDrawingLabel"
                        color: "#9aa0aa"
                        text: root.bridge && root.bridge.selectedDrawingLabel.length > 0
                              ? qsTr("Selected: %1").arg(root.bridge.selectedDrawingLabel) : ""
                    }
                    Label {
                        objectName: "sheetPageLabel"
                        color: "#9aa0aa"
                        Layout.fillWidth: true
                        elide: Text.ElideRight
                        text: root.controller
                              ? qsTr("X-sheet of %1").arg(root.controller.pageName) : ""
                    }
                    Button {
                        objectName: "openArtworkPanelButton"
                        id: openArtworkPanelButton
                        text: qsTr("Open artwork ▸")
                        enabled: root.bridge !== null && root.bridge.canOpenArtwork
                        onClicked: if (root.bridge) root.bridge.openSelectedArtwork()
                    }
                }
            }

            Loader {
                id: sheetLoader
                objectName: "sheetLoader"
                Layout.fillWidth: true
                Layout.fillHeight: true
                // Only load the sheet view when a sheet is actually bound: a
                // canvas-only window should not pull in the animation workspace.
                source: root.sheet ? "qrc:/XSheetView.qml" : ""
                onLoaded: {
                    if (!item) return
                    item.sheet = root.sheet
                    item.bridge = root.bridge
                    // A name, so a benchmark can read the sheet's own properties
                    // (row height, first row) instead of the window's.
                    item.objectName = "sheetView"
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
