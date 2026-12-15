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
    //! The session log, when the application supplied one. Guarded everywhere: the
    //! suites build the window without one.
    property var diag: null
    //! True once a frame has actually been painted — the difference between "the
    //! window exists" and "the artist can see the canvas".
    property bool firstFramePainted: false
    //! Throttle for the "moving the view" note: a pinch changes the camera dozens of
    //! times a second, and the log is meant to be readable, not exhaustive.
    property double lastCameraNote: 0
    //! How many frames the canvas has painted. Written to the log every sixty frames and
    //! after every touch, so a session that dies knows whether it died on its first
    //! frame or on its three hundredth.
    property int paintedFrames: 0
    //! Worst paint of the current reporting window, in ms. A pinch that dies is a
    //! different defect depending on whether its frames took 8 ms or 800, and the
    //! log had no number for that.
    property double worstFrameMs: 0
    property double lastSampleNote: 0
    //! The X-sheet controller, bound by the loader to *this* document's active
    //! page (docs 21). Null in tests that only exercise the canvas.
    property var sheet: null
    //! The workflow bridge (docs 22): opening a drawing's artwork from its exposure
    //! and coming back. Null in windows that only show the canvas.
    property var bridge: null
    //! 0 Illustration, 1 Multi page, 2 Animate: three views of one document,
    //! never three documents (docs 21 §6).
    property int workspace: 0
    color: "#232323"

    function workspaceName() {
        return workspace === 1 ? qsTr("Multi page")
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
            const path = root.pendingOpenPath.length > 0
                    ? root.pendingOpenPath
                    : (root.controller ? root.controller.currentPath : "")
            if (path.length === 0) {
                root.errorText(qsTr("Choose a project in File \u203A Open"))
                return
            }
            if (root.controller.load(path)) {
                root.workspace = 0
                root.errorText(qsTr("Opened %1").arg(path))
                root.pendingOpenPath = ""
            }
        }
    }

    property string pendingAction: ""
    //! A path waiting for the unsaved-work question to be answered.
    property string pendingOpenPath: ""
    //! The X-sheet is a session, not a workspace (design D.8): it opens over the
    //! canvas and closes back to the exact frame the artist was drawing.
    property bool sheetOpen: false
    //! The input inspector is a developer panel, not part of the drawing
    //! interface: it is one tap away and it is not on screen by default.
    property bool showDiagnostics: false
    //! The Pages screen is asked for, not lived in (design C.4).
    property bool pageManagerOpen: false
    //! The template sheet on the Pages screen: closed until an image is imported.
    property bool templateSheetOpen: false
    property bool onionEnabled: true
    //! The frame Flip returns to, and the timer that alternates while it is held.
    property int flipReturnFrame: -1
    function startFlip() {
        if (!controller || !controller.pageHasAnimation()) return;
        flipReturnFrame = controller.frame;
        flipTimer.restart();
        if (flipReturnFrame > 0) controller.frame = flipReturnFrame - 1;
    }
    function stopFlip() {
        flipTimer.stop();
        if (flipReturnFrame >= 0 && controller) controller.frame = flipReturnFrame;
        flipReturnFrame = -1;
    }

    //! The flip rhythm: about four alternations a second — faster than a hand can
    //! flip paper, slower than the eye blurs two drawings into one.
    Timer {
        id: flipTimer
        interval: 130
        repeat: true
        onTriggered: {
            if (!root.controller) { stop(); return; }
            const base = Math.max(0, root.flipReturnFrame);
            root.controller.frame = (root.controller.frame === base)
                    ? Math.max(0, base - 1) : base;
        }
    }
    //! Layers are reachable from every workspace, as a sheet over the canvas
    //! rather than a permanent column: Multi page and Animate are small screens.
    property bool layersOpen: false
    //! Illustration's inspector is retractable too (design E.6): a drawing surface
    //! that cannot be given back to the canvas is not canvas-first.
    property bool sidePanelOpen: false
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

    // The view moving is a phase: a pinch is the one gesture that repaints the whole
    // canvas continuously, so it is the one that finds anything wrong with painting.
    Connections {
        target: root.controller
        function onCameraChanged() {
            if (!root.diag) return;
            const now = Date.now();
            if (now - root.lastCameraNote < 1500) return;
            root.lastCameraNote = now;
            // Memory and the worst frame are in this line on purpose: they are the
            // two facts that separate "the process was killed for memory" from "the
            // window stopped answering because the frames were enormous" from "it
            // died in code". The line is written once per second and a half, so it
            // cannot itself cost frames.
            root.diag.note("moving the view (zoom " + Math.round(root.controller.zoom * 100)
                           + " %, rotation " + Math.round(root.controller.rotation) + "°"
                           + ", " + root.diag.memoryMb() + " MB"
                           + ", worst frame " + Math.round(root.worstFrameMs) + " ms)");
            root.worstFrameMs = 0;
        }
    }

    onWorkspaceChanged: {
        if (diag) diag.note(workspace === 2 ? "the Animate workspace"
                                            : workspace === 1 ? "the Pages workspace"
                                                              : "the Illustration workspace");
        // Playback belongs to Animate: leaving the workspace stops it rather than
        // letting frames advance behind another screen (design E.7).
        if (root.sheet && root.workspace !== 2) {
            root.sheet.stopPlayback();
            root.sheetOpen = false;
        }
        if (root.workspace !== 1) root.pageManagerOpen = false;
        if (root.controller) root.controller.animateDrawing = (root.workspace === 2);
    }

    // Breadcrumbs. If a workspace ever stalls on a device, the log names the last
    // phase it reached instead of stopping at a blank window.
    Component.onCompleted: {
        console.log("[editor] constructed, workspace", workspace);
        if (diag) diag.note("the editor was constructed");
        if (root.controller) root.controller.animateDrawing = (root.workspace === 2);
    }

    Timer {
        id: statusTimer
        interval: 4000
        onTriggered: statusLabel.text = ""
    }


    // The approved control, short form: used inside panels and bars, where a
    // 36 px dialog button would be too tall for the row it sits in.
    component Chip: UiButton {
        compact: true
    }

    // A sentence about what just happened ("Opened …", "Hold extended to frame 9"),
    // at the bottom edge, over the canvas, gone in four seconds. Not a bar: a bar
    // would move the artwork every time something was said.
    Rectangle {
        objectName: "statusToast"
        visible: statusLabel.text.length > 0
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 16
        height: 30
        width: statusLabel.implicitWidth + 26
        radius: 2
        color: "#1C1C1C"
        border.width: 1
        border.color: "#3E3E3E"
        z: 50

        Label {
            id: statusLabel
            objectName: "statusLabel"
            anchors.centerIn: parent
            color: "#C4C1BA"
            font.pixelSize: 12
            text: ""
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            objectName: "canvasRow"
            // Left-handed layout mirrors the *row*, not the things in it: the
            // inspector changes side and no control changes meaning.
            LayoutMirroring.enabled: root.leftHanded
            LayoutMirroring.childrenInherit: false
            // The canvas is present in all three workspaces: Multi page draws on a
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
                diag: root.diag
                leftHanded: root.leftHanded
                Layout.fillHeight: true
                // The rail's own width: 60 for the tools and 72 for the scales
                // beside them, with the hairline and the padding. Squeezing it to
                // 120 clipped the numbers the artist is setting.
                Layout.preferredWidth: 140
                Layout.minimumWidth: 140
                Layout.maximumWidth: 140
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
                    id: canvas
                    objectName: "canvasItem"
                    anchors.fill: parent
                    controller: root.controller
                    // The first painted frame is a phase of its own: a window that
                    // exists but has never painted is exactly what a freeze looks
                    // like from the outside.
                    onPainted: {
                        root.paintedFrames++;
                        if (canvas.lastPaintMs > root.worstFrameMs)
                            root.worstFrameMs = canvas.lastPaintMs;
                        if (!root.diag) return;
                        if (!root.firstFramePainted) {
                            root.firstFramePainted = true;
                            root.diag.note("the canvas painted its first frame");
                        } else if (root.paintedFrames % 60 === 0) {
                            root.diag.note("painting, frame " + root.paintedFrames);
                        }
                    }
                }

                CanvasInputArea {
                    id: inputArea
                    objectName: "inputArea"
                    anchors.fill: parent
                    controller: root.controller
                    // A touch on the canvas is a phase, and the one that matters: the
                    // note says how many frames had been painted when it arrived, so a
                    // session that dies knows what it was doing.
                    onSampleReceived: {
                        if (!root.diag) return;
                        const now = Date.now();
                        if (now - root.lastSampleNote < 1000) return;
                        root.lastSampleNote = now;
                        root.diag.note("touching the canvas, frame " + root.paintedFrames);
                    }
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
                    radius: 2
                    color: "#1C1C1C"
                    // eats taps so nothing draws underneath the panel
                    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }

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
                        UiButton {
                            objectName: "vectorLeftButton"
                            text: "←"
                            onClicked: root.controller.nudgeSelectedVector(-10, 0)
                        }
                        UiButton {
                            objectName: "vectorRightButton"
                            text: "→"
                            onClicked: root.controller.nudgeSelectedVector(10, 0)
                        }
                        UiButton {
                            objectName: "vectorUpButton"
                            text: "↑"
                            onClicked: root.controller.nudgeSelectedVector(0, -10)
                        }
                        UiButton {
                            objectName: "vectorDownButton"
                            text: "↓"
                            onClicked: root.controller.nudgeSelectedVector(0, 10)
                        }
                        UiButton {
                            objectName: "vectorScaleUpButton"
                            text: qsTr("Bigger")
                            onClicked: root.controller.scaleSelectedVectorBy(1.1)
                        }
                        UiButton {
                            objectName: "vectorScaleDownButton"
                            text: qsTr("Smaller")
                            onClicked: root.controller.scaleSelectedVectorBy(1 / 1.1)
                        }
                        UiButton {
                            objectName: "vectorRotateButton"
                            text: qsTr("Turn 15°")
                            onClicked: root.controller.rotateSelectedVectorBy(15)
                        }
                        UiButton {
                            objectName: "vectorDeleteButton"
                            text: qsTr("Delete")
                            onClicked: root.controller.deleteSelectedVector()
                        }
                    }
                }


                // --- panels: over the canvas, never beside it -----------------
                // A panel that occupies layout space is a panel that permanently
                // taxes the artwork. This one slides over the right edge, closes
                // with the same button that opened it, and eats the taps that land
                // on it so a finger resting there cannot draw underneath.
                Rectangle {
                    objectName: "sidePanel"
                    // Asking for the advanced brush settings is asking to see them:
                    // a control that opens inside a closed panel is a control that
                    // did nothing.
                    visible: root.workspace === 0 &&
                             (root.sidePanelOpen || brushStudio.advancedOpen)
                    anchors { top: parent.top; bottom: parent.bottom }
                    // Handedness moves the panel to the hand that uses it. The canvas
                    // underneath is the same size either way: the panel covers, it
                    // does not take layout space.
                    x: root.leftHanded ? 0 : parent.width - width
                    width: Math.min(340, Math.max(260, parent.width * 0.38))
                    color: "#1E1E1E"
                    border.color: "#2a2f38"
                    z: 8

                    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                Layout.fillWidth: true
                                color: "#EFEDE7"
                                font.pixelSize: 12
                                font.bold: true
                                text: qsTr("Brush and layers")
                            }
                            Chip {
                                objectName: "diagnosticsButton"
                                text: qsTr("Input")
                                checkable: true
                                checked: root.showDiagnostics
                                onClicked: root.showDiagnostics = checked
                            }
                            Chip {
                                objectName: "closePanelButton"
                                text: qsTr("Done")
                                onClicked: root.sidePanelOpen = false
                            }
                        }

                        BrushStudio {
                            id: brushStudio
                            objectName: "brushStudio"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 300
                            controller: root.controller
                        }
                        InputInspector {
                            objectName: "inputInspector"
                            visible: root.showDiagnostics
                            Layout.fillWidth: true
                            Layout.preferredHeight: visible ? 110 : 0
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

                // --- layers, on demand, in every workspace --------------------
                Rectangle {
                    objectName: "layerSheet"
                    visible: root.layersOpen && root.workspace !== 0
                    anchors.fill: parent
                    color: "#12141a"
                    // eats taps so nothing draws underneath the panel
                    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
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
                                    color: "#EFEDE7"
                                    font.bold: true
                                    text: qsTr("Layers on this page")
                                }
                                UiButton {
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
                    // It is a child of a layout as well as an anchored item: without
                    // the layout hints a layout child is sized from its implicit size,
                    // which for a Rectangle is nothing — and a sheet with no height
                    // has no rows, however correct its model is.
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: "#0e1013"
                    // eats taps so nothing draws underneath the panel
                    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
                    z: 10

                    // Opening the sheet is a session: the grid is laid out again the
                    // moment it comes back on screen, so it cannot open onto rows that
                    // were laid out before it was closed — or, on the first open, onto
                    // nothing at all, because a hidden view never laid itself out.
                    Connections {
                        target: root
                        function onSheetOpenChanged() {
                            if (root.sheetOpen && sheetLoader.item)
                                Qt.callLater(sheetLoader.item.relayout)
                        }
                    }

                    Loader {
                        id: sheetLoader
                        objectName: "sheetLoader"
                        anchors { fill: parent; topMargin: 44 }
                        // Built only when Animate is in front. The sheet is a large
                        // component with a scrolling grid and a fetch loop; loading it
                        // into a workspace that never shows it is work the artist
                        // waits for and cannot see.
                        source: (root.sheet && root.workspace === 2) ? "XSheetView.qml" : ""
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
                        color: "#2A2A2A"

                        Label {
                            anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter }
                            color: "#EFEDE7"
                            text: root.controller
                                  ? qsTr("X-sheet of %1").arg(root.controller.pageName) : ""
                        }
                        UiButton {
                            objectName: "closeSheetButton"
                            anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                            text: qsTr("Back to drawing")
                            onClicked: root.sheetOpen = false
                        }
                    }
                }

                // --- the Pages screen, on demand (design C.4) -----------------
                // ===================================================== Pages
                //
                // The approved screen (docs/design/16-pages.md, 09-pages-manager):
                // one grid of every page, the open one edged in clay, and an action
                // bar at the bottom that acts on the page you selected. Each cell
                // is the page's *actual* artwork on paper — the same core thumbnail
                // the X-sheet shows for a drawing, rendered from the same document.
                //
                // Nothing here writes anything itself: every control calls the
                // controller, which edits the shared document and its history.
                Rectangle {
                    id: pageManager
                    objectName: "pageManager"
                    visible: root.workspace === 1 && root.pageManagerOpen
                    anchors.fill: parent
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: "#232323"
                    // eats taps so nothing draws underneath
                    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
                    z: 10

                    property int selectedPage: root.controller ? root.controller.pageIndex : 0
                    property int pagesTick: 0

                    // The grid and the document cannot disagree about which page is
                    // selected: opening the screen selects the open page, and any
                    // change of page (a menu command, an add, an undo) moves the
                    // selection with it. A stale selection here would mean the
                    // action bar acting on a page nobody chose.
                    onVisibleChanged: {
                        if (!visible) return
                        // The grid is laid out again each time the screen opens.
                        Qt.callLater(pageList.forceLayout)
                        if (root.controller)
                            selectedPage = root.controller.pageIndex
                    }

                    Connections {
                        target: root.controller
                        function onDocumentChanged() {
                            pageManager.pagesTick++;
                            if (pageManager.visible)
                                pageManager.selectedPage = root.controller.pageIndex;
                        }
                        function onHistoryChanged() { pageManager.pagesTick++ }
                    }

                    //! Every page, with its preview, rebuilt when the document or the
                    //! history moved. `pageSummaries()` publishes the previews to the
                    //! image provider as it goes, so every URL in this list resolves.
                    readonly property var pages: {
                        root.controller;
                        pageManager.pagesTick;
                        pageManager.selectedPage;
                        return root.controller ? root.controller.pageSummaries() : [];
                    }
                    readonly property int pageColumns: Math.max(2, Math.min(6,
                            Math.floor((width - 112) / 232)))
                    readonly property var templateInfo: {
                        pageManager.pagesTick;
                        for (let i = 0; i < pageManager.pages.length; ++i)
                            if (pageManager.pages[i].template) return pageManager.pages[i];
                        return null;
                    }

                    function openSelected() {
                        if (!root.controller) return;
                        // `selectPage` returns nothing, so guarding on it read as false
                        // and the screen stayed open over the page it had just opened.
                        root.controller.selectPage(pageManager.selectedPage);
                        root.pageManagerOpen = false;
                    }
                    function act(fn) {
                        if (!root.controller) return;
                        // The page actions act on the *open* page, so the selection
                        // is made first: what the artist chose is what is acted on.
                        //
                        // Deferred, not called on the spot: these verbs change the
                        // model the button lives in, so Delete destroys the delegate
                        // whose handler is still on the stack. That is a use after
                        // free, and on the tablet it is a crash. callLater runs the
                        // verb once the handler has returned.
                        const target = pageManager.selectedPage;
                        Qt.callLater(() => {
                            if (!root.controller) return;
                            root.controller.selectPage(target);
                            fn();
                            pageManager.pagesTick++;
                        });
                    }

                    // --- header -------------------------------------------------
                    Item {
                        id: pagesHeader
                        anchors { left: parent.left; right: parent.right; top: parent.top }
                        anchors.leftMargin: 56
                        anchors.rightMargin: 40
                        height: 118

                        Label {
                            id: pagesTitle
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.topMargin: 34
                            text: qsTr("Pages")
                            color: "#EFEDE7"
                            font.family: "Inter"
                            font.pixelSize: 26
                            font.weight: Font.DemiBold
                        }
                        Label {
                            objectName: "pagesSubtitle"
                            anchors.left: parent.left
                            anchors.top: pagesTitle.bottom
                            anchors.topMargin: 6
                            color: "#8B8882"
                            font.family: "Inter"
                            font.pixelSize: 12
                            text: {
                                pageManager.pagesTick;
                                const summary = root.controller ? root.controller.projectSummary() : null;
                                if (!summary) return "";
                                let line = qsTr("%1 · %2 pages · one layout")
                                        .arg(summary.title).arg(summary.pages);
                                line += pageManager.templateInfo
                                        ? qsTr(" · one template") : qsTr(" · no template");
                                return line;
                            }
                        }

                        Row {
                            anchors.right: parent.right
                            anchors.verticalCenter: pagesTitle.verticalCenter
                            spacing: 14

                            // The save state, where the design puts it: quiet, right.
                            Row {
                                spacing: 6
                                anchors.verticalCenter: parent.verticalCenter
                                Rectangle {
                                    width: 7; height: 7; radius: 4
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: root.controller && root.controller.dirty ? "#C2924C" : "#8FA885"
                                }
                                Label {
                                    objectName: "pagesSaveState"
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: "#8B8882"
                                    font.family: "Inter"
                                    font.pixelSize: 12
                                    text: root.controller && root.controller.dirty
                                          ? qsTr("unsaved changes")
                                          : (root.controller && root.controller.currentPath.length > 0
                                             ? qsTr("saved") : qsTr("not saved yet"))
                                }
                            }
                            Label {
                                objectName: "pagesFolderLabel"
                                anchors.verticalCenter: parent.verticalCenter
                                color: "#6B6862"
                                font.family: "Inter"
                                font.pixelSize: 11
                                elide: Text.ElideMiddle
                                width: 260
                                horizontalAlignment: Text.AlignRight
                                text: root.controller ? root.controller.currentPath : ""
                            }
                            UiButton {
                                objectName: "closePageManagerButton"
                                width: 32; height: 32
                                text: "\u00d7"
                                onClicked: root.pageManagerOpen = false
                            }
                        }
                    }

                    // --- the grid -----------------------------------------------
                    GridView {
                        id: pageList
                        objectName: "pageList"
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: pagesHeader.bottom
                        anchors.bottom: pagesActions.top
                        anchors.leftMargin: 56
                        anchors.rightMargin: 40
                        clip: true
                        cellWidth: Math.floor(width / pageManager.pageColumns)
                        cellHeight: Math.floor(cellWidth * 0.78) + 34
                        model: pageManager.pages
                        // Keep the open page in view when the screen opens.
                        Component.onCompleted: positionViewAtIndex(
                            Math.max(0, Math.min(count - 1, pageManager.selectedPage)),
                            GridView.Beginning)
                        onWidthChanged: positionViewAtCurrent()

                        function positionViewAtCurrent() {
                            if (count > 0) positionViewAtIndex(
                                Math.max(0, Math.min(count - 1, root.controller
                                                             ? root.controller.pageIndex : 0)),
                                GridView.Contain)
                        }

                        delegate: Item {
                            id: pageCard
                            required property var modelData
                            required property int index
                            width: pageList.cellWidth
                            height: pageList.cellHeight

                            readonly property bool selected: index === pageManager.selectedPage
                            readonly property bool current: index === (root.controller
                                                                       ? root.controller.pageIndex : -1)

                            // The paper, with the page's own artwork on it. The preview
                            // is the composite the canvas draws, at thumbnail size.
                            Rectangle {
                                id: cardPaper
                                objectName: "pageThumbCard"
                                x: 8
                                y: 4
                                width: parent.width - 16
                                height: parent.height - 34
                                color: "#F5F3EC"
                                border.width: pageCard.selected ? 2 : 1
                                border.color: pageCard.selected ? "#C4654A" : "#3E3E3E"

                                Image {
                                    objectName: "pageThumb"
                                    anchors.fill: parent
                                    anchors.margins: 5
                                    source: pageCard.modelData.thumb
                                    cache: true
                                    asynchronous: true
                                    fillMode: Image.PreserveAspectFit
                                    smooth: true
                                }
                                // A page that has never been drawn on reads as paper,
                                // which is the truth: it is a blank page, not a broken
                                // preview.
                                Rectangle {
                                    visible: pageCard.modelData.thumb.length === 0
                                    anchors.fill: parent
                                    anchors.margins: 5
                                    color: "transparent"
                                    border.width: 1
                                    border.color: "#E4E0D5"
                                }
                                // The template every page shares, named on the page
                                // that carries it.
                                Label {
                                    visible: pageCard.modelData.template === true
                                    anchors.left: parent.left
                                    anchors.bottom: parent.bottom
                                    anchors.margins: 5
                                    color: "#8B8882"
                                    font.family: "Inter"
                                    font.pixelSize: 9
                                    text: qsTr("template")
                                }
                            }

                            Label {
                                anchors.top: cardPaper.bottom
                                anchors.topMargin: 7
                                anchors.horizontalCenter: parent.horizontalCenter
                                color: pageCard.selected ? "#E0B7A8"
                                     : pageCard.current ? "#C4C1BA" : "#8B8882"
                                font.family: "Inter"
                                font.pixelSize: 12
                                text: index + 1
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: pageManager.selectedPage = index
                                onDoubleClicked: pageManager.openSelected()
                            }
                        }
                    }

                    // --- the action bar -----------------------------------------
                    Rectangle {
                        id: pagesActions
                        objectName: "pagesActionBar"
                        anchors { left: parent.left; right: parent.right; bottom: pagesFooter.top }
                        anchors.leftMargin: 56
                        anchors.rightMargin: 40
                        height: 76
                        color: "transparent"
                        border.width: 0

                        Row {
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 8

                            // The one clay button on the screen: opening the page you
                            // selected is what this screen is for.
                            UiButton {
                                id: openPageButton
                                objectName: "pageManagerOpenButton"
                                height: 44
                                width: Math.max(150, implicitWidth)
                                text: qsTr("Open page %1").arg(pageManager.selectedPage + 1)
                                onClicked: pageManager.openSelected()
                                background: Rectangle {
                                    radius: 3
                                    color: openPageButton.down ? "#8F4330" : "#B0533A"
                                }
                                contentItem: Label {
                                    text: openPageButton.text
                                    color: "#1A1613"
                                    font.family: "Inter"
                                    font.pixelSize: 13
                                    font.weight: Font.DemiBold
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                }
                            }
                            UiButton {
                                objectName: "pageManagerAddButton"
                                height: 44; text: qsTr("Add page")
                                onClicked: pageManager.act(() => root.controller.addPage())
                            }
                            UiButton {
                                objectName: "pageManagerDuplicateButton"
                                height: 44; text: qsTr("Duplicate")
                                onClicked: pageManager.act(() => root.controller.duplicatePage())
                            }
                            UiButton {
                                objectName: "pageManagerDeleteButton"
                                height: 44; text: qsTr("Delete")
                                enabled: pageManager.pages.length > 1
                                onClicked: pageManager.act(() => root.controller.deletePage())
                            }
                            UiButton {
                                objectName: "pageManagerUpButton"
                                height: 44; text: "\u2190"
                                enabled: pageManager.selectedPage > 0
                                onClicked: pageManager.act(() => root.controller.movePageUp())
                            }
                            UiButton {
                                objectName: "pageManagerDownButton"
                                height: 44; text: "\u2192"
                                enabled: pageManager.selectedPage < pageManager.pages.length - 1
                                onClicked: pageManager.act(() => root.controller.movePageDown())
                            }

                            // Renaming the page you are looking at is the one page
                            // operation that needs a word rather than a tap.
                            UiField {
                                id: renameField
                                objectName: "pageRenameField"
                                anchors.verticalCenter: parent.verticalCenter
                                width: 130
                                height: 44
                                placeholderText: qsTr("name")
                                text: {
                                    pageManager.pagesTick;
                                    const p = pageManager.pages[pageManager.selectedPage];
                                    return p ? p.name : "";
                                }
                                onAccepted: {
                                    if (!root.controller) return;
                                    root.controller.selectPage(pageManager.selectedPage);
                                    if (root.controller.renamePage(renameField.text))
                                        pageManager.pagesTick++;
                                    else
                                        root.errorText(root.controller.lastError);
                                }
                            }

                            // The template: one image, stored once, on every page.
                            UiButton {
                                objectName: "importTemplateButton"
                                height: 44
                                text: pageManager.templateInfo ? qsTr("Replace template…")
                                                               : qsTr("Template…")
                                onClicked: root.templateSheetOpen = !root.templateSheetOpen
                            }
                        }

                        Label {
                            objectName: "pagesHint"
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            color: "#6B6862"
                            font.family: "Inter"
                            font.pixelSize: 12
                            text: qsTr("select a page, then one of these")
                        }
                    }

                    // --- template import ----------------------------------------
                    // Only open when asked for: an image is imported, not configured,
                    // and the field stays out of the way until then.
                    Rectangle {
                        id: templateSheet
                        objectName: "templateSheet"
                        visible: root.templateSheetOpen
                        anchors.right: parent.right
                        anchors.rightMargin: 40
                        anchors.bottom: pagesFooter.top
                        anchors.bottomMargin: 84
                        width: 380
                        height: 210
                        color: "#2E2E2E"
                        border.width: 1
                        border.color: "#4C4C4C"

                        Column {
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 10

                            Label {
                                text: qsTr("One image, on every page")
                                color: "#EFEDE7"
                                font.family: "Inter"
                                font.pixelSize: 14
                                font.weight: Font.DemiBold
                            }
                            Label {
                                color: "#8B8882"
                                font.family: "Inter"
                                font.pixelSize: 11
                                width: parent.width
                                wrapMode: Text.WordWrap
                                text: qsTr("A PNG, JPG or TIFF from this device. It is stored "
                                         + "once and linked from a locked layer on every page.")
                            }
                            UiField {
                                id: templatePathField
                                objectName: "templatePathField"
                                width: parent.width
                                height: 40
                                placeholderText: qsTr("path to the image")
                            }
                            Row {
                                spacing: 10
                                SpinBox {
                                    id: templatePageCount
                                    objectName: "templatePageCount"
                                    from: 1
                                    to: 64
                                    value: pageManager.pages.length > 0
                                           ? pageManager.pages.length : 6
                                    editable: true
                                    implicitHeight: 40
                                    font.pixelSize: 13
                                    // The stock spin box is a pale pill; this is the
                                    // dark inset the sheet's other fields are.
                                    background: Rectangle {
                                        color: "#1C1C1C"
                                        radius: 2
                                        border.width: 1
                                        border.color: templatePageCount.activeFocus ? "#B0533A" : "#3E3E3E"
                                    }
                                    contentItem: TextInput {
                                        text: templatePageCount.displayText
                                        color: "#EFEDE7"
                                        font: templatePageCount.font
                                        horizontalAlignment: Qt.AlignHCenter
                                        verticalAlignment: Qt.AlignVCenter
                                        readOnly: !templatePageCount.editable
                                        validator: templatePageCount.validator
                                        inputMethodHints: Qt.ImhFormattedNumbersOnly
                                        onTextEdited: templatePageCount.contentItem.text = text
                                    }
                                    up.indicator: Rectangle {
                                        x: parent.width - width - 4
                                        y: 4
                                        width: 20
                                        height: parent.height / 2 - 5
                                        radius: 2
                                        color: templatePageCount.up.pressed ? "#2E2E2E" : "#262626"
                                        Label {
                                            anchors.centerIn: parent
                                            text: "\u25B2"
                                            color: "#C4C1BA"
                                            font.pixelSize: 8
                                        }
                                    }
                                    down.indicator: Rectangle {
                                        x: parent.width - width - 4
                                        y: parent.height / 2 + 1
                                        width: 20
                                        height: parent.height / 2 - 5
                                        radius: 2
                                        color: templatePageCount.down.pressed ? "#2E2E2E" : "#262626"
                                        Label {
                                            anchors.centerIn: parent
                                            text: "\u25BC"
                                            color: "#C4C1BA"
                                            font.pixelSize: 8
                                        }
                                    }
                                }
                                UiButton {
                                    objectName: "pageManagerTemplateApply"
                                    height: 40
                                    text: qsTr("Make pages")
                                    enabled: templatePathField.text.length > 0
                                    onClicked: {
                                        const ok = root.controller.importStoryboardTemplate(
                                                        templatePathField.text, templatePageCount.value,
                                                        Math.round(root.controller.pageWidth),
                                                        Math.round(root.controller.pageHeight),
                                                        root.controller.projectSummary().dpi);
                                        if (!ok) root.errorText(qsTr("Import failed: %1")
                                                                .arg(root.controller.lastError));
                                        else {
                                            root.errorText(qsTr("Imported %1 pages")
                                                           .arg(templatePageCount.value));
                                            root.templateSheetOpen = false;
                                            pageManager.pagesTick++;
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // --- footer -------------------------------------------------
                    Item {
                        id: pagesFooter
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                        anchors.leftMargin: 56
                        anchors.rightMargin: 40
                        height: 52

                        Label {
                            objectName: "pagesFooterNote"
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            color: "#6B6862"
                            font.family: "Inter"
                            font.pixelSize: 11
                            text: pageManager.pages.length > 0
                                  ? qsTr("%1 pages · every change written as it happens")
                                    .arg(pageManager.pages.length)
                                  : ""
                        }
                        Label {
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            color: "#6B6862"
                            font.family: "Inter"
                            font.pixelSize: 11
                            text: root.controller && root.controller.dirty
                                  ? qsTr("unsaved") : qsTr("up to date")
                        }
                    }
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
            Layout.preferredHeight: 40
            visible: root.controller && root.controller.hasRecoverableWork
            color: "#2A211D"
            border.color: "#8F4330"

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
                UiButton {
                    objectName: "recoveryAcceptButton"
                    text: qsTr("Recover")
                    onClicked: if (root.controller) root.controller.recoverLastSnapshot()
                }
                UiButton {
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
            // See AppShell's status bar: a height binding on a layout child is a
            // feedback loop with the layout.
            visible: root.bridge && root.bridge.showingArtwork === true
            Layout.preferredHeight: visible ? 34 : 0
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
                UiButton {
                    objectName: "returnToSheetButton"
                    id: returnToSheetButton
                    text: qsTr("◂ Back to X-sheet")
                    onClicked: if (root.bridge) root.bridge.returnToSheet()
                }
            }
        }

        // --- multi page: the page strip, inside the thumb arc ----------------
        Rectangle {
            objectName: "pageStrip"
            visible: root.workspace === 1
            Layout.fillWidth: true
            height: 56
            color: "#1C1C1C"

            RowLayout {
                anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                spacing: 6
                UiButton {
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
                UiButton {
                    objectName: "pageNextButton"
                    text: "▶"
                    enabled: root.controller
                             && root.controller.pageIndex + 1 < root.controller.pageCount
                    onClicked: root.controller.selectPage(root.controller.pageIndex + 1)
                }
                Item { Layout.fillWidth: true }
                UiButton {
                    objectName: "storyboardLayersButton"
                    text: qsTr("Layers")
                    onClicked: root.layersOpen = true
                }
                UiButton {
                    objectName: "storyboardPagesButton"
                    text: qsTr("Pages\u2026")
                    onClicked: root.pageManagerOpen = true
                }
                Label {
                    id: storyboardStatus
                    color: "#B0533A"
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
            color: "#1C1C1C"

            RowLayout {
                anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                spacing: 6
                LayoutMirroring.enabled: root.leftHanded
                LayoutMirroring.childrenInherit: false

                UiButton {
                    objectName: "animatePrevButton"
                    text: "◀"
                    onClicked: if (root.sheet) root.sheet.stepFrame(-1)
                }
                UiButton {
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
                UiButton {
                    objectName: "animateNextButton"
                    text: "▶"
                    onClicked: if (root.sheet) root.sheet.stepFrame(1)
                }

                ColumnLayout {
                    spacing: 2
                    Label {
                        objectName: "animateIdentityLabel"
                        color: "#EFEDE7"
                        font.pixelSize: 14
                        text: root.controller ? root.controller.drawingIdentity : ""
                    }
                    Label {
                        objectName: "animateStatusLabel"
                        color: root.sheet && root.sheet.playing ? "#B9C7A4" : "#8B8882"
                        font.pixelSize: 11
                        text: root.sheet
                              ? (root.sheet.playing ? qsTr("playing at %1 fps")
                                                        .arg(Math.round(root.sheet.fps || 24))
                                                    : qsTr("drawing mode"))
                              : qsTr("no X-sheet on this page")
                    }
                }

                Item { Layout.fillWidth: true }

                UiButton {
                    objectName: "drawingPrevButton"
                    text: qsTr("\u25C0 drawing")
                    onClicked: if (root.sheet) root.sheet.selectPreviousDrawing()
                }
                UiButton {
                    objectName: "drawingNextButton"
                    text: qsTr("drawing \u25B6")
                    onClicked: if (root.sheet) root.sheet.selectNextDrawing()
                }
                // Traditional frame checking. Hold Flip and the canvas alternates
                // between the drawing you are on and the one before it, four times a
                // second — the way a hand flips paper. Release, and you are back on
                // the drawing you were on. It moves the frame, because that is what
                // checking a drawing against the previous one *is*.
                UiButton {
                    objectName: "flipButton"
                    text: qsTr("Flip")
                    enabled: root.controller !== null && root.controller.pageHasAnimation()
                    onDownChanged: down ? root.startFlip() : root.stopFlip()
                }
                UiButton {
                    objectName: "onionButton"
                    text: qsTr("Onion")
                    checkable: true
                    checked: root.onionEnabled
                    onClicked: root.onionEnabled = checked
                }
                UiButton {
                    objectName: "animateLayersButton"
                    text: qsTr("Layers")
                    onClicked: root.layersOpen = true
                }
                UiButton {
                    objectName: "animateSheetButton"
                    text: qsTr("X-sheet")
                    onClicked: root.sheetOpen = true
                }
                // Column navigation: the sheet's other axis. A frame step is time;
                // this is which column the pen is on, and it does not move time.
                RowLayout {
                    spacing: 2
                    UiButton {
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
                    UiButton {
                        objectName: "animateLevelNextButton"
                        text: "\u25B6"
                        enabled: root.controller && root.controller.animateLevelCount > 1
                        onClicked: if (root.controller) root.controller.stepAnimateLevel(1)
                    }
                }
                UiButton {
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
                UiButton {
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
                UiButton {
                    objectName: "unsavedDiscardButton"
                    id: unsavedDiscardButton
                    text: qsTr("Discard")
                    onClicked: {
                        if (root.controller) root.controller.discardChanges()
                        unsavedDialog.close()
                        root.runPending(root.pendingAction)
                    }
                }
                UiButton {
                    objectName: "unsavedCancelButton"
                    id: unsavedCancelButton
                    text: qsTr("Cancel")
                    onClicked: unsavedDialog.close()
                }
            }
        }
    }
}
