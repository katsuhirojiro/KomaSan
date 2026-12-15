// Koma-San — a segmented switch.
//
// Two to four exclusive choices, in one row, in one frame, with the chosen segment
// marked by the accent wash rather than by a second accent colour. This replaces the
// rows of competing pill buttons: one frame reads as one decision.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
import QtQuick
import "../../Theme.js" as Theme

Item {
    id: control
    objectName: "komaSegmented"

    property var model: []
    property int currentIndex: 0
    visible: model.length > 0

    signal activated(int index)

    implicitHeight: Theme.controlHeight
    implicitWidth: Math.max(120, row.implicitWidth + Theme.space4)

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusControl
        color: Theme.chrome
        border.width: 1
        border.color: Theme.hairline
    }

    Row {
        id: row
        anchors.fill: parent
        anchors.margins: 2
        spacing: 0

        Repeater {
            model: control.model
            delegate: Rectangle {
                required property int index
                required property var modelData

                width: Math.max(Theme.touchTarget, (row.width) / Math.max(1, control.model.length))
                height: row.height
                radius: Theme.radiusSwatch
                color: control.currentIndex === index ? Theme.accentWash
                     : mouse.containsMouse ? Theme.controlHover : "transparent"

                Text {
                    anchors.centerIn: parent
                    text: modelData
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.labelSize
                    font.weight: control.currentIndex === index ? Font.Medium : Font.Normal
                    color: control.currentIndex === index ? Theme.accentText : Theme.ink300
                }

                MouseArea {
                    id: mouse
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: control.activated(index)
                }
            }
        }
    }
}
