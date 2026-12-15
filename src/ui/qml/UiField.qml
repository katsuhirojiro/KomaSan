// Koma-San — the one text field.
//
// A dark inset: #1A1A1A, one hairline, 2 px radius, 13 px ink. The approved form
// reads as a column of these with their labels above, not as white boxes.
import QtQuick
import QtQuick.Controls

TextField {
    id: field
    implicitHeight: 32
    leftPadding: 10
    rightPadding: 10
    topPadding: 0
    bottomPadding: 0
    focusPolicy: Qt.StrongFocus
    font.pixelSize: 13
    color: "#EFEDE7"
    placeholderTextColor: "#6B6862"
    selectionColor: "#8F4330"
    selectedTextColor: "#F5F3EC"
    selectByMouse: true

    background: Rectangle {
        radius: 2
        color: field.enabled ? "#1A1A1A" : "#181818"
        border.width: 1
        border.color: field.activeFocus ? "#8F4330" : "#3E3E3E"
    }
}
