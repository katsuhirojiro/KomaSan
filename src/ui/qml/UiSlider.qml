// Koma-San — the one slider.
//
// A 2 px groove, the travelled part in clay, a small light handle with a hairline.
// Qt's default Slider is a pale pill on a pale track, which is the same defect the
// buttons had: it looks like a form on the web, not like an instrument.
import QtQuick
import QtQuick.Controls

Slider {
    id: slider

    implicitHeight: 22
    implicitWidth: 180
    focusPolicy: Qt.NoFocus

    background: Rectangle {
        x: slider.leftPadding
        y: slider.topPadding + slider.availableHeight / 2 - height / 2
        width: slider.availableWidth
        height: 2
        color: "#3E3E3E"

        Rectangle {
            width: Math.max(0, slider.visualPosition * parent.width)
            height: parent.height
            color: slider.enabled ? "#B0533A" : "#6B6862"
        }
    }

    handle: Rectangle {
        x: slider.leftPadding + slider.visualPosition * (slider.availableWidth - width)
        y: slider.topPadding + slider.availableHeight / 2 - height / 2
        width: 10
        height: 18
        radius: 2
        color: slider.pressed ? "#F5F3EC" : (slider.enabled ? "#EFEDE7" : "#8B8882")
        border.width: 1
        border.color: "#8F4330"
    }
}
