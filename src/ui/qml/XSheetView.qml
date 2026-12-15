// Koma-San — the X-sheet: a virtualised, touch-first grid (docs/design/02 and 03).
//
// Three things this file is careful about, because the audit found all three broken:
//
//   1. *Scrolling.* Every pointer can drag the sheet. A tap selects a cell; a drag
//      scrolls; a long-press starts a range or grabs a hold's edge. The previous
//      version put a `MouseArea` with `preventStealing` over a `Flickable`, so the
//      body could not be dragged at all and the sheet only moved when the playhead
//      did.
//   2. *Incremental rendering.* Rows are `ListView` delegates, not one `Canvas`
//      repainting the whole viewport on every step. Only rows that appear, or whose
//      bound data changes, are rendered; scrolling reuses what is already there.
//      (Measured before/after in docs/design/08-implementation-log.md.)
//   3. *Two doors, one operation.* Dragging a hold's edge and the compact
//      "Extend exposure" menu both call `SheetController.extendTo`, which refuses
//      to overwrite an occupied frame (decision D-3).
//
// The engine, the controller and the document are unchanged by this view: it asks
// for a window of rows and cells and draws them.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    color: "#141416"

    // --- geometry (all in pixels; the theme supplies these in the shell) ----
    //! Standard is the drawing-first default: tall enough for a paper preview in
    //! every cell, short enough that exposures are still read as timing.
    property int rowHeight: 56
    property int levelWidth: 190
    property int headerWidth: 56
    //! Width of the frame column inside each cell: the exposure number and the
    //! hold's braid live here, the paper lives to the right of it.
    property int numberColumn: 34
    property int onionBefore: 2
    property int onionAfter: 1

    property var sheet: null
    property var bridge: null

    property int firstRow: 0
    property int firstLevel: 0
    property int visibleRows: Math.max(1, Math.ceil(flick.height / rowHeight))
    property int visibleLevels: Math.max(1, Math.floor((width - headerWidth) / levelWidth))
    //! Rows rendered beyond the viewport, so a short drag does not show a gap.
    property int rowMargin: 4

    //! Per-row caches. A row delegate reads *its own* row and nothing else, so a
    //! scroll only costs the rows that entered the window: the previous design
    //! rebuilt a bucket table for the whole window and every delegate's Repeater
    //! re-created its cells with it, which is what a three-row scroll step paid for.
    property var rowCellCache: ({})
    property var rowStateCache: ({})
    //! Bumped when the level window changes: cached cell arrays hold specific levels.
    property int levelRevision: 0
    //! Bumped whenever `rowCellCache` is rebuilt wholesale (an edit, an undo, a
    //! density change). The row delegates read it through `cellModelFor()`.
    property int rowCacheTick: 0
    //! Instrumentation for sheet_perf_test: how many per-row queries and how many
    //! cell items have been created since the last reset.
    property int cellsFetched: 0
    //! Queries made while a binding was being evaluated. Counting them inline wrote
    //! to a property of `root` *inside* the Repeater's `model` binding, which Qt
    //! reports — correctly — as a binding loop, and a row whose model binding has been
    //! broken never shows its cells. The rows therefore queue, and the count is
    //! settled on the next turn of the event loop, outside any binding.
    property var pendingFetches: []
    //! Emitted when every row must ask for its cells again. The rows fill their
    //! Repeater *imperatively* from this signal: a binding whose evaluation writes
    //! anything on the view (a cache, a counter) is reported as a binding loop, and a
    //! row whose model binding has been broken silently shows no cells at all.
    signal rowNeedsRefill()
    property int cellItemsCreated: 0
    //! The frame the playhead is on. Kept as its own property so moving the playhead
    //! repaints two rows instead of rebuilding the window's model.
    property int playheadRow: 0
    property var assignable: []
    property int revisionCount: 0
    property var selectionInfo: ({ row: 0, level: 0, width: 1, height: 1 })
    //! The hold under the selection, so every frame that exposes the *same* drawing
    //! can say so. Read through the controller, which reads the engine: the view
    //! keeps no second copy of the exposure.
    readonly property var selectedHold: {
        root.revisionCount;
        root.selectionInfo;
        if (!root.sheet) return ({ valid: false, drawing: 0 });
        return root.sheet.holdAt(root.selectionInfo.row, root.selectionInfo.level);
    }
    //! Drawing the selection stands for; 0 when it stands for a blank cell.
    readonly property int identityDrawing: selectedHold && selectedHold.valid
                                          ? Number(selectedHold.drawing) || 0 : 0
    property string notice: ""
    //! 0 compact (number + a print of the drawing), 1 standard (paper preview),
    //! 2 preview (a large paper card). Derived from the row height, never stored
    //! twice: the button changes the height and the density follows.
    readonly property int density: rowHeight >= 88 ? 2 : rowHeight >= 46 ? 1 : 0

    //! Playhead-follow diagnostics: view_test prints them when the window fails
    //! to track the playhead, so the numbers explain the failure.
    property int followCount: 0
    property int followRowsInView: 0
    property int followLastFirstRow: -1
    property int followTargetRow: -1

    // --- pointer accounting (view_test reads these to explain a failed drag) --
    //! What the last press reported. Shift-extend is decided at press time, so when
    //! it does not extend, this is the number that says whether the modifier ever
    //! arrived.
    property int lastPressModifiers: 0
    property int pressCount: 0
    property int moveCount: 0
    property int releaseCount: 0
    property bool dragActive: false

    // --- hold dragging (D-3) ------------------------------------------------
    property bool edgeDragging: false
    property int dragLevel: -1
    property int dragRowBegin: -1
    property int dragRowEnd: -1

    signal noticeRequested(string text)

    function showNotice(text) {
        root.notice = text;
        noticeTimer.restart();
    }

    // ---------------------------------------------------------- data window
    //! The levels the window holds: one column of margin on each side.
    function windowLevelRange() {
        const levelStart = Math.max(0, root.firstLevel - 1);
        const levelCount = root.sheet
                ? Math.min(root.sheet.levelCount - levelStart, root.visibleLevels + 2) : 0;
        return { start: levelStart, count: Math.max(0, levelCount) };
    }

    //! One row's cells, fetched at most once per (row, level window). A delegate
    //! calls this for its own index, so scrolling pays for the rows that entered.
    function cellsForRow(row) {
        if (!root.sheet || row < 0 || row >= root.sheet.rowCount)
            return [];
        const cached = root.rowCellCache[row];
        if (cached !== undefined)
            return cached;
        const levels = windowLevelRange();
        const cells = levels.count > 0
                ? root.sheet.cells(row, 1, levels.start, levels.count,
                                   root.onionBefore, root.onionAfter)
                : [];
        root.rowCellCache[row] = cells;
        root.pendingFetches.push(row);
        Qt.callLater(root.settleFetchCount);
        return cells;
    }

    //! Re-lay the grid out from scratch — used when the sheet is opened over the
    //! canvas. A ListView inside a panel that was closed while it existed has laid
    //! nothing out since it was re-shown, and a sheet that reopens empty is worse than
    //! one that never opened: the timing looks like it was lost.
    function relayout() {
        if (!root.sheet) return;
        root.refreshAll();
        flick.forceLayout();
        root.rowNeedsRefill();
    }

    function settleFetchCount() {
        if (!root.pendingFetches || root.pendingFetches.length === 0) return;
        root.cellsFetched += root.pendingFetches.length;
        root.pendingFetches.length = 0;
    }

    //! The model for one row's Repeater. A function call, not an inline binding that
    //! reads `rowCellCache`: a binding that both reads and writes the cache is a
    //! binding loop, and Qt says so on every sheet.
    function cellModelFor(row) {
        root.rowCacheTick;
        return root.cellsForRow(row);
    }

    //! One row's state (frame number, whether it holds a drawing).
    function rowState(row) {
        if (!root.sheet || row < 0 || row >= root.sheet.rowCount)
            return { row: row, number: row + 1, hasDrawing: false, onPlayhead: false,
                     onionDistance: 0 };
        const cached = root.rowStateCache[row];
        if (cached !== undefined)
            return cached;
        const rows = root.sheet.rows(row, 1, 0, 0);
        const state = rows.length > 0 ? rows[0] : { row: row, number: row + 1, hasDrawing: false };
        root.rowStateCache[row] = state;
        return state;
    }

    //! Drop rows that left the window (plus the margin). The cache stays bounded by
    //! the window, so a long session cannot grow it without limit.
    function pruneRowCaches() {
        const low = root.firstRow - root.rowMargin - 1;
        const high = root.firstRow + root.visibleRows + root.rowMargin + 1;
        for (const key in root.rowCellCache) {
            const row = +key;
            if (row < low || row > high) {
                delete root.rowCellCache[key];
                root.rowCacheTick++;
            }
        }
        for (const key in root.rowStateCache) {
            const row = +key;
            if (row < low || row > high) delete root.rowStateCache[key];
        }
    }

    //! A structural change (an edit, an undo, a new document): every row's data may
    //! be different, so the caches go and the delegates are told to re-read.
    function refreshAll() {
        if (!root.sheet)
            return;
        root.rowCellCache = ({});
        root.rowCacheTick++;
        root.rowStateCache = ({});
        root.playheadRow = root.sheet.frame;
        root.assignable = root.sheet.drawingChoices();
        root.revisionCount++;
        const selection = root.sheet.selection();
        if (selection)
            root.selectionInfo = selection;
        root.rowNeedsRefill();
    }

    function rowInfo(row) { return rowState(row); }

    function cellInfo(row, level) {
        const cells = cellsForRow(row);
        for (let i = 0; i < cells.length; ++i)
            if (cells[i] && cells[i].level === level) return cells[i];
        return null;
    }

    function levelAtX(x) {
        return Math.max(0, Math.floor((x + flick.contentX) / root.levelWidth));
    }

    //! Is this cell inside the current block selection? A drag that starts inside
    //! it moves the cells; anywhere else the drag scrolls the sheet.
    function cellInSelection(row, level) {
        if (!root.sheet) return false;
        const sel = root.sheet.selection();
        return row >= sel.row && row < sel.row + sel.height
            && level >= sel.level && level < sel.level + sel.width;
    }

    //! Shift+press: extend the block to the pressed cell (anchor stays put).
    function extendSelectionAt(row, level) {
        if (root.sheet) root.sheet.extendSelection(row, level);
    }

    function updateViewport() {
        const firstVisibleRow = Math.floor(flick.contentY / root.rowHeight);
        const firstVisibleLevel = Math.floor(flick.contentX / root.levelWidth);
        let rowChanged = false;
        let levelChanged = false;
        if (firstVisibleRow !== root.firstRow) { root.firstRow = firstVisibleRow; rowChanged = true; }
        if (firstVisibleLevel !== root.firstLevel) { root.firstLevel = firstVisibleLevel; levelChanged = true; }
        if ((rowChanged || levelChanged) && root.sheet) {
            root.sheet.setViewport(root.firstRow, root.visibleRows, root.firstLevel,
                                   root.visibleLevels, root.rowHeight, root.levelWidth,
                                   root.headerWidth);
            // A scroll is not an edit. Rows that stayed in the window keep their
            // cells; the ones that entered fetch their own. Nothing is rebuilt.
            if (levelChanged) {
                root.rowCellCache = ({});
                root.levelRevision++;
                root.rowNeedsRefill();
            }
            root.pruneRowCaches();
        }
    }

    function followPlayhead() {
        if (!root.sheet)
            return;
        root.followCount++;
        const frame = root.sheet.frame;
        const rowsInView = Math.max(1, Math.ceil(flick.height / root.rowHeight));
        root.followRowsInView = rowsInView;
        const top = root.firstRow;
        if (frame >= top && frame < top + rowsInView)
            return;
        // Centre the frame but never scroll past the last full window: the
        // playhead has to stay visible at the end of the sheet too.
        const lastFirstRow = Math.min(Math.max(0, root.sheet.rowCount - rowsInView),
                                      Math.max(0, Math.floor((flick.contentHeight - flick.height) / root.rowHeight)));
        root.followLastFirstRow = lastFirstRow;
        const targetRow = Math.min(Math.max(0, frame - Math.floor(rowsInView / 2)), lastFirstRow);
        root.followTargetRow = targetRow;
        flick.contentY = targetRow * root.rowHeight;
    }

    function scrollBy(rows) {
        const max = Math.max(0, (root.sheet ? root.sheet.rowCount : 0) - root.visibleRows);
        const target = Math.max(0, Math.min(max, root.firstRow + rows));
        flick.contentY = target * root.rowHeight;
    }

    // ------------------------------------------------------------ selection
    function selectAt(row, x) {
        if (!root.sheet)
            return;
        root.sheet.selectCell(row, levelAtX(x));
    }

    function beginEdgeDrag(row, level) {
        const hold = root.sheet ? root.sheet.holdAt(row, level) : null;
        root.dragLevel = level;
        root.dragRowBegin = row;
        root.dragRowEnd = hold && hold.valid ? hold.lastRow : row;
        root.edgeDragging = true;
    }

    function updateEdgeDrag(row) {
        root.dragRowEnd = Math.max(root.dragRowBegin, row);
        edgeHint.visible = true;
        edgeHint.text = qsTr("hold to frame %1 — release to apply").arg(root.dragRowEnd + 1);
    }

    function finishEdgeDrag() {
        edgeHint.visible = false;
        if (!root.edgeDragging || !root.sheet) {
            root.edgeDragging = false;
            return;
        }
        const level = root.dragLevel;
        const row = root.dragRowBegin;
        const end = root.dragRowEnd;
        root.edgeDragging = false;
        root.dragLevel = -1;
        root.dragRowBegin = -1;
        root.dragRowEnd = -1;
        if (end <= row)
            return;
        // One operation behind two doors: this is the drag door (D-3/D-7 of 03).
        if (!root.sheet.extendTo(level, row, end))
            root.showNotice(root.sheet.lastError);
        else
            root.showNotice(qsTr("Hold extended to frame %1").arg(end + 1));
        refreshAll();
    }

    function cancelEdgeDrag() {
        edgeHint.visible = false;
        root.edgeDragging = false;
        root.dragLevel = -1;
        root.dragRowBegin = -1;
        root.dragRowEnd = -1;
    }

    // -------------------------------------------------------------- signals
    Connections {
        target: root.sheet
        function onChanged(span) { root.refreshAll(); }
        function onDocumentChanged() { root.revisionCount++; root.refreshAll(); }
        // Moving the playhead is a repaint of two rows, not a rebuild: set the row,
        // and let the window scroll only if the playhead left it.
        function onFrameChanged(frame) { root.playheadRow = frame; root.followPlayhead(); }
        function onScrollToRow(row) { flick.contentY = Math.max(0, row - 2) * root.rowHeight; }
        function onSelectionChanged() {
            if (root.sheet) root.selectionInfo = root.sheet.selection();
        }
        function onErrorOccurred(message) { root.showNotice(message); }
    }

    Component.onCompleted: {
        if (root.sheet) {
            root.sheet.setViewport(root.firstRow, root.visibleRows, root.firstLevel,
                                   root.visibleLevels, root.rowHeight, root.levelWidth,
                                   root.headerWidth);
            root.refreshAll();
            root.followPlayhead();
        }
    }

    onWidthChanged: refreshAll()
    // A window that is resized (rotation, keyboard, panel) shows a different number
    // of rows: the window model must be re-queried, not just re-laid out.
    onVisibleRowsChanged: refreshAll()
    onVisibleLevelsChanged: refreshAll()
    onRowHeightChanged: refreshAll()
    onHeightChanged: refreshAll()

    Timer {
        id: noticeTimer
        interval: 3500
        onTriggered: root.notice = ""
    }

    // ======================================================= compact toolbar
    Rectangle {
        id: toolbar
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 44
        color: "#1C1C1C"

        // The left-hand tools live in a horizontally flickable strip: on a phone in
        // portrait the row is wider than the window, and a clipped button is a button
        // that cannot be pressed (docs/design/00 §A.3).
        Flickable {
            id: toolsScroll
            anchors { left: parent.left; right: toolsRight.left; top: parent.top; bottom: parent.bottom }
            contentWidth: Math.max(width, toolsLeft.implicitWidth + 16)
            contentHeight: height
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            clip: true

            Row {
                id: toolsLeft
                anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
                spacing: 6

            UiButton {
                objectName: "sheetUndoButton"
                text: qsTr("Undo")
                enabled: root.sheet && root.sheet.canUndo
                onClicked: root.sheet.undo()
            }
            UiButton {
                objectName: "sheetRedoButton"
                text: qsTr("Redo")
                enabled: root.sheet && root.sheet.canRedo
                onClicked: root.sheet.redo()
            }
            UiButton {
                objectName: "insertFramesButton"
                text: qsTr("Insert")
                onClicked: root.sheet.insertFrames(root.selectionInfo.level,
                                                   root.selectionInfo.row, 1)
            }
            UiButton {
                objectName: "removeFramesButton"
                text: qsTr("Remove")
                onClicked: root.sheet.removeFrames(root.selectionInfo.level,
                                                   root.selectionInfo.row, 1)
            }
            UiButton {
                objectName: "copyCellsButton"
                text: qsTr("Copy")
                onClicked: root.sheet.copySelection()
            }
            UiButton {
                objectName: "eraseCellsButton"
                text: qsTr("Erase")
                onClicked: root.sheet.eraseSelection()
            }
            // Column management: the sheet has always had one column per level in
            // the model and no way to add one from the interface (docs 23 Part B).
            UiButton {
                objectName: "addColumnButton"
                text: qsTr("+ Column")
                height: 44
                width: Math.max(96, implicitWidth)
                onClicked: root.sheet.addLevel("")
            }
            UiButton {
                objectName: "removeColumnButton"
                text: qsTr("\u2212 Column")
                height: 44
                width: Math.max(96, implicitWidth)
                onClicked: root.sheet.removeLevel(root.selectionInfo.level)
            }
            }
        }

        Row {
            id: toolsRight
            anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            spacing: 8
            Label {
                objectName: "sheetFrameLabel"
                color: "#d0d0d0"
                text: root.sheet ? qsTr("Frame %1 / %2").arg(root.sheet.frame + 1)
                                                    .arg(root.sheet.rowCount) : ""
            }
            UiButton {
                objectName: "sheetPrevFrameButton"
                text: "\u25C0"
                onClicked: root.sheet.stepFrame(-1)
            }
            UiButton {
                objectName: "sheetNextFrameButton"
                text: "\u25B6"
                onClicked: root.sheet.stepFrame(1)
            }
            // Three densities, named for what they show: the timing alone, the
            // paper previews, or the previews large enough to check a drawing in.
            UiButton {
                objectName: "densityButton"
                text: root.density === 0 ? qsTr("Compact")
                    : root.density === 1 ? qsTr("Preview") : qsTr("Large")
                onClicked: {
                    const next = (root.density + 1) % 3;
                    root.rowHeight = next === 0 ? 32 : next === 1 ? 56 : 96;
                    root.levelWidth = next === 0 ? 170 : next === 1 ? 190 : 240;
                    root.updateViewport();
                    root.refreshAll();
                }
            }
        }
    }

    // ================================================ drawing action strip
    Rectangle {
        id: drawingBar
        anchors { left: parent.left; right: parent.right; top: toolbar.bottom }
        height: 40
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
            UiButton {
                objectName: "previousDrawingButton"
                text: "\u25C0 Drawing"
                onClicked: root.sheet.selectPreviousDrawing()
            }
            UiButton {
                objectName: "nextDrawingButton"
                text: qsTr("Drawing \u25B6")
                onClicked: root.sheet.selectNextDrawing()
            }
            UiButton {
                objectName: "copyDrawingButton"
                text: qsTr("Copy drawing")
                onClicked: {
                    const number = root.sheet.copySelectedDrawing();
                    if (number > 0) root.showNotice(qsTr("Drawing copied as %1").arg(number));
                }
            }
            UiField {
                id: renumberField
                objectName: "renumberField"
                width: 64
                height: 30
                anchors.verticalCenter: parent.verticalCenter
                placeholderText: qsTr("No.")
                inputMethodHints: Qt.ImhDigitsOnly
            }
            UiButton {
                objectName: "renumberDrawingButton"
                text: qsTr("Renumber")
                onClicked: root.sheet.renumberSelectedDrawing(parseInt(renumberField.text))
            }
            UiButton {
                objectName: "extendExposureButton"
                text: qsTr("Hold +1")
                onClicked: {
                    if (!root.sheet) return;
                    const cell = root.sheet.holdAt(root.selectionInfo.row,
                                                   root.selectionInfo.level);
                    if (!cell.valid) { root.showNotice(qsTr("Select a drawn cell first")); return; }
                    if (!root.sheet.extendExposure(root.selectionInfo.level,
                                                   root.selectionInfo.row, 1))
                        root.showNotice(root.sheet.lastError);
                    else
                        root.showNotice(qsTr("Drawing %1 held for %2 frames")
                                        .arg(cell.number).arg(cell.runLength + 1));
                }
            }
            Label {
                objectName: "selectedDrawingLabel"
                anchors.verticalCenter: parent.verticalCenter
                color: "#9aa0aa"
                text: root.bridge && root.bridge.selectedDrawingLabel.length > 0
                      ? qsTr("Selected: %1").arg(root.bridge.selectedDrawingLabel) : ""
            }
        }

        Row {
            anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
            spacing: 6
            UiCombo {
                objectName: "assignDrawingCombo"
                id: assignDrawingCombo
                width: 120
                height: 30
                anchors.verticalCenter: parent.verticalCenter
                model: root.assignable
                textRole: "label"
                valueRole: "number"
                enabled: root.sheet !== null && count > 0
            }
            UiButton {
                objectName: "assignDrawingButton"
                text: qsTr("Assign")
                enabled: root.sheet !== null && assignDrawingCombo.count > 0
                onClicked: {
                    const number = assignDrawingCombo.currentValue;
                    if (number === undefined || number === null) return;
                    if (root.sheet.assignSelectedDrawing(number))
                        root.showNotice(qsTr("Drawing %1 assigned").arg(number));
                }
            }
            UiButton {
                objectName: "openArtworkButton"
                text: qsTr("Open artwork")
                enabled: root.bridge !== null && root.bridge.canOpenArtwork
                onClicked: if (root.bridge) root.bridge.openSelectedArtwork()
            }
        }
    }

    // ================================================================ header
    Rectangle {
        id: levelHeaderStrip
        anchors { left: parent.left; right: parent.right; top: drawingBar.bottom }
        height: 28
        color: "#1C1C1C"
        clip: true

        Item {
            id: levelHeaderInner
            x: root.headerWidth - flick.contentX
            height: parent.height
            width: root.sheet ? root.sheet.levelCount * root.levelWidth : 0

            Row {
                Repeater {
                    model: root.sheet ? root.sheet.levelNames : []
                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        width: root.levelWidth
                        height: 28
                        color: index === root.selectionInfo.level ? "#2b3a4d" : "#1C1C1C"
                        Label {
                            anchors.centerIn: parent
                            color: "#C4C1BA"
                            font.pixelSize: 12
                            text: modelData
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.sheet.selectLevel(index)
                        }
                    }
                }
            }
        }
    }

    // ================================================================= grid
    ListView {
        id: flick
        objectName: "flick"
        anchors {
            left: parent.left
            right: parent.right
            top: levelHeaderStrip.bottom
            bottom: parent.bottom
            leftMargin: root.headerWidth
        }
        clip: true
        model: root.sheet ? root.sheet.rowCount : 0
        boundsBehavior: Flickable.StopAtBounds
        // Both axes scroll and the content is larger than the view on both, so the
        // default (auto) direction already allows both. Naming a direction here
        // asked for an enum value this Qt no longer knows, which the log reported as
        // "Unable to assign [undefined] to FlickableDirection" on every sheet.
        //! Rows are as wide as the sheet, so horizontal scrolling is the ListView's
        //! own and needs no second scroll container.
        contentWidth: root.sheet ? root.sheet.levelCount * root.levelWidth : 0
        // One row of margin, not eight: the delegate is a full row of cells and the
        // item budget is what view_test measures (576 000 cells must stay a window).
        cacheBuffer: root.rowHeight
        pressDelay: 0
        onContentYChanged: root.updateViewport()
        onContentXChanged: root.updateViewport()
        onMovementEnded: root.updateViewport()

        // The pointer surface lives in the *content* item, not floating over the
        // viewport and not inside a delegate. The Flickable can still steal a drag
        // (so the sheet scrolls), a click is never lost to a recycled delegate, and
        // content coordinates make row/column arithmetic trivial.
        MouseArea {
            id: sheetPointer
            objectName: "sheetPointer"
            width: Math.max(1, flick.contentWidth)
            height: Math.max(1, flick.contentHeight)
            acceptedButtons: Qt.LeftButton | Qt.RightButton

            property int pressRow: -1
            property int pressLevel: -1
            property real pressX: 0
            property real pressY: 0

            function rowAt(y) { return Math.floor(y / root.rowHeight) }
            function levelAt(x) { return Math.floor(x / root.levelWidth) }

            onPressed: function(mouse) {
                root.pressCount++;
                root.lastPressModifiers = mouse.modifiers;
                pressRow = rowAt(mouse.y);
                pressLevel = levelAt(mouse.x);
                pressX = mouse.x;
                pressY = mouse.y;
                // Shift extends the block *now*, not on release: a range is a
                // decision about where the finger landed, and waiting for the
                // release would make it depend on the click being delivered.
                if ((mouse.modifiers & Qt.ShiftModifier) && root.sheet) {
                    root.extendSelectionAt(pressRow, pressLevel);
                    preventStealing = true;
                    return;
                }
                // A press inside the selection is a move gesture: it must not
                // scroll the sheet out from under the finger. A press anywhere
                // else leaves the drag to the Flickable, and selects on release.
                preventStealing = mouse.button === Qt.LeftButton
                                  && root.cellInSelection(pressRow, pressLevel);
            }
            onClicked: function(mouse) {
                if (mouse.modifiers & Qt.ShiftModifier) return;  // done at press
                if (root.sheet) root.sheet.selectCell(rowAt(mouse.y), levelAt(mouse.x));
            }
            onDoubleClicked: function(mouse) {
                if (root.bridge) root.bridge.openSelectedArtwork();
            }
            onPressAndHold: function(mouse) {
                // The hold door: from here the gesture is ours, not a scroll.
                preventStealing = true;
                root.beginEdgeDrag(rowAt(mouse.y), levelAt(mouse.x));
                root.updateEdgeDrag(rowAt(mouse.y));
                root.showNotice(qsTr("Drag to the last frame of the hold, then release"));
            }
            onPositionChanged: function(mouse) {
                if (root.edgeDragging) {
                    root.updateEdgeDrag(rowAt(mouse.y));
                    return;
                }
                if (pressRow < 0) return;
                root.moveCount++;
                const far = Math.abs(mouse.x - pressX) > 12 || Math.abs(mouse.y - pressY) > 12;
                if (far && !root.dragActive) root.dragActive = true;
            }
            onReleased: function(mouse) {
                root.releaseCount++;
                preventStealing = false;
                if (root.edgeDragging) { root.finishEdgeDrag(); return; }
                if (root.dragActive) {
                    root.dragActive = false;
                    const row = rowAt(mouse.y);
                    const level = levelAt(mouse.x);
                    if (row >= 0 && root.sheet
                            && !root.sheet.moveSelection(level, row,
                                   (mouse.modifiers & Qt.ControlModifier) !== 0))
                        root.showNotice(root.sheet.lastError);
                }
                pressRow = -1;
            }
            onCanceled: {
                preventStealing = false;
                if (root.edgeDragging) root.cancelEdgeDrag();
                root.dragActive = false;
                pressRow = -1;
            }
        }

        delegate: Rectangle {
            id: rowItem
            required property int index
            width: Math.max(flick.width, flick.contentWidth)
            height: root.rowHeight

            // Bound to `revisionCount` and to this delegate's own index: a scroll
            // that does not change either costs this row nothing.
            readonly property var info: { root.revisionCount; return root.rowState(index) }
            readonly property bool onPlayhead: index === root.playheadRow
            readonly property bool hasDrawing: info ? info.hasDrawing : false
            //! Onion tint, computed from the playhead rather than stored in the
            //! model: the playhead moves every frame and the model must not.
            readonly property int onionDistance: index - root.playheadRow

            color: onPlayhead ? "#33291C"
                 : (onionDistance < 0 && onionDistance >= -root.onionBefore) ? "#20262B"
                 : (onionDistance > 0 && onionDistance <= root.onionAfter) ? "#2B2020"
                 : "#1C1C1C"

            // One cell per level that the window actually fetched. Cells are drawn
            // at their absolute x, so horizontal scrolling needs no re-layout.
            Repeater {
                // The row asks for its own cells (cached), so a scroll step creates
                // items only for the rows that entered the window. The model is set
                // by `refill()` rather than by a binding: filling the cache inside a
                // binding is a binding loop, and Qt then stops evaluating it.
                id: cellRepeater
                model: []
                function refill() {
                    const cells = root.cellsForRow(index);
                    cellRepeater.model = cells ? cells : [];
                }
                Component.onCompleted: refill()
                Connections {
                    target: root
                    function onRowNeedsRefill() { cellRepeater.refill(); }
                }
                delegate: Item {
                    id: cellItem
                    Component.onCompleted: root.cellItemsCreated++
                    required property var modelData
                    readonly property var cell: modelData

                    // --- what this cell is, in the sheet's own vocabulary --------
                    //! A cell that exposes a drawing: it has paper and a preview.
                    readonly property bool exposed: cell.state === "drawn"
                                                    || cell.state === "held"
                                                    || cell.state === "missing"
                    //! A frame of a hold: the same drawing, not a new one.
                    readonly property bool heldFrame: cell.state === "held"
                    readonly property bool missing: cell.state === "missing"
                    //! Part of a multi-frame exposure: the braid runs down it.
                    readonly property bool inRun: cell.runLength > 1
                    readonly property bool runStart: cell.runStart === index
                    //! Every frame that exposes the drawing currently selected — the
                    //! selection's relationship to the artwork.
                    readonly property bool sameArtwork: root.identityDrawing !== 0
                            && cell.drawing === root.identityDrawing
                            && cell.level === root.selectionInfo.level
                    readonly property bool selected: cell.level === root.selectionInfo.level
                            && index >= root.selectionInfo.row
                            && index < root.selectionInfo.row + root.selectionInfo.height

                    x: cell.level * root.levelWidth
                    width: root.levelWidth
                    height: root.rowHeight
                    visible: cell.level >= root.firstLevel - 1 &&
                             cell.level <= root.firstLevel + root.visibleLevels + 1

                    // --- the cell frame -----------------------------------------
                    Rectangle {
                        anchors { fill: parent; margins: 1 }
                        color: "transparent"
                        border.width: cellItem.selected ? 2 : 1
                        border.color: cellItem.selected ? "#C4654A"
                                    : cellItem.sameArtwork ? "#8F4330"
                                    : "#2E2E2E"
                    }

                    // --- the braid: a hold, across its whole duration -----------
                    // One hairline down the left of the number column, unbroken
                    // between the frames of a hold, with a tick where it begins. It
                    // is what says "one drawing, held" without repeating the number
                    // on every frame.
                    Rectangle {
                        objectName: "cellHoldBraid"
                        visible: cellItem.inRun && root.density > 0
                        x: root.numberColumn - 3
                        y: 0
                        width: 1.5
                        height: parent.height
                        color: cellItem.sameArtwork ? "#C4654A" : "#6B6862"
                    }
                    Rectangle {
                        visible: cellItem.inRun && cellItem.runStart && root.density > 0
                        x: root.numberColumn - 7
                        y: parent.height / 2 - 3
                        width: 9
                        height: 1.5
                        color: cellItem.sameArtwork ? "#C4654A" : "#6B6862"
                    }

                    // --- the paper: the drawing, at the exposure it belongs to --
                    // A drawn cell is a piece of paper in the grid. A held frame is
                    // the *same* piece of paper, quieter: same preview, same
                    // identity, one layer down. A blank cell has no paper at all,
                    // which is why an empty frame is unmistakable.
                    Rectangle {
                        id: paper
                        objectName: "cellPaper"
                        visible: cellItem.exposed && root.density > 0
                        x: root.numberColumn + 1
                        y: 3
                        width: Math.max(12, parent.width - x - 8)
                        height: parent.height - 6
                        color: cellItem.missing ? "#E7D9D2" : "#F5F3EC"
                        border.width: 1
                        border.color: cellItem.sameArtwork ? "#C4654A" : "#CFCBC0"
                        opacity: cellItem.heldFrame ? 0.78 : 1
                    }

                    // The preview is the actual artwork: the page the canvas draws
                    // on, rendered by the core thumbnail cache and served under a
                    // revision-keyed URL. A blank cell builds no image item at all.
                    Loader {
                        active: cellItem.exposed && cellItem.cell.thumb !== "" && root.density > 0
                        anchors.fill: paper
                        anchors.margins: 3
                        sourceComponent: Image {
                            objectName: "cellThumb"
                            source: cellItem.cell.thumb
                            cache: true
                            asynchronous: true
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                            // A held frame is the same drawing: the preview stays,
                            // the contrast drops, and the braid carries the timing.
                            opacity: cellItem.heldFrame ? 0.7 : 1
                        }
                    }

                    // Compact density: no paper, a small print of the drawing, so
                    // scrolling a long sheet still shows which drawing is where.
                    Loader {
                        active: cellItem.exposed && cellItem.cell.thumb !== ""
                                && root.density === 0
                        x: root.numberColumn
                        anchors.verticalCenter: parent.verticalCenter
                        width: 26
                        height: Math.max(10, root.rowHeight - 10)
                        sourceComponent: Image {
                            objectName: "cellThumbCompact"
                            source: cellItem.cell.thumb
                            cache: true
                            asynchronous: true
                            fillMode: Image.PreserveAspectFit
                            smooth: false
                            opacity: cellItem.heldFrame ? 0.55 : 0.95
                        }
                    }

                    // The drawing number: on the exposure's first frame at full ink,
                    // on the frames of its hold quietly, nowhere on a blank. The
                    // number *is* the drawing's identity in the column.
                    Label {
                        objectName: "cellNumber"
                        width: root.numberColumn - 6
                        anchors.verticalCenter: parent.verticalCenter
                        horizontalAlignment: Text.AlignHCenter
                        color: cellItem.missing ? "#C4796B"
                             : cellItem.selected ? "#E0B7A8"
                             : cellItem.heldFrame ? "#7A766E"
                             : index === root.playheadRow ? "#D9C48F" : "#C4C1BA"
                        font.family: "Inter"
                        font.pixelSize: root.density === 0 ? 13 : 12
                        font.weight: cellItem.runStart || cellItem.selected
                                     ? Font.DemiBold : Font.Normal
                        text: cell.number
                    }
                }
            }
        }
    }

    // Row numbers, scrolled with the grid and never overlapping the cells.
    Item {
        id: rowHeaderStrip
        anchors {
            left: parent.left
            top: levelHeaderStrip.bottom
            bottom: parent.bottom
        }
        width: root.headerWidth
        clip: true

        Item {
            id: rowHeaderInner
            width: root.headerWidth
            y: -flick.contentY
            height: flick.contentHeight

            // One item per row in view plus the margin. The items are created once
            // and only their `y` and text change as the sheet scrolls: the row
            // numbers are the frame indices, which the view already knows.
            Repeater {
                model: root.visibleRows + root.rowMargin * 2 + 2
                delegate: Rectangle {
                    required property int index
                    readonly property int row: root.firstRow - root.rowMargin + index
                    y: row * root.rowHeight
                    width: root.headerWidth
                    height: root.rowHeight
                    visible: row >= 0 && row < (root.sheet ? root.sheet.rowCount : 0)
                    color: row === root.playheadRow ? "#3a3216" : "#1C1C1C"
                    Label {
                        anchors.centerIn: parent
                        color: row !== root.playheadRow ? "#C4C1BA" : "#E0B7A8"
                        font.pixelSize: 12
                        text: row + 1
                    }
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            onClicked: function(mouse) {
                root.selectAt(Math.floor((mouse.y + flick.contentY) / root.rowHeight),
                              root.selectionInfo.level * root.levelWidth + 1);
            }
        }
    }

    // A drag in progress says what releasing will do, where the hand is looking.
    Label {
        id: edgeHint
        visible: false
        anchors { horizontalCenter: parent.horizontalCenter; top: levelHeaderStrip.bottom }
        topPadding: 6
        color: "#E0B7A8"
        font.pixelSize: 12
        text: ""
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

    Rectangle {
        id: errorBannerArea
        objectName: "errorBannerArea"
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: errorBannerLabel.text.length > 0 ? 24 : 0
        visible: height > 0
        color: "#3a1f24"

        Label {
            id: errorBannerLabel
            objectName: "errorBanner"
            anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            color: "#f0c0c6"
            font.pixelSize: 12
            text: root.sheet ? root.sheet.lastError : ""
        }
    }
}
