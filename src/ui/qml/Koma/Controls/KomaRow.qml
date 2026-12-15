// Koma-San — a list row.
//
// 40 px, one line of primary text, one line of secondary detail, the selected row
// marked by the accent wash and a 2 px accent edge on the left. No rounded cards in
// a list: a list is a list.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
import QtQuick
import "../../Theme.js" as Theme

Rectangle {
    id: control
    objectName: "komaRow"

    property string text: ""
    property string detail: ""
    property bool selected: false
    property string glyph: ""

    signal clicked()

    implicitHeight: Theme.listRowHeight
    implicitWidth: 200
    radius: Theme.radiusSwatch
    color: selected ? Theme.accentWash
         : area.containsMouse ? Theme.controlHover : "transparent"

    Rectangle {
        width: 2
        height: parent.height - Theme.space8
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.accent
        visible: control.selected
        radius: 1
    }

    Text {
        id: glyphText
        anchors.left: parent.left
        anchors.leftMargin: Theme.space8
        anchors.verticalCenter: parent.verticalCenter
        text: control.glyph
        visible: control.glyph.length > 0
        font.family: Theme.fontFamily
        font.pixelSize: Theme.labelSize
        color: Theme.ink500
    }

    Text {
        id: main
        anchors.left: glyphText.visible ? glyphText.right : parent.left
        anchors.leftMargin: glyphText.visible ? Theme.space8 : Theme.space12
        anchors.right: parent.right
        anchors.rightMargin: Theme.space8
        anchors.verticalCenter: parent.verticalCenter
        text: control.text
        elide: Text.ElideMiddle
        font.family: Theme.fontFamily
        font.pixelSize: Theme.bodySize
        font.weight: control.selected ? Font.Medium : Font.Normal
        color: control.selected ? Theme.accentText : Theme.ink100
    }

    Text {
        anchors.right: parent.right
        anchors.rightMargin: Theme.space8
        anchors.verticalCenter: parent.verticalCenter
        text: control.detail
        visible: control.detail.length > 0
        font.family: Theme.fontFamily
        font.pixelSize: Theme.metaSize
        color: Theme.ink500
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        onClicked: control.clicked()
    }
}
