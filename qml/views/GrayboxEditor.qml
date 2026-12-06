import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Director
import Director.Core

// Draw gray boxes over a take, animate them with keyframes, and send the grayboxed video
// back to a video-edit model with an instruction for what should fill the gray.
Item {
    id: root
    property string scene: ""
    property string editId: ""
    signal done()

    readonly property var sceneObj: {
        App.revision
        for (const s of App.scenes) if (s.slug === scene) return s
        return null
    }
    readonly property var edit: {
        if (!sceneObj) return null
        for (const e of sceneObj.edits || []) if (e.id === editId) return e
        return null
    }
    readonly property var take: {
        if (!sceneObj || !edit) return null
        for (const t of sceneObj.takes || []) if (t.id === edit.take) return t
        return null
    }

    property var tracks: []
    property string currentTrack: ""
    property bool showRendered: false
    readonly property real t: player.position
    readonly property var boxes: App.grayboxBoxesAt(tracks, t)
    readonly property var busy: App.busyEdits[scene + "/" + editId]

    Component.onCompleted: {
        tracks = edit ? (edit.tracks || []) : []
        if (tracks.length) currentTrack = tracks[0].id
    }

    Timer { id: saveTimer; interval: 400; onTriggered: App.updateEdit(root.scene, root.editId, { tracks: root.tracks }) }
    function setTracks(t) { tracks = t; saveTimer.restart() }
    function trackById(id) { for (const tr of tracks) if (tr.id === id) return tr; return null }
    function patchTrack(id, fields) {
        setTracks(tracks.map(tr => tr.id === id ? Object.assign({}, tr, fields) : tr))
    }

    PromptPreview {
        id: preview
        onGenerate: (key, text) => App.renderEdit(root.scene, root.editId, true, key, text)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: Theme.gap

        RowLayout {
            Layout.fillWidth: true
            AppButton { kind: "ghost"; glyph: "←"; text: qsTr("Back to scene"); onClicked: { saveTimer.stop(); App.updateEdit(root.scene, root.editId, { tracks: root.tracks }); root.done() } }
            Text {
                text: qsTr("Graybox edit · %1 · %2").arg(root.sceneObj ? root.sceneObj.title : "").arg(root.take ? root.take.id : "")
                color: Theme.text; font.pixelSize: Theme.fontLarge + 2; font.weight: Font.Bold
                Layout.fillWidth: true
            }
            AppButton { kind: "danger"; text: qsTr("Delete edit"); onClicked: { App.removeEdit(root.scene, root.editId); root.done() } }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.pad

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 6

                VideoPlayer {
                    id: player
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    source: root.showRendered && root.edit && root.edit.rendered ? App.url(root.edit.rendered)
                          : root.take ? App.url(root.take.video) : ""

                    // Live mask preview (hidden when showing the rendered result).
                    Canvas {
                        id: mask
                        parent: player.overlay
                        anchors.fill: parent
                        visible: !root.showRendered
                        opacity: maskOpacity.value
                        property var boxes: root.boxes
                        onBoxesChanged: requestPaint()
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            const w = width, h = height
                            const reveal = boxes.filter(b => b.mode === "reveal")
                            const shape = (b) => {
                                ctx.beginPath()
                                if (b.shape === "ellipse") ctx.ellipse(b.x * w, b.y * h, b.w * w, b.h * h)
                                else ctx.rect(b.x * w, b.y * h, b.w * w, b.h * h)
                            }
                            ctx.fillStyle = "#808080"
                            if (reveal.length) {
                                ctx.fillRect(0, 0, w, h)
                                ctx.globalCompositeOperation = "destination-out"
                                for (const b of reveal) { shape(b); ctx.fill() }
                                ctx.globalCompositeOperation = "source-over"
                            }
                            for (const b of boxes) if (b.mode !== "reveal") { shape(b); ctx.fill() }
                        }
                    }

                    // Handle for the selected track at the current time.
                    Rectangle {
                        id: handle
                        parent: player.overlay
                        readonly property var box: {
                            for (const b of root.boxes) if (b.trackId === root.currentTrack) return b
                            return null
                        }
                        visible: box !== null && !root.showRendered
                        x: box ? box.x * parent.width : 0
                        y: box ? box.y * parent.height : 0
                        width: box ? box.w * parent.width : 0
                        height: box ? box.h * parent.height : 0
                        color: "transparent"
                        border.color: Theme.accent
                        border.width: 2

                        function commit() {
                            const pw = parent.width, ph = parent.height
                            root.setTracks(App.grayboxSetKey(root.tracks, root.currentTrack, root.t,
                                                             handle.x / pw, handle.y / ph, handle.width / pw, handle.height / ph))
                            // Dragging replaced the bindings with fixed values; restore them.
                            handle.x = Qt.binding(() => handle.box ? handle.box.x * handle.parent.width : 0)
                            handle.y = Qt.binding(() => handle.box ? handle.box.y * handle.parent.height : 0)
                            handle.width = Qt.binding(() => handle.box ? handle.box.w * handle.parent.width : 0)
                            handle.height = Qt.binding(() => handle.box ? handle.box.h * handle.parent.height : 0)
                        }
                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.SizeAllCursor
                            drag.target: handle
                            drag.threshold: 0
                            onPressed: player.player.pause()
                            onReleased: handle.commit()
                        }
                        Rectangle {
                            width: 14; height: 14; radius: 3
                            color: Theme.accent
                            anchors.right: parent.right; anchors.bottom: parent.bottom
                            anchors.margins: -7
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.SizeFDiagCursor
                                property point start
                                property size startSize
                                onPressed: (m) => { player.player.pause(); start = mapToItem(handle.parent, m.x, m.y); startSize = Qt.size(handle.width, handle.height) }
                                onPositionChanged: (m) => {
                                    const p = mapToItem(handle.parent, m.x, m.y)
                                    handle.width = Math.max(10, startSize.width + p.x - start.x)
                                    handle.height = Math.max(10, startSize.height + p.y - start.y)
                                }
                                onReleased: handle.commit()
                            }
                        }
                    }
                }

                // keyframe ruler for the current track
                Rectangle {
                    Layout.fillWidth: true
                    height: 28
                    radius: 6
                    color: Theme.sunken
                    border.color: Theme.border
                    readonly property var track: root.trackById(root.currentTrack)
                    Rectangle {
                        visible: parent.track !== null
                        x: parent.track && player.duration > 0 ? parent.track.start / player.duration * parent.width : 0
                        width: parent.track && player.duration > 0 ? ((parent.track.end < 0 ? player.duration : parent.track.end) - parent.track.start) / player.duration * parent.width : 0
                        height: parent.height
                        color: "#22808080"
                        radius: 6
                    }
                    Repeater {
                        model: parent.track ? parent.track.keys : []
                        delegate: Rectangle {
                            required property var modelData
                            width: 10; height: 10; rotation: 45
                            color: Math.abs(modelData.t - root.t) < 0.05 ? Theme.accent : Theme.text
                            x: player.duration > 0 ? modelData.t / player.duration * parent.width - 5 : 0
                            anchors.verticalCenter: parent.verticalCenter
                            MouseArea { anchors.fill: parent; anchors.margins: -4; onClicked: player.seek(modelData.t) }
                        }
                    }
                    Rectangle {
                        x: player.duration > 0 ? root.t / player.duration * parent.width : 0
                        width: 2; height: parent.height; color: Theme.accent
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Text { text: qsTr("Mask opacity"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                    Slider { id: maskOpacity; from: 0.2; to: 1; value: 0.75; Layout.preferredWidth: 120 }
                    CheckBox {
                        text: qsTr("Show rendered video")
                        enabled: !!(root.edit && root.edit.rendered)
                        checked: root.showRendered
                        onToggled: root.showRendered = checked
                    }
                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                        text: qsTr("Drag the box to move it, the corner to resize. Each change sets a keyframe at the current time.")
                        color: Theme.textFaint; font.pixelSize: Theme.fontSmall
                    }
                }
            }

            // ------------------------------------------------------------- side panel
            ScrollView {
                Layout.preferredWidth: 320
                Layout.minimumWidth: 280
                Layout.fillHeight: true
                contentWidth: availableWidth
                clip: true

                ColumnLayout {
                    width: parent.width
                    spacing: Theme.gap

                    Card {
                        Layout.fillWidth: true
                        title: qsTr("Gray boxes")
                        subtitle: qsTr("Cover: gray out a region to replace. Reveal: gray out everything except the region.")
                        RowLayout {
                            AppButton { compact: true; text: qsTr("+ Cover box"); onClicked: { root.setTracks(App.grayboxAddTrack(root.tracks, "cover", root.t)); root.currentTrack = root.tracks[root.tracks.length - 1].id } }
                            AppButton { compact: true; text: qsTr("+ Reveal box"); onClicked: { root.setTracks(App.grayboxAddTrack(root.tracks, "reveal", root.t)); root.currentTrack = root.tracks[root.tracks.length - 1].id } }
                        }
                        Repeater {
                            model: root.tracks
                            delegate: Rectangle {
                                id: trackCard
                                required property var modelData
                                required property int index
                                Layout.fillWidth: true
                                implicitHeight: trackCol.implicitHeight + 16
                                radius: Theme.radius
                                color: modelData.id === root.currentTrack ? Theme.accentSoft : Theme.raised
                                border.color: modelData.id === root.currentTrack ? Theme.accent : Theme.border
                                MouseArea { anchors.fill: parent; onClicked: root.currentTrack = trackCard.modelData.id }
                                ColumnLayout {
                                    id: trackCol
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    spacing: 6
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Text { text: qsTr("Box %1").arg(trackCard.index + 1); color: Theme.text; font.weight: Font.DemiBold; Layout.fillWidth: true }
                                        ComboBox {
                                            Layout.preferredWidth: 96
                                            model: [qsTr("Cover"), qsTr("Reveal")]
                                            currentIndex: trackCard.modelData.mode === "reveal" ? 1 : 0
                                            onActivated: (i) => root.patchTrack(trackCard.modelData.id, { mode: i === 1 ? "reveal" : "cover" })
                                        }
                                        ComboBox {
                                            Layout.preferredWidth: 96
                                            model: [qsTr("Rect"), qsTr("Ellipse")]
                                            currentIndex: trackCard.modelData.shape === "ellipse" ? 1 : 0
                                            onActivated: (i) => root.patchTrack(trackCard.modelData.id, { shape: i === 1 ? "ellipse" : "rect" })
                                        }
                                    }
                                    RowLayout {
                                        AppButton { compact: true; text: qsTr("Start here"); onClicked: root.patchTrack(trackCard.modelData.id, { start: root.t }) }
                                        AppButton { compact: true; text: qsTr("End here"); onClicked: root.patchTrack(trackCard.modelData.id, { end: root.t }) }
                                        AppButton { compact: true; kind: "ghost"; text: qsTr("Full length"); onClicked: root.patchTrack(trackCard.modelData.id, { start: 0, end: -1 }) }
                                    }
                                    Text {
                                        text: qsTr("Visible %1 → %2 · %n keyframe(s)", "", trackCard.modelData.keys.length)
                                              .arg(Theme.formatTime(trackCard.modelData.start)).arg(trackCard.modelData.end < 0 ? qsTr("end") : Theme.formatTime(trackCard.modelData.end))
                                        color: Theme.textDim; font.pixelSize: Theme.fontSmall
                                    }
                                    RowLayout {
                                        AppButton {
                                            compact: true; text: qsTr("Delete key at playhead")
                                            onClicked: root.setTracks(App.grayboxRemoveKey(root.tracks, trackCard.modelData.id, root.t))
                                        }
                                        Item { Layout.fillWidth: true }
                                        AppButton {
                                            compact: true; kind: "danger"; glyph: "✕"
                                            onClicked: { const tr = root.tracks.slice(); tr.splice(trackCard.index, 1); root.setTracks(tr); if (root.currentTrack === trackCard.modelData.id) root.currentTrack = tr.length ? tr[0].id : "" }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Card {
                        Layout.fillWidth: true
                        title: qsTr("What should fill the gray?")
                        TextArea2 {
                            Layout.fillWidth: true
                            minHeight: 100
                            mentions: true
                            dictationField: "edit:" + root.editId
                            placeholder: qsTr("e.g. Remove the coffee cup; replace with an empty table. Or: @Bill now wears a red scarf.")
                            value: root.edit ? (root.edit.instruction || "") : ""
                            onEdited: (t) => App.updateEdit(root.scene, root.editId, { instruction: t })
                        }
                        ModelPicker {
                            Layout.fillWidth: true
                            label: qsTr("Video edit model")
                            capability: "videoEdit"
                            value: root.edit ? (root.edit.model || "") : ""
                            onPicked: (k) => App.updateEdit(root.scene, root.editId, { model: k })
                        }
                        ProgressBar {
                            visible: root.busy !== undefined
                            Layout.fillWidth: true
                            value: root.busy || 0
                        }
                        RowLayout {
                            AppButton {
                                text: qsTr("Render preview")
                                enabled: root.busy === undefined && root.tracks.length > 0
                                onClicked: { App.updateEdit(root.scene, root.editId, { tracks: root.tracks }); App.renderEdit(root.scene, root.editId, false); root.showRendered = true }
                            }
                            AppButton {
                                kind: "primary"; glyph: "✦"; text: qsTr("Render & send…")
                                enabled: root.busy === undefined && root.tracks.length > 0
                                onClicked: {
                                    App.updateEdit(root.scene, root.editId, { tracks: root.tracks })
                                    preview.openWith("videoEdit", ["videoEdit"], root.edit.model || "", (k) => App.composeEdit(root.scene, root.editId, k))
                                }
                            }
                        }
                        Text {
                            text: qsTr("The result becomes a new take of this scene, linked to the original.")
                            color: Theme.textFaint; font.pixelSize: Theme.fontSmall; wrapMode: Text.WordWrap; Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }
}
