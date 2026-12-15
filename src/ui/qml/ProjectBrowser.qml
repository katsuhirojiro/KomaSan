// Koma-San — the project browser: what the application opens on.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One launch experience for all three project types: new, open, or continue where
// the artist left off. Recent projects come from the controller (QSettings), so the
// list survives a restart without an account, a server or a login. Opening is a
// path — the application has no native file picker yet, and a typed path is honest
// about that; the recent list is what removes the typing in practice.
//
// The screen is built from the component library and the tokens, in that order: the
// title is the largest type on it and nothing else competes, the recent list is a
// list of rows rather than a stack of cards, and the only accent is the one button
// that starts something.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Koma/Controls"
import "Theme.js" as Theme

Rectangle {
    id: browser
    objectName: "projectBrowser"
    color: Theme.window

    property var controller: null
    //! The session log, when the application supplied one: the last session's fate is
    //! shown here, on the screen the artist meets first.
    property var diag: null
    //! 0 = the start screen, 1 = New Project. The assistant is a page of the
    //! browser, not a floating dialog: it needs the whole screen on a tablet.
    property int page: 0

    signal newProjectRequested()
    signal projectCreated(var params)
    signal openRequested(string path)
    signal recoverRequested()

    function startNewProject() {
        assistant.reset();
        page = 1;
    }

    function cancelNewProject() {
        page = 0;
    }

    function say(text) {
        browserMessageLabel.text = text;
        messageTimer.restart();
    }

    Timer {
        id: messageTimer
        interval: 5000
        onTriggered: browserMessageLabel.text = ""
    }

    StackLayout {
        anchors.fill: parent
        currentIndex: browser.page

        // ------------------------------------------------------------- start
        // A stack page is an Item: a layout child of a StackLayout cannot also be
        // anchored, and a page needs margins.
        Item {
            id: startPage

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: Theme.space24
                anchors.leftMargin: Theme.space32
                anchors.rightMargin: Theme.space32
                spacing: Theme.space16

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space12

                    ColumnLayout {
                        spacing: Theme.space2
                        Text {
                            text: qsTr("Koma-San")
                            color: Theme.ink100
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.displaySize
                            font.weight: Font.DemiBold
                        }
                        Text {
                            text: qsTr("ILLUSTRATION · STORYBOARD · ANIMATION")
                            color: Theme.ink500
                            font.family: Theme.fontFamily
                            font.pixelSize: Theme.metaSize
                            font.weight: Font.Medium
                            font.letterSpacing: Theme.trackingMeta
                        }
                    }

                    Item { Layout.fillWidth: true }

                    KomaButton {
                        objectName: "newProjectButton"
                        text: qsTr("New project…")
                        kind: "primary"
                        onClicked: browser.startNewProject()
                    }
                    KomaButton {
                        objectName: "openProjectButton"
                        text: qsTr("Open project…")
                        onClicked: openDialog.open()
                    }
                    KomaButton {
                        objectName: "recoverProjectButton"
                        text: qsTr("Recover unsaved work")
                        kind: "quiet"
                        visible: browser.controller && browser.controller.hasRecoverableWork
                        onClicked: browser.recoverRequested()
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    color: Theme.hairline
                }

                Text {
                    text: qsTr("Recent projects")
                    color: Theme.ink300
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.titleSize
                    font.weight: Font.Medium
                }

                ListView {
                    objectName: "recentProjectList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: browser.controller ? browser.controller.recentProjects : []
                    spacing: 0

                    delegate: Item {
                        id: recentRow
                        required property int index
                        required property var modelData

                        width: ListView.view.width
                        height: Theme.listRowHeight

                        Rectangle {
                            anchors.fill: parent
                            color: recentHover.hovered ? Theme.controlHover : "transparent"
                        }
                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width
                            height: 1
                            color: Theme.hairline
                        }

                        HoverHandler { id: recentHover }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.space8
                            anchors.rightMargin: Theme.space8
                            spacing: Theme.space12

                            Text {
                                text: modelData.title && modelData.title.length > 0
                                      ? modelData.title
                                      : qsTr("Untitled")
                                color: Theme.ink100
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.bodySize
                                font.weight: Font.Medium
                                Layout.preferredWidth: 200
                                elide: Text.ElideRight
                            }
                            Text {
                                text: modelData.path
                                color: Theme.ink500
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.metaSize
                                Layout.fillWidth: true
                                elide: Text.ElideMiddle
                            }
                            Text {
                                text: modelData.kind === 2 ? qsTr("animation")
                                    : modelData.kind === 1 ? qsTr("storyboard")
                                    : qsTr("illustration")
                                color: Theme.ink500
                                font.family: Theme.fontFamily
                                font.pixelSize: Theme.metaSize
                            }
                        }

                        MouseArea {
                            anchors.fill: parent
                            objectName: "recentItem" + recentRow.index
                            onClicked: browser.openRequested(recentRow.modelData.path)
                        }
                    }
                }

                Text {
                    objectName: "recentEmptyLabel"
                    visible: !browser.controller || browser.controller.recentProjects.length === 0
                    text: qsTr("No recent projects yet. A project appears here as soon as it is saved.")
                    color: Theme.ink500
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.labelSize
                }

                Text {
                    objectName: "browserMessage"
                    id: browserMessageLabel
                    Layout.fillWidth: true
                    color: Theme.warning
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.labelSize
                    elide: Text.ElideRight
                    text: ""
                }


                // The previous session did not end: say what it was doing. This is the
                // only channel a freeze has — no crash report, no cable, no adb.
                Rectangle {
                    objectName: "lastSessionStall"
                    Layout.fillWidth: true
                    visible: browser.diag && browser.diag.lastStall.length > 0
                    implicitHeight: visible ? 38 : 0
                    color: Theme.accentWash
                    border.width: 1
                    border.color: Theme.accentDeep

                    Text {
                        objectName: "lastSessionStallLabel"
                        anchors { left: parent.left; leftMargin: 12; right: parent.right; rightMargin: 184 }
                        anchors.verticalCenter: parent.verticalCenter
                        color: Theme.accentText
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.labelSize
                        elide: Text.ElideRight
                        text: browser.diag ? browser.diag.lastStall : ""
                    }
                    // The report has to be readable and copyable *on the tablet*: there
                    // is no adb here, so this button is the only way a crash ever
                    // leaves the device.
                    UiButton {
                        objectName: "showStallReportButton"
                        anchors { right: parent.right; rightMargin: 88; verticalCenter: parent.verticalCenter }
                        compact: true
                        quiet: true
                        text: qsTr("Details")
                        onClicked: {
                            reportArea.text = browser.diag ? browser.diag.reportText() : "";
                            reportSheet.visible = true;
                        }
                    }
                    UiButton {
                        objectName: "dismissStallButton"
                        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                        compact: true
                        quiet: true
                        text: qsTr("Dismiss")
                        onClicked: if (browser.diag) browser.diag.clearReport()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.space8

                    Text {
                        objectName: "browserRecoveryLabel"
                        Layout.fillWidth: true
                        color: Theme.warning
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.metaSize
                        elide: Text.ElideRight
                        text: browser.controller && browser.controller.hasRecoverableWork
                              ? browser.controller.recoverableSummary : ""
                    }
                    KomaButton {
                        objectName: "clearRecentsButton"
                        text: qsTr("Clear list")
                        kind: "quiet"
                        visible: browser.controller && browser.controller.recentProjects.length > 0
                        onClicked: browser.controller.clearRecentProjects()
                    }
                }
            }
        }

        // ------------------------------------------------------ new project
        NewProjectView {
            id: assistant
            objectName: "newProjectAssistant"
            onCancelled: browser.cancelNewProject()
            onCreated: (params) => browser.projectCreated(params)
        }
    }

    // --- open by path -------------------------------------------------------
    // No native picker: the application types the path, and the recent list means
    // the artist rarely has to. The dialog says so instead of pretending.
    Dialog {
        id: openDialog
        objectName: "openProjectDialog"
        modal: true
        focus: true
        anchors.centerIn: parent
        title: qsTr("Open project")
        standardButtons: Dialog.NoButton
        implicitWidth: 460
        padding: Theme.space16

        background: Rectangle {
            color: Theme.raised
            radius: Theme.radiusSheet
            border.width: 1
            border.color: Theme.hairline
        }

        contentItem: ColumnLayout {
            spacing: Theme.space12

            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.ink300
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                text: qsTr("Path to the .koma file. The recent list on the start screen is "
                         + "the quicker way back to a project you have saved.")
            }

            TextField {
                objectName: "openProjectPathField"
                id: openPathField
                Layout.fillWidth: true
                placeholderText: qsTr("/path/to/project.koma")
                color: Theme.ink100
                selectionColor: Theme.accent
                selectedTextColor: Theme.window
                font.family: Theme.fontFamily
                font.pixelSize: Theme.bodySize
                leftPadding: Theme.space8
                text: browser.controller && browser.controller.recentProjects.length > 0
                      ? browser.controller.recentProjects[0].path : ""

                background: Rectangle {
                    radius: Theme.radiusControl
                    color: Theme.control
                    border.width: 1
                    border.color: openPathField.activeFocus ? Theme.accent : Theme.hairline
                }
            }

            Text {
                objectName: "openProjectError"
                color: Theme.danger
                font.family: Theme.fontFamily
                font.pixelSize: Theme.metaSize
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: ""
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.space8

                Item { Layout.fillWidth: true }

                KomaButton {
                    objectName: "openProjectCancelButton"
                    text: qsTr("Cancel")
                    onClicked: openDialog.close()
                }
                KomaButton {
                    objectName: "openProjectConfirmButton"
                    text: qsTr("Open")
                    kind: "primary"
                    onClicked: {
                        const path = openPathField.text.trim();
                        if (path.length === 0) return;
                        openDialog.close();
                        browser.openRequested(path);
                    }
                }
            }
        }
    }

    // --- the report, on the screen ------------------------------------------------
    //
    // A cabless crash report: the build, the memory, the module table and the raw
    // lines - notes, beats, stalls with both thread phases, the fatal signal and its
    // backtrace. Selectable and copyable, so it can be sent from the tablet itself.
    Rectangle {
        id: reportSheet
        objectName: "sessionReportSheet"
        anchors.fill: parent
        visible: false
        z: 100
        color: Theme.window

        Column {
            anchors { fill: parent; margins: 24 }
            spacing: Theme.space8

            Text {
                text: qsTr("What this build recorded")
                color: Theme.ink100
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize + 2
                font.weight: Font.DemiBold
            }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: qsTr("Tap Copy, then paste it into the conversation. Every line here is dated and named: which build, how much memory, which phase, which signal.")
                color: Theme.ink500
                font.family: Theme.fontFamily
                font.pixelSize: Theme.metaSize
            }
            Rectangle {
                width: parent.width
                height: parent.height - 108
                color: Theme.panel
                border.width: 1
                border.color: Theme.hairline

                Flickable {
                    id: reportFlick
                    anchors { fill: parent; margins: 8 }
                    clip: true
                    contentWidth: reportArea.width
                    contentHeight: reportArea.height
                    boundsBehavior: Flickable.StopAtBounds

                    TextArea {
                        id: reportArea
                        objectName: "sessionReportText"
                        width: reportFlick.width
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.WrapAnywhere
                        color: Theme.ink300
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.metaSize
                        text: ""
                    }
                }
            }
            Row {
                spacing: Theme.space8
                UiButton {
                    objectName: "copyReportButton"
                    compact: true
                    text: qsTr("Copy")
                    onClicked: {
                        reportArea.selectAll();
                        reportArea.copy();
                    }
                }
                UiButton {
                    objectName: "closeReportButton"
                    compact: true
                    quiet: true
                    text: qsTr("Close")
                    onClicked: reportSheet.visible = false
                }
            }
        }
    }
}
