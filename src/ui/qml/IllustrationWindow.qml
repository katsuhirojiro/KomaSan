// Koma-San — illustration canvas workspace.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One window, one canvas, one layer panel. Drawing goes straight into the shared
// document through CanvasController; the canvas item renders the visible tiles
// and nothing else.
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

                Slider {
                    objectName: "sizeSlider"
                    Layout.preferredWidth: 140
                    from: 0.5
                    to: 64
                    value: root.controller ? root.controller.brushSize : 6
                    onMoved: root.controller.brushSize = value
                }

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

                Item { Layout.fillWidth: true }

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

                CanvasItem {
                    objectName: "canvasItem"
                    anchors.fill: parent
                    controller: root.controller
                }

                MouseArea {
                    id: inputArea
                    objectName: "inputArea"
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton
                    propagateComposedEvents: false
                    // Pointer capture, explicit: once the press started a stroke,
                    // every move belongs to it until the release. Testing
                    // `mouse.buttons` instead loses moves from devices and test
                    // harnesses that do not report the button on every event.
                    property bool drawing: false

                    onPressed: (mouse) => {
                        drawing = root.controller.beginStroke(mouse.x, mouse.y, 1.0);
                        mouse.accepted = true;
                    }
                    onPositionChanged: (mouse) => {
                        if (drawing)
                            root.controller.continueStroke(mouse.x, mouse.y, 1.0);
                    }
                    onReleased: (mouse) => {
                        if (drawing)
                            root.controller.endStroke();
                        drawing = false;
                        mouse.accepted = true;
                    }
                }

                // Page border, drawn from the same camera the tiles use.
                Rectangle {
                    color: "transparent"
                    border.width: 1
                    border.color: "#3a4150"
                    visible: false
                }
            }

            // --- layer panel ---------------------------------------------
            LayerPanel {
                objectName: "layerPanel"
                Layout.preferredWidth: 280
                Layout.fillHeight: true
                controller: root.controller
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
