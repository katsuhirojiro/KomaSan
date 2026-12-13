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

    signal cancelled()
    signal created(var params)

    function reset() {
        projectType = -1;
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

    component TypeCard: Rectangle {
        id: card
        property string title: ""
        property string subtitle: ""
        property string detail: ""
        property int kind: 0
        Layout.fillWidth: true
        Layout.fillHeight: true
        radius: 14
        color: hover.hovered ? "#20262f" : "#262626"
        border.color: hover.hovered ? "#4d7bd0" : "#2b323d"
        border.width: 1.5

        signal picked()

        HoverHandler { id: hover }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 8
            Label {
                text: card.title
                color: "#EFEDE7"
                font.pixelSize: 20
                font.bold: true
            }
            Label {
                text: card.subtitle
                color: "#B5B2AA"
                font.pixelSize: 13
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Item { Layout.fillHeight: true }
            Label {
                text: card.detail
                color: "#7f8b9d"
                font.pixelSize: 11
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
        }
        MouseArea {
            anchors.fill: parent
            onClicked: card.picked()
        }
    }

    // --- step one: the type ------------------------------------------------
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 14
        visible: assistant.projectType < 0

        Label {
            text: qsTr("New project")
            color: "#EFEDE7"
            font.pixelSize: 26
            font.bold: true
        }
        Label {
            text: qsTr("Three kinds of project, one application. Choose what you are making; "
                     + "the next screen asks only for what that project needs.")
            color: "#96a0b0"
            font.pixelSize: 13
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16

            TypeCard {
                objectName: "newTypeIllustration"
                title: qsTr("Illustration")
                subtitle: qsTr("One drawing, one canvas. Layers, brushes and vector strokes.")
                detail: qsTr("opens the Illustration workspace")
                onPicked: assistant.chooseType(0)
            }
            TypeCard {
                objectName: "newTypeStoryboard"
                title: qsTr("Multi page")
                subtitle: qsTr("A multi-page board. Optional image template repeated on every page.")
                detail: qsTr("opens the Storyboard workspace")
                onPicked: assistant.chooseType(1)
            }
            TypeCard {
                objectName: "newTypeAnimation"
                title: qsTr("Animation")
                subtitle: qsTr("Traditional 2D: a canvas, an X-sheet, frame rate and length.")
                detail: qsTr("opens the Animate workspace")
                onPicked: assistant.chooseType(2)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Button {
                objectName: "newProjectCancelButton"
                text: qsTr("Cancel")
                onClicked: assistant.cancelled()
            }
        }
    }

    // --- step two: the settings for that type ------------------------------
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 12
        visible: assistant.projectType >= 0

        RowLayout {
            Layout.fillWidth: true
            Button {
                objectName: "newProjectBackButton"
                text: qsTr("‹ Types")
                onClicked: assistant.projectType = -1
            }
            Label {
                objectName: "newProjectTitle"
                text: assistant.projectType === 0 ? qsTr("New illustration")
                    : assistant.projectType === 1 ? qsTr("New multi page")
                    : qsTr("New animation")
                color: "#EFEDE7"
                font.pixelSize: 22
                font.bold: true
                Layout.fillWidth: true
            }
        }

        // Presets: the sizes an artist actually starts from.
        RowLayout {
            spacing: 8
            Label { text: qsTr("Preset"); color: "#8B8882"; font.pixelSize: 12 }
            Button { objectName: "presetHd"; text: qsTr("Screen 1920×1200"); onClicked: assistant.applyPreset(4) }
            Button { objectName: "presetLandscape"; text: qsTr("Landscape 1920×1080"); onClicked: assistant.applyPreset(0) }
            Button { objectName: "presetA4"; text: qsTr("A4 300 dpi"); onClicked: assistant.applyPreset(1) }
            Button { objectName: "presetSquare"; text: qsTr("Square 2000"); onClicked: assistant.applyPreset(2) }
            Button { objectName: "presetTablet"; text: qsTr("1600×1200"); onClicked: assistant.applyPreset(3) }
            Item { Layout.fillWidth: true }
        }

        GridLayout {
            columns: 4
            columnSpacing: 10
            rowSpacing: 10

            Label { text: qsTr("Width (px)"); color: "#B5B2AA" }
            TextField {
                objectName: "projectWidthField"
                id: widthField
                Layout.preferredWidth: 120
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 1; top: 16384 }
            }
            Label { text: qsTr("Height (px)"); color: "#B5B2AA" }
            TextField {
                objectName: "projectHeightField"
                id: heightField
                Layout.preferredWidth: 120
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 1; top: 16384 }
            }

            Label { text: qsTr("Resolution (dpi)"); color: "#B5B2AA" }
            TextField {
                objectName: "projectDpiField"
                id: dpiField
                Layout.preferredWidth: 120
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 24; top: 2400 }
            }
            Label {
                objectName: "projectPhysicalSize"
                color: "#7f8b9d"
                text: qsTr("%1 × %2 mm when printed").arg(assistant.physicalWidthMm())
                                                     .arg(assistant.physicalHeightMm())
                Layout.columnSpan: 2
            }

            // Every type: the name it is saved under, and the stack it starts on.
            Label { text: qsTr("Name"); color: "#B5B2AA" }
            TextField {
                objectName: "projectTitleField"
                id: titleField
                Layout.preferredWidth: 160
                placeholderText: qsTr("Untitled")
            }
            Label { text: qsTr("Layers"); color: "#B5B2AA" }
            TextField {
                objectName: "projectLayersField"
                id: layersField
                Layout.preferredWidth: 120
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 1; top: 16 }
            }

            Label { text: qsTr("Layer template"); color: "#B5B2AA" }
            ComboBox {
                objectName: "projectLayerTemplate"
                Layout.preferredWidth: 180
                model: assistant.layerTemplates
                currentIndex: assistant.layerTemplateIndex
                onActivated: (index) => assistant.layerTemplateIndex = index
            }
            Label { text: qsTr("Resolution"); color: "#B5B2AA" }
            Label {
                objectName: "projectColourMode"
                color: "#8B8882"
                text: qsTr("RGB · 8 bit · sRGB")
            }

            // Multi page only
            Label {
                visible: assistant.projectType === 1
                text: qsTr("Pages"); color: "#B5B2AA"
            }
            TextField {
                objectName: "projectPagesField"
                id: pagesField
                visible: assistant.projectType === 1
                Layout.preferredWidth: 120
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 1; top: 64 }
            }
            Label {
                visible: assistant.projectType === 1
                text: qsTr("Template image (optional)"); color: "#B5B2AA"
            }
            TextField {
                objectName: "projectTemplateField"
                id: templateField
                visible: assistant.projectType === 1
                Layout.preferredWidth: 260
                placeholderText: qsTr("/path/to/reference.png")
            }

            // Animation only
            Label {
                visible: assistant.projectType === 2
                text: qsTr("Frame rate"); color: "#B5B2AA"
            }
            TextField {
                objectName: "projectFpsField"
                id: fpsField
                visible: assistant.projectType === 2
                Layout.preferredWidth: 120
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 1; top: 60 }
            }
            Label {
                visible: assistant.projectType === 2
                text: qsTr("Frames"); color: "#B5B2AA"
            }
            TextField {
                objectName: "projectFramesField"
                id: framesField
                visible: assistant.projectType === 2
                Layout.preferredWidth: 120
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 2; top: 2000 }
            }
            Label {
                visible: assistant.projectType === 2
                text: qsTr("Levels"); color: "#B5B2AA"
            }
            TextField {
                objectName: "projectLevelsField"
                id: levelsField
                visible: assistant.projectType === 2
                Layout.preferredWidth: 120
                inputMethodHints: Qt.ImhDigitsOnly
                validator: IntValidator { bottom: 1; top: 8 }
            }
        }

        Label {
            objectName: "newProjectError"
            Layout.fillWidth: true
            color: "#e08a6a"
            font.pixelSize: 12
            wrapMode: Text.WordWrap
            text: assistant.error
            visible: assistant.error.length > 0
        }

        Item { Layout.fillHeight: true }

        RowLayout {
            Layout.fillWidth: true
            Label {
                objectName: "newProjectSummary"
                Layout.fillWidth: true
                color: "#8B8882"
                font.pixelSize: 12
                wrapMode: Text.WordWrap
                text: assistant.projectType === 0
                      ? qsTr("One page, %1 × %2 px at %3 dpi.").arg(widthField.text)
                            .arg(heightField.text).arg(dpiField.text)
                      : assistant.projectType === 1
                        ? qsTr("%1 pages, %2 × %3 px at %4 dpi.").arg(pagesField.text)
                              .arg(widthField.text).arg(heightField.text).arg(dpiField.text)
                        : qsTr("%1 frames at %2 fps, %3 × %4 px at %5 dpi.")
                              .arg(framesField.text).arg(fpsField.text)
                              .arg(widthField.text).arg(heightField.text).arg(dpiField.text)
            }
            Button {
                objectName: "newProjectCancelButton2"
                text: qsTr("Cancel")
                onClicked: assistant.cancelled()
            }
            Button {
                objectName: "createProjectButton"
                text: qsTr("Create")
                highlighted: true
                onClicked: assistant.createProject()
            }
        }
    }
}
