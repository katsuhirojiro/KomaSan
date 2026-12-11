// Koma-San — the button.
//
// One shape, four meanings. It is a rectangle with a 4 px radius and a hairline,
// not a capsule: a capsule at this size is a pill, and a row of pills is the
// interface this redesign exists to remove. The primary fill is the accent and it
// carries dark graphite text, because white on this accent measures 2.51:1.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
import QtQuick
import QtQuick.Controls
import "../../Theme.js" as Theme

AbstractButton {
    id: control
    objectName: "komaButton"

    // "default" | "primary" | "danger" | "quiet"
    property string kind: "default"
    // A glyph in front of the text, at the icon size the rest of the product uses.
    property string glyph: ""

    hoverEnabled: true
    padding: 0
    implicitHeight: Theme.controlHeight
    implicitWidth: Math.max(Theme.touchTarget, content.implicitWidth + Theme.space16 * 2)

    readonly property string state: !enabled ? "disabled"
                                         : checked ? "selected"
                                         : down ? "pressed"
                                         : hovered ? "hover" : "rest"

    background: Rectangle {
        radius: Theme.radiusControl
        color: {
            if (control.kind === "primary") return control.down ? Theme.accentDeep : Theme.accent
            if (control.kind === "danger") return control.down ? Theme.controlActive
                                            : control.hovered ? Theme.controlHover : Theme.control
            if (control.kind === "quiet") return control.hovered || control.down ? Theme.controlHover
                                                                                  : "transparent"
            return Theme.surface(control.state)
        }
        border.width: control.kind === "quiet" || control.kind === "primary" ? 0 : 1
        border.color: control.kind === "danger" ? Theme.danger : Theme.hairline
        opacity: control.enabled ? 1.0 : 0.6
    }

    contentItem: Item {
        implicitWidth: content.implicitWidth
        implicitHeight: content.implicitHeight

        Row {
        id: content
        spacing: Theme.space6
        anchors.centerIn: parent
        Text {
            visible: control.glyph.length > 0
            text: control.glyph
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            color: control.kind === "primary" ? Theme.window
                 : control.kind === "danger" ? Theme.danger
                 : control.checked ? Theme.accentText : Theme.ink300
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            text: control.text
            visible: control.text.length > 0
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.weight: Font.Medium
            color: control.kind === "primary" ? Theme.window
                 : !control.enabled ? Theme.ink700
                 : control.kind === "danger" ? Theme.danger
                 : control.checked ? Theme.accentText : Theme.ink100
            anchors.verticalCenter: parent.verticalCenter
        }
        }
    }
}
