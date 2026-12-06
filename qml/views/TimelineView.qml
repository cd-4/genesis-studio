import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Director
import Director.Core

// The cut: every scene's clips in order. Drag a clip to reorder it within its scene, drag its
// edges to trim, split at the playhead (S), delete (Del). Drag a scene's header to reorder
// scenes. Export the whole film, or each clip as its own file for a finishing editor.
Item {
    id: root
    signal openScene(string slug)

    readonly property var scenes: { App.revision; return App.timeline() }
    readonly property var flat: {
        const out = []
        for (const s of scenes) for (const c of s.clips) out.push(Object.assign({ scene: s.scene, title: s.title }, c))
        return out
    }
    readonly property real total: scenes.length ? scenes[scenes.length - 1].start + scenes[scenes.length - 1].length : 0
    property real pxPerSec: 60
    property string selectedClip: ""
    property string selectedScene: ""
    property int playing: -1         // index into `flat`
    property real playhead: 0        // seconds on the film timeline
    readonly property int trackX: 16 // left padding inside the track area

    function clipAt(t) {
        for (let i = 0; i < flat.length; ++i)
            if (t >= flat[i].start && t < flat[i].start + flat[i].length) return i
        return flat.length ? flat.length - 1 : -1
    }
    function load(i, sourceTime, autoplay) {
        if (i < 0 || i >= flat.length) { playing = -1; player.player.pause(); return }
        const c = flat[i]
        playing = i
        const url = App.url(c.video)
        if (player.source.toString() !== url) player.source = url
        player.seek(sourceTime)
        if (autoplay) player.player.play()
    }
    function seekFilm(t) {
        playhead = Math.max(0, Math.min(total, t))
        const i = clipAt(playhead)
        if (i >= 0) load(i, flat[i]["in"] + (playhead - flat[i].start), player.playing)
    }
    function playAll() { seekFilm(playhead >= total - 0.05 ? 0 : playhead); player.player.play() }
    function selectedFlat() { return flat.find(c => c.id === selectedClip && c.scene === selectedScene) }
    function splitAtPlayhead() {
        const i = clipAt(playhead)
        if (i < 0) return
        const c = flat[i]
        App.splitClip(c.scene, c.id, c["in"] + (playhead - c.start))
    }
    function deleteSelected() {
        const c = selectedFlat()
        if (c) { App.removeClip(c.scene, c.id); selectedClip = "" }
    }

    Shortcut { sequence: "S"; enabled: root.visible; onActivated: root.splitAtPlayhead() }
    Shortcut { sequences: [StandardKey.Delete, "Backspace"]; enabled: root.visible && root.selectedClip !== ""; onActivated: root.deleteSelected() }

    FileDialog {
        id: exportDialog
        title: qsTr("Export film")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "mp4"
        nameFilters: [qsTr("MP4 video (*.mp4)")]
        onAccepted: App.exportTimeline(selectedFile)
    }
    FolderDialog {
        id: clipsDialog
        title: qsTr("Export every clip into a folder")
        onAccepted: App.exportClips(selectedFolder)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: Theme.gap

        SectionHeader {
            Layout.fillWidth: true
            title: qsTr("Timeline")
            subtitle: qsTr("%n scene(s) · %1. Build the base cut here, then finish in your editor.", "", root.scenes.length).arg(Theme.formatTime(root.total))
            AppButton { text: qsTr("Play"); glyph: player.playing ? "❚❚" : "▶"; enabled: root.total > 0; onClicked: player.playing ? player.player.pause() : root.playAll() }
            AppButton {
                text: qsTr("Export clips…")
                enabled: App.ffmpegAvailable && root.total > 0 && !App.exporting
                onClicked: clipsDialog.open()
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Each clip as its own MP4, numbered in order, ready to import into another editor.")
            }
            AppButton {
                kind: "primary"; glyph: "⤓"
                text: App.exporting ? qsTr("Exporting %1%").arg(Math.round(App.exportProgress * 100)) : qsTr("Export film…")
                enabled: App.ffmpegAvailable && root.total > 0 && !App.exporting
                onClicked: exportDialog.open()
            }
            AppButton { visible: App.exporting; kind: "danger"; text: qsTr("Cancel"); onClicked: App.cancelExport() }
        }

        VideoPlayer {
            id: player
            Layout.fillWidth: true
            Layout.fillHeight: true
            onEnded: if (root.playing >= 0) root.load(root.playing + 1, root.flat[root.playing + 1] ? root.flat[root.playing + 1]["in"] : 0, true)
            Connections {
                target: player.player
                function onPositionChanged() {
                    if (root.playing < 0 || root.playing >= root.flat.length) return
                    const c = root.flat[root.playing]
                    root.playhead = c.start + Math.max(0, player.position - c["in"])
                    if (player.playing && player.position >= c.out - 0.02) {
                        if (root.playing + 1 < root.flat.length) root.load(root.playing + 1, root.flat[root.playing + 1]["in"], true)
                        else player.player.pause()
                    }
                }
            }
        }

        // ------------------------------------------------------------------ toolbar
        RowLayout {
            Layout.fillWidth: true
            AppButton { compact: true; glyph: "✂"; text: qsTr("Split at playhead (S)"); enabled: root.flat.length > 0; onClicked: root.splitAtPlayhead() }
            AppButton { compact: true; kind: "danger"; text: qsTr("Delete clip"); enabled: root.selectedClip !== ""; onClicked: root.deleteSelected() }
            Text { text: Theme.formatTime(root.playhead); color: Theme.text; font.family: Theme.mono; Layout.leftMargin: 8 }
            Item { Layout.fillWidth: true }
            Text { text: qsTr("Zoom"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
            Slider { from: 15; to: 300; value: root.pxPerSec; onMoved: root.pxPerSec = value; Layout.preferredWidth: 160 }
        }

        // ------------------------------------------------------------------ tracks
        ScrollView {
            id: trackScroll
            Layout.fillWidth: true
            Layout.preferredHeight: 196
            ScrollBar.vertical.policy: ScrollBar.AlwaysOff
            clip: true
            contentWidth: Math.max(availableWidth, root.total * root.pxPerSec + root.trackX * 2 + 200)

            Item {
                id: track
                width: trackScroll.contentWidth
                height: 186

                // ruler (click or drag to move the playhead)
                Rectangle {
                    width: parent.width; height: 22
                    color: Theme.sunken
                    Repeater {
                        model: Math.ceil(root.total) + 2
                        delegate: Item {
                            required property int index
                            readonly property int every: root.pxPerSec < 30 ? 10 : root.pxPerSec < 60 ? 5 : 1
                            visible: index % every === 0
                            x: root.trackX + index * root.pxPerSec
                            Rectangle { width: 1; height: 8; color: Theme.borderStrong }
                            Text { x: 3; y: 6; text: index + "s"; color: Theme.textFaint; font.pixelSize: 9 }
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        onPressed: (m) => root.seekFilm((m.x - root.trackX) / root.pxPerSec)
                        onPositionChanged: (m) => { if (pressed) root.seekFilm((m.x - root.trackX) / root.pxPerSec) }
                    }
                }

                // scene headers: drag to reorder scenes
                Repeater {
                    model: root.scenes
                    delegate: Rectangle {
                        id: sceneHead
                        required property var modelData
                        required property int index
                        x: root.trackX + modelData.start * root.pxPerSec
                        y: 26
                        width: Math.max(110, modelData.length * root.pxPerSec - 2)
                        height: 22
                        radius: 4
                        color: headDrag.active ? Theme.accentSoft : Theme.raised
                        border.color: Theme.border
                        z: headDrag.active ? 10 : 1
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            x: 6
                            width: parent.width - 12
                            elide: Text.ElideRight
                            text: "⠿ " + (sceneHead.index + 1) + ". " + sceneHead.modelData.title + (sceneHead.modelData.clips.length === 0 ? qsTr("  (no clips)") : "")
                            color: sceneHead.modelData.clips.length === 0 ? Theme.danger : Theme.text
                            font.pixelSize: Theme.fontSmall
                            font.weight: Font.DemiBold
                        }
                        DragHandler {
                            id: headDrag
                            yAxis.enabled: false
                            onActiveChanged: {
                                if (active) return
                                // Drop: count the other scenes whose middle is left of the dragged header.
                                const t = (sceneHead.x - root.trackX) / root.pxPerSec
                                let target = 0
                                for (let i = 0; i < root.scenes.length; ++i) {
                                    if (i === sceneHead.index) continue
                                    if (t > root.scenes[i].start + root.scenes[i].length / 2 - (i > sceneHead.index ? sceneHead.modelData.length : 0)) target++
                                }
                                App.moveScene(sceneHead.modelData.scene, target)
                                sceneHead.x = Qt.binding(() => root.trackX + sceneHead.modelData.start * root.pxPerSec)
                            }
                        }
                        TapHandler { onDoubleTapped: root.openScene(sceneHead.modelData.scene) }
                    }
                }

                // clips
                Repeater {
                    model: root.flat
                    delegate: Rectangle {
                        id: clipItem
                        required property var modelData
                        required property int index
                        readonly property bool selected: root.selectedClip === modelData.id && root.selectedScene === modelData.scene
                        property real trimIn: 0   // seconds trimmed (live, while dragging an edge)
                        property real trimOut: 0
                        x: root.trackX + (modelData.start + trimIn) * root.pxPerSec
                        y: 52
                        width: Math.max(6, (modelData.length - trimIn - trimOut) * root.pxPerSec - 2)
                        height: 76
                        radius: 6
                        color: Theme.raised
                        border.width: selected ? 2 : 1
                        border.color: selected ? Theme.accent : root.playing === index ? Theme.info : Theme.borderStrong
                        clip: true
                        z: moveDrag.active ? 10 : 1

                        Image {
                            anchors.fill: parent
                            anchors.margins: 1
                            source: App.thumbnail(clipItem.modelData.video, App.thumbRevision)
                            fillMode: Image.PreserveAspectCrop
                            opacity: 0.5
                            asynchronous: true
                        }
                        Column {
                            x: 8; y: 5
                            Text { text: clipItem.modelData.take.replace("take-", "#"); color: "white"; font.pixelSize: Theme.fontSmall; font.weight: Font.DemiBold; style: Text.Outline; styleColor: "#80000000" }
                            Text { text: (clipItem.modelData.length - clipItem.trimIn - clipItem.trimOut).toFixed(1) + "s"; color: "#ddd"; font.pixelSize: Theme.fontSmall; style: Text.Outline; styleColor: "#80000000" }
                        }

                        // body: click to select, drag to reorder within the scene
                        Item {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            TapHandler {
                                onTapped: {
                                    root.selectedClip = clipItem.modelData.id
                                    root.selectedScene = clipItem.modelData.scene
                                    root.seekFilm(clipItem.modelData.start)
                                }
                            }
                            DragHandler {
                                id: moveDrag
                                target: clipItem
                                yAxis.enabled: false
                                onActiveChanged: {
                                    if (active) return
                                    const c = clipItem.modelData
                                    const scene = root.scenes.find(s => s.scene === c.scene)
                                    const center = (clipItem.x + clipItem.width / 2 - root.trackX) / root.pxPerSec
                                    let target = 0
                                    for (let i = 0; i < scene.clips.length; ++i)
                                        if (scene.clips[i].id !== c.id && center > scene.clips[i].start + scene.clips[i].length / 2) target++
                                    App.moveClip(c.scene, c.id, target)
                                    clipItem.x = Qt.binding(() => root.trackX + (clipItem.modelData.start + clipItem.trimIn) * root.pxPerSec)
                                }
                            }
                        }

                        // left edge: trim the in point
                        Rectangle {
                            width: 8; height: parent.height
                            color: leftDrag.active || leftHover.hovered ? Theme.accent : "transparent"
                            HoverHandler { id: leftHover; cursorShape: Qt.SizeHorCursor }
                            DragHandler {
                                id: leftDrag
                                target: null
                                yAxis.enabled: false
                                onTranslationChanged: {
                                    const c = clipItem.modelData
                                    clipItem.trimIn = Math.max(-c["in"], Math.min(c.length - 0.1, translation.x / root.pxPerSec))
                                }
                                onActiveChanged: {
                                    if (active) return
                                    const c = clipItem.modelData
                                    App.trimClip(c.scene, c.id, c["in"] + clipItem.trimIn, c.out)
                                    clipItem.trimIn = 0
                                }
                            }
                        }
                        // right edge: trim the out point
                        Rectangle {
                            anchors.right: parent.right
                            width: 8; height: parent.height
                            color: rightDrag.active || rightHover.hovered ? Theme.accent : "transparent"
                            HoverHandler { id: rightHover; cursorShape: Qt.SizeHorCursor }
                            DragHandler {
                                id: rightDrag
                                target: null
                                yAxis.enabled: false
                                onTranslationChanged: {
                                    const c = clipItem.modelData
                                    const maxExtend = Math.max(0, c.takeDuration - c.out)
                                    clipItem.trimOut = Math.max(-maxExtend, Math.min(c.length - 0.1, -translation.x / root.pxPerSec))
                                }
                                onActiveChanged: {
                                    if (active) return
                                    const c = clipItem.modelData
                                    App.trimClip(c.scene, c.id, c["in"], c.out - clipItem.trimOut)
                                    clipItem.trimOut = 0
                                }
                            }
                        }
                    }
                }

                // voice lines
                Repeater {
                    model: {
                        const out = []
                        for (const s of root.scenes) for (const v of s.voice) out.push(v)
                        return out
                    }
                    delegate: Rectangle {
                        required property var modelData
                        x: root.trackX + modelData.start * root.pxPerSec
                        y: 136
                        width: Math.max(60, lineText.implicitWidth + 12)
                        height: 24
                        radius: 12
                        color: "#203045"
                        border.color: Theme.info
                        Text { id: lineText; anchors.centerIn: parent; text: "🗣 " + modelData.line.substring(0, 40); color: Theme.text; font.pixelSize: Theme.fontSmall }
                    }
                }

                // playhead
                Rectangle {
                    x: root.trackX + root.playhead * root.pxPerSec - 1
                    width: 2
                    height: parent.height
                    color: Theme.accent
                    z: 20
                }
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.textFaint
            font.pixelSize: Theme.fontSmall
            text: qsTr("Drag clips to reorder them, drag their edges to trim, press S to split at the playhead. Drag a scene header to move the whole scene; double-click it to open the scene. Add more takes to a scene's cut from the Scenes view.")
        }
    }
}
