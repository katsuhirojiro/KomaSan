// Koma-San — a value slider with its number.
//
// The number is not a tooltip and not a bubble: it sits in the row above the track,
// to the right of the label, and it updates while the finger is still on the track.
// There is no separate confirm step, because a size or an opacity is a thing you
// look at on the artwork, not a thing you submit.
//
// Dragging anywhere on the track moves the value (tap-to-jump), and the 28 px track
// sits inside a 40 px target so a finger does not have to be precise.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
import QtQuick
import QtQuick.Controls
import "../../Theme.js" as Theme

Item {
    id: control
    objectName: "komaSlider"

    property string label: ""
    property real from: 0
    property real to: 100
    // The track is the value: an alias, not a copy, so a parent that writes `value`
    // and a finger that drags the handle are talking about the same number.
    property alias value: slider.value
    property real stepSize: 0
    property int decimals: 0
    property string unit: ""
    property bool showValue: true
    property color accentColor: Theme.accent

    signal edited(real value)
    signal committed(real value)

    implicitHeight: Theme.space16 + Theme.space4 + Theme.controlHeight

    function display() {
        return value.toFixed(decimals) + (unit.length > 0 ? unit : "")
    }

    Text {
        id: labelText
        text: control.label
        visible: control.label.length > 0
        font.family: Theme.fontFamily
        font.pixelSize: Theme.labelSize
        font.weight: Font.Medium
        color: Theme.ink300
        anchors.left: parent.left
        anchors.top: parent.top
    }

    Text {
        id: valueText
        objectName: "valueText"
        text: control.display()
        visible: control.showValue
        font.family: Theme.fontFamily
        font.pixelSize: Theme.labelSize
        font.weight: Font.Medium
        color: Theme.ink100
        anchors.right: parent.right
        anchors.top: parent.top
    }

    Slider {
        id: slider
        objectName: "track"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: Theme.space16 + Theme.space4
        height: Theme.controlHeight
        from: control.from
        to: control.to
        stepSize: control.stepSize
        live: true
        padding: 0

        onMoved: control.edited(value)
        onPressedChanged: if (!pressed) control.committed(value)

        background: Rectangle {
            x: 0
            y: (slider.availableHeight - height) / 2
            width: slider.availableWidth
            height: 4
            radius: 2
            color: Theme.controlActive

            Rectangle {
                width: slider.visualPosition * parent.width
                height: parent.height
                radius: parent.radius
                color: control.accentColor
            }
        }

        handle: Rectangle {
            x: slider.visualPosition * (slider.availableWidth - width)
            y: (slider.availableHeight - height) / 2
            width: 18
            height: 18
            radius: 9
            color: slider.pressed ? Theme.ink100 : Theme.ink300
            border.width: 1
            border.color: Theme.window
        }
    }
}
