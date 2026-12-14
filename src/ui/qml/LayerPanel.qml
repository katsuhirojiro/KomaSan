// Koma-San — layer panel.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The panel is a *view*: every row reads its state from the document through
// LayerListModel, and every control calls into CanvasController, which pushes
// exactly one undo entry. Deleting, hiding or reordering a layer in another way
// is therefore impossible from here.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: panel
    property var controller: null
    color: "#20232a"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Label {
                text: qsTr("Layers")
                color: "#e6e6e6"
                font.bold: true
                Layout.fillWidth: true
            }
            Label {
                text: controller ? qsTr("Page %1/%2").arg(controller.pageIndex + 1)
                                                    .arg(controller.pageCount) : ""
                color: "#9aa0a6"
            }
        }

        ListView {
            id: layerList
            objectName: "layerList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            model: controller ? controller.layerModel : null
            clip: true
            spacing: 4

            delegate: Rectangle {
                id: row
                required property int index
                required property string layerName
                required property bool layerVisible
                required property bool layerLocked
                required property real layerOpacity
                required property bool layerActive
                required property int layerKind

                // 0 raster, 1 vector, 2 template — doc::LayerKind.
                readonly property bool isVector: layerKind === 1
                readonly property bool isTemplate: layerKind === 2

                width: layerList.width
                height: 64
                radius: 4
                color: layerActive ? "#31394a" : "#262a33"
                border.width: layerActive ? 2 : 1
                border.color: layerActive ? "#5b8ee0" : "#333844"

                MouseArea {
                    anchors.fill: parent
                    onClicked: controller.selectLayerRow(row.index)
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 2

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        UiField {
                            id: nameField
                            objectName: "layerNameField"
                            Layout.fillWidth: true
                            text: row.layerName
                            color: "#e6e6e6"
                            background: Rectangle { color: "transparent" }
                            onEditingFinished: controller.renameLayerRow(row.index, text)
                        }

                        UiButton {
                            objectName: "visibleToggle"
                            width: 26
                            height: 26
                            text: row.layerVisible ? "V" : "-"
                            onClicked: controller.setLayerVisible(row.index, !row.layerVisible)
                        }
                        UiButton {
                            objectName: "lockToggle"
                            width: 26
                            height: 26
                            text: row.layerLocked ? "L" : "U"
                            enabled: !row.isTemplate
                            onClicked: controller.setLayerLocked(row.index, !row.layerLocked)
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Label {
                            text: row.isTemplate ? qsTr("reference")
                                                 : (row.isVector ? qsTr("vector") : qsTr("raster"))
                            color: "#8b929c"
                            font.pixelSize: 11
                        }
                        UiSlider {
                            objectName: "opacitySlider"
                            Layout.fillWidth: true
                            from: 0
                            to: 1
                            value: row.layerOpacity
                            onMoved: controller.setLayerOpacity(row.index, value)
                        }
                    }
                }
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 3
            columnSpacing: 4
            rowSpacing: 4

            UiButton {
                objectName: "addRasterButton"
                text: qsTr("+ Raster")
                Layout.fillWidth: true
                onClicked: controller.addRasterLayer()
            }
            UiButton {
                objectName: "addVectorButton"
                text: qsTr("+ Vector")
                Layout.fillWidth: true
                onClicked: controller.addVectorLayer()
            }
            UiButton {
                objectName: "duplicateLayerButton"
                text: qsTr("Dup")
                Layout.fillWidth: true
                onClicked: controller.duplicateActiveLayer()
            }
            UiButton {
                objectName: "deleteLayerButton"
                text: qsTr("Delete")
                Layout.fillWidth: true
                onClicked: controller.deleteActiveLayer()
            }
            UiButton {
                objectName: "layerUpButton"
                text: qsTr("Up")
                Layout.fillWidth: true
                onClicked: controller.moveLayerRowUp(controller.layerIndex)
            }
            UiButton {
                objectName: "layerDownButton"
                text: qsTr("Down")
                Layout.fillWidth: true
                onClicked: controller.moveLayerRowDown(controller.layerIndex)
            }
        }
    }
}
