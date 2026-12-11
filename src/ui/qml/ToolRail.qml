// Koma-San — the drawing tool rail and the two direct-manipulation dials.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Layout follows the artist's reference: a narrow scrollable column of tools on the
// edge of the drawing surface, and beside it — shorter, vertically centred — two
// circular controls, opacity above size. Press either one, hold, and move the
// finger up or down: the value changes continuously and shows its number while it
// moves. There is no plus/minus pair and no settings dialog in the way.
//
// Two rules this file exists to keep:
//  * the rail never covers the canvas and never forwards an event to it, so
//    adjusting size cannot leave a mark on the drawing;
//  * the tools are the real ones. A brush button selects the brush the rasteriser
//    will use, and a brush that draws vector strokes also puts the canvas into the
//    vector pen mode, so the selected tool and the produced mark cannot disagree.
import QtQuick
import QtQuick.Controls

Item {
    id: rail
    objectName: "toolRail"

    property var controller: null
    //! Mirrors the window's handedness setting; the parent layout flips this item,
    //! and the value is only used to keep the value bubble inside the window.
    property bool leftHanded: false

    //! Text of the floating readout ("Size 12.5 px", "Opacity 64%").
    property string readout: ""
    property bool readoutVisible: false

    implicitWidth: 120

    // --- the tools ---------------------------------------------------------
    readonly property var catalog: controller ? controller.brushCatalog() : []
    readonly property int brushCount: catalog.length

    //! Buttons that exist right now. A repeater's delegates are the evidence that the
    //! rail offers the tools; counting them from the delegates themselves is the only
    //! statement that stays true if a delegate never arrives.
    property int brushButtons: 0
    property int modeButtons: 0

    //! Hand the repeaters their sizes. A repeater that is handed its model *once*,
    //! while the editor is still wiring the controller in, keeps the size it was born
    //! with — the built application showed eight brushes in the catalogue and an empty
    //! column, so the size is now pushed whenever the catalogue or the controller
    //! changes, not left to a binding.
    function syncModels() {
        brushRepeater.model = catalog.length;
        modeRepeater.model = controller ? controller.toolModeNames.length : 0;
    }
    onCatalogChanged: syncModels()
    onControllerChanged: syncModels()
    Component.onCompleted: syncModels()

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
        objectName: ""
        property int iconKind: 0
        property bool active: false
        property string caption: ""
        signal activated()

        width: 52
        height: caption.length > 0 ? 52 : 52

        Rectangle {
            anchors.fill: parent
            radius: 10
            color: button.active ? "#2b3445" : "transparent"
            border.width: button.active ? 1.5 : 0
            border.color: "#6f9bdc"
        }
        // The accent bar repeats the selection at the rail's inner edge, where the
        // eye already is while drawing.
        Rectangle {
            visible: button.active
            width: 3
            height: 24
            radius: 2
            color: "#7fb0ff"
            anchors.left: parent.left
            anchors.leftMargin: -6
            anchors.verticalCenter: parent.verticalCenter
        }
        ToolIcon {
            anchors.centerIn: parent
            width: 28
            height: 28
            kind: button.iconKind
            ink: button.active ? "#eaf1ff" : "#c3ccda"
        }
        MouseArea {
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
                // An integer model, handed over by syncModels(): one delegate per
                // catalogue entry, indexed into the catalogue.
                model: 0
                delegate: RailButton {
                    // The button names itself when it arrives. A name built by a
                    // binding that reads the repeater's index was empty in the built
                    // application (eight delegates, no names); the counter cannot be
                    // undefined, and delegates complete in model order.
                    Component.onCompleted: {
                        objectName = "railBrush" + rail.brushButtons;
                        rail.brushButtons++;
                    }
                    Component.onDestruction: rail.brushButtons--
                    iconKind: rail.iconFor(rail.catalog[index].name)
                    active: rail.controller && rail.controller.brushIndex === index
                    onActivated: {
                        // Pressing the tool already in hand opens its menu (that is
                        // how a brush is chosen); pressing another one selects it.
                        if (rail.controller && rail.controller.brushIndex === index) {
                            rail.openBrushMenu();
                        } else {
                            rail.selectBrush(index);
                        }
                    }
                }
            }

            // A hairline between "what draws" and "how it draws".
            Rectangle {
                width: 34
                height: 1
                color: "#333a45"
                anchors.horizontalCenter: parent.horizontalCenter
            }

            Repeater {
                id: modeRepeater
                model: 0
                delegate: RailButton {
                    Component.onCompleted: {
                        objectName = "railMode" + rail.modeButtons;
                        rail.modeButtons++;
                    }
                    Component.onDestruction: rail.modeButtons--
                    iconKind: 8 + index      // freehand, line, curve, select
                    active: rail.controller && rail.controller.toolMode === index
                    onActivated: if (rail.controller) rail.controller.toolMode = index
                }
            }
        }
    }

    // --- size and opacity, held and dragged --------------------------------
    component Dial: Item {
        id: dial
        objectName: "dial"
        property string kind: "size"          // "size" | "opacity"
        property var controller: null
        property bool held: false
        property real holdStartY: 0
        property real holdStartValue: 0

        width: 56
        height: 84

        readonly property real value: kind === "size"
                                      ? (controller ? controller.toolSize : 6)
                                      : (controller ? controller.toolOpacity : 1)

        Rectangle {
            anchors.fill: parent
            radius: 12
            color: dial.held ? "#232a35" : "#1b1f26"
            border.width: dial.held ? 1.5 : 1
            border.color: dial.held ? "#7fb0ff" : "#2c333d"
        }

        // The mark itself: a round tip at the current size, or a mass at the
        // current opacity. The number is in the bubble; this is what it looks like.
        Rectangle {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -10
            width: dial.kind === "size"
                   ? Math.max(6, Math.min(38, 4 + dial.value * 0.9))
                   : 34
            height: width
            radius: width / 2
            color: "#e8eefb"
            opacity: dial.kind === "size" ? 0.92 : Math.max(0.06, dial.value)
            border.color: "#8fa2bd"
            border.width: 1
        }

        Label {
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 6
            anchors.horizontalCenter: parent.horizontalCenter
            text: dial.kind === "size"
                  ? Math.round(dial.value * 10) / 10 + " px"
                  : Math.round(dial.value * 100) + "%"
            color: "#aab6c8"
            font.pixelSize: 11
        }

        Label {
            anchors.top: parent.top
            anchors.topMargin: 5
            anchors.horizontalCenter: parent.horizontalCenter
            text: dial.kind === "size" ? qsTr("SIZE") : qsTr("OPACITY")
            color: "#6f7b8c"
            font.pixelSize: 8
            font.letterSpacing: 1
        }

        MouseArea {
            id: area
            anchors.fill: parent
            objectName: dial.kind === "size" ? "sizeDialArea" : "opacityDialArea"
            preventStealing: true

            function apply(dy) {
                if (!dial.controller) return;
                if (dial.kind === "size") {
                    // 60 px of travel doubles the radius: slow enough near the
                    // small end to place a 1 px line, fast enough to cross the range.
                    const next = Math.min(128, Math.max(0.5,
                                     dial.holdStartValue * Math.pow(2, dy / 60)));
                    dial.controller.toolSize = Math.round(next * 4) / 4;
                } else {
                    const next = Math.min(1, Math.max(0,
                                     dial.holdStartValue + dy / 180));
                    dial.controller.toolOpacity = Math.round(next * 100) / 100;
                }
                rail.readout = dial.kind === "size"
                             ? qsTr("Size %1 px").arg(Math.round(dial.controller.toolSize * 10) / 10)
                             : qsTr("Opacity %1%").arg(Math.round(dial.controller.toolOpacity * 100));
                rail.readoutVisible = true;
            }

            onPressed: (mouse) => {
                if (!dial.controller) return;
                dial.held = true;
                dial.holdStartY = mouse.y;
                dial.holdStartValue = dial.kind === "size" ? dial.controller.toolSize
                                                           : dial.controller.toolOpacity;
                rail.readout = dial.kind === "size"
                             ? qsTr("Size %1 px").arg(Math.round(dial.holdStartValue * 10) / 10)
                             : qsTr("Opacity %1%").arg(Math.round(dial.holdStartValue * 100));
                rail.readoutVisible = true;
                readoutTimer.stop();
            }
            onPositionChanged: (mouse) => {
                if (!dial.held) return;
                area.apply(dial.holdStartY - mouse.y);   // up is more
            }
            onReleased: {
                dial.held = false;
                readoutTimer.restart();
            }
            onCanceled: {
                dial.held = false;
                rail.readoutVisible = false;
            }
        }
    }

    Column {
        anchors.left: tools.right
        anchors.leftMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        spacing: 10

        Dial {
            objectName: "opacityDial"
            kind: "opacity"
            controller: rail.controller
        }
        Dial {
            objectName: "sizeDial"
            kind: "size"
            controller: rail.controller
        }
    }

    Timer {
        id: readoutTimer
        interval: 1400
        onTriggered: rail.readoutVisible = false
    }

    BrushMenu {
        id: brushMenu
        objectName: "toolRailBrushMenu"
        controller: rail.controller
        onBrushChosen: (index) => rail.selectBrush(index)
    }
}
