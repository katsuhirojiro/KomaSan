// Koma-San — Brush Studio.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Three levels, because a tool panel that shows nine sliders at once teaches
// nobody anything and hides the two controls that matter:
//
//   * essentials, always open  - size and opacity, the two things a person
//     reaches for mid-drawing;
//   * dynamics, one click open - how pressure affects width and density, and the
//     end taper: the settings that make a pencil a pencil;
//   * advanced, one click open - spacing, edge hardness, stabiliser, prediction:
//     real controls for when the character still is not right, not the first
//     thing anybody should meet.
//
// Every control writes into the *current tool's* spec in CanvasController, so a
// size set on the pencil never follows the artist to the shading tool. The
// preview at the top is drawn by the same pipeline the canvas uses.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Koma 1.0

Rectangle {
    id: studio
    property var controller: null
    property bool dynamicsOpen: false
    property bool advancedOpen: false
    color: "#20232a"

    function clamp01(value) { return Math.max(0.0, Math.min(1.0, value)); }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Label {
                text: qsTr("Brush Studio")
                color: "#e6e6e6"
                font.bold: true
                Layout.fillWidth: true
            }
            Label {
                objectName: "studioToolName"
                text: studio.controller ? studio.controller.toolName : ""
                color: "#9aa0a6"
            }
        }

        BrushPreviewItem {
            objectName: "brushPreview"
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            controller: studio.controller
        }

        // --- essentials ---------------------------------------------------
        Label { text: qsTr("Size"); color: "#c9ced6"; font.pixelSize: 11 }
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            UiSlider {
                id: sizeSlider
                objectName: "sizeSlider"
                Layout.fillWidth: true
                from: 0.5
                to: 64.0
                value: studio.controller ? studio.controller.toolSize : 6.0
                onMoved: if (studio.controller) studio.controller.toolSize = value
            }
            Label {
                objectName: "sizeValue"
                Layout.preferredWidth: 42
                horizontalAlignment: Text.AlignRight
                text: (studio.controller ? studio.controller.toolSize.toFixed(1) : "6.0") + " px"
                color: "#9aa0a6"
                font.pixelSize: 11
            }
        }

        Label { text: qsTr("Opacity"); color: "#c9ced6"; font.pixelSize: 11 }
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            UiSlider {
                objectName: "opacitySlider"
                Layout.fillWidth: true
                from: 0.01
                to: 1.0
                value: studio.controller ? studio.controller.toolOpacity : 1.0
                onMoved: if (studio.controller) studio.controller.toolOpacity = value
            }
            Label {
                objectName: "opacityValue"
                Layout.preferredWidth: 42
                horizontalAlignment: Text.AlignRight
                text: Math.round((studio.controller ? studio.controller.toolOpacity : 1.0) * 100) + "%"
                color: "#9aa0a6"
                font.pixelSize: 11
            }
        }

        // --- dynamics -----------------------------------------------------
        UiButton {
            objectName: "dynamicsHeader"
            Layout.fillWidth: true
            flat: true
            text: (studio.dynamicsOpen ? "▾  " : "▸  ") + qsTr("Dynamics")
            onClicked: studio.dynamicsOpen = !studio.dynamicsOpen
        }
        ColumnLayout {
            Layout.fillWidth: true
            visible: studio.dynamicsOpen
            spacing: 4

            Label { text: qsTr("Pressure → width"); color: "#c9ced6"; font.pixelSize: 11 }
            UiSlider {
                objectName: "pressureWidthSlider"
                Layout.fillWidth: true
                from: 0.0
                to: 1.0
                value: studio.controller ? studio.controller.toolPressureWidth : 0.5
                onMoved: if (studio.controller) studio.controller.toolPressureWidth = value
            }
            Label { text: qsTr("Pressure → density"); color: "#c9ced6"; font.pixelSize: 11 }
            UiSlider {
                objectName: "pressureAlphaSlider"
                Layout.fillWidth: true
                from: 0.0
                to: 1.0
                value: studio.controller ? studio.controller.toolPressureAlpha : 0.4
                onMoved: if (studio.controller) studio.controller.toolPressureAlpha = value
            }
            Label { text: qsTr("End taper"); color: "#c9ced6"; font.pixelSize: 11 }
            UiSlider {
                objectName: "taperSlider"
                Layout.fillWidth: true
                from: 0.0
                to: 32.0
                value: studio.controller ? studio.controller.toolTaperPx : 0.0
                onMoved: if (studio.controller) studio.controller.toolTaperPx = value
            }
        }

        // --- advanced -----------------------------------------------------
        UiButton {
            objectName: "advancedHeader"
            Layout.fillWidth: true
            flat: true
            text: (studio.advancedOpen ? "▾  " : "▸  ") + qsTr("Advanced")
            onClicked: studio.advancedOpen = !studio.advancedOpen
        }
        ColumnLayout {
            Layout.fillWidth: true
            visible: studio.advancedOpen
            spacing: 4

            Label { text: qsTr("Spacing"); color: "#c9ced6"; font.pixelSize: 11 }
            UiSlider {
                objectName: "spacingSlider"
                Layout.fillWidth: true
                from: 0.02
                to: 1.0
                value: studio.controller ? studio.controller.toolSpacing : 0.2
                onMoved: if (studio.controller) studio.controller.toolSpacing = value
            }
            Label { text: qsTr("Edge hardness"); color: "#c9ced6"; font.pixelSize: 11 }
            UiSlider {
                objectName: "hardnessSlider"
                Layout.fillWidth: true
                from: 0.0
                to: 1.0
                value: studio.controller ? studio.controller.toolHardness : 0.8
                onMoved: if (studio.controller) studio.controller.toolHardness = value
            }
            Label { text: qsTr("Stabiliser"); color: "#c9ced6"; font.pixelSize: 11 }
            UiSlider {
                objectName: "stabiliseSlider"
                Layout.fillWidth: true
                from: 0.0
                to: 0.95
                value: studio.controller ? studio.controller.toolStabilise : 0.25
                onMoved: if (studio.controller) studio.controller.toolStabilise = value
            }
            Label { text: qsTr("Prediction (ms)"); color: "#c9ced6"; font.pixelSize: 11 }
            UiSlider {
                objectName: "predictSlider"
                Layout.fillWidth: true
                from: 0.0
                to: 24.0
                value: studio.controller ? studio.controller.toolPredictMs : 0.0
                onMoved: if (studio.controller) studio.controller.toolPredictMs = value
            }
            UiButton {
                objectName: "resetToolButton"
                Layout.fillWidth: true
                text: qsTr("Reset this tool")
                onClicked: if (studio.controller) studio.controller.resetToolDefaults()
            }
        }

        Item { Layout.fillHeight: true }
    }
}
