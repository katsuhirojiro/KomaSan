// Koma-San — the one button.
//
// The approved language: a flat rectangle, 2 px radius, one hairline, 13 px text,
// and a *single* clay surface for the primary action on a screen. Nothing is a pill;
// nothing is white. Qt's default Controls style is a rounded, filled, 48 px pill,
// which is what made the shipped window look nothing like the approved design.
import QtQuick
import QtQuick.Controls

Button {
    id: button
    //! The one filled, clay action on a screen ("Create illustration", "Open page 7").
    property bool primary: false
    //! A control that is only text until you press it (menu verbs, brush name).
    property bool quiet: false
    //! A control that stays on (workspace, Layers, Onion, middle of a segmented row).
    property bool selected: false
    //! Destructive verbs ("Delete", "Discard").
    property bool destructive: false
    //! A control that sits on a bar and is therefore shorter than a dialog button.
    property bool compact: false

    implicitHeight: compact ? 30 : 36
    implicitWidth: Math.max(compact ? 44 : 72, contentItem.implicitWidth + (compact ? 20 : 28))
    leftPadding: compact ? 10 : 14
    rightPadding: compact ? 10 : 14
    topPadding: 0
    bottomPadding: 0
    focusPolicy: Qt.NoFocus
    font.pixelSize: compact ? 12.5 : 13

    contentItem: Text {
        text: button.text
        font: button.font
        color: button.enabled
             ? (button.primary ? "#F5F3EC"
                : button.selected ? "#E0B7A8"
                : button.destructive ? "#D9806A"
                : button.quiet ? "#C4C1BA" : "#EFEDE7")
             : "#6B6862"
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: 2
        color: {
            if (button.primary)
                return button.enabled ? (button.down ? "#8F4330" : "#B0533A") : "#3A2A24"
            if (button.selected) return button.down ? "#43312A" : "#3A2A24"
            if (button.quiet) return button.down ? "#2C2C2C" : (button.hovered ? "#262626" : "transparent")
            return button.down ? "#2E2E2E" : (button.hovered ? "#282828" : "transparent")
        }
        border.width: (button.primary || button.quiet || (button.selected && button.quiet)) ? 0 : 1
        border.color: button.selected ? "#8F4330" : (button.hovered ? "#4C4C4C" : "#3E3E3E")
        Behavior on color { ColorAnimation { duration: 90 } }
    }

    // A disabled control still says why not, when it has a reason.
    ToolTip.visible: hovered && text.length > 0
    ToolTip.text: text
    ToolTip.delay: 900
}
