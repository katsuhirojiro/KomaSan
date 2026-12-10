// Koma-San — X-sheet workspace (virtualised).
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Only the visible window exists as items: rows come from `root.sheet.rows(...)` and
// cells from `root.sheet.cells(...)` for the current viewport (docs 17 §3). Every
// edit goes through the SheetController, which forwards to SheetEngine; this
// file holds no document state and never reverses an edit locally. After an
// edit the controller emits `changed(span)` and only that span is re-queried
// (docs 17 §4).
import QtQuick
import QtQuick.Controls.Basic

// Delegates must see the root's ids (docs 17 §3): without this pragma every
// `root.sheet` access inside a delegate is an unqualified-access warning.
pragma ComponentBehavior: Bound

FocusScope {
    id: root

    property int rowHeight: 24
    property int levelWidth: 88
    property int headerWidth: 56
    property int onionBefore: 2
    property int onionAfter: 1

    //! Injected by the C++ loader through `QQuickView::setInitialProperties`.
    //! Typed `var` on purpose: the authoritative API is the C++ bridge
    //! (`controller.h`); a QML-side copy of it would make the view a second
    //! source of truth, which ADR-0011 forbids. Until the loader sets it, the
    //! view paints an empty sheet (that state is also what the smoke test checks).
    property var sheet: null
    //! The workflow bridge (docs 22): opening a drawing, copying it, renumbering it.
    //! Optional, exactly like `sheet`: a sheet with no bridge is still a sheet.
    property var bridge: null
    //! Preview geometry: the preview sits at the left of the cell and the number
    //! after it, so a drawing reads as "picture, then name".
    property int thumbWidth: 20
    property int thumbHeight: 18
    property int thumbGutter: 24
    property int firstRow: 0
    property int firstLevel: 0
    property int visibleRows: Math.ceil(flick.height / rowHeight)
    property int visibleLevels: Math.max(1, Math.floor((width - headerWidth) / levelWidth))
    property var cellData: []
    //! The drawings registered in the selected column, for assignment (docs 23).
    //! Kept as a property so the combo box has something to bind to: the
    //! controller's list does not notify, its neighbours do.
    property var assignable: []
    property var rowData: []
    property var selectionInfo: ({ row: 0, level: 0, width: 1, height: 1 })
    property int dragRow: -1
    property int dragLevel: -1
    property bool dragActive: false
    property bool moveArmed: false
    property bool dragging: false
    //! Pointer-path diagnostics: a drag that never reaches `onReleased` must be
    //! visible in tests instead of looking like a silently ignored gesture.
    property int pressCount: 0
    property int followCount: 0
    property int followRowsInView: 0
    property int followLastFirstRow: -1
    property int followTargetRow: -1
    property int moveCount: 0
    property int releaseCount: 0

    signal frameReported(int frame)
    //! A short confirmation ("Drawing copied as 7"). Errors keep their own banner.
    property string notice: ""

    function showNotice(text) {
        root.notice = text
        noticeTimer.restart()
    }

    function refreshAll() {
        if (!root.sheet)
            return
        root.sheet.setViewport(root.firstRow, root.visibleRows, root.firstLevel,
                               root.visibleLevels, root.rowHeight, root.levelWidth,
                               root.headerWidth)
        root.cellData = root.sheet.cells(root.firstRow, root.visibleRows,
                                         root.firstLevel, root.visibleLevels,
                                         root.onionBefore, root.onionAfter)
        root.rowData = root.sheet.rows(root.firstRow, root.visibleRows,
                                       root.onionBefore, root.onionAfter)
        root.assignable = root.sheet.drawingChoices()
        flick.contentHeight = root.sheet.rowCount * root.rowHeight
        sheetArea.requestPaint()
    }

    function patchSpan(span) {
        if (!root.sheet)
            return
        if (span.needsFullReload) {
            refreshAll()
            return
        }
        // Re-query only the changed rows, keeping every other row untouched.
        for (let row = span.firstRow; row <= span.lastRow; ++row) {
            let offset = row - root.firstRow
            if (offset < 0 || offset >= root.visibleRows)
                continue
            let fresh = root.sheet.cells(row, 1, root.firstLevel, root.visibleLevels,
                                         root.onionBefore, root.onionAfter)
            let base = offset * root.visibleLevels
            // Replace the whole row segment: patching only `fresh.length` entries
            // would leave stale cells behind when a level stops exposing.
            for (let column = 0; column < root.visibleLevels; ++column) {
                if (base + column >= root.cellData.length)
                    break
                if (column < fresh.length)
                    root.cellData[base + column] = fresh[column]
            }
        }
        sheetArea.requestPaint()
    }

    //! A sheet that is already bound when the view appears must show its rows at
    //! once. Waiting for the controller's next signal leaves an empty grid until
    //! the artist clicks something — and a benchmark that scrolls before the first
    //! signal measures an empty window (docs 23 §A2).
    onSheetChanged: if (sheet) refreshAll()

    Component.onCompleted: if (sheet) refreshAll()

    onFirstRowChanged: refreshAll()
    onFirstLevelChanged: refreshAll()
    onVisibleRowsChanged: refreshAll()
    onVisibleLevelsChanged: refreshAll()
    onOnionBeforeChanged: refreshAll()
    onOnionAfterChanged: refreshAll()

    //! Bridge signals: the view holds no document state, so every refresh is
    //! driven from here (docs 17 §4).
    Connections {
        target: root.sheet

        function onChanged(span) {
            root.patchSpan(span)
        }
        function onDocumentChanged() {
            root.refreshAll()
        }
        function onFrameChanged(frame) {
            root.followPlayhead()
            sheetArea.requestPaint()
        }
        function onScrollToRow(row) {
            const rowsInView = Math.max(1, Math.ceil(flick.height / root.rowHeight))
            let target = Math.max(0, Math.min(row - Math.floor(rowsInView / 3),
                                              Math.max(0, root.sheet.rowCount - rowsInView)))
            flick.contentY = target * root.rowHeight
            root.setFirstRow(target)
        }
        function onSelectionChanged() {
            if (root.sheet) {
                root.selectionInfo = root.sheet.selection()
                root.assignable = root.sheet.drawingChoices()
            }
            sheetArea.requestPaint()
        }
        function onErrorOccurred(message) {
            errorBanner.text = message
        }
    }

    //! Keep the playhead inside the window, the way a paper X-sheet is scrolled
    //! to the frame you are working on.
    function followPlayhead() {
        if (!root.sheet)
            return
        let frame = root.sheet.frame
        // Measure the window from the flickable itself: `visibleRows` is a
        // binding that lags behind the first layout pass, and using a stale
        // value scrolls past the end of the sheet.
        root.followCount++
        let rowsInView = Math.max(1, Math.ceil(flick.height / root.rowHeight))
        root.followRowsInView = rowsInView
        if (frame >= root.firstRow && frame < root.firstRow + rowsInView)
            return
        // Centre the frame, but never scroll past the last full window: the
        // playhead must stay visible at the end of the sheet too.
        let lastFirstRow = Math.min(
            Math.max(0, root.sheet.rowCount - rowsInView),
            Math.max(0, Math.floor((flick.contentHeight - flick.height) / root.rowHeight)))
        root.followLastFirstRow = lastFirstRow
        let targetRow = Math.min(Math.max(0, frame - Math.floor(rowsInView / 2)),
                                 lastFirstRow)
        root.followTargetRow = targetRow
        let target = targetRow * root.rowHeight
        if (Math.abs(target - flick.contentY) < 1)
            root.setFirstRow(targetRow)
        else
            flick.contentY = target
    }

    //! Scroll position is the viewport's first row; contentY follows it, and
    //! this entry point exists because a clamped flickable cannot always reach
    //! the requested pixel offset.
    function setFirstRow(row) {
        if (row === root.firstRow)
            return
        root.firstRow = row
    }

    // ------------------------------------------------------------ toolbar
    Rectangle {
        id: toolbar
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 40
        color: "#1c1c1e"

        Row {
            anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
            spacing: 6

            Button {
                text: "Undo"
                enabled: root.sheet.canUndo
                onClicked: root.sheet.undo()
                ToolTip.visible: hovered
                ToolTip.text: root.sheet.undoLabel
            }
            Button { text: "Redo"; enabled: root.sheet.canRedo; onClicked: root.sheet.redo() }
            Button { text: "Insert"; onClicked: root.sheet.insertFrames(root.selectionInfo.level, root.selectionInfo.row, 1) }
            Button { text: "Remove"; onClicked: root.sheet.removeFrames(root.selectionInfo.level, root.selectionInfo.row, 1) }
            Button { text: "Copy"; onClicked: root.sheet.copySelection() }
            Button { text: "Cut"; onClicked: root.sheet.cutSelection() }
            Button { text: "Paste"; onClicked: root.sheet.paste(root.selectionInfo.level, root.selectionInfo.row, 0) }
            Button { text: "Erase"; onClicked: root.sheet.eraseSelection() }
            Button { text: "Reverse"; onClicked: root.sheet.applyPattern("reverse", 0, 0) }
            Button { text: "Swing"; onClicked: root.sheet.applyPattern("swing", 0, 0) }
        }

        Row {
            anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            spacing: 8
            Label {
                color: "#d0d0d0"
                text: "Frame " + (root.sheet.frame + 1) + " / " + root.sheet.rowCount
            }
            Button { text: "◀"; onClicked: root.sheet.stepFrame(-1) }
            Button { text: "▶"; onClicked: root.sheet.stepFrame(1) }
        }
    }

    // ------------------------------------------------- drawing bar
    // The drawing operations live on their own strip: eleven cell operations, seven
    // drawing operations and the frame counter do not fit on one line at tablet
    // width, and a button pushed off the window is a button the artist cannot
    // press (docs 23 §A1).
    Rectangle {
        id: drawingBar
        anchors { left: parent.left; right: parent.right; top: toolbar.bottom }
        height: 34
        color: "#181a1d"

        Row {
            anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
            spacing: 6

            Label {
                anchors.verticalCenter: parent.verticalCenter
                color: "#8b9099"
                font.pixelSize: 11
                text: qsTr("DRAWING")
            }

            // --- drawing navigation and management (docs 22 §5) -------------
            Button {
                objectName: "previousDrawingButton"
                id: previousDrawingButton
                text: "◀ Drawing"
                enabled: root.sheet !== null
                onClicked: root.sheet.selectPreviousDrawing()
            }
            Button {
                objectName: "nextDrawingButton"
                id: nextDrawingButton
                text: "Drawing ▶"
                enabled: root.sheet !== null
                onClicked: root.sheet.selectNextDrawing()
            }
            Button {
                objectName: "copyDrawingButton"
                id: copyDrawingButton
                text: "Copy drawing"
                enabled: root.sheet !== null
                onClicked: {
                    if (!root.bridge) return
                    const number = root.sheet.copySelectedDrawing()
                    if (number > 0) root.showNotice("Drawing copied as " + number)
                }
            }
            TextField {
                objectName: "renumberField"
                id: renumberField
                width: 64
                height: 30
                placeholderText: "No."
                validator: IntValidator { bottom: 1; top: 9999 }
                inputMethodHints: Qt.ImhDigitsOnly
            }
            Button {
                objectName: "renumberDrawingButton"
                id: renumberDrawingButton
                text: "Renumber"
                enabled: root.sheet !== null
                onClicked: {
                    const value = parseInt(renumberField.text)
                    if (isNaN(value)) { root.showNotice("Type the new drawing number first"); return }
                    if (root.sheet.renumberSelectedDrawing(value))
                        root.showNotice("Renumbered to " + value)
                }
            }
            // Assignment, not creation: the chosen drawing already exists in this
            // column (with its artwork and its holds), and this cell is told to
            // expose it. "Copy drawing" above makes a *new* drawing instead.
            ComboBox {
                objectName: "assignDrawingCombo"
                id: assignDrawingCombo
                width: 104
                height: 30
                model: root.assignable
                textRole: "label"
                valueRole: "number"
                enabled: root.sheet !== null && count > 0
                ToolTip.visible: hovered
                ToolTip.text: qsTr("A drawing already registered in this column")
            }
            Button {
                objectName: "assignDrawingButton"
                id: assignDrawingButton
                text: qsTr("Assign")
                enabled: root.sheet !== null && assignDrawingCombo.count > 0
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Put this drawing on the selected cell. It stays the "
                                   + "same drawing: no copy, same artwork")
                onClicked: {
                    const number = assignDrawingCombo.currentValue
                    if (number === undefined || number === null)
                        return
                    if (root.sheet.assignSelectedDrawing(number))
                        root.showNotice(qsTr("Drawing %1 assigned").arg(number))
                }
            }
            Button {
                objectName: "openArtworkButton"
                id: openArtworkButton
                text: qsTr("Open artwork ▸")
                highlighted: root.bridge !== null && root.bridge.canOpenArtwork
                enabled: root.sheet !== null && root.bridge !== null
                onClicked: if (root.bridge) root.bridge.openSelectedArtwork()
            }
        }
    }

    // ------------------------------------------------- virtualised viewport
    Rectangle {
        id: viewport
        anchors { left: parent.left; right: parent.right; top: drawingBar.bottom; bottom: parent.bottom }
        color: "#141416"
        clip: true

        // Column headers: their own strip. Overlaying them on the first rows
        // would swallow clicks meant for the sheet (found by the runtime test).
        Rectangle {
            id: levelHeaderStrip
            anchors { left: parent.left; right: parent.right; top: parent.top }
            height: 28
            color: "#1c1c1e"
            clip: true

            Row {
                id: levelHeader
                anchors {
                    top: parent.top
                    left: parent.left
                    leftMargin: root.headerWidth - flick.contentX +
                                root.firstLevel * root.levelWidth
                }
                Repeater {
                    model: root.sheet ? root.sheet.levelNames : []
                    delegate: Rectangle {
                        id: levelDelegate
                        required property var modelData
                        required property int index
                        width: root.levelWidth
                        height: 28
                        color: levelDelegate.index === root.selectionInfo.level
                               ? "#2b3a4d" : "#1c1c1e"
                        Label {
                            anchors.centerIn: parent
                            color: "#cfcfd4"
                            font.pixelSize: 12
                            text: levelDelegate.modelData
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.sheet.selectLevel(levelDelegate.index)
                        }
                    }
                }
            }
        }

        Flickable {
            id: flick
            objectName: "flick"
            anchors {
                left: parent.left
                right: parent.right
                top: levelHeaderStrip.bottom
                bottom: parent.bottom
                leftMargin: root.headerWidth
            }
            contentWidth: root.sheet.levelCount * root.levelWidth
            contentHeight: root.sheet.rowCount * root.rowHeight
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            // A pointer that lands on a cell is dragging cells, not the sheet.
            interactive: !pointer.pressed
            onContentYChanged: {
                let row = Math.floor(contentY / root.rowHeight)
                if (row !== root.firstRow) root.firstRow = row
            }
            onContentXChanged: {
                let level = Math.floor(contentX / root.levelWidth)
                if (level !== root.firstLevel) root.firstLevel = level
            }

            // Cell painting is one Canvas for the window, not one item per cell.
            Canvas {
                id: sheetArea
                width: flick.width
                height: flick.height
                renderStrategy: Canvas.Immediate
                onPaint: {
                    let ctx = getContext("2d")
                    ctx.reset()
                    ctx.fillStyle = "#141416"
                    ctx.fillRect(0, 0, width, height)

                    for (let r = 0; r < root.rowData.length; ++r) {
                        let rowView = root.rowData[r]
                        let y = r * root.rowHeight
                        if (rowView.hasDrawing)
                            ctx.fillStyle = "#1b1b1f"
                        else
                            ctx.fillStyle = "#141416"
                        ctx.fillRect(0, y, width, root.rowHeight)
                        if (rowView.onPlayhead) {
                            ctx.fillStyle = "#2a2413"
                            ctx.fillRect(0, y, width, root.rowHeight)
                        } else if (rowView.onionDistance < 0) {
                            ctx.fillStyle = "#101a24"
                            ctx.fillRect(0, y, width, root.rowHeight)
                        } else if (rowView.onionDistance > 0) {
                            ctx.fillStyle = "#241416"
                            ctx.fillRect(0, y, width, root.rowHeight)
                        }
                    }

                    for (let i = 0; i < root.cellData.length; ++i) {
                        let cell = root.cellData[i]
                        if (!cell)
                            continue
                        let column = cell.level - root.firstLevel
                        if (column < 0 || column >= root.visibleLevels)
                            continue
                        let cx = column * root.levelWidth
                        let cy = (cell.row - root.firstRow) * root.rowHeight
                        ctx.strokeStyle = "#2b2b30"
                        ctx.lineWidth = 1
                        ctx.strokeRect(cx + 0.5, cy + 0.5, root.levelWidth - 1, root.rowHeight - 1)

                        if (cell.visual === 0) continue  // blank

                        if (cell.visual === 3) {         // missing drawing: refuse to lie
                            ctx.fillStyle = "#5a1d1d"
                            ctx.fillRect(cx + 2, cy + 2, root.levelWidth - 4, root.rowHeight - 4)
                            continue
                        }

                        // Holds are drawn dimmer than a drawing's first frame.
                        ctx.fillStyle = cell.visual === 1 ? "#e8e4d8" : "#8f8b80"
                        ctx.font = (cell.visual === 1 ? "bold " : "") + "13px sans-serif"
                        ctx.textBaseline = "middle"
                        // The preview takes the left of the cell, so the number
                        // starts after it and the two never overlap (docs 22 §3).
                        let numberX = cx + 8
                        if (cell.thumb)
                            numberX = cx + root.thumbGutter + 4
                        ctx.fillText(cell.number, numberX, cy + root.rowHeight / 2)

                        // A hold marker: this row continues the drawing above it.
                        if (cell.state === "held") {
                            ctx.strokeStyle = "#6f6a5a"
                            ctx.beginPath()
                            ctx.moveTo(cx + 6, cy + root.rowHeight / 2)
                            ctx.lineTo(cx + 10, cy + root.rowHeight / 2)
                            ctx.stroke()
                        }
                        // Registered but never drawn: an outline, never a picture.
                        if (cell.state === "undrawn") {
                            ctx.strokeStyle = "#7a6a3a"
                            ctx.setLineDash([2, 2])
                            ctx.strokeRect(cx + 4.5, cy + 3.5, root.thumbWidth - 1,
                                           root.rowHeight - 7)
                            ctx.setLineDash([])
                        }

                        if (cell.runLength > 1 && cell.visual === 1) {
                            // Hold bracket on the right edge of the first frame.
                            ctx.strokeStyle = "#c8a34a"
                            ctx.beginPath()
                            ctx.moveTo(cx + root.levelWidth - 6, cy + 4)
                            ctx.lineTo(cx + root.levelWidth - 6, cy + root.rowHeight * cell.runLength - 4)
                            ctx.stroke()
                        }
                    }

                    // Selection rectangle.
                    if (root.selectionInfo.width > 0) {
                        ctx.strokeStyle = "#57a6ff"
                        ctx.lineWidth = 2
                        ctx.strokeRect(
                            (root.selectionInfo.level - root.firstLevel) * root.levelWidth + 1,
                            (root.selectionInfo.row - root.firstRow) * root.rowHeight + 1,
                            root.selectionInfo.width * root.levelWidth - 2,
                            root.selectionInfo.height * root.rowHeight - 2)
                    }

                    // Playhead.
                    let playheadY = (root.sheet.frame - root.firstRow) * root.rowHeight
                    if (playheadY >= 0 && playheadY <= height) {
                        ctx.strokeStyle = "#f0c040"
                        ctx.lineWidth = 2
                        ctx.beginPath()
                        ctx.moveTo(0, playheadY + 1)
                        ctx.lineTo(width, playheadY + 1)
                        ctx.stroke()
                    }
                }
            }

            // Drawing previews: one Image per *visible drawing's first frame*.
            // Nothing is loaded for a hold, a blank or an off-screen row, and the
            // URL carries the artwork revision, so an edited drawing is a new image
            // and an unchanged one is a cache hit (docs 22 §3).
            Repeater {
                id: previews
                objectName: "sheetPreviews"
                model: root.cellData
                delegate: Image {
                    id: preview
                    required property var modelData
                    visible: modelData.thumb !== undefined && modelData.thumb.length > 0
                    source: visible ? modelData.thumb : ""
                    cache: true
                    asynchronous: true
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    width: root.thumbWidth
                    height: root.thumbHeight
                    x: (modelData.level - root.firstLevel) * root.levelWidth + 3
                    y: (modelData.row - root.firstRow) * root.rowHeight +
                       (root.rowHeight - root.thumbHeight) / 2
                }
            }

            MouseArea {
                id: pointer
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                // Cell drags belong to the sheet, not to the flickable: without
                // this the Flickable steals the grab as soon as the pointer
                // moves and the drag never reaches `onReleased`.
                preventStealing: true
                onPressed: function(mouse) {
                    root.pressCount++
                    let hit = root.sheet.hitTest(mouse.x, mouse.y)
                    if (!hit.valid) return
                    root.dragRow = hit.row
                    root.dragLevel = hit.level
                    root.dragActive = false
                    if (mouse.modifiers & Qt.ShiftModifier) {
                        // Shift extends the range; it never moves cells.
                        root.sheet.extendSelection(hit.row, hit.level)
                        root.moveArmed = false
                        return
                    }
                    let selection = root.sheet.selection()
                    let inside = !selection.empty &&
                                 hit.row >= selection.row &&
                                 hit.row < selection.row + selection.height &&
                                 hit.level >= selection.level &&
                                 hit.level < selection.level + selection.width
                    // A press inside the selection (or a fresh tap) arms a move:
                    // dragging then moves those cells instead of selecting more.
                    if (!inside)
                        root.sheet.selectCell(hit.row, hit.level)
                    root.moveArmed = true
                }
                onDoubleClicked: function(mouse) {
                    // Desktop convenience; the toolbar button is the tablet path.
                    if (!root.bridge) return
                    let hit = root.sheet.hitTest(mouse.x, mouse.y)
                    if (!hit.valid) return
                    root.sheet.selectCell(hit.row, hit.level)
                    root.bridge.openSelectedArtwork()
                }
                onPositionChanged: function(mouse) {
                    root.moveCount++
                    if (!pressed) return
                    let hit = root.sheet.hitTest(mouse.x, mouse.y)
                    if (!hit.valid) return
                    if (hit.row === root.dragRow && hit.level === root.dragLevel)
                        return
                    root.dragActive = true
                    if (!root.moveArmed)
                        root.sheet.extendSelection(hit.row, hit.level)
                }
                onReleased: function(mouse) {
                    root.releaseCount++
                    let armed = root.moveArmed
                    let active = root.dragActive
                    root.moveArmed = false
                    root.dragActive = false
                    if (!armed || !active) return
                    let hit = root.sheet.hitTest(mouse.x, mouse.y)
                    if (!hit.valid) return
                    // Ctrl drag inserts (shifts frames), plain drag overwrites.
                    root.sheet.moveSelection(hit.level, hit.row,
                                             (mouse.modifiers & Qt.ControlModifier) !== 0)
                }
            }
        }

        // Row-number header, virtualised with the same window and scrolled with
        // the sheet: it must never overlap the cells either.
        Rectangle {
            id: rowHeaderStrip
            anchors {
                left: parent.left
                top: levelHeaderStrip.bottom
                bottom: parent.bottom
            }
            width: root.headerWidth
            color: "#1c1c1e"
            clip: true

            Column {
                id: rowHeader
                width: root.headerWidth
                anchors {
                    left: parent.left
                    top: parent.top
                    topMargin: root.firstRow * root.rowHeight - flick.contentY
                }
                Repeater {
                    model: root.rowData
                    delegate: Rectangle {
                        id: rowDelegate
                        required property var modelData
                        width: root.headerWidth
                        height: root.rowHeight
                        color: rowDelegate.modelData.onPlayhead ? "#3a3216" : "#1c1c1e"
                        Label {
                            anchors.centerIn: parent
                            color: rowDelegate.modelData.onionDistance !== 0
                                   ? "#8a8a94" : "#cfcfd4"
                            font.pixelSize: 12
                            text: rowDelegate.modelData.number
                        }
                    }
                }
            }
        }
    }

    Timer {
        id: noticeTimer
        interval: 2500
        onTriggered: root.notice = ""
    }

    //! Confirmations are shown where the artist is looking, next to the sheet.
    Label {
        objectName: "sheetNotice"
        anchors {
            right: parent.right
            bottom: errorBannerArea.top
            margins: 10
        }
        visible: root.notice.length > 0
        text: root.notice
        color: "#cfe3b8"
        font.pixelSize: 12
    }

    //! Rejected operations are reported, never swallowed (docs 17 §6).
    Rectangle {
        id: errorBannerArea
        objectName: "errorBannerArea"
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: errorBanner.text.length > 0 ? 24 : 0
        color: "#4a1c18"
        visible: height > 0 && root.sheet !== null
        Label {
            id: errorBanner
            objectName: "errorBanner"
            anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
            color: "#ffb4a8"
            font.pixelSize: 12
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }
    }
}
