// Koma-San — a labelled field.
//
// The label is 11 px, above the field, in the secondary ink: a field is read by its
// label first and its value second, and neither of them is the largest text on the
// screen. The field itself is 32 px with a 4 px radius and one hairline.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
import QtQuick
import QtQuick.Controls
import "../../Theme.js" as Theme

Column {
    id: control
    objectName: "komaField"
    spacing: Theme.space4

    property string label: ""
    property string suffix: ""
    property bool invalid: false
    property alias text: field.text
    property alias input: field

    signal accepted()

    Text {
        text: control.label
        visible: control.label.length > 0
        font.family: Theme.fontFamily
        font.pixelSize: Theme.metaSize
        font.weight: Font.Medium
        font.letterSpacing: Theme.trackingMeta
        color: Theme.ink500
    }

    TextField {
        id: field
        width: parent.width
        height: Theme.controlHeight
        leftPadding: Theme.space8
        rightPadding: control.suffix.length > 0 ? Theme.space32 : Theme.space8
        verticalAlignment: TextInput.AlignVCenter
        color: Theme.ink100
        selectionColor: Theme.accent
        selectedTextColor: Theme.window
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        onAccepted: control.accepted()

        background: Rectangle {
            radius: Theme.radiusControl
            color: Theme.control
            border.width: 1
            border.color: control.invalid ? Theme.danger
                        : field.activeFocus ? Theme.accent : Theme.hairline
        }

        Text {
            anchors.right: parent.right
            anchors.rightMargin: Theme.space8
            anchors.verticalCenter: parent.verticalCenter
            text: control.suffix
            visible: control.suffix.length > 0
            font.family: Theme.fontFamily
            font.pixelSize: Theme.metaSize
            color: Theme.ink500
        }
    }
}
