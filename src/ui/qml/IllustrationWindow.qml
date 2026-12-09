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
    color: "#14161a"

    function errorText(text) {
        statusLabel.text = text;
        statusTimer.restart();
    }

    Connections {
        target: root.controller
        function onErrorOccurred(message) { root.errorText(message); }
    }

    Timer {
        id: statusTimer
        interval: 4000
        onTriggered: statusLabel.text = ""
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // --- toolbar -----------------------------------------------------
        Rectangle {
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

        // --- page bar ----------------------------------------------------
        Rectangle {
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
    }
}
