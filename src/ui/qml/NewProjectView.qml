// Koma-San — New Project, in two steps.
//
// SPDX-License-Identifier: (Koma-San project licence — gate G0, not yet chosen)
//
// Step one is the project type: Illustration, Storyboard, Animation. Step two shows
// only the settings that type actually has — an illustration has no frame rate, an
// animation has no page count. That is the whole point of splitting the screen: the
// artist never fills in a field that the project will not use.
//
// The Idea is Clip Studio Paint's New dialog (choose, then configure, with presets);
// the layout is Koma-San's — three large targets instead of a tree, and a live line
// saying what the canvas will measure when printed.
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: assistant
    objectName: "newProjectView"
    color: "#232323"

    property int projectType: -1      // -1 not chosen, else 0/1/2
    //! The layer template the project starts on. The names are the stacking order
    //! the document will actually have, not a mode: `layerTemplateNames()` in the
    //! controller owns the mapping.
    property int layerTemplateIndex: 1
    readonly property var layerTemplates: ["Single", "Line art", "Rough and ink",
                                           "Colour and line"]
    property string error: ""
    //! Which canvas preset is in force (0 Screen, 1 Print, 2 Square, 3 Landscape).
    property int presetIndex: -1

    signal cancelled()
    signal created(var params)

    // An outlined card: the approved type chooser. A hairline, a glyph, the name and
    // one sentence; clay when chosen, with the check that says so.
    component TypeCard: Rectangle {
        id: card
        property string title: ""
        property string subtitle: ""
        property string glyph: ""
        property int kind: 0
        Layout.fillWidth: true
        Layout.preferredHeight: 96
        radius: 2
        color: assistant.projectType === kind ? "#2A211D" : (hover.hovered ? "#232323" : "transparent")
        border.width: 1
        border.color: assistant.projectType === kind ? "#B0533A" : (hover.hovered ? "#4C4C4C" : "#3E3E3E")

        signal picked()
        HoverHandler { id: hover }

        Row {
            anchors { left: parent.left; leftMargin: 16; top: parent.top; topMargin: 16 }
            spacing: 12
            Label {
                text: card.glyph
                color: assistant.projectType === card.kind ? "#E0B7A8" : "#8B8882"
                font.pixelSize: 16
                width: 18
            }
            Column {
                spacing: 4
                width: card.width - 96
                Label {
                    text: card.title
                    color: "#EFEDE7"
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                }
                Label {
                    text: card.subtitle
                    color: "#8B8882"
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    width: parent.width
                }
            }
        }
        Label {
            visible: assistant.projectType === card.kind
            anchors { right: parent.right; rightMargin: 14; top: parent.top; topMargin: 16 }
            text: "\u2713"
            color: "#B0533A"
            font.pixelSize: 14
        }
        MouseArea {
            anchors.fill: parent
            onClicked: card.picked()
        }
    }

    // A labelled field: the label above, the value in a dark inset, an optional unit
    // at the right edge of the inset — the approved form.
    component Field: ColumnLayout {
        id: wrapper
        property string label: ""
        property string suffix: ""
        property string placeholder: ""
        property string fieldObjectName: ""
        property alias text: input.text
        Layout.fillWidth: true
        spacing: 4

        Label {
            text: wrapper.label
            color: "#8B8882"
            font.pixelSize: 11
        }
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            UiField {
                id: input
                objectName: wrapper.fieldObjectName
                anchors.fill: parent
                placeholderText: wrapper.placeholder
                rightPadding: wrapper.suffix.length > 0 ? 34 : 10
            }
            Label {
                visible: wrapper.suffix.length > 0
                anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                text: wrapper.suffix
                color: "#6B6862"
                font.pixelSize: 11
            }
        }
    }


    function reset() {
        // Illustration, chosen before the sheet is read. Opening the sheet with nothing
        // chosen leaves a dim Create button and no reason given: the artist has to
        // guess that a card is a control. One type is always in force.
        projectType = 0;
        error = "";
        widthField.text = "1600";
        heightField.text = "1200";
        dpiField.text = "150";
        pagesField.text = "4";
        fpsField.text = "24";
        framesField.text = "24";
        levelsField.text = "1";
        layersField.text = "1";
        titleField.text = "";
        templateField.text = "";
        layerTemplateIndex = 1;      // "Line art": what a drawing starts on
    }

    Component.onCompleted: reset()

    //! mm for the current pixel size at the current resolution: the field that makes
    //! "resolution" mean something instead of being decoration.
    function physicalWidthMm() {
        const dpi = Math.max(1, parseInt(dpiField.text) || 72);
        return Math.round((parseInt(widthField.text) || 0) / dpi * 25.4);
    }
    function physicalHeightMm() {
        const dpi = Math.max(1, parseInt(dpiField.text) || 72);
        return Math.round((parseInt(heightField.text) || 0) / dpi * 25.4);
    }

    function chooseType(type) {
        projectType = type;
        error = "";
        if (type === 1) {
            widthField.text = "1600"; heightField.text = "1200";
            pagesField.text = "4"; dpiField.text = "150";
        } else if (type === 2) {
            widthField.text = "1600"; heightField.text = "1200";
            fpsField.text = "24"; framesField.text = "24"; dpiField.text = "150";
        } else {
            widthField.text = "1600"; heightField.text = "1200"; dpiField.text = "150";
        }
    }

    function applyPreset(kind) {
        presetIndex = kind
        if (kind === 0) { widthField.text = "1920"; heightField.text = "1080"; dpiField.text = "72"; }
        else if (kind === 1) { widthField.text = "2480"; heightField.text = "3508"; dpiField.text = "300"; }
        else if (kind === 2) { widthField.text = "2000"; heightField.text = "2000"; dpiField.text = "150"; }
        else if (kind === 3) { widthField.text = "1600"; heightField.text = "1200"; dpiField.text = "150"; }
        else if (kind === 4) { widthField.text = "1920"; heightField.text = "1200"; dpiField.text = "150"; }
    }

    function createProject() {
        error = "";
        const width = parseInt(widthField.text);
        const height = parseInt(heightField.text);
        const dpi = parseInt(dpiField.text);
        if (!(width > 0) || !(height > 0) || width > 16384 || height > 16384) {
            error = qsTr("The canvas needs a width and a height between 1 and 16384 px.");
            return;
        }
        if (!(dpi >= 24) || dpi > 2400) {
            error = qsTr("Resolution must be between 24 and 2400 dpi.");
            return;
        }
        const layers = parseInt(layersField.text) || 1;
        const params = { type: projectType, width: width, height: height, dpi: dpi,
                         pages: 1, fps: 24, frames: 24, template: "",
                         title: titleField.text.trim(),
                         layers: Math.max(1, Math.min(16, layers)),
                         layerTemplate: assistant.layerTemplates[assistant.layerTemplateIndex],
                         levels: Math.max(1, Math.min(8, parseInt(levelsField.text) || 1)) };
        if (projectType === 1) {
            const pages = parseInt(pagesField.text);
            if (!(pages >= 1) || pages > 64) {
                error = qsTr("A multi-page project needs between 1 and 64 pages.");
                return;
            }
            params.pages = pages;
            params.template = templateField.text.trim();
        } else if (projectType === 2) {
            const fps = parseInt(fpsField.text);
            const frames = parseInt(framesField.text);
            if (!(fps >= 1) || fps > 60) {
                error = qsTr("Frame rate must be between 1 and 60 fps.");
                return;
            }
            if (!(frames >= 2) || frames > 2000) {
                error = qsTr("The X-sheet needs between 2 and 2000 frames.");
                return;
            }
            params.fps = fps;
            params.frames = frames;
        }
        assistant.created(params);
    }

    // ============================================================== the sheet
    //
    // The approved screen (docs/design/15-new-project.md, 05-new-project-illustration):
    // one sheet with a hairline, three type cards, the settings in two columns of
    // labelled fields, a live paper preview on the right, and the verbs at the foot.
    // Everything on it is a real setting and every one of them reaches the document.
    Rectangle {
        id: sheet
        objectName: "newProjectSheet"
        anchors.centerIn: parent
        // The approved frame: 172 px of margin each side at 1920, and 104 above and
        // below at 1200. At smaller windows the sheet shrinks and the body scrolls.
        width: Math.min(parent.width - 120, 1580)
        height: Math.min(parent.height - 200, 990)
        color: "#1E1E1E"
        border.width: 1
        border.color: "#3E3E3E"

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            // --- title ------------------------------------------------------
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 92
                Column {
                    anchors { left: parent.left; leftMargin: 30; top: parent.top; topMargin: 26 }
                    spacing: 6
                    Label {
                        text: qsTr("New project")
                        color: "#EFEDE7"
                        font.pixelSize: 26
                        font.weight: Font.DemiBold
                    }
                    Label {
                        text: qsTr("A project is a document. The type decides what the shell opens with.")
                        color: "#8B8882"
                        font.pixelSize: 13
                    }
                }
                UiButton {
                    objectName: "newProjectCloseButton"
                    anchors { right: parent.right; rightMargin: 18; verticalCenter: parent.verticalCenter }
                    quiet: true
                    text: "\u2715"
                    implicitWidth: 34
                    onClicked: assistant.cancelled()
                }
                Rectangle {
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: 1
                    color: "#3E3E3E"
                }
            }

            // The body scrolls; the verbs at the foot do not. On a tablet in landscape
            // the sheet is 510 px tall and the settings are taller than that: before
            // this, the layout squeezed the fields and drew "Create" below the window
            // edge, so a project could not be started at all.
            Flickable {
                id: bodyScroll
                objectName: "newProjectScroll"
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: width
                contentHeight: bodyColumn.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.VerticalFlick
                ScrollBar.vertical: ScrollBar {
                    policy: ScrollBar.AsNeeded
                }

                ColumnLayout {
                    id: bodyColumn
                    width: bodyScroll.width
                    // As tall as the sheet allows when it fits — so the paper preview
                    // still fills its column at 1920 x 1200 — and as tall as its own
                    // contents when it does not, so a short window scrolls rather than
                    // squeezing fields until their text leaves them.
                    height: Math.max(bodyScroll.height, implicitHeight)
                    spacing: 0

                    // --- type -------------------------------------------------------
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.margins: 30
                        Layout.bottomMargin: 18
                        spacing: 10

                        Label {
                            text: qsTr("Type")
                            color: "#8B8882"
                            font.pixelSize: 11
                            font.letterSpacing: 0.6
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            TypeCard {
                                objectName: "newTypeIllustration"
                                kind: 0
                                glyph: "\u25C7"
                                title: qsTr("Illustration")
                                subtitle: qsTr("One page and one surface: layers, brushes, vector and raster.")
                                onPicked: assistant.chooseType(0)
                            }
                            TypeCard {
                                objectName: "newTypeStoryboard"
                                kind: 1
                                glyph: "\u25A6"
                                title: qsTr("Multi-page project")
                                subtitle: qsTr("A stack of pages on one layout — a board, a comic, a picture book.")
                                onPicked: assistant.chooseType(1)
                            }
                            TypeCard {
                                objectName: "newTypeAnimation"
                                kind: 2
                                glyph: "\u25B6"
                                title: qsTr("Animation")
                                subtitle: qsTr("Drawings on an exposure sheet, played back at a frame rate.")
                                onPicked: assistant.chooseType(2)
                            }
                        }
                    }

                    // --- settings and the paper -------------------------------------
                    // "Settings", the heading the approved frame puts over the form.
                    Label {
                        Layout.fillWidth: true
                        Layout.leftMargin: 30
                        Layout.topMargin: 6
                        text: qsTr("Settings")
                        color: "#8B8882"
                        font.pixelSize: 11
                        font.letterSpacing: 0.6
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 30
                        Layout.rightMargin: 30
                        Layout.bottomMargin: 8
                        spacing: 40

                        // the form
                        ColumnLayout {
                            Layout.preferredWidth: 620
                            // At the top of its column: the paper is taller than the
                            // fields, and a centred form leaves a band of nothing
                            // between the heading and the first field.
                            Layout.alignment: Qt.AlignTop
                            spacing: 12

                            Field {
                                label: qsTr("Project name")
                                fieldObjectName: "projectNameField"
                                id: titleField
                                Layout.fillWidth: true
                                placeholder: qsTr("Untitled")
                            }
                            Field {
                                label: qsTr("Save in")
                                fieldObjectName: "projectFolderField"
                                Layout.fillWidth: true
                                placeholder: qsTr("KomaSan / <project name>")
                            }

                            // canvas presets: the sizes a tablet and a sheet of paper actually are
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 6
                                Label {
                                    text: qsTr("Canvas")
                                    color: "#8B8882"
                                    font.pixelSize: 11
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 0
                                    Repeater {
                                        model: [qsTr("Screen"), qsTr("Print"), qsTr("Square"), qsTr("Landscape")]
                                        UiButton {
                                            Layout.fillWidth: true
                                            compact: true
                                            implicitHeight: 32
                                            selected: assistant.presetIndex === index
                                            text: modelData
                                            onClicked: assistant.applyPreset(index)
                                        }
                                    }
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 18
                                Field {
                                    label: qsTr("Width")
                                    suffix: qsTr("px")
                                    fieldObjectName: "projectWidthField"
                                    id: widthField
                                    Layout.fillWidth: true
                                }
                                Field {
                                    label: qsTr("Height")
                                    suffix: qsTr("px")
                                    fieldObjectName: "projectHeightField"
                                    id: heightField
                                    Layout.fillWidth: true
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 18
                                Field {
                                    label: qsTr("Resolution")
                                    suffix: qsTr("dpi")
                                    fieldObjectName: "projectDpiField"
                                    id: dpiField
                                    Layout.fillWidth: true
                                }
                                UiCombo {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 32
                                    visible: assistant.projectType === 1
                                    model: [qsTr("Pages"), qsTr("Pages, one side"), qsTr("Pages, double-sided")]
                                    currentIndex: 0
                                }
                                Field {
                                    label: qsTr("Pages")
                                    fieldObjectName: "projectPagesField"
                                    id: pagesField
                                    Layout.fillWidth: true
                                    visible: assistant.projectType === 1
                                }
                                Field {
                                    label: qsTr("Frame rate")
                                    suffix: qsTr("fps")
                                    fieldObjectName: "projectFpsField"
                                    id: fpsField
                                    Layout.fillWidth: true
                                    visible: assistant.projectType === 2
                                }
                                Field {
                                    label: qsTr("Frames")
                                    fieldObjectName: "projectFramesField"
                                    id: framesField
                                    Layout.fillWidth: true
                                    visible: assistant.projectType === 2
                                }
                                Field {
                                    label: qsTr("Columns")
                                    fieldObjectName: "projectLevelsField"
                                    id: levelsField
                                    Layout.fillWidth: true
                                    visible: assistant.projectType === 2
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 18
                                Field {
                                    label: qsTr("Layers")
                                    fieldObjectName: "projectLayersField"
                                    id: layersField
                                    Layout.fillWidth: true
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4
                                    Label {
                                        text: qsTr("Layer template")
                                        color: "#8B8882"
                                        font.pixelSize: 11
                                    }
                                    UiCombo {
                                        objectName: "projectLayerTemplate"
                                        Layout.fillWidth: true
                                        implicitHeight: 32
                                        model: assistant.layerTemplates
                                        currentIndex: assistant.layerTemplateIndex
                                        onActivated: assistant.layerTemplateIndex = index
                                    }
                                }
                            }
                            Field {
                                label: qsTr("Template image")
                                fieldObjectName: "projectTemplateField"
                                id: templateField
                                Layout.fillWidth: true
                                placeholder: qsTr("/path/to/template.png  (linked from every page)")
                                visible: assistant.projectType === 1
                            }
                        }

                        // the paper, at the size the settings say, on the card the
                        // approved frame draws it on
                        ColumnLayout {
                            Layout.preferredWidth: 520
                            spacing: 10

                            Rectangle {
                                objectName: "paperCard"
                                Layout.fillWidth: true
                                Layout.preferredHeight: 400
                                color: "#DCD9D2"

                                Rectangle {
                                    id: paperPreview
                                    anchors.centerIn: parent
                                    property real ratio: Math.min(1, Math.min((parent.width - 60) / Math.max(1, parseInt(widthField.text)),
                                                                              (parent.height - 60) / Math.max(1, parseInt(heightField.text))))
                                    width: Math.max(40, (parseInt(widthField.text) || 1600) * ratio)
                                    height: Math.max(30, (parseInt(heightField.text) || 1200) * ratio)
                                    color: "#F5F3EC"
                                    border.width: 1
                                    border.color: "#00000030"
                                    Label {
                                        anchors.centerIn: parent
                                        text: (parseInt(widthField.text) || 0) + " \u00D7 " + (parseInt(heightField.text) || 0) + qsTr(" px")
                                        color: "#8B8882"
                                        font.pixelSize: 12
                                    }
                                }
                            }
                            Label {
                                Layout.fillWidth: true
                                color: "#6B6862"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: assistant.physicalWidthMm() + " \u00D7 " + assistant.physicalHeightMm()
                                      + qsTr(" mm at ") + (parseInt(dpiField.text) || 72) + qsTr(" dpi")
                            }
                            Label {
                                Layout.fillWidth: true
                                color: "#6B6862"
                                font.pixelSize: 12
                                wrapMode: Text.WordWrap
                                text: qsTr("sRGB \u00B7 8 bit \u00B7 no guides \u00B7 no crop marks")
                            }
                        }
                    }

                }
            }

            // --- foot -------------------------------------------------------
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 74
                Rectangle {
                    anchors { left: parent.left; right: parent.right; top: parent.top }
                    height: 1
                    color: "#3E3E3E"
                }
                Label {
                    objectName: "newProjectStatus"
                    anchors { left: parent.left; leftMargin: 30; verticalCenter: parent.verticalCenter }
                    text: assistant.error.length > 0 ? assistant.error
                          : qsTr("Nothing is created until Create is pressed.")
                    color: assistant.error.length > 0 ? "#D9806A" : "#6B6862"
                    font.pixelSize: 12
                }
                Row {
                    anchors { right: parent.right; rightMargin: 28; verticalCenter: parent.verticalCenter }
                    spacing: 10
                    UiButton {
                        objectName: "newProjectCancelButton"
                        text: qsTr("Cancel")
                        onClicked: assistant.cancelled()
                    }
                    UiButton {
                        objectName: "createProjectButton"
                        primary: true
                        text: assistant.projectType === 1 ? qsTr("Create multi-page")
                              : assistant.projectType === 2 ? qsTr("Create animation")
                              : qsTr("Create illustration")
                        enabled: assistant.projectType >= 0
                        onClicked: assistant.createProject()
                    }
                }
            }
        }
    }
}
