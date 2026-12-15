// Koma-San — the icon button.
//
// The visual is a 20 px glyph at one stroke weight; the target is 40 px, because a
// finger is 9 mm wide and a 20 px icon is not. No fill at rest, a wash when active,
// a hairline only when the button is part of a group that needs an edge.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
import QtQuick
import QtQuick.Controls
import "../../Theme.js" as Theme

AbstractButton {
    id: control
    objectName: "komaIconButton"

    property string glyph: ""
    //! Active means "this is the current tool / the open panel", not "pressed".
    property bool active: false
    property bool edged: false
    property color glyphColor: active ? Theme.accentText : Theme.ink300

    hoverEnabled: true
    padding: 0
    implicitWidth: Theme.touchTarget
    implicitHeight: Theme.touchTarget

    background: Rectangle {
        radius: Theme.radiusControl
        color: control.active ? Theme.accentWash
             : control.down ? Theme.controlActive
             : control.hovered ? Theme.controlHover : "transparent"
        border.width: control.edged ? 1 : 0
        border.color: Theme.hairline
        opacity: control.enabled ? 1.0 : 0.5
    }

    contentItem: Item {
        implicitWidth: Theme.touchTarget
        implicitHeight: Theme.touchTarget

        Text {
            text: control.glyph
            font.family: Theme.fontFamily
            font.pixelSize: Theme.iconSize
            color: control.glyphColor
            anchors.centerIn: parent
        }
    }
}
