// Koma-San — the brush selection menu.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Opened by pressing the active tool on the rail, or the brush name at the top of
// the drawing interface. Every row is built from `CanvasController::brushCatalog()`
// — the same table the rasteriser reads — so a name in this list cannot describe a
// brush the pipeline does not have, and the swatch is drawn from that brush's own
// radius, alpha, hardness and grain rather than invented.
//
// Deliberately not a node editor: name, category, the mark it makes, and which one
// is in hand. Deeper configuration stays in Brush Studio.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: menu
    objectName: "brushMenu"

    property var controller: null
    property var catalog: []

    signal brushChosen(int index)

    modal: false
    focus: true
    padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    // Landscape tablet: eight rows plus header stay inside the window.
    width: Math.min(420, (parent ? parent.width : 420) - 24)
    height: Math.min(header.height + list.contentHeight + 4, parent ? parent.height - 80 : 560)

    function reload() {
        catalog = controller ? controller.brushCatalog() : [];
        list.currentIndex = controller ? controller.brushIndex : 0;
    }

    onOpened: reload()

    background: Rectangle {
        color: "#181b21"
        border.color: "#333a45"
        radius: 10
    }

    contentItem: ColumnLayout {
        spacing: 0

        Rectangle {
            id: header
            Layout.fillWidth: true
            height: 44
            color: "#101318"
            radius: 10

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 10
                Label {
                    objectName: "brushMenuTitle"
                    text: qsTr("Brushes")
                    color: "#e6eaf2"
                    font.bold: true
                    font.pixelSize: 15
                    Layout.fillWidth: true
                }
                Label {
                    text: menu.controller ? menu.controller.toolName : ""
                    color: "#9fb8dd"
                    font.pixelSize: 12
                }
            }
        }

        ListView {
            id: list
            objectName: "brushMenuList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: menu.catalog
            boundsBehavior: Flickable.StopAtBounds

            delegate: Item {
                id: row
                width: list.width
                height: 58

                readonly property bool current: menu.controller
                                                 && menu.controller.brushIndex === index

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: 4
                    radius: 8
                    color: row.current ? "#243044" : (hover.hovered ? "#1d222a" : "transparent")
                    border.color: row.current ? "#4d7bd0" : "transparent"
                }

                HoverHandler { id: hover }

                // The mark this brush makes, at its own radius, alpha and hardness.
                Item {
                    id: swatch
                    width: 40
                    height: 40
                    anchors.left: parent.left
                    anchors.leftMargin: 14
                    anchors.verticalCenter: parent.verticalCenter

                    Rectangle {
                        anchors.centerIn: parent
                        width: Math.min(36, 8 + modelData.size * 0.9)
                        height: width
                        radius: width / 2
                        color: modelData.eraser ? "#20242b" : "#dfe6f2"
                        opacity: modelData.eraser ? 1 : Math.max(0.15, modelData.opacity)
                        border.color: modelData.eraser ? "#8a93a3" : "transparent"
                        border.width: modelData.eraser ? 1 : 0
                    }
                    // Grain and a hard edge are visible as a rim, not as a number.
                    Rectangle {
                        anchors.centerIn: parent
                        width: 36
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.width: Math.max(0, 3 * (1 - modelData.hardness))
                        border.color: "#ffffff"
                        opacity: modelData.eraser ? 0 : 0.10 * modelData.grain
                    }
                }

                Column {
                    anchors.left: swatch.right
                    anchors.leftMargin: 12
                    anchors.right: values.left
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2

                    Label {
                        objectName: "brushName" + index
                        text: modelData.name
                        color: "#e6eaf2"
                        font.pixelSize: 14
                        font.bold: row.current
                        elide: Text.ElideRight
                        width: parent.width
                    }
                    Label {
                        text: qsTr("%1 · %2").arg(modelData.category)
                                             .arg(modelData.vector ? qsTr("vector strokes")
                                                                       : qsTr("raster"))
                        color: "#8d96a6"
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        width: parent.width
                    }
                }

                Column {
                    id: values
                    anchors.right: parent.right
                    anchors.rightMargin: 16
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Label {
                        text: qsTr("%1 px").arg(Math.round(modelData.size * 10) / 10)
                        color: "#a9b4c6"
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignRight
                        width: 56
                    }
                    Label {
                        text: qsTr("%1%").arg(Math.round(modelData.opacity * 100))
                        color: "#a9b4c6"
                        font.pixelSize: 11
                        horizontalAlignment: Text.AlignRight
                        width: 56
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    objectName: "brushItem" + index
                    onClicked: {
                        menu.brushChosen(index);
                        menu.close();
                    }
                }
            }
        }
    }
}
