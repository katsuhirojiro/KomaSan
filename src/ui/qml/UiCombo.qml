// Koma-San — the one drop-down: a dark field with the value and a quiet caret.
import QtQuick
import QtQuick.Controls

ComboBox {
    id: combo
    implicitHeight: 32
    implicitWidth: 180
    leftPadding: 10
    rightPadding: 26
    font.pixelSize: 13
    focusPolicy: Qt.NoFocus

    contentItem: Text {
        leftPadding: 0
        text: combo.displayText
        font: combo.font
        color: combo.enabled ? "#EFEDE7" : "#6B6862"
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        text: "\u25BE"
        color: "#8B8882"
        font.pixelSize: 11
        x: combo.width - 18
        y: (combo.height - height) / 2
    }

    background: Rectangle {
        radius: 2
        color: "#1A1A1A"
        border.width: 1
        border.color: combo.activeFocus ? "#8F4330" : "#3E3E3E"
    }

    delegate: ItemDelegate {
        id: row
        width: combo.width
        height: 30
        leftPadding: 10
        font.pixelSize: 13
        contentItem: Text {
            text: row.text
            font: row.font
            color: row.highlighted ? "#F5F3EC" : "#C4C1BA"
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            color: row.highlighted ? "#3A2A24" : "transparent"
        }
    }

    popup: Popup {
        y: combo.height + 2
        width: combo.width
        implicitHeight: contentItem.implicitHeight + 8
        padding: 4
        background: Rectangle {
            color: "#1C1C1C"
            radius: 2
            border.width: 1
            border.color: "#3E3E3E"
        }
        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: combo.popup.visible ? combo.delegateModel : null
            currentIndex: combo.highlightedIndex
        }
    }
}
