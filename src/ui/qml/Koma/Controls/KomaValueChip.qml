// Koma-San — a value chip.
//
// The size, the opacity and the brush name, as three quiet chips: a small label, a
// number in the primary ink, no fill until touched. This is what replaces a floating
// brush HUD - the number is always in reach, and it never covers the artwork.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
import QtQuick
import "../../Theme.js" as Theme

Rectangle {
    id: control
    objectName: "komaValueChip"

    property string caption: ""
    property string value: ""
    property bool active: false

    signal tapped()

    implicitWidth: content.implicitWidth + Theme.space16
    implicitHeight: Theme.controlHeightCompact
    radius: Theme.radiusControl
    color: area.containsMouse || active ? Theme.controlHover : "transparent"
    border.width: 0

    Row {
        id: content
        anchors.centerIn: parent
        spacing: Theme.space6

        Text {
            text: control.caption
            visible: control.caption.length > 0
            font.family: Theme.fontFamily
            font.pixelSize: Theme.metaSize
            font.weight: Font.Medium
            font.letterSpacing: Theme.trackingMeta
            color: Theme.ink500
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            text: control.value
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.weight: Font.Medium
            color: control.active ? Theme.accentText : Theme.ink100
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onClicked: control.tapped()
    }
}
