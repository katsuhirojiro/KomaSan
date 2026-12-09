// Koma-San — what the hand is actually reporting.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// The point of this panel is honesty about hardware. "Pressure" alone does not
// tell an artist whether their tablet is reporting pressure or whether the app is
// inventing it, so the panel shows the pointer kind, the capability mask the
// device reported, the sample rate, and the two timing numbers *separately*:
// input→painted latency and the cost of processing the sample. They are different
// problems and a single number would hide which one is bad.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: inspector
    property var controller: null
    property real latencyP50: 0
    property real latencyP95: 0
    property real processingP50: 0
    color: "#1b1e24"

    // The timing numbers are recorded on the render thread and polled here: no
    // signal per frame, no QML work inside paint().
    Timer {
        interval: 250
        running: true
        repeat: true
        onTriggered: {
            if (!inspector.controller) return
            inspector.latencyP50 = inspector.controller.latencyP50Ms
            inspector.latencyP95 = inspector.controller.latencyP95Ms
            inspector.processingP50 = inspector.controller.processingP50Ms
        }
    }

    function row(label, value) { return label + ": " + value; }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 3

        Label {
            text: qsTr("Input")
            color: "#e6e6e6"
            font.bold: true
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.maximumWidth: 280
            columns: 2
            columnSpacing: 8
            rowSpacing: 2

            Label {
                objectName: "pointerKindLabel"
                text: inspector.row(qsTr("pointer"),
                                    inspector.controller ? inspector.controller.pointerKind
                                                         : "—")
                color: inspector.controller && inspector.controller.pointerKind === "Stylus"
                       ? "#7fd18b" : "#c9ced6"
                font.pixelSize: 11
                elide: Text.ElideRight
                Layout.maximumWidth: 150
                Layout.fillWidth: true
            }
            Label {
                objectName: "capabilityLabel"
                text: inspector.controller ? inspector.controller.capabilityNames : ""
                color: "#9aa0a6"
                font.pixelSize: 11
                elide: Text.ElideRight
                Layout.maximumWidth: 150
            }
            Label {
                objectName: "pressureLabel"
                text: inspector.row(qsTr("pressure"),
                                    inspector.controller
                                    ? inspector.controller.pressure.toFixed(2)
                                      + (inspector.controller.pressureActive ? "" : " (none)")
                                    : "—")
                color: "#c9ced6"
                font.pixelSize: 11
                elide: Text.ElideRight
                Layout.maximumWidth: 150
                Layout.fillWidth: true
            }
            Label {
                objectName: "tiltLabel"
                text: inspector.controller
                      ? "tilt " + inspector.controller.tiltX.toFixed(0) + "°/"
                        + inspector.controller.tiltY.toFixed(0) + "°"
                      : ""
                color: "#9aa0a6"
                font.pixelSize: 11
                elide: Text.ElideRight
                Layout.maximumWidth: 150
            }
            Label {
                objectName: "rateLabel"
                text: inspector.row(qsTr("rate"),
                                    (inspector.controller
                                     ? Math.round(inspector.controller.samplesPerSecond) : 0) + "/s")
                color: "#c9ced6"
                font.pixelSize: 11
                elide: Text.ElideRight
                Layout.maximumWidth: 150
                Layout.fillWidth: true
            }
            Label {
                objectName: "countsLabel"
                text: inspector.controller
                      ? "S " + inspector.controller.stylusSamples + " · F "
                        + inspector.controller.fingerSamples + " · M "
                        + inspector.controller.mouseSamples
                      : ""
                color: "#9aa0a6"
                font.pixelSize: 11
                elide: Text.ElideRight
                Layout.maximumWidth: 150
            }
            Label {
                objectName: "latencyLabel"
                text: qsTr("input→paint %1 / %2 ms (p50/p95)")
                          .arg(inspector.latencyP50.toFixed(1))
                          .arg(inspector.latencyP95.toFixed(1))
                color: "#c9ced6"
                font.pixelSize: 11
                elide: Text.ElideRight
                Layout.maximumWidth: 150
                Layout.fillWidth: true
            }
            Label {
                objectName: "processingLabel"
                text: qsTr("process %1 ms").arg(inspector.processingP50.toFixed(2))
                color: "#9aa0a6"
                font.pixelSize: 11
                elide: Text.ElideRight
                Layout.maximumWidth: 150
            }
        }
    }
}
