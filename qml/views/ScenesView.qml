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
    // The scene's cuts (shots), and the one being worked on: its takes are listed and generated.
    readonly property var cuts: { App.revision; return scene ? App.sceneCuts(scene.slug) : [] }
    readonly property var cut: { for (const c of cuts) if (c.current) return c; return cuts.length ? cuts[0] : null }
    readonly property int cutIndex: cut ? cuts.findIndex(c => c.id === cut.id) : -1
    function cutOf(t) { return t.cut && cuts.some(c => c.id === t.cut) ? t.cut : (cuts.length ? cuts[0].id : "") }
    readonly property var cutTakes: scene && cut ? (scene.takes || []).filter(t => cutOf(t) === cut.id) : []
    readonly property var cutParams: cut && cut.params ? cut.params : ({})
    function updateCut(fields) { if (cut) App.updateCut(selected, cut.id, fields) }
    property string editing: "" // edit id open in the graybox editor

    onSceneChanged: if (!scene) Qt.callLater(() => { if (!root.scene && App.scenes.length > 0) App.currentScene = App.scenes[0].slug })
    Component.onCompleted: if (!scene && App.scenes.length > 0) App.currentScene = App.scenes[0].slug

    function update(fields) { App.updateScene(selected, fields) }
    function previewPrompt() {
        preview.openWith("video", ["video", "motionRef"], scene ? (scene.model || "") : "", (k) => App.composeScene(root.selected, k, root.cut ? root.cut.id : ""))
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
        onGenerate: (key, text) => App.generateTake(root.selected, key, text, root.cut ? root.cut.id : "")
    }
    MediaPlayer { id: audioPlayer; audioOutput: AudioOutput {} }

    Dialog {
        id: deleteCut
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Delete cut %1?").arg(root.cutIndex + 1)
        standardButtons: Dialog.Yes | Dialog.Cancel
        Text {
            width: 360
            wrapMode: Text.WordWrap
            color: Theme.text
            text: qsTr("Its %n take(s) are deleted too. Undo brings them back.", "", root.cut ? root.cut.takeCount : 0)
        }
        onAccepted: App.removeCut(root.selected, root.cut.id)
    }

    // Asks before deleting a scene (it takes its cuts and takes with it).
    Dialog {
        id: deleteScene
        property var scene: null
        function ask(sc) { scene = sc; open() }
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Delete “%1”?").arg(scene ? scene.title : "")
        standardButtons: Dialog.Yes | Dialog.Cancel
        Text {
            width: 360
            wrapMode: Text.WordWrap
            color: Theme.text
            text: qsTr("The scene and its %n take(s) are deleted. Undo (Ctrl+Z) brings them back.", "", deleteScene.scene ? (deleteScene.scene.takes || []).length : 0)
        }
        onAccepted: if (scene) App.removeScene(scene.slug)
    }

    // From the Jobs panel: open an edit in the graybox editor, or play the take now shown.
    property bool playPending: false
    function reveal(edit, play) {
        root.editing = edit
        if (!play || edit !== "") return
        playPending = true
        Qt.callLater(startPending)
    }
    function startPending() {
        const st = player.player.mediaStatus
        if (playPending && (st === MediaPlayer.LoadedMedia || st === MediaPlayer.BufferedMedia || st === MediaPlayer.EndOfMedia)) {
            playPending = false
            player.player.play()
        }
    }
    Connections {
        target: player.player
        function onMediaStatusChanged() { if (root.playPending) Qt.callLater(root.startPending) }
    }

    // Right-click menu of a take tile.
    Menu {
        id: takeMenu
        property var take: null
        readonly property bool alone: take !== null && root.cutTakes.length < 2
        function openFor(t, item, pos) { take = t; popup(item, pos.x, pos.y) }
        MenuItem {
            text: qsTr("Choose for this cut")
            enabled: takeMenu.take !== null && root.scene && root.scene.selectedTake !== takeMenu.take.id
            onTriggered: App.selectTake(root.selected, takeMenu.take.id)
        }
        MenuItem {
            text: qsTr("Make it its own cut")
            enabled: !takeMenu.alone
            ToolTip.visible: hovered
            ToolTip.delay: 500
            ToolTip.text: takeMenu.alone ? qsTr("It is this cut's only take, so it already plays as its own cut.")
                                         : qsTr("Moves the take into a new cut right after this one, so both takes play (trim each as you like).")
            onTriggered: App.takeToCut(root.selected, takeMenu.take.id)
        }
        MenuItem {
            text: qsTr("Add to sequence")
            onTriggered: App.addClip(root.selected, takeMenu.take.id)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Extend…")
            onTriggered: extendDialog.openFor(takeMenu.take.id)
        }
        MenuItem {
            text: qsTr("Graybox edit")
            enabled: App.ffmpegAvailable
            onTriggered: root.editing = App.createEdit(root.selected, takeMenu.take.id)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Delete take")
            onTriggered: App.removeTake(root.selected, takeMenu.take.id)
        }
    }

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
                DurationSlider {
                    Layout.preferredWidth: 200
                    label: qsTr("Add")
                    model: extendModel.value || App.defaultModel("videoExtend")
                    value: extendDialog.duration
                    onMoved: (s) => extendDialog.duration = s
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
                            // The scene's first shot: the first cut with a chosen take.
                            const picks = (modelData.cuts || []).map(c => c.selectedTake).filter(t => !!t).concat([modelData.selectedTake])
                            for (const id of picks) for (const t of modelData.takes || []) if (t.id === id) return t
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
                            AppButton {
                                visible: sceneItem.hovered || sceneItem.highlighted
                                compact: true; kind: "ghost"; glyph: "✕"
                                ToolTip.visible: hovered; ToolTip.delay: 500; ToolTip.text: qsTr("Delete scene")
                                onClicked: deleteScene.ask(sceneItem.modelData)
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
            text: qsTr("A scene is one generated clip. Describe what happens, mention characters with @Name, pick the location, and Genesis Studio builds the VIBE / CHARACTERS / SETTING / SCENE prompt with the right reference sheets.")
            AppButton { kind: "primary"; text: qsTr("New scene"); onClicked: App.currentScene = App.addScene("") }
        }

        // ------------------------------------------------------------- editor
        ColumnLayout {
            visible: root.scene !== null && root.editing === ""
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

        ScrollView {
            id: scroll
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
                        key: root.selected
                        value: root.scene ? root.scene.title : ""
                        onEdited: (t, k) => App.updateScene(k, { title: t })
                    }
                    AppButton { kind: "danger"; text: qsTr("Delete scene"); onClicked: deleteScene.ask(root.scene) }
                }

                // ---- player + takes
                Card {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    title: qsTr("Cuts & takes")
                    subtitle: qsTr("A scene is a run of cuts (shots). Each cut has its own takes: iterate on them, and the one you pick plays in the scene.")

                    // ---- the cuts, in order
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 118
                        ScrollBar.vertical.policy: ScrollBar.AlwaysOff
                        Row {
                            spacing: 8
                            Repeater {
                                model: root.cuts
                                delegate: Rectangle {
                                    id: cutTile
                                    required property var modelData
                                    required property int index
                                    width: 170; height: 108
                                    radius: Theme.radius
                                    color: modelData.current ? Theme.raised : Theme.panel
                                    border.color: modelData.current ? Theme.accent : Theme.borderStrong
                                    border.width: modelData.current ? 2 : 1
                                    Image {
                                        id: cutThumb
                                        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 4 }
                                        height: 66
                                        fillMode: Image.PreserveAspectCrop
                                        clip: true
                                        source: cutTile.modelData.video ? App.thumbnail(cutTile.modelData.video, App.thumbRevision) : ""
                                        Rectangle {
                                            anchors.fill: parent
                                            visible: !cutTile.modelData.video
                                            color: Theme.bg
                                            Text { anchors.centerIn: parent; text: qsTr("No take yet"); color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                                        }
                                    }
                                    Text {
                                        anchors { left: parent.left; right: parent.right; top: cutThumb.bottom; margins: 6; topMargin: 4 }
                                        text: (cutTile.index + 1) + ". " + (cutTile.modelData.title || cutTile.modelData.description || qsTr("Cut %1").arg(cutTile.index + 1))
                                        color: Theme.text; font.pixelSize: Theme.fontSmall; font.weight: Font.DemiBold
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 6; bottomMargin: 4 }
                                        text: qsTr("%n take(s)", "", cutTile.modelData.takeCount)
                                              + (cutTile.modelData.duration > 0 ? " · " + cutTile.modelData.duration.toFixed(1) + "s" : "")
                                        color: Theme.textDim; font.pixelSize: Theme.fontSmall - 1
                                    }
                                    MouseArea {
                                        anchors.fill: parent
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: App.selectCut(root.selected, cutTile.modelData.id)
                                    }
                                }
                            }
                            Rectangle {
                                width: 110; height: 108; radius: Theme.radius; color: "transparent"; border.color: Theme.borderStrong
                                Text { anchors.centerIn: parent; text: qsTr("+ Cut"); color: Theme.textDim }
                                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: App.addCut(root.selected, root.cut ? root.cut.id : "") }
                                ToolTip.visible: hoverCut.hovered; ToolTip.text: qsTr("Add a cut after the selected one")
                                HoverHandler { id: hoverCut }
                            }
                        }
                    }

                    // ---- the selected cut
                    RowLayout {
                        Layout.fillWidth: true
                        visible: root.cut !== null
                        Field {
                            Layout.fillWidth: true
                            label: qsTr("Cut %1 title").arg(root.cutIndex + 1)
                            placeholder: qsTr("e.g. Badge close-up")
                            key: root.selected + "/" + (root.cut ? root.cut.id : "")
                            value: root.cut ? (root.cut.title || "") : ""
                            onEdited: (t, k) => App.updateCut(k.split("/")[0], k.split("/")[1], { title: t })
                        }
                        AppButton { compact: true; kind: "ghost"; glyph: "◀"; enabled: root.cutIndex > 0; onClicked: App.moveCut(root.selected, root.cut.id, root.cutIndex - 1)
                                    ToolTip.visible: hovered; ToolTip.text: qsTr("Move earlier") }
                        AppButton { compact: true; kind: "ghost"; glyph: "▶"; enabled: root.cutIndex >= 0 && root.cutIndex < root.cuts.length - 1; onClicked: App.moveCut(root.selected, root.cut.id, root.cutIndex + 1)
                                    ToolTip.visible: hovered; ToolTip.text: qsTr("Move later") }
                        AppButton { compact: true; kind: "danger"; text: qsTr("Delete cut"); enabled: root.cuts.length > 1; onClicked: deleteCut.open() }
                    }
                    TextArea2 {
                        Layout.fillWidth: true
                        visible: root.cut !== null
                        label: qsTr("This cut (the shot to generate; the scene description below is the context)")
                        minHeight: 70
                        mentions: true
                        placeholder: root.cuts.length > 1 ? qsTr("e.g. Close on @BuckJohnson's sheriff badge bouncing as he rides at dusk.")
                                                          : qsTr("Optional: describe this shot. Leave empty to generate from the scene description alone.")
                        key: root.selected + "/" + (root.cut ? root.cut.id : "")
                        value: root.cut ? (root.cut.description || "") : ""
                        onEdited: (t, k) => App.updateCut(k.split("/")[0], k.split("/")[1], { description: t })
                    }
                    VideoPlayer {
                        id: player
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(440, scroll.availableWidth * 0.42)
                        source: root.selectedTake && root.selectedTake.video ? App.url(root.selectedTake.video) : ""
                        scrubBandHeight: sectionStrip.sections.length ? 34 : 0

                        // Edited sections: one dropdown per section to show the original or an edit.
                        Item {
                            id: sectionStrip
                            parent: player.scrubBand
                            width: parent ? parent.width : 0
                            readonly property var sections: { App.revision; return root.selectedTake ? App.takeSections(root.selected, root.selectedTake.id) : [] }
                            readonly property string base: root.selectedTake ? (root.selectedTake.base || root.selectedTake.id) : ""
                            readonly property bool stitching: App.busyEdits[root.selected + "/" + base] !== undefined
                            height: player.scrubBandHeight
                            Repeater {
                                model: sectionStrip.sections
                                delegate: Item {
                                    required property var modelData
                                    readonly property real len: Math.max(0.001, player.duration)
                                    x: Math.max(0, Math.min(modelData.start / len, 1)) * sectionStrip.width
                                    width: Math.max(4, (Math.min(modelData.end, len) - modelData.start) / len * sectionStrip.width)
                                    height: 32
                                    Rectangle {
                                        anchors { left: parent.left; right: parent.right; top: parent.top }
                                        height: 4; radius: 2
                                        color: modelData.chosen ? Theme.accent : Theme.borderStrong
                                    }
                                    ComboBox {
                                        id: pick
                                        y: 6
                                        anchors.horizontalCenter: parent.horizontalCenter
                                        width: Math.max(parent.width, 130)
                                        height: 26
                                        font.pixelSize: Theme.fontSmall
                                        enabled: !sectionStrip.stitching
                                        textRole: "label"
                                        model: modelData.options
                                        currentIndex: Math.max(0, modelData.options.findIndex(o => o.edit === modelData.chosen))
                                        displayText: sectionStrip.stitching ? qsTr("Stitching…") : currentText
                                        onActivated: (i) => App.chooseSection(root.selected, root.selectedTake.id, modelData["in"], modelData.options[i].edit)
                                        ToolTip.visible: hovered
                                        ToolTip.text: qsTr("Edited section %1 → %2: show the original or an edit").arg(Theme.formatTime(modelData.start)).arg(Theme.formatTime(modelData.end))
                                    }
                                }
                            }
                        }
                    }
                    // ---- trim: the part of the take the scene plays
                    ColumnLayout {
                        id: trimBar
                        Layout.fillWidth: true
                        visible: root.selectedTake !== null
                        spacing: 4
                        readonly property real len: Math.max(0.001, player.duration > 0 ? player.duration : (root.selectedTake ? (root.selectedTake.duration || 0) : 0))
                        readonly property real savedIn: root.selectedTake ? (root.selectedTake["in"] || 0) : 0
                        readonly property real savedOut: root.selectedTake && root.selectedTake.out > 0 ? Math.min(root.selectedTake.out, len) : len
                        // Live values while a handle is dragged.
                        property real dragIn: -1
                        property real dragOut: -1
                        readonly property real tIn: dragIn >= 0 ? dragIn : savedIn
                        readonly property real tOut: dragOut >= 0 ? dragOut : savedOut
                        readonly property bool trimmed: savedIn > 0.01 || savedOut < len - 0.01
                        function trim(a, b) { App.trimTake(root.selected, root.selectedTake.id, a, b >= len - 0.01 ? -1 : b) }

                        // Playback stays inside the trim: play starts at the in point and stops (or
                        // loops) at the out point. Scrubbing and the handles can still show the rest.
                        Connections {
                            target: player
                            function onPositionChanged() {
                                if (!trimBar.trimmed || !player.playing || trimBar.dragIn >= 0 || trimBar.dragOut >= 0)
                                    return
                                if (player.position >= trimBar.savedOut - 0.02) {
                                    if (player.loop) { player.seek(trimBar.savedIn) }
                                    else { player.player.pause(); player.seek(trimBar.savedOut) }
                                }
                            }
                            function onPlayingChanged() {
                                if (player.playing && trimBar.trimmed
                                        && (player.position < trimBar.savedIn - 0.02 || player.position >= trimBar.savedOut - 0.05))
                                    player.seek(trimBar.savedIn)
                            }
                            function onDurationChanged() {
                                // A take just loaded: show its first kept frame.
                                if (player.duration > 0 && trimBar.savedIn > 0.01 && player.position < 0.01)
                                    player.seek(trimBar.savedIn)
                            }
                        }
                        Shortcut { sequence: "I"; enabled: trimBar.visible && root.visible && root.editing === ""; onActivated: trimBar.trim(player.position, trimBar.savedOut) }
                        Shortcut { sequence: "O"; enabled: trimBar.visible && root.visible && root.editing === ""; onActivated: trimBar.trim(trimBar.savedIn, player.position) }

                        Item {
                            id: track
                            Layout.fillWidth: true
                            Layout.preferredHeight: 22
                            readonly property real px: width / trimBar.len
                            Rectangle { anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: 8; radius: 4; color: Theme.sunken }
                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                x: trimBar.tIn * track.px
                                width: Math.max(2, (trimBar.tOut - trimBar.tIn) * track.px)
                                height: 8; radius: 4
                                color: trimBar.trimmed || trimBar.dragIn >= 0 || trimBar.dragOut >= 0 ? Theme.accent : Theme.borderStrong
                            }
                            // playhead
                            Rectangle { x: Math.min(track.width - 2, player.position * track.px); width: 2; height: parent.height; color: Theme.text; opacity: 0.6 }
                            Repeater {
                                model: ["in", "out"]
                                delegate: Rectangle {
                                    required property string modelData
                                    readonly property bool isIn: modelData === "in"
                                    width: 10; height: 22; radius: 3
                                    x: (isIn ? trimBar.tIn : trimBar.tOut) * track.px - width / 2
                                    color: handleArea.pressed || handleArea.containsMouse ? Theme.accent : Theme.text
                                    MouseArea {
                                        id: handleArea
                                        anchors.fill: parent
                                        anchors.margins: -4
                                        hoverEnabled: true
                                        cursorShape: Qt.SizeHorCursor
                                        preventStealing: true
                                        onPositionChanged: (m) => {
                                            if (!pressed) return
                                            const t = Math.max(0, Math.min(trimBar.len, mapToItem(track, m.x, 0).x / track.px))
                                            if (parent.isIn) trimBar.dragIn = Math.min(t, trimBar.tOut - 0.1)
                                            else trimBar.dragOut = Math.max(t, trimBar.tIn + 0.1)
                                            player.seek(parent.isIn ? trimBar.dragIn : trimBar.dragOut)
                                        }
                                        onReleased: {
                                            if (trimBar.dragIn >= 0 || trimBar.dragOut >= 0) trimBar.trim(trimBar.tIn, trimBar.tOut)
                                            trimBar.dragIn = -1; trimBar.dragOut = -1
                                        }
                                    }
                                    ToolTip.visible: handleArea.containsMouse && !handleArea.pressed
                                    ToolTip.delay: 500
                                    ToolTip.text: isIn ? qsTr("Drag to trim the start (I sets it at the playhead)") : qsTr("Drag to trim the end (O sets it at the playhead)")
                                }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                color: trimBar.trimmed ? Theme.text : Theme.textDim
                                font.pixelSize: Theme.fontSmall
                                text: trimBar.trimmed
                                      ? qsTr("Trimmed: %1 → %2 · plays %3 s of %4 s").arg(Theme.formatTime(trimBar.tIn)).arg(Theme.formatTime(trimBar.tOut))
                                            .arg((trimBar.tOut - trimBar.tIn).toFixed(1)).arg(trimBar.len.toFixed(1))
                                      : qsTr("Untrimmed · %1 s · drag the ends or press I / O").arg(trimBar.len.toFixed(1))
                            }
                            AppButton { compact: true; text: qsTr("Set in"); onClicked: trimBar.trim(player.position, trimBar.savedOut) }
                            AppButton { compact: true; text: qsTr("Set out"); onClicked: trimBar.trim(trimBar.savedIn, player.position) }
                            AppButton { compact: true; kind: "ghost"; text: qsTr("Clear trim"); enabled: trimBar.trimmed; onClicked: trimBar.trim(0, -1) }
                        }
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
                        AppButton {
                            compact: true; text: qsTr("+ Add to sequence")
                            onClicked: App.addClip(root.selected, root.selectedTake.id)
                            ToolTip.visible: hovered; ToolTip.text: qsTr("Also play this take in the scene, after the rest (see the Timeline).")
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
                        AppButton { compact: true; text: qsTr("Next cut's first frame"); enabled: App.ffmpegAvailable && root.cutIndex < root.cuts.length - 1; onClicked: App.frameToNextCut(root.selected, root.selectedTake.id, player.position) }
                        AppButton { compact: true; text: qsTr("Next scene's first frame"); enabled: App.ffmpegAvailable; onClicked: root.frameToNextScene() }
                        AppButton { compact: true; text: qsTr("This cut's last frame"); enabled: App.ffmpegAvailable; onClicked: { const f = App.grabFrame(root.selected, root.selectedTake.id, player.position); if (f) App.setSceneFrame(root.selected, "last", f) } }
                        Item { Layout.fillWidth: true }
                    }
                    ScrollView {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 104
                        ScrollBar.vertical.policy: ScrollBar.AlwaysOff
                        Row {
                            spacing: 8
                            Repeater {
                                model: root.cutTakes.slice().reverse()
                                delegate: ImageTile {
                                    required property var modelData
                                    width: 150; height: 86
                                    source: App.thumbnail(modelData.video, App.thumbRevision)
                                    fill: Image.PreserveAspectCrop
                                    badge: modelData.id.replace("take-", "#") + (modelData.edit ? " ▨" : "")
                                    selected: root.scene.selectedTake === modelData.id
                                    onClicked: App.selectTake(root.selected, modelData.id)
                                    onDeleteRequested: App.removeTake(root.selected, modelData.id)
                                    // Right-click (or long-press): more for this take.
                                    TapHandler {
                                        acceptedButtons: Qt.RightButton
                                        onTapped: (point) => takeMenu.openFor(parent.modelData, parent, point.position)
                                    }
                                    TapHandler {
                                        acceptedDevices: PointerDevice.TouchScreen
                                        onLongPressed: takeMenu.openFor(parent.modelData, parent, point.position)
                                    }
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
                                      ? qsTr("Scene sequence: %n clip(s), edited by hand", "", parent.parent.clips.length)
                                      : qsTr("Scene sequence: the chosen take of each cut, in order")
                                color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                Layout.fillWidth: true
                            }
                            AppButton {
                                visible: !!(root.scene && root.scene.clips && root.scene.clips.length > 0)
                                compact: true; kind: "ghost"; text: qsTr("Reset to the cuts' takes")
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
                                    readonly property bool review: !!modelData.result && !modelData.approved
                                    compact: true
                                    kind: review ? "primary" : "secondary"
                                    text: modelData.id + " (" + modelData.take + ")"
                                          + (App.busyEdits[root.selected + "/" + modelData.id] !== undefined ? " …"
                                             : review ? qsTr(" · ready to review") : modelData.approved ? qsTr(" · approved") : "")
                                    onClicked: root.editing = modelData.id
                                    ToolTip.visible: hovered && review
                                    ToolTip.text: qsTr("Open it, preview the edited section and approve it to use it in the take.")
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
                        key: root.selected
                        value: root.scene ? (root.scene.description || "") : ""
                        onEdited: (t, k) => App.updateScene(k, { description: t })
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
                            key: root.selected
                            value: root.scene ? (root.scene.vibeExtra || "") : ""
                            onEdited: (t, k) => App.updateScene(k, { vibeExtra: t })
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

                // ---- first / last frame
                Card {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    Layout.bottomMargin: 24
                    title: root.cuts.length > 1 ? qsTr("First & last frame of cut %1").arg(root.cutIndex + 1) : qsTr("First & last frame")
                    // ---- first / last frame control
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.pad
                        readonly property var info: { App.providersRevision; return App.modelInfo(root.scene && root.scene.model ? root.scene.model : App.defaultModel("video")) }
                        Repeater {
                            model: [{ which: "first", label: qsTr("First frame") }, { which: "last", label: qsTr("Last frame") }]
                            delegate: ColumnLayout {
                                required property var modelData
                                readonly property string rel: root.cutParams[modelData.which + "Frame"] || ""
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
                                        compact: true
                                        text: root.cutIndex === 0 ? qsTr("From previous scene") : qsTr("From previous cut")
                                        enabled: App.ffmpegAvailable
                                        onClicked: root.cutIndex === 0 ? App.useLastFrameOfPreviousScene(root.selected)
                                                                      : App.useLastFrameOfPreviousCut(root.selected, root.cut ? root.cut.id : "")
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
                            text: qsTr("Pin where this cut starts and ends, for continuity between cuts and scenes. Grab frames from any take with the buttons under the player.")
                        }
                    }

                }
            }
        }

        // ---- generation: pinned under the editor so it is always in reach
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: genBar.implicitHeight + 2 * Theme.pad
            color: Theme.panel
            Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: Theme.border }
            ColumnLayout {
                id: genBar
                anchors.fill: parent
                anchors.leftMargin: 24
                anchors.rightMargin: 24
                anchors.topMargin: Theme.pad
                anchors.bottomMargin: Theme.pad
                spacing: 8
              RowLayout {
                Layout.fillWidth: true
                spacing: Theme.pad
                ModelPicker {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignBottom
                    label: qsTr("Video model")
                    capability: "video"
                    capabilities: ["video", "motionRef"]
                    value: root.scene ? (root.scene.model || "") : ""
                    onPicked: (k) => root.update({ model: k })
                }
                DurationSlider {
                    Layout.preferredWidth: 220
                    Layout.minimumWidth: 160
                    Layout.alignment: Qt.AlignBottom
                    model: root.scene && root.scene.model ? root.scene.model : App.defaultModel("video")
                    // Per cut, falling back to the scene's length.
                    value: root.cutParams.duration || (root.scene && root.scene.params ? (root.scene.params.duration || 8) : 8)
                    onMoved: (s) => root.updateCut({ params: Object.assign({}, root.cutParams, { duration: s }) })
                }
                ColumnLayout {
                    Layout.alignment: Qt.AlignBottom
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
              RowLayout {
                Layout.fillWidth: true
                spacing: Theme.pad
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: qsTr("Results appear under the cut's takes. Progress in Jobs (Ctrl+J).")
                    color: Theme.textFaint; font.pixelSize: Theme.fontSmall
                }
                AppButton {
                    Layout.alignment: Qt.AlignBottom
                    text: qsTr("Preview prompt")
                    onClicked: root.previewPrompt()
                }
                AppButton {
                    Layout.alignment: Qt.AlignBottom
                    kind: "primary"; glyph: "✦"
                    text: root.cuts.length > 1 ? qsTr("Generate take for cut %1").arg(root.cutIndex + 1) : qsTr("Generate take")
                    onClicked: App.generateTake(root.selected, "", "", root.cut ? root.cut.id : "")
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
