import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtMultimedia
import Director
import Director.Core

Item {
    id: root
    signal openPreferences()

    readonly property string selected: App.currentScene
    readonly property var scene: {
        App.revision
        for (const s of App.scenes) if (s.slug === selected) return s
        return null
    }
    readonly property var selectedTake: {
        if (!scene) return null
        for (const t of scene.takes || []) if (t.id === scene.selectedTake) return t
        return null
    }
    readonly property var detectedCast: { App.revision; return scene ? App.resolveCast(scene.slug) : [] }
    property string editing: "" // edit id open in the graybox editor

    onSceneChanged: if (!scene) Qt.callLater(() => { if (!root.scene && App.scenes.length > 0) App.currentScene = App.scenes[0].slug })
    Component.onCompleted: if (!scene && App.scenes.length > 0) App.currentScene = App.scenes[0].slug

    function update(fields) { App.updateScene(selected, fields) }
    function previewPrompt() {
        preview.openWith("video", ["video", "motionRef"], scene ? (scene.model || "") : "", (k) => App.composeScene(root.selected, k))
    }
    function castRows() { return scene ? (scene.cast || []).slice() : [] }
    function charName(slug) { for (const c of App.characters) if (c.slug === slug) return c.name; return slug }
    function outfitsOf(slug) { for (const c of App.characters) if (c.slug === slug) return c.outfits || []; return [] }

    FileDialog {
        id: importTake
        title: qsTr("Import a video as a take")
        nameFilters: [qsTr("Videos (*.mp4 *.mov *.webm *.mkv *.m4v)")]
        onAccepted: App.importTake(root.selected, selectedFile)
    }
    PromptPreview {
        id: preview
        onGenerate: (key, text) => App.generateTake(root.selected, key, text)
    }
    MediaPlayer { id: audioPlayer; audioOutput: AudioOutput {} }

    function frameToNextScene() {
        const i = App.scenes.findIndex(s => s.slug === root.selected)
        if (i < 0 || i + 1 >= App.scenes.length) { App.toast(qsTr("This is the last scene."), "warning"); return }
        const f = App.grabFrame(root.selected, root.selectedTake.id, player.position)
        if (f) App.setSceneFrame(App.scenes[i + 1].slug, "first", f)
    }

    FileDialog {
        id: frameDialog
        property string which: "first"
        title: qsTr("Choose a frame image")
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.webp)")]
        onAccepted: App.importSceneFrame(root.selected, which, selectedFile)
    }

    PromptPreview {
        id: extendPreview
        onGenerate: (key, text) => App.extendTake(root.selected, extendDialog.take, extendInstruction.text, extendDialog.duration, key, text)
    }

    Dialog {
        id: extendDialog
        property string take: ""
        property int duration: 5
        function openFor(t) { take = t; open() }
        anchors.centerIn: Overlay.overlay
        width: 560
        modal: true
        title: qsTr("Extend %1").arg(take)
        background: Rectangle { color: Theme.panel; radius: Theme.radiusLarge; border.color: Theme.borderStrong }
        contentItem: ColumnLayout {
            spacing: Theme.gap
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.textDim
                text: qsTr("Generates a continuation that starts where this take ends. The result is added to the scene's cut right after it.")
            }
            TextArea2 {
                id: extendInstruction
                Layout.fillWidth: true
                label: qsTr("What happens next")
                mentions: true
                minHeight: 90
                placeholder: qsTr("e.g. @Bill turns to the jury and points at the door.")
            }
            RowLayout {
                ModelPicker { id: extendModel; Layout.fillWidth: true; label: qsTr("Model"); capability: "videoExtend"; onPicked: (k) => value = k }
                ColumnLayout {
                    Text { text: qsTr("Add"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                    ComboBox {
                        readonly property var opts: [3, 5, 8, 10]
                        model: opts.map(d => d + " s")
                        currentIndex: 1
                        onActivated: (i) => extendDialog.duration = opts[i]
                    }
                }
            }
        }
        footer: DialogButtonBox {
            background: null
            padding: Theme.pad
            AppButton {
                text: qsTr("Review prompt…")
                onClicked: {
                    extendDialog.close()
                    extendPreview.openWith("videoExtend", ["videoExtend"], extendModel.value,
                                           (k) => App.composeExtend(root.selected, extendDialog.take, extendInstruction.text, k))
                }
            }
            AppButton {
                kind: "primary"; glyph: "⇥"; text: qsTr("Extend")
                onClicked: { App.extendTake(root.selected, extendDialog.take, extendInstruction.text, extendDialog.duration, extendModel.value, ""); extendDialog.close() }
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // ------------------------------------------------------------- scene list
        Rectangle {
            visible: root.editing === ""
            Layout.fillHeight: true
            Layout.preferredWidth: 250
            color: Theme.bg
            Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.border }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                RowLayout {
                    Layout.fillWidth: true
                    Text { text: qsTr("Scenes"); color: Theme.text; font.pixelSize: Theme.fontLarge; font.weight: Font.Bold; Layout.fillWidth: true }
                    AppButton { kind: "primary"; glyph: "+"; text: qsTr("New"); compact: true; onClicked: App.currentScene = App.addScene("") }
                }
                ListView {
                    id: sceneList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    model: App.scenes
                    delegate: ItemDelegate {
                        id: sceneItem
                        required property var modelData
                        required property int index
                        width: ListView.view.width
                        height: 70
                        highlighted: modelData.slug === root.selected
                        onClicked: App.currentScene = modelData.slug
                        background: Rectangle { radius: Theme.radius; color: parent.highlighted ? Theme.accentSoft : parent.hovered ? Theme.hover : "transparent" }
                        readonly property var take: {
                            for (const t of modelData.takes || []) if (t.id === modelData.selectedTake) return t
                            return null
                        }
                        contentItem: RowLayout {
                            spacing: 8
                            Text { text: sceneItem.index + 1; color: Theme.textFaint; font.pixelSize: Theme.fontSmall; Layout.preferredWidth: 14 }
                            Rectangle {
                                Layout.preferredWidth: 80; Layout.preferredHeight: 45
                                radius: 6; color: Theme.sunken; clip: true
                                Image { anchors.fill: parent; source: sceneItem.take ? App.thumbnail(sceneItem.take.video, App.thumbRevision) : ""; fillMode: Image.PreserveAspectCrop; asynchronous: true }
                                Text { anchors.centerIn: parent; visible: !sceneItem.take; text: "▣"; color: Theme.textFaint; font.pixelSize: 18 }
                            }
                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                Text { text: sceneItem.modelData.title; color: Theme.text; font.pixelSize: Theme.fontBody; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text { text: qsTr("%n take(s)", "", (sceneItem.modelData.takes || []).length); color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                            }
                            ColumnLayout {
                                spacing: 0
                                visible: sceneItem.hovered || sceneItem.highlighted
                                AppButton { compact: true; kind: "ghost"; glyph: "▴"; implicitHeight: 20; enabled: sceneItem.index > 0; onClicked: App.moveScene(sceneItem.modelData.slug, sceneItem.index - 1) }
                                AppButton { compact: true; kind: "ghost"; glyph: "▾"; implicitHeight: 20; enabled: sceneItem.index < App.scenes.length - 1; onClicked: App.moveScene(sceneItem.modelData.slug, sceneItem.index + 1) }
                            }
                        }
                    }
                }
            }
        }

        EmptyState {
            visible: root.scene === null
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignCenter
            glyph: "▣"
            title: qsTr("No scenes yet")
            text: qsTr("A scene is one generated clip. Describe what happens, mention characters with @Name, pick the location, and Director builds the VIBE / CHARACTERS / SETTING / SCENE prompt with the right reference sheets.")
            AppButton { kind: "primary"; text: qsTr("New scene"); onClicked: App.currentScene = App.addScene("") }
        }

        // ------------------------------------------------------------- editor
        ScrollView {
            id: scroll
            visible: root.scene !== null && root.editing === ""
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                width: scroll.availableWidth
                spacing: Theme.pad

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: 24
                    Layout.bottomMargin: 0
                    Field {
                        Layout.fillWidth: true
                        input.font.pixelSize: Theme.fontTitle
                        input.font.weight: Font.Bold
                        value: root.scene ? root.scene.title : ""
                        onEdited: (t) => root.update({ title: t })
                    }
                    AppButton { kind: "danger"; text: qsTr("Delete scene"); onClicked: App.removeScene(root.selected) }
                }

                // ---- player + takes
                Card {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    title: qsTr("Takes")
                    VideoPlayer {
                        id: player
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(440, scroll.availableWidth * 0.42)
                        source: root.selectedTake && root.selectedTake.video ? App.url(root.selectedTake.video) : ""
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: root.selectedTake !== null
                        Text {
                            Layout.fillWidth: true
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            elide: Text.ElideRight
                            text: root.selectedTake ? (root.selectedTake.imported ? qsTr("Imported: %1").arg(root.selectedTake.imported)
                                                       : qsTr("%1 · %2%3").arg(root.selectedTake.id).arg(root.selectedTake.provider + ":" + root.selectedTake.model)
                                                         .arg(root.selectedTake.edit ? qsTr(" · graybox edit of %1").arg(root.selectedTake.parentTake) : "")) : ""
                        }
                        AppButton { compact: true; text: qsTr("Set in"); onClicked: App.updateTake(root.selected, root.selectedTake.id, { "in": player.position }) }
                        AppButton { compact: true; text: qsTr("Set out"); onClicked: App.updateTake(root.selected, root.selectedTake.id, { out: player.position }) }
                        AppButton {
                            compact: true; text: qsTr("+ Add to cut")
                            onClicked: App.addClip(root.selected, root.selectedTake.id)
                            ToolTip.visible: hovered; ToolTip.text: qsTr("Append this take to the scene's cut (see the Timeline).")
                        }
                        AppButton {
                            compact: true; glyph: "⇥"; text: qsTr("Extend…")
                            onClicked: extendDialog.openFor(root.selectedTake.id)
                        }
                        AppButton {
                            compact: true; kind: "primary"; glyph: "▨"; text: qsTr("Graybox edit")
                            enabled: App.ffmpegAvailable
                            onClicked: root.editing = App.createEdit(root.selected, root.selectedTake.id)
                        }
                    }
                    RowLayout {
                        visible: root.selectedTake !== null
                        Layout.fillWidth: true
                        Text { text: qsTr("Frame at playhead:"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                        AppButton { compact: true; text: qsTr("Use as next scene's first frame"); enabled: App.ffmpegAvailable; onClicked: root.frameToNextScene() }
                        AppButton { compact: true; text: qsTr("Use as this scene's last frame"); enabled: App.ffmpegAvailable; onClicked: { const f = App.grabFrame(root.selected, root.selectedTake.id, player.position); if (f) App.setSceneFrame(root.selected, "last", f) } }
                        Item { Layout.fillWidth: true }
                    }
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 104
                        ScrollBar.vertical.policy: ScrollBar.AlwaysOff
                        Row {
                            spacing: 8
                            Repeater {
                                model: root.scene ? (root.scene.takes || []).slice().reverse() : []
                                delegate: ImageTile {
                                    required property var modelData
                                    width: 150; height: 86
                                    source: App.thumbnail(modelData.video, App.thumbRevision)
                                    fill: Image.PreserveAspectCrop
                                    badge: modelData.id.replace("take-", "#") + (modelData.edit ? " ▨" : "")
                                    selected: root.scene.selectedTake === modelData.id
                                    onClicked: App.selectTake(root.selected, modelData.id)
                                    onDeleteRequested: App.removeTake(root.selected, modelData.id)
                                }
                            }
                            Rectangle {
                                width: 150; height: 86; radius: Theme.radius; color: "transparent"; border.color: Theme.borderStrong
                                Text { anchors.centerIn: parent; text: qsTr("+ Import video"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: importTake.open() }
                            }
                        }
                    }
                    // ---- the scene's cut
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        readonly property var clips: { App.revision; return root.scene ? App.sceneClips(root.selected) : [] }
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: root.scene && root.scene.clips && root.scene.clips.length
                                      ? qsTr("Cut: %n clip(s)", "", parent.parent.clips.length)
                                      : qsTr("Cut: the selected take (add takes to build a longer cut)")
                                color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                Layout.fillWidth: true
                            }
                            AppButton {
                                visible: !!(root.scene && root.scene.clips && root.scene.clips.length > 0)
                                compact: true; kind: "ghost"; text: qsTr("Reset to selected take")
                                onClicked: App.resetCut(root.selected)
                            }
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 6
                            Repeater {
                                model: parent.parent.clips
                                delegate: Rectangle {
                                    required property var modelData
                                    required property int index
                                    height: 28
                                    width: clipRow.implicitWidth + 14
                                    radius: 14
                                    color: Theme.raised
                                    border.color: Theme.borderStrong
                                    Row {
                                        id: clipRow
                                        anchors.centerIn: parent
                                        spacing: 6
                                        Text { text: (index + 1) + "."; color: Theme.textFaint; font.pixelSize: Theme.fontSmall; anchors.verticalCenter: parent.verticalCenter }
                                        Text { text: modelData.take.replace("take-", "#"); color: Theme.text; font.pixelSize: Theme.fontSmall; font.weight: Font.DemiBold; anchors.verticalCenter: parent.verticalCenter }
                                        Text { text: modelData["in"].toFixed(1) + "–" + modelData.out.toFixed(1) + "s"; color: Theme.textDim; font.pixelSize: Theme.fontSmall; anchors.verticalCenter: parent.verticalCenter }
                                        AppButton { compact: true; kind: "ghost"; glyph: "✕"; implicitHeight: 20; onClicked: App.removeClip(root.selected, modelData.id) }
                                    }
                                }
                            }
                        }
                    }
                    ColumnLayout {
                        visible: root.scene && (root.scene.edits || []).length > 0
                        Layout.fillWidth: true
                        spacing: 4
                        Text { text: qsTr("Graybox edits"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 6
                            Repeater {
                                model: root.scene ? (root.scene.edits || []) : []
                                delegate: AppButton {
                                    required property var modelData
                                    compact: true
                                    text: modelData.id + " (" + modelData.take + ")" + (App.busyEdits[root.selected + "/" + modelData.id] !== undefined ? " …" : "")
                                    onClicked: root.editing = modelData.id
                                }
                            }
                        }
                    }
                }

                // ---- description and cast
                Card {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    title: qsTr("Scene")
                    TextArea2 {
                        Layout.fillWidth: true
                        label: qsTr("What happens")
                        minHeight: 130
                        mentions: true
                        dictationField: "scene:" + root.selected
                        placeholder: qsTr("e.g. @Bill:courtroom paces in front of the jury, then slams a folder on the table. Slow push-in, low angle.")
                        value: root.scene ? (root.scene.description || "") : ""
                        onEdited: (t) => root.update({ description: t })
                    }

                    Text { text: qsTr("Cast (from the cast list and names found in the text)"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 6
                        Repeater {
                            model: root.detectedCast
                            delegate: Rectangle {
                                required property var modelData
                                height: 30
                                width: chipRow.implicitWidth + 16
                                radius: 15
                                color: Theme.raised
                                border.color: modelData.source === "mention" ? Theme.info : Theme.borderStrong
                                Row {
                                    id: chipRow
                                    anchors.centerIn: parent
                                    spacing: 6
                                    Text { text: modelData.name; color: Theme.text; font.pixelSize: Theme.fontSmall + 1; font.weight: Font.DemiBold }
                                    Text {
                                        text: {
                                            if (!modelData.outfit) return qsTr("base look")
                                            for (const o of root.outfitsOf(modelData.character)) if (o.slug === modelData.outfit) return o.name
                                            return modelData.outfit
                                        }
                                        color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                    }
                                    Text { text: modelData.source === "mention" ? qsTr("· from text") : ""; color: Theme.info; font.pixelSize: Theme.fontSmall }
                                }
                            }
                        }
                        Text { visible: root.detectedCast.length === 0; text: qsTr("No characters yet: mention one with @ or add a row below."); color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                    }

                    Repeater {
                        model: root.scene ? (root.scene.cast || []) : []
                        delegate: RowLayout {
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            ComboBox {
                                Layout.preferredWidth: 220
                                model: App.characters
                                textRole: "name"
                                currentIndex: App.characters.findIndex(c => c.slug === modelData.character)
                                onActivated: (i) => { const rows = root.castRows(); rows[index] = { character: App.characters[i].slug, outfit: "" }; root.update({ cast: rows }) }
                            }
                            ComboBox {
                                Layout.preferredWidth: 220
                                readonly property var opts: [{ slug: "", name: qsTr("Base look") }].concat(root.outfitsOf(modelData.character))
                                model: opts
                                textRole: "name"
                                currentIndex: Math.max(0, opts.findIndex(o => o.slug === (modelData.outfit || "")))
                                onActivated: (i) => { const rows = root.castRows(); rows[index] = { character: modelData.character, outfit: opts[i].slug }; root.update({ cast: rows }) }
                            }
                            AppButton { compact: true; kind: "ghost"; glyph: "✕"; onClicked: { const rows = root.castRows(); rows.splice(index, 1); root.update({ cast: rows }) } }
                            Item { Layout.fillWidth: true }
                        }
                    }
                    AppButton {
                        compact: true
                        text: qsTr("+ Add cast member")
                        enabled: App.characters.length > 0
                        onClicked: { const rows = root.castRows(); rows.push({ character: App.characters[0].slug, outfit: "" }); root.update({ cast: rows }) }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.pad
                        ColumnLayout {
                            spacing: 4
                            Text { text: qsTr("Location (setting)"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                            ComboBox {
                                Layout.preferredWidth: 260
                                readonly property var opts: [{ slug: "", name: qsTr("(none)") }].concat(App.locations)
                                model: opts
                                textRole: "name"
                                currentIndex: Math.max(0, opts.findIndex(l => root.scene && l.slug === (root.scene.location || "")))
                                onActivated: (i) => root.update({ location: opts[i].slug })
                            }
                        }
                        Field {
                            Layout.fillWidth: true
                            label: qsTr("Extra style for this scene (added to the vibe)")
                            placeholder: qsTr("e.g. flashback: desaturated, soft focus")
                            value: root.scene ? (root.scene.vibeExtra || "") : ""
                            onEdited: (t) => root.update({ vibeExtra: t })
                        }
                    }
                }

                // ---- performances and dialogue
                Card {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    title: qsTr("Performance & dialogue")
                    subtitle: qsTr("Attach a recording of yourself to drive a character's motion and expressions, and write lines to voice.")

                    Repeater {
                        model: root.scene ? (root.scene.performances || []) : []
                        delegate: RowLayout {
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            Text { text: "◉"; color: Theme.accent }
                            ComboBox {
                                Layout.preferredWidth: 240
                                model: App.performances
                                textRole: "name"
                                currentIndex: App.performances.findIndex(p => p.slug === modelData.performance)
                                onActivated: (i) => { const rows = (root.scene.performances || []).slice(); rows[index] = { performance: App.performances[i].slug, character: modelData.character || "" }; root.update({ performances: rows }) }
                            }
                            Text { text: qsTr("drives"); color: Theme.textDim }
                            ComboBox {
                                Layout.preferredWidth: 200
                                readonly property var opts: [{ slug: "", name: qsTr("(main character)") }].concat(App.characters)
                                model: opts
                                textRole: "name"
                                currentIndex: Math.max(0, opts.findIndex(c => c.slug === (modelData.character || "")))
                                onActivated: (i) => { const rows = (root.scene.performances || []).slice(); rows[index] = { performance: modelData.performance, character: opts[i].slug }; root.update({ performances: rows }) }
                            }
                            AppButton { compact: true; kind: "ghost"; glyph: "✕"; onClicked: { const rows = (root.scene.performances || []).slice(); rows.splice(index, 1); root.update({ performances: rows }) } }
                            Item { Layout.fillWidth: true }
                        }
                    }
                    AppButton {
                        compact: true
                        text: App.performances.length ? qsTr("+ Attach performance") : qsTr("Record a performance first (Performances section)")
                        enabled: App.performances.length > 0
                        onClicked: { const rows = (root.scene.performances || []).slice(); rows.push({ performance: App.performances[0].slug, character: "" }); root.update({ performances: rows }) }
                    }

                    Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border; Layout.topMargin: 6; Layout.bottomMargin: 6 }

                    Repeater {
                        model: root.scene ? (root.scene.dialogue || []) : []
                        delegate: RowLayout {
                            id: lineRow
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            function patch(fields) {
                                const rows = (root.scene.dialogue || []).slice()
                                rows[index] = Object.assign({}, rows[index], fields)
                                root.update({ dialogue: rows })
                            }
                            ComboBox {
                                Layout.preferredWidth: 170
                                model: App.characters
                                textRole: "name"
                                currentIndex: App.characters.findIndex(c => c.slug === lineRow.modelData.character)
                                onActivated: (i) => lineRow.patch({ character: App.characters[i].slug, audio: "" })
                            }
                            Field {
                                Layout.fillWidth: true
                                placeholder: qsTr("Line of dialogue")
                                value: lineRow.modelData.line || ""
                                onEdited: (t) => lineRow.patch({ line: t, audio: "" })
                            }
                            SpinBox {
                                from: 0; to: 600; stepSize: 5
                                value: Math.round((lineRow.modelData.offset || 0) * 10)
                                editable: true
                                Layout.preferredWidth: 110
                                textFromValue: (v) => (v / 10).toFixed(1) + "s"
                                valueFromText: (t) => Math.round(parseFloat(t) * 10)
                                onValueModified: lineRow.patch({ offset: value / 10 })
                                ToolTip.visible: hovered; ToolTip.text: qsTr("When the line starts within the clip (for export)")
                            }
                            AppButton { compact: true; glyph: "🗣"; text: lineRow.modelData.audio ? qsTr("Redo") : qsTr("Voice"); onClicked: App.generateVoiceLine(root.selected, lineRow.index) }
                            AppButton { compact: true; kind: "ghost"; glyph: "▶"; visible: !!lineRow.modelData.audio; onClicked: { audioPlayer.source = App.url(lineRow.modelData.audio); audioPlayer.play() } }
                            AppButton { compact: true; kind: "ghost"; glyph: "✕"; onClicked: { const rows = (root.scene.dialogue || []).slice(); rows.splice(lineRow.index, 1); root.update({ dialogue: rows }) } }
                        }
                    }
                    AppButton {
                        compact: true
                        text: qsTr("+ Add line")
                        enabled: App.characters.length > 0
                        onClicked: { const rows = (root.scene.dialogue || []).slice(); rows.push({ character: (root.detectedCast[0] || App.characters[0]).character || App.characters[0].slug, line: "" }); root.update({ dialogue: rows }) }
                    }
                }

                // ---- generation
                Card {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    Layout.bottomMargin: 24
                    title: qsTr("Generate")
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.pad
                        ModelPicker {
                            Layout.fillWidth: true
                            label: qsTr("Video model")
                            capability: "video"
                            capabilities: ["video", "motionRef"]
                            value: root.scene ? (root.scene.model || "") : ""
                            onPicked: (k) => root.update({ model: k })
                        }
                        ColumnLayout {
                            spacing: 4
                            Text { text: qsTr("Duration"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                            ComboBox {
                                readonly property var opts: [4, 5, 6, 8, 10, 15]
                                model: opts.map(d => d + " s")
                                currentIndex: Math.max(0, opts.indexOf(root.scene && root.scene.params ? (root.scene.params.duration || 8) : 8))
                                onActivated: (i) => root.update({ params: Object.assign({}, root.scene.params || {}, { duration: opts[i] }) })
                            }
                        }
                        ColumnLayout {
                            spacing: 4
                            Text { text: qsTr("Resolution"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                            ComboBox {
                                readonly property var opts: ["720p", "1080p"]
                                model: opts
                                currentIndex: Math.max(0, opts.indexOf(root.scene && root.scene.params ? (root.scene.params.resolution || "720p") : "720p"))
                                onActivated: (i) => root.update({ params: Object.assign({}, root.scene.params || {}, { resolution: opts[i] }) })
                            }
                        }
                    }
                    // ---- first / last frame control
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.pad
                        readonly property var info: { App.providersRevision; return App.modelInfo(root.scene && root.scene.model ? root.scene.model : App.defaultModel("video")) }
                        Repeater {
                            model: [{ which: "first", label: qsTr("First frame") }, { which: "last", label: qsTr("Last frame") }]
                            delegate: ColumnLayout {
                                required property var modelData
                                readonly property string rel: root.scene && root.scene.params ? (root.scene.params[modelData.which + "Frame"] || "") : ""
                                readonly property bool supported: modelData.which === "first" ? !!parent.info.firstFrame : !!parent.info.lastFrame
                                spacing: 4
                                Text {
                                    text: modelData.label + (supported ? "" : qsTr(" (not supported by this model)"))
                                    color: supported ? Theme.textDim : Theme.warning
                                    font.pixelSize: Theme.fontSmall
                                }
                                ImageTile {
                                    width: 200; height: 112
                                    source: rel ? App.url(rel) : ""
                                    showDelete: rel !== ""
                                    onDeleteRequested: App.setSceneFrame(root.selected, modelData.which, "")
                                }
                                RowLayout {
                                    AppButton {
                                        visible: modelData.which === "first"
                                        compact: true; text: qsTr("From previous scene")
                                        enabled: App.ffmpegAvailable
                                        onClicked: App.useLastFrameOfPreviousScene(root.selected)
                                    }
                                    AppButton { compact: true; text: qsTr("Import…"); onClicked: { frameDialog.which = modelData.which; frameDialog.open() } }
                                }
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            color: Theme.textFaint
                            font.pixelSize: Theme.fontSmall
                            text: qsTr("Pin where the shot starts and ends for continuity between scenes. Grab frames from any take with the buttons under the player.")
                        }
                    }

                    RowLayout {
                        AppButton {
                            text: qsTr("Preview prompt")
                            onClicked: root.previewPrompt()
                        }
                        AppButton {
                            kind: "primary"; glyph: "✦"; text: qsTr("Generate take")
                            onClicked: App.generateTake(root.selected, "", "")
                        }
                        Text {
                            Layout.leftMargin: 8
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: qsTr("Results appear under Takes when ready. Track progress in Jobs (Ctrl+J).")
                            color: Theme.textFaint; font.pixelSize: Theme.fontSmall
                        }
                    }
                }
            }
        }

        Loader {
            visible: root.editing !== ""
            active: root.editing !== "" && root.scene !== null
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceComponent: GrayboxEditor {
                scene: root.selected
                editId: root.editing
                onDone: root.editing = ""
            }
        }
    }
}
