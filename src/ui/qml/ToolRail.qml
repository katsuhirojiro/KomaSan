// Koma-San — the drawing tool rail and the two vertical scales beside it.
//
// SPDX-License-Identifier: (Koma-San project license — gate G0, not yet chosen)
//
// The approved layout (docs/design/13-sixth-study.md, 15-new-project.md §the rail):
//
//   ┌────┬──────────┐
//   │ .  │  120 px  │   the number first, at 22 px, because it is the value
//   │ /  │  Size    │   the hand is setting — the label is the caption
//   │ \  │   │      │
//   │ .  │   ▬      │   the track: press anywhere, drag, the value moves
//   │    │   │      │   continuously and the number follows it
//   │    │          │
//   │    │  100 %   │
//   │    │  Opacity │
//   └────┴──────────┘
//
// Rules this file keeps, each of them a thing that was wrong before:
//
//  * The two scales never collapse into rows while the brush panel is open, and
//    they never leave the rail: they are the two values an artist changes most,
//    and a value that is not on screen is a value that is not being adjusted.
//  * The rail is its own surface. A press here is a tool press; it can never
//    start a stroke on the canvas that happens to begin at the edge.
//  * One number, two places: the thumb and the readout are bound to the same
//    value, so a finger that moves the handle has already changed the number.
//  * Press-and-drag is *relative* (a 60 px drag doubles the size, which is what
//    makes a 1 px line placeable); a tap without a drag seeks to the point that
//    was touched. Both end up calling the controller, never a local copy.

import QtQuick
import QtQuick.Controls

