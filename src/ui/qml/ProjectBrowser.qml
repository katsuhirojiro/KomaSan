// Koma-San — the project browser: what the application opens on.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// One launch experience for all three project types: new, open, or continue where
// the artist left off. Recent projects come from the controller (QSettings), so the
// list survives a restart without an account, a server or a login. Opening is a
// path — the application has no native file picker yet, and a typed path is honest
// about that; the recent list is what removes the typing in practice.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: browser
    objectName: "projectBrowser"
    color: "#14161a"

    property var controller: null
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
                anchors.margins: 28
                spacing: 16

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Label {
                        text: qsTr("Koma-San")
                        color: "#eef2f8"
                        font.pixelSize: 30
                        font.bold: true
                    }
                    Label {
                        text: qsTr("illustration · storyboard · animation")
                        color: "#7f8b9d"
                        font.pixelSize: 13
                        Layout.alignment: Qt.AlignBottom
                        Layout.bottomMargin: 6
                    }
                    Item { Layout.fillWidth: true }
                }

                RowLayout {
                    spacing: 12
                    Button {
                        objectName: "newProjectButton"
                        text: qsTr("New project…")
                        highlighted: true
                        onClicked: browser.startNewProject()
                    }
                    Button {
                        objectName: "openProjectButton"
                        text: qsTr("Open project…")
                        onClicked: openDialog.open()
                    }
                    Button {
                        objectName: "recoverProjectButton"
                        text: qsTr("Recover unsaved work")
                        visible: browser.controller && browser.controller.hasRecoverableWork
                        onClicked: browser.recoverRequested()
                    }
                    Item { Layout.fillWidth: true }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 1
                    color: "#252b34"
                }

                Label {
                    text: qsTr("Recent projects")
                    color: "#c6cedb"
                    font.pixelSize: 15
                    font.bold: true
                }

                ListView {
                    objectName: "recentProjectList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    model: browser.controller ? browser.controller.recentProjects : []
                    spacing: 6

                    delegate: Rectangle {
                        id: recentRow
                        width: ListView.view.width
                        height: 56
                        radius: 10
                        color: recentHover.hovered ? "#20262f" : "#181c23"
                        border.color: "#252b34"

                        HoverHandler { id: recentHover }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 10
                            spacing: 10
                            Label {
                                text: modelData.title && modelData.title.length > 0
                                      ? modelData.title
                                      : qsTr("Untitled")
                                color: "#e6eaf2"
                                font.pixelSize: 14
                                font.bold: true
                                Layout.preferredWidth: 220
                                elide: Text.ElideRight
                            }
                            Label {
                                text: modelData.path
                                color: "#8d96a6"
                                font.pixelSize: 11
                                Layout.fillWidth: true
                                elide: Text.ElideMiddle
                            }
                            Label {
                                text: modelData.kind === 2 ? qsTr("animation")
                                    : modelData.kind === 1 ? qsTr("storyboard")
                                    : qsTr("illustration")
                                color: "#7f8b9d"
                                font.pixelSize: 11
                            }
                        }
                        MouseArea {
                            anchors.fill: parent
                            objectName: "recentItem" + index
                            onClicked: browser.openRequested(modelData.path)
                        }
                    }
                }

                Label {
                    objectName: "recentEmptyLabel"
                    visible: !browser.controller || browser.controller.recentProjects.length === 0
                    text: qsTr("No recent projects yet. A project appears here as soon as it is saved.")
                    color: "#7f8b9d"
                    font.pixelSize: 12
                }

                Label {
                    objectName: "browserMessage"
                    id: browserMessageLabel
                    Layout.fillWidth: true
                    color: "#e0a04a"
                    font.pixelSize: 12
                    elide: Text.ElideRight
                    text: ""
                }

                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        objectName: "browserRecoveryLabel"
                        Layout.fillWidth: true
                        color: "#f0dfae"
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        text: browser.controller && browser.controller.hasRecoverableWork
                              ? browser.controller.recoverableSummary : ""
                    }
                    Button {
                        objectName: "clearRecentsButton"
                        text: qsTr("Clear list")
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

        contentItem: ColumnLayout {
            spacing: 10
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: "#c6cedb"
                text: qsTr("Path to the .koma file. The recent list on the start screen is "
                         + "the quicker way back to a project you have saved.")
            }
            TextField {
                objectName: "openProjectPathField"
                id: openPathField
                Layout.fillWidth: true
                placeholderText: qsTr("/path/to/project.koma")
                text: browser.controller && browser.controller.recentProjects.length > 0
                      ? browser.controller.recentProjects[0].path : ""
            }
            Label {
                objectName: "openProjectError"
                color: "#e08a6a"
                font.pixelSize: 11
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: ""
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                Button {
                    objectName: "openProjectCancelButton"
                    text: qsTr("Cancel")
                    onClicked: openDialog.close()
                }
                Button {
                    objectName: "openProjectConfirmButton"
                    text: qsTr("Open")
                    highlighted: true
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
}
