import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Director
import Director.Core

Item {
    id: root
    property string selected: ""
    readonly property var character: {
        App.revision
        for (const c of App.characters) if (c.slug === selected) return c
        return null
    }
    onCharacterChanged: if (!character) Qt.callLater(() => { if (!root.character && App.characters.length > 0) root.selected = App.characters[0].slug })
    Component.onCompleted: if (App.characters.length > 0) selected = App.characters[0].slug

    property string importTarget: "" // "" = base sheet, else outfit slug

    FileDialog {
        id: importDialog
        title: qsTr("Import a character sheet")
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.webp)")]
        onAccepted: {
            if (root.importTarget === "") App.importCharacterSheet(root.selected, selectedFile)
            else App.importOutfitSheet(root.selected, root.importTarget, selectedFile)
        }
    }
    FileDialog {
        id: inspirationDialog
        title: qsTr("Add inspiration images")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.webp)")]
        onAccepted: { for (const f of selectedFiles) App.addCharacterInspiration(root.selected, f) }
    }
    PromptPreview {
        id: preview
        property string outfit: ""
        onGenerate: (key, text) => {
            if (outfit === "") App.generateCharacterSheet(root.selected, key, text)
            else App.generateOutfitSheet(root.selected, outfit, key, text)
        }
    }
    Popup {
        id: viewer
        property string source: ""
        anchors.centerIn: Overlay.overlay
        width: Overlay.overlay ? Overlay.overlay.width - 80 : 800
        height: Overlay.overlay ? Overlay.overlay.height - 80 : 600
        modal: true
        background: Rectangle { color: "#ee000000"; radius: Theme.radiusLarge }
        Image { anchors.fill: parent; anchors.margins: 10; source: viewer.source; fillMode: Image.PreserveAspectFit }
        MouseArea { anchors.fill: parent; onClicked: viewer.close() }
    }

    function generateSheet(outfit) {
        preview.outfit = outfit
        if (outfit === "")
            preview.openWith("image", ["image", "imageEdit"], "", (k) => App.composeCharacterSheet(root.selected, k))
        else
            preview.openWith("imageEdit", ["imageEdit"], "", (k) => App.composeOutfitSheet(root.selected, outfit, k))
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ------------------------------------------------------------- list
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 250
            color: Theme.bg
            Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.border }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                Text { text: qsTr("Characters"); color: Theme.text; font.pixelSize: Theme.fontLarge; font.weight: Font.Bold }
                RowLayout {
                    Layout.fillWidth: true
                    Field {
                        id: newName
                        Layout.fillWidth: true
                        placeholder: qsTr("New character name")
                        onAccepted: add()
                        function add() {
                            const s = App.addCharacter(text)
                            if (s) { root.selected = s; text = "" }
                        }
                    }
                    AppButton { kind: "primary"; glyph: "+"; onClicked: newName.add() }
                }
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    model: App.characters
                    delegate: ItemDelegate {
                        required property var modelData
                        width: ListView.view.width
                        height: 64
                        highlighted: modelData.slug === root.selected
                        onClicked: root.selected = modelData.slug
                        background: Rectangle { radius: Theme.radius; color: parent.highlighted ? Theme.accentSoft : parent.hovered ? Theme.hover : "transparent" }
                        contentItem: RowLayout {
                            spacing: 10
                            Rectangle {
                                Layout.preferredWidth: 72; Layout.preferredHeight: 44
                                radius: 6; color: Theme.sunken; clip: true
                                Image { anchors.fill: parent; source: App.url(modelData.sheet); fillMode: Image.PreserveAspectFit; sourceSize.width: 160; asynchronous: true }
                                Text { anchors.centerIn: parent; visible: !modelData.sheet; text: "☺"; color: Theme.textFaint; font.pixelSize: 20 }
                            }
                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                Text { text: modelData.name; color: Theme.text; font.pixelSize: Theme.fontBody; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text { text: qsTr("%n outfit(s)", "", (modelData.outfits || []).length); color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                            }
                        }
                    }
                }
            }
        }

        // ------------------------------------------------------------- detail
        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            active: root.character !== null
            sourceComponent: detail
        }
        EmptyState {
            visible: root.character === null
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignCenter
            glyph: "☺"
            title: qsTr("No characters yet")
            text: qsTr("Add a character, describe how they look, and generate a style sheet: front, side and back views on a plain background. Scenes reference these sheets automatically.")
        }
    }

    Component {
        id: detail
        ScrollView {
            id: scroll
            contentWidth: availableWidth
            clip: true
            readonly property var c: root.character

            ColumnLayout {
                width: scroll.availableWidth
                spacing: Theme.pad

                SectionHeader {
                    Layout.fillWidth: true
                    Layout.margins: 24
                    Layout.bottomMargin: 0
                    title: scroll.c ? scroll.c.name : ""
                    subtitle: qsTr("Reference in scenes as @%1 or just by name.").arg(scroll.c ? scroll.c.name.replace(/ /g, "") : "")
                    AppButton {
                        kind: "danger"; text: qsTr("Delete")
                        onClicked: confirmDelete.open()
                    }
                }

                Dialog {
                    id: confirmDelete
                    anchors.centerIn: Overlay.overlay
                    modal: true
                    title: qsTr("Delete %1?").arg(scroll.c ? scroll.c.name : "")
                    standardButtons: Dialog.Yes | Dialog.Cancel
                    Text { text: qsTr("This removes the character, its outfits and all generated sheets from the project folder."); color: Theme.text; wrapMode: Text.WordWrap; width: 360 }
                    onAccepted: App.removeCharacter(root.selected)
                }

                GridLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    columns: scroll.availableWidth > 980 ? 2 : 1
                    columnSpacing: Theme.pad
                    rowSpacing: Theme.pad

                    // ---- appearance
                    Card {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        title: qsTr("Appearance")
                        subtitle: qsTr("Only describe how they look. The sheet layout (front/side/back, plain background) and the vibe are added by the template.")
                        Field {
                            Layout.fillWidth: true
                            label: qsTr("Name")
                            key: root.selected
                            value: scroll.c ? scroll.c.name : ""
                            onEdited: (t, k) => App.updateCharacter(k, { name: t })
                        }
                        Field {
                            Layout.fillWidth: true
                            label: qsTr("Aliases (comma separated)")
                            placeholder: qsTr("e.g. Detective, Billy")
                            key: root.selected
                            value: scroll.c ? (scroll.c.aliases || []).join(", ") : ""
                            onEdited: (t, k) => App.updateCharacter(k, { aliases: t.split(",").map(s => s.trim()).filter(s => s.length) })
                        }
                        TextArea2 {
                            Layout.fillWidth: true
                            label: qsTr("Description")
                            dictationField: "character:" + root.selected
                            minHeight: 140
                            placeholder: qsTr("Age, build, face, hair, skin, distinctive features, default clothing and colors…")
                            key: root.selected
                            value: scroll.c ? scroll.c.description : ""
                            onEdited: (t, k) => App.updateCharacter(k, { description: t })
                        }
                        Text { text: qsTr("Inspiration images (optional, sent with the sheet prompt)"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 6
                            Repeater {
                                model: scroll.c ? (scroll.c.inspiration || []) : []
                                delegate: ImageTile {
                                    required property string modelData
                                    width: 90; height: 64
                                    source: App.url(modelData)
                                    fill: Image.PreserveAspectCrop
                                    onDeleteRequested: App.removeCharacterImage(root.selected, modelData)
                                    onClicked: { viewer.source = source; viewer.open() }
                                }
                            }
                            AppButton { compact: true; text: qsTr("+ Add"); onClicked: inspirationDialog.open() }
                        }

                        Text { text: qsTr("Voice"); color: Theme.textDim; font.pixelSize: Theme.fontSmall; Layout.topMargin: 6 }
                        ColumnLayout {
                            Layout.fillWidth: true
                            ModelPicker {
                                id: voiceModel
                                Layout.fillWidth: true
                                capability: "voice"
                                value: scroll.c && scroll.c.voice ? (scroll.c.voice.model || "") : ""
                                onPicked: (k) => App.updateCharacter(root.selected, { voice: Object.assign({}, scroll.c.voice || {}, { model: k }) })
                            }
                            ComboBox {
                                id: voiceCombo
                                Layout.fillWidth: true
                                readonly property var voices: { App.providersRevision; return App.voicesFor(voiceModel.value || App.defaultModel("voice")) }
                                model: voices
                                textRole: "name"
                                valueRole: "id"
                                displayText: currentIndex >= 0 ? currentText : (scroll.c && scroll.c.voice && scroll.c.voice.id ? scroll.c.voice.id : qsTr("Choose a voice"))
                                currentIndex: voices.findIndex(v => scroll.c && scroll.c.voice && v.id === scroll.c.voice.id)
                                onActivated: (i) => App.updateCharacter(root.selected, { voice: Object.assign({}, scroll.c.voice || {}, { id: voices[i].id, name: voices[i].name }) })
                            }
                        }
                    }

                    // ---- sheet
                    Card {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1.3
                        Layout.alignment: Qt.AlignTop
                        title: qsTr("Style sheet")
                        ImageTile {
                            Layout.fillWidth: true
                            Layout.preferredHeight: width * 9 / 16
                            source: scroll.c && scroll.c.sheet ? App.url(scroll.c.sheet) : ""
                            showDelete: false
                            onClicked: if (source) { viewer.source = source; viewer.open() }
                        }
                        RowLayout {
                            AppButton { kind: "primary"; glyph: "✦"; text: scroll.c && scroll.c.sheet ? qsTr("Generate another") : qsTr("Generate sheet"); onClicked: root.generateSheet("") }
                            AppButton { text: qsTr("Import image…"); onClicked: { root.importTarget = ""; importDialog.open() } }
                        }
                        Text {
                            visible: scroll.c && (scroll.c.history || []).length > 0
                            text: qsTr("History: click to view, “Use” to make it the sheet")
                            color: Theme.textDim; font.pixelSize: Theme.fontSmall
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 6
                            Repeater {
                                model: scroll.c ? (scroll.c.history || []).slice().reverse() : []
                                delegate: ImageTile {
                                    required property string modelData
                                    width: 120; height: 68
                                    source: App.url(modelData)
                                    selected: scroll.c && scroll.c.sheet === modelData
                                    showSelect: true
                                    onSelectRequested: App.setCharacterSheet(root.selected, modelData)
                                    onDeleteRequested: App.removeCharacterImage(root.selected, modelData)
                                    onClicked: { viewer.source = source; viewer.open() }
                                }
                            }
                        }
                    }
                }

                // ---- outfits
                Card {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    Layout.bottomMargin: 24
                    title: qsTr("Outfits")
                    subtitle: qsTr("Variants of the base sheet: the model keeps the same character and only changes the clothes. Use them in scenes with @%1:outfit or the cast dropdown.")
                              .arg(scroll.c ? scroll.c.name.replace(/ /g, "") : "")

                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        Text { text: qsTr("Presets:"); color: Theme.textDim; font.pixelSize: Theme.fontSmall; height: 26; verticalAlignment: Text.AlignVCenter }
                        Repeater {
                            model: App.outfitPresets
                            delegate: AppButton {
                                required property var modelData
                                compact: true
                                text: "+ " + modelData.name
                                onClicked: App.addOutfit(root.selected, modelData.name, modelData.prompt)
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Field { id: outfitName; Layout.preferredWidth: 220; placeholder: qsTr("Custom outfit name") }
                        Field { id: outfitPrompt; Layout.fillWidth: true; placeholder: qsTr("What it looks like") }
                        AppButton {
                            text: qsTr("Add")
                            enabled: outfitName.text.trim().length > 0
                            onClicked: { App.addOutfit(root.selected, outfitName.text, outfitPrompt.text); outfitName.text = ""; outfitPrompt.text = "" }
                        }
                    }

                    Repeater {
                        model: scroll.c ? (scroll.c.outfits || []) : []
                        delegate: Rectangle {
                            id: outfitCard
                            required property var modelData
                            Layout.fillWidth: true
                            implicitHeight: outfitRow.implicitHeight + 20
                            radius: Theme.radius
                            color: Theme.raised
                            border.color: Theme.border
                            RowLayout {
                                id: outfitRow
                                anchors.fill: parent
                                anchors.margins: 10
                                spacing: 12
                                ImageTile {
                                    Layout.preferredWidth: 220
                                    Layout.preferredHeight: 124
                                    source: outfitCard.modelData.sheet ? App.url(outfitCard.modelData.sheet) : ""
                                    showDelete: false
                                    onClicked: if (source) { viewer.source = source; viewer.open() }
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Field {
                                        Layout.fillWidth: true
                                        value: outfitCard.modelData.name
                                        onEdited: (t) => App.updateOutfit(root.selected, outfitCard.modelData.slug, { name: t })
                                    }
                                    TextArea2 {
                                        Layout.fillWidth: true
                                        minHeight: 54
                                        placeholder: qsTr("Describe the outfit")
                                        value: outfitCard.modelData.prompt || ""
                                        onEdited: (t) => App.updateOutfit(root.selected, outfitCard.modelData.slug, { prompt: t })
                                    }
                                    RowLayout {
                                        AppButton { compact: true; kind: "primary"; glyph: "✦"; text: qsTr("Generate"); enabled: !!(scroll.c && scroll.c.sheet); onClicked: root.generateSheet(outfitCard.modelData.slug) }
                                        AppButton { compact: true; text: qsTr("Import…"); onClicked: { root.importTarget = outfitCard.modelData.slug; importDialog.open() } }
                                        Text { text: "@" + (scroll.c ? scroll.c.name.replace(/ /g, "") : "") + ":" + outfitCard.modelData.slug; color: Theme.textFaint; font.pixelSize: Theme.fontSmall; font.family: Theme.mono }
                                        Item { Layout.fillWidth: true }
                                        AppButton { compact: true; kind: "danger"; text: qsTr("Remove"); onClicked: App.removeOutfit(root.selected, outfitCard.modelData.slug) }
                                    }
                                    Flow {
                                        Layout.fillWidth: true
                                        spacing: 4
                                        visible: (outfitCard.modelData.history || []).length > 1
                                        Repeater {
                                            model: (outfitCard.modelData.history || []).slice().reverse()
                                            delegate: ImageTile {
                                                required property string modelData
                                                width: 80; height: 45
                                                source: App.url(modelData)
                                                selected: outfitCard.modelData.sheet === modelData
                                                showSelect: true
                                                onSelectRequested: App.setOutfitSheet(root.selected, outfitCard.modelData.slug, modelData)
                                                onDeleteRequested: App.removeOutfitImage(root.selected, outfitCard.modelData.slug, modelData)
                                                onClicked: { viewer.source = source; viewer.open() }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