Item {
    id: rail
    objectName: "toolRail"

    property var controller: null
    //! The session log, when the application supplied one.
    property var diag: null
    //! Mirrors the window's handedness setting; the parent layout flips this item.
    property bool leftHanded: false

    //! Text of the floating readout ("Size 12.5 px", "Opacity 64%").
    property string readout: ""
    property bool readoutVisible: false

    // 60 px of tools + 80 px of scales: the approved rail, in device-independent
    // pixels, at the same distance from the canvas as the design sheet.
    implicitWidth: 140

    Rectangle {
        anchors.fill: parent
        color: "#1E1E1E"
    }
    Rectangle {
        anchors { right: parent.right; top: parent.top; bottom: parent.bottom }
        width: 1
        color: "#3E3E3E"
    }

    // --- the tools ---------------------------------------------------------
    readonly property var catalog: controller ? controller.brushCatalog() : []
    readonly property int brushCount: catalog.length

    //! Buttons that exist right now. A repeater's delegates are the evidence that
    //! the rail offers the tools; counting them from the delegates themselves is the
    //! only statement that stays true if a delegate never arrives.
    property int brushButtons: 0
    property int modeButtons: 0

    //! Name and draw every tool button the column holds. `onItemAdded` dresses each
    //! button as it arrives — the model is a binding on the catalogue, so the
    //! buttons arrive whenever the engine's catalogue does — and this pass covers
    //! the buttons that were already there when the rail completed.
    function dressAll() {
        for (let i = 0; i < brushRepeater.count; ++i) dressBrush(brushRepeater.itemAt(i), i);
        for (let i = 0; i < modeRepeater.count; ++i) dressMode(modeRepeater.itemAt(i), i);
    }
    Component.onCompleted: dressAll()

    function selectBrush(index) {
        if (!controller || index < 0 || index >= catalog.length) return;
        controller.brushIndex = index;
        // A vector pen brush is the vector pen mode; a raster brush leaves it.
        if (catalog[index].vector) {
            controller.toolMode = 3;
        } else if (controller.toolMode === 3) {
            controller.toolMode = 0;
        }
    }

    //! Name and draw one brush button. Called by the Repeater, which is the only
    //! scope that knows an index. `railBrush2` is the third brush in the catalogue
    //! or nothing at all — never a button named after the wrong brush.
    function dressBrush(item, index) {
        if (!item) return;
        // Put the button in the column myself. A delegate that arrives without a
        // parent is a button nobody can see or press — it is in the rail's model and
        // in nothing else — so the rail is explicit about where its tools live.
        if (item.parent !== toolColumn) item.parent = toolColumn;
        item.objectName = "railBrush" + index;
        item.slot = index;
        if (index >= 0 && index < catalog.length) {
            item.iconKind = iconFor(catalog[index].name);
            item.caption = catalog[index].name;
        }
    }

    //! The same for the four drawing modes below the compass.
    function dressMode(item, index) {
        if (!item) return;
        if (item.parent !== toolColumn) item.parent = toolColumn;
        item.objectName = "railMode" + index;
        item.slot = index;
        item.iconKind = 8 + index;          // freehand, line, curve, select
    }

    //! The tool button at `index`, or null. The rail is the only thing that knows
    //! where its buttons are, so it is what a caller asks.
    function toolButton(index) {
        return brushRepeater.itemAt(index);
    }

    //! The drawing-mode button at `index`.
    function modeButton(index) {
        return modeRepeater.itemAt(index);
    }

    //! A press on a tool: the brush already in hand opens its menu (that is how a
    //! brush is chosen), any other press selects it.
    function pressBrush(index) {
        if (!controller || index < 0) return;
        if (controller.brushIndex === index) {
            openBrushMenu();
        } else {
            selectBrush(index);
        }
    }

    function openBrushMenu() {
        brushMenu.reload();
        brushMenu.open();
    }

    //! Icon kind for a brush index, keyed by the brush's *name* so the glyph
    //! follows the pipeline's table rather than a duplicated index list.
    function iconFor(name) {
        switch (name) {
        case "Pencil": return 0;
        case "Sketch pencil": return 1;
        case "Ink pen": return 2;
        case "Marker": return 3;
        case "Eraser": return 4;
        case "Vector pen": return 5;
        case "Technical pen": return 6;
        case "Shading": return 7;
        default: return 0;
        }
    }

    component RailButton: Item {
        id: button
        // No objectName default here: a binding written inside the component wins
        // over the name the rail gives the button, so the whole column would be
        // nameless to anything looking from outside. The rail names its tools.
        property int iconKind: 0
        property bool active: false
        property string caption: ""
        //! Which entry of the rail's own list this button is. The delegate cannot
        //! read the Repeater's `index` — an inline component is compiled as its own
        //! component and never sees a delegate's context properties — so the rail
        //! hands the number over when the button arrives.
        property int slot: -1
        //! The finger is on this tool right now. A press is state the rail owns, not
        //! something only the mouse area knows.
        readonly property bool pressed: pressArea.pressed
        signal activated()

        width: 44
        height: 44

        Rectangle {
            anchors.fill: parent
            radius: 4
            color: button.active ? "#3A302B" : "transparent"
            border.width: button.active ? 1 : 0
            border.color: "#B0533A"
        }
        // The clay strip repeats the selection at the rail's inner edge, where the
        // eye already is while drawing.
        Rectangle {
            visible: button.active
            width: 3
            height: 26
            radius: 2
            color: "#B0533A"
            anchors.left: parent.left
            anchors.leftMargin: -4
            anchors.verticalCenter: parent.verticalCenter
        }
        ToolIcon {
            anchors.centerIn: parent
            width: 22
            height: 22
            kind: button.iconKind
            ink: button.active ? "#EFEDE7" : "#C4C1BA"
        }
        MouseArea {
            id: pressArea
            anchors.fill: parent
            // The rail is its own surface: a press here is a tool press, never a
            // canvas stroke that happens to start at the edge.
            preventStealing: true
            onClicked: button.activated()
        }
    }

    Flickable {
        id: tools
        objectName: "toolRailScroll"
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 60
        contentWidth: width
        contentHeight: toolColumn.implicitHeight + 12
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: toolColumn
            anchors.top: parent.top
            anchors.topMargin: 6
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 4

            Repeater {
                id: brushRepeater
                // The catalogue *is* the model: a binding, not a push, so a rail
                // built before its controller was wired still grows when the
                // catalogue arrives.
                model: rail.catalog.length
                // The Repeater owns the index, so the Repeater names the button:
                // `onItemAdded` runs in this scope, where index is real.
                onItemAdded: function (index, item) { rail.dressBrush(item, index); }
                delegate: RailButton {
                    Component.onCompleted: rail.brushButtons++
                    Component.onDestruction: rail.brushButtons--
                    active: rail.controller && rail.controller.brushIndex === slot
                    onActivated: rail.pressBrush(slot)
                }
            }

            // A hairline between "what draws" and "how it draws".
            Rectangle {
                width: 30
                height: 1
                color: "#3E3E3E"
                anchors.horizontalCenter: parent.horizontalCenter
            }

            Repeater {
                id: modeRepeater
                model: rail.controller ? rail.controller.toolModeNames.length : 0
                onItemAdded: function (index, item) { rail.dressMode(item, index); }
                delegate: RailButton {
                    Component.onCompleted: rail.modeButtons++
                    Component.onDestruction: rail.modeButtons--
                    active: rail.controller && rail.controller.toolMode === slot
                    onActivated: if (rail.controller) rail.controller.toolMode = slot
                }
            }
        }
    }

    // --- the two vertical scales -------------------------------------------
    //! One vertical scale. `kind` decides what it reads and writes; everything
    //! else is the same control in the same place, twice.
    component Scale: Item {
        id: scale
        objectName: "dial"
        property string kind: "size"          // "size" | "opacity"
        property var controller: null
        property bool held: false
        property real holdStartY: 0
        property real holdStartValue: 0
        property real pressY: 0
        property bool moved: false

        width: 72
        height: 158

        readonly property real value: kind === "size"
                                      ? (controller ? controller.toolSize : 6)
                                      : (controller ? controller.toolOpacity : 1)
        //! 0 at the bottom of the travel, 1 at the top. Size is logarithmic: half
        //! the travel is half the diameter, so the small end stays usable.
        readonly property real fraction: {
            // isFinite first: Math.min/Math.max pass NaN through, and a NaN fraction
            // puts the thumb at a position that is not a position.
            if (!isFinite(value)) return 0;
            return kind === "size"
                ? Math.max(0, Math.min(1, Math.log(Math.max(0.5, value) / 0.5)
                                          / Math.log(128 / 0.5)))
                : Math.max(0, Math.min(1, value));
        }

        // The number first, at reading size.
        Item {
            id: numberBlock
            anchors.top: parent.top
            anchors.topMargin: 0
            width: parent.width
            height: 44

            Label {
                id: numberLabel
                objectName: scale.kind === "size" ? "sizeReadout" : "opacityReadout"
                anchors.left: parent.left
                anchors.top: parent.top
                color: "#EFEDE7"
                font.family: "Inter"
                font.pixelSize: 21
                font.weight: Font.DemiBold
                text: scale.kind === "size"
                      ? (Math.round(scale.value * 10) / 10).toString()
                      : Math.round(scale.value * 100).toString()
            }
            Label {
                anchors.left: numberLabel.right
                anchors.leftMargin: 4
                anchors.baseline: numberLabel.baseline
                color: "#8B8882"
                font.family: "Inter"
                font.pixelSize: 11
                text: scale.kind === "size" ? "px" : "%"
            }
            Label {
                objectName: scale.kind === "size" ? "sizeCaption" : "opacityCaption"
                anchors.left: parent.left
                anchors.top: numberLabel.bottom
                anchors.topMargin: 1
                color: "#8B8882"
                font.family: "Inter"
                font.pixelSize: 11
                text: scale.kind === "size" ? qsTr("Size") : qsTr("Opacity")
            }
        }

        // The track. A hairline, a filled part below the thumb in clay, and a wide
        // enough hit area that a finger does not have to find the 2 px line.
        Item {
            id: trackArea
            anchors.top: numberBlock.bottom
            anchors.topMargin: 8
            anchors.horizontalCenter: parent.horizontalCenter
            width: parent.width
            height: parent.height - numberBlock.height - 8

            readonly property real trackTop: 8
            readonly property real trackBottom: height - 8
            readonly property real travel: Math.max(1, trackBottom - trackTop)

            Rectangle {
                id: groove
                anchors.horizontalCenter: parent.horizontalCenter
                y: trackArea.trackTop
                width: 2
                height: trackArea.travel
                color: "#4C4C4C"
            }
            Rectangle {
                anchors.horizontalCenter: groove.horizontalCenter
                width: 2
                y: trackArea.trackTop + trackArea.travel * (1 - scale.fraction)
                height: trackArea.travel * scale.fraction
                color: "#B0533A"
            }
            Rectangle {
                id: thumb
                objectName: scale.kind === "size" ? "sizeScaleThumb" : "opacityScaleThumb"
                anchors.horizontalCenter: groove.horizontalCenter
                width: 26
                height: 10
                radius: 3
                y: trackArea.trackTop + trackArea.travel * (1 - scale.fraction) - height / 2
                color: scale.held ? "#EFEDE7" : "#C4C1BA"
                border.width: scale.held ? 2 : 0
                border.color: "#B0533A"
            }
            //! A press that lands anywhere in this column is a press on the scale.
            MouseArea {
                id: area
                anchors.fill: parent
                objectName: scale.kind === "size" ? "sizeDialArea" : "opacityDialArea"
                preventStealing: true

                function commit(next) {
                    if (!scale.controller) return;
                    // A value that is not a number is not a size. Refused here as well
                    // as in the controller: the readout must never print NaN, and the
                    // dial must never write one back into the tool.
                    if (!isFinite(next)) return;
                    if (scale.kind === "size") {
                        // 60 px of travel doubles the radius: slow enough near the
                        // small end to place a 1 px line, fast enough to cross the
                        // range in one gesture.
                        const clamped = Math.min(128, Math.max(0.5, next));
                        scale.controller.toolSize = Math.round(clamped * 4) / 4;
                    } else {
                        const clamped = Math.min(1, Math.max(0, next));
                        scale.controller.toolOpacity = Math.round(clamped * 100) / 100;
                    }
                    rail.readout = scale.kind === "size"
                                 ? qsTr("Size %1 px").arg(Math.round(scale.controller.toolSize * 10) / 10)
                                 : qsTr("Opacity %1%").arg(Math.round(scale.controller.toolOpacity * 100));
                    rail.readoutVisible = true;
                }

                //! The value a touch at `y` means: the inverse of `fraction`.
                function valueAt(y) {
                    const t = 1 - Math.max(0, Math.min(1, (y - trackArea.trackTop) / trackArea.travel));
                    if (scale.kind === "size") return 0.5 * Math.pow(128 / 0.5, t);
                    return t;
                }

                onPressed: (mouse) => {
                    if (!scale.controller) return;
                    if (rail.diag)
                        rail.diag.note(scale.kind === "size" ? "dragging the size dial"
                                                             : "dragging the opacity dial");
                    scale.held = true;
                    scale.holdStartY = mouse.y;
                    scale.pressY = mouse.y;
                    scale.moved = false;
                    scale.holdStartValue = scale.kind === "size" ? scale.controller.toolSize
                                                                 : scale.controller.toolOpacity;
                    rail.readout = scale.kind === "size"
                                 ? qsTr("Size %1 px").arg(Math.round(scale.holdStartValue * 10) / 10)
                                 : qsTr("Opacity %1%").arg(Math.round(scale.holdStartValue * 100));
                    rail.readoutVisible = true;
                    readoutTimer.stop();
                }
                onPositionChanged: (mouse) => {
                    if (!scale.held) return;
                    if (Math.abs(mouse.y - scale.pressY) > 4) scale.moved = true;
                    const dy = scale.holdStartY - mouse.y;   // up is more
                    if (scale.kind === "size") {
                        commit(scale.holdStartValue * Math.pow(2, dy / 60));
                    } else {
                        commit(scale.holdStartValue + dy / 180);
                    }
                }
                onReleased: {
                    if (rail.diag) rail.diag.note("the dial was released");
                    // A tap that never dragged seeks to the point it touched.
                    if (scale.held && !scale.moved) commit(valueAt(scale.pressY));
                    scale.held = false;
                    readoutTimer.restart();
                }
                onCanceled: {
                    scale.held = false;
                    rail.readoutVisible = false;
                }
                onDoubleClicked: {
                    // Back to the tool's own default, read from the catalogue the
                    // pipeline publishes — not to a number invented here.
                    if (!scale.controller) return;
                    const entry = rail.catalog[scale.controller.brushIndex];
                    if (!entry) return;
                    if (scale.kind === "size") scale.controller.toolSize = entry.size;
                    else scale.controller.toolOpacity = entry.opacity;
                }
            }
        }
    }

    Column {
        anchors.left: tools.right
        anchors.leftMargin: 0
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6

        // Size above opacity: the approved order, and the order the hand reaches
        // for while drawing.
        Scale {
            objectName: "sizeDial"
            kind: "size"
            controller: rail.controller
        }
        Scale {
            objectName: "opacityDial"
            kind: "opacity"
            controller: rail.controller
        }
    }

    Timer {
        id: readoutTimer
        interval: 1400
        onTriggered: rail.readoutVisible = false
    }

    // The brush in hand, in words, at the foot of the rail: the one place a name is
    // needed while drawing, and one tap from the brush list. (The approved sheet
    // prints it as the family over the brush's name.)
    Item {
        id: brushIdentity
        objectName: "brushIdentity"
        anchors { left: tools.right; right: parent.right; bottom: parent.bottom }
        anchors.bottomMargin: 10
        anchors.leftMargin: 2
        height: 42

        UiButton {
            objectName: "activeBrushLabel"
            anchors.fill: parent
            quiet: true
            compact: true
            text: rail.controller ? rail.controller.toolName : ""
            onClicked: rail.openBrushMenu()
            contentItem: Column {
                spacing: 1
                x: 8
                width: parent ? parent.width - 12 : 60
                Label {
                    text: rail.controller ? rail.controller.toolModeNames[rail.controller.toolMode] : ""
                    color: "#6B6862"
                    font.pixelSize: 10
                    width: parent.width
                    elide: Text.ElideRight
                }
                Label {
                    text: rail.controller ? rail.controller.toolName : ""
                    color: "#C4C1BA"
                    font.pixelSize: 12
                    width: parent.width
                    elide: Text.ElideRight
                }
            }
        }
    }

    BrushMenu {
        id: brushMenu
        objectName: "toolRailBrushMenu"
        controller: rail.controller
        onBrushChosen: (index) => rail.selectBrush(index)
    }
}
