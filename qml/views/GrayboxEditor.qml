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
    // What the player shows: "take" (the take, with the boxes drawn over it), "rendered" (the
    // grayboxed video that is sent) or "result" (an edited section waiting for review).
    property string view: "take"
    readonly property bool showRendered: view !== "take"
    readonly property var result: edit && edit.result ? edit.result : null
    readonly property real sectionIn: edit ? (edit.sectionIn || 0) : 0
    readonly property real sectionOut: edit && edit.sectionOut !== undefined ? edit.sectionOut : -1
    readonly property bool hasSection: sectionIn > 0 || sectionOut > 0
    onResultChanged: if (!result && view === "result") view = "take"
    function setSection(a, b) { App.updateEdit(scene, editId, { sectionIn: a, sectionOut: b }) }
    readonly property real t: player.position
    readonly property var boxes: App.grayboxBoxesAt(tracks, t)
    readonly property var busy: App.busyEdits[scene + "/" + editId]

    property bool painting: false        // brush paint mode
    property real brushSize: 0.03        // radius, fraction of the frame width
    property var liveStroke: []          // points being painted [x0,y0,x1,y1,...]
    readonly property var currentTrackObj: trackById(currentTrack)
    readonly property bool brushTrack: currentTrackObj !== null && currentTrackObj.shape === "brush"

    Component.onCompleted: {
        tracks = edit ? (edit.tracks || []) : []
        if (tracks.length) currentTrack = tracks[0].id
    }
    // Follow undo/redo (but never overwrite edits that are still being saved).
    onEditChanged: if (edit && !saveTimer.running) tracks = edit.tracks || []

    Timer { id: saveTimer; interval: 400; onTriggered: App.updateEdit(root.scene, root.editId, { tracks: root.tracks }) }
    function setTracks(t) { tracks = t; saveTimer.restart() }
    function trackById(id) { for (const tr of tracks) if (tr.id === id) return tr; return null }
    function patchTrack(id, fields) {
        setTracks(tracks.map(tr => tr.id === id ? Object.assign({}, tr, fields) : tr))
    }

    // Arrow keys step frame by frame (Shift: one second). Text fields keep their arrows.
    Shortcut { sequence: "Left"; enabled: root.visible; onActivated: player.step(-1) }
    Shortcut { sequence: "Right"; enabled: root.visible; onActivated: player.step(1) }
    Shortcut { sequence: "Shift+Left"; enabled: root.visible; onActivated: player.step(-Math.round(player.fps)) }
    Shortcut { sequence: "Shift+Right"; enabled: root.visible; onActivated: player.step(Math.round(player.fps)) }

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
                    source: root.view === "result" && root.result ? App.url(root.result.video)
                          : root.view === "rendered" && root.edit && root.edit.rendered ? App.url(root.edit.rendered)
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
                        Connections { target: root; function onLiveStrokeChanged() { mask.requestPaint() } }
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            const w = width, h = height
                            const reveal = boxes.filter(b => b.mode === "reveal")
                            ctx.fillStyle = "#808080"
                            ctx.strokeStyle = "#808080"
                            ctx.lineCap = "round"
                            ctx.lineJoin = "round"
                            const strokePath = (pts, bx, by, bw, bh) => {
                                ctx.beginPath()
                                ctx.moveTo(bx + pts[0] * bw, by + pts[1] * bh)
                                if (pts.length === 2) ctx.lineTo(bx + pts[0] * bw + 0.01, by + pts[1] * bh)
                                for (let i = 2; i + 1 < pts.length; i += 2) ctx.lineTo(bx + pts[i] * bw, by + pts[i + 1] * bh)
                            }
                            const draw = (b) => {
                                const bx = b.x * w, by = b.y * h, bw = b.w * w, bh = b.h * h
                                if (b.shape === "brush") {
                                    for (const st of (b.strokes || [])) {
                                        ctx.lineWidth = Math.max(1, st.r * 2 * bw)
                                        strokePath(st.pts, bx, by, bw, bh)
                                        ctx.stroke()
                                    }
                                    return
                                }
                                ctx.beginPath()
                                if (b.shape === "ellipse") ctx.ellipse(bx, by, bw, bh)
                                else ctx.rect(bx, by, bw, bh)
                                ctx.fill()
                            }
                            if (reveal.length) {
                                ctx.fillRect(0, 0, w, h)
                                ctx.globalCompositeOperation = "destination-out"
                                for (const b of reveal) draw(b)
                                ctx.globalCompositeOperation = "source-over"
                            }
                            for (const b of boxes) if (b.mode !== "reveal") draw(b)
                            // The stroke being painted right now.
                            if (root.liveStroke.length >= 2) {
                                ctx.globalCompositeOperation = root.currentTrackObj && root.currentTrackObj.mode === "reveal" ? "destination-out" : "source-over"
                                ctx.lineWidth = Math.max(1, root.brushSize * 2 * w)
                                strokePath(root.liveStroke, 0, 0, w, h)
                                ctx.stroke()
                                ctx.globalCompositeOperation = "source-over"
                            }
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
                        visible: box !== null && !root.showRendered && !(root.painting && root.brushTrack)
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

                // Brush painting over the frame.
                MouseArea {
                    parent: player.overlay
                    anchors.fill: parent
                    enabled: root.painting && root.brushTrack && !root.showRendered
                    visible: enabled
                    z: 5
                    cursorShape: Qt.CrossCursor
                    onPressed: (m) => { player.player.pause(); root.liveStroke = [m.x / width, m.y / height] }
                    onPositionChanged: (m) => {
                        if (!pressed) return
                        const p = root.liveStroke.slice()
                        p.push(m.x / width, m.y / height)
                        root.liveStroke = p
                    }
                    onReleased: {
                        if (root.liveStroke.length >= 2)
                            root.setTracks(App.grayboxAddStroke(root.tracks, root.currentTrack, root.t, root.liveStroke, root.brushSize))
                        root.liveStroke = []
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
                    // the section being edited
                    Rectangle {
                        visible: root.hasSection && root.view === "take" && player.duration > 0
                        x: player.duration > 0 ? root.sectionIn / player.duration * parent.width : 0
                        width: player.duration > 0 ? ((root.sectionOut < 0 ? player.duration : root.sectionOut) - root.sectionIn) / player.duration * parent.width : 0
                        height: parent.height
                        color: "transparent"
                        border.color: Theme.accent
                        border.width: 2
                        radius: 6
                    }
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
                    Text { text: qsTr("Show"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                    ComboBox {
                        Layout.preferredWidth: 170
                        readonly property var views: ["take", "rendered", "result"]
                        model: [qsTr("Take with boxes"), qsTr("Grayboxed render"), qsTr("Edited result")]
                        currentIndex: views.indexOf(root.view)
                        onActivated: (i) => {
                            const v = views[i]
                            if (v === "rendered" && !(root.edit && root.edit.rendered)) return
                            if (v === "result" && !root.result) return
                            root.view = v
                        }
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
                        title: qsTr("Section")
                        subtitle: qsTr("Edit just part of the take. Only the section is grayboxed and sent; approve the result to stitch it back in.")
                        Text {
                            text: root.hasSection
                                  ? qsTr("%1 → %2 (%3)").arg(Theme.formatTime(root.sectionIn))
                                        .arg(root.sectionOut < 0 ? qsTr("end") : Theme.formatTime(root.sectionOut))
                                        .arg(Theme.formatTime((root.sectionOut < 0 ? (root.view === "take" ? player.duration : root.sectionIn) : root.sectionOut) - root.sectionIn))
                                  : qsTr("Whole take")
                            color: Theme.text; font.weight: Font.DemiBold
                        }
                        RowLayout {
                            enabled: root.view === "take"
                            AppButton {
                                compact: true; text: qsTr("Start here")
                                onClicked: root.setSection(root.t, root.sectionOut >= 0 && root.sectionOut <= root.t ? -1 : root.sectionOut)
                            }
                            AppButton {
                                compact: true; text: qsTr("End here")
                                enabled: root.t > root.sectionIn + 0.1
                                onClicked: root.setSection(root.sectionIn, root.t)
                            }
                            AppButton { compact: true; kind: "ghost"; text: qsTr("Whole take"); enabled: root.hasSection; onClicked: root.setSection(0, -1) }
                        }
                        AppButton {
                            compact: true; kind: "ghost"; glyph: "▶"; text: qsTr("Play section")
                            visible: root.hasSection && root.view === "take"
                            onClicked: { player.seek(root.sectionIn); player.player.play() }
                        }
                    }

                    Card {
                        visible: root.result !== null
                        Layout.fillWidth: true
                        title: root.result && (root.result["in"] > 0 || root.result.out > 0) ? qsTr("Edited section ready") : qsTr("Edited take ready")
                        subtitle: root.result ? qsTr("Replaces %1 → %2 of %3.").arg(Theme.formatTime(root.result.in))
                                                    .arg(root.result.out < 0 ? qsTr("the end") : Theme.formatTime(root.result.out))
                                                    .arg(root.take ? root.take.id : "") : ""
                        Text {
                            visible: !!(root.edit && root.edit.approved)
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: root.result && (root.result["in"] > 0 || root.result.out > 0)
                                  ? qsTr("Approved. In the scene, the dropdown under the scrubber switches this section between the original and its edits.")
                                  : qsTr("Approved: it is a new take of this scene.")
                            color: Theme.textDim; font.pixelSize: Theme.fontSmall
                        }
                        RowLayout {
                            AppButton { compact: true; glyph: "▶"; text: qsTr("Preview"); onClicked: { root.view = "result"; player.seek(0); player.player.play() } }
                            AppButton {
                                compact: true; kind: "primary"
                                text: root.result && (root.result["in"] > 0 || root.result.out > 0) ? qsTr("Approve & stitch") : qsTr("Approve")
                                visible: !(root.edit && root.edit.approved)
                                enabled: root.busy === undefined
                                onClicked: { App.approveEdit(root.scene, root.editId); root.view = "take" }
                            }
                            AppButton { compact: true; kind: "ghost"; text: qsTr("Discard"); onClicked: { App.discardEditResult(root.scene, root.editId); root.view = "take" } }
                        }
                    }

                    Card {
                        Layout.fillWidth: true
                        title: qsTr("Gray boxes")
                        subtitle: qsTr("Cover: gray out a region to replace. Reveal: gray out everything except the region.")
                        RowLayout {
                            AppButton { compact: true; text: qsTr("+ Cover box"); onClicked: { root.setTracks(App.grayboxAddTrack(root.tracks, "cover", root.t)); root.currentTrack = root.tracks[root.tracks.length - 1].id } }
                            AppButton { compact: true; text: qsTr("+ Reveal box"); onClicked: { root.setTracks(App.grayboxAddTrack(root.tracks, "reveal", root.t)); root.currentTrack = root.tracks[root.tracks.length - 1].id } }
                            AppButton { compact: true; glyph: "🖌"; text: qsTr("+ Brush"); onClicked: { root.setTracks(App.grayboxAddTrack(root.tracks, "cover", root.t, "brush")); root.currentTrack = root.tracks[root.tracks.length - 1].id; root.painting = true } }
                        }
                        ColumnLayout {
                            visible: root.brushTrack
                            Layout.fillWidth: true
                            spacing: 4
                            RowLayout {
                                AppButton {
                                    compact: true
                                    kind: root.painting ? "primary" : "secondary"
                                    glyph: "🖌"
                                    text: root.painting ? qsTr("Painting") : qsTr("Paint")
                                    onClicked: root.painting = !root.painting
                                }
                                Text { text: qsTr("Size"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                                Slider { from: 0.005; to: 0.15; value: root.brushSize; onMoved: root.brushSize = value; Layout.fillWidth: true }
                                AppButton { compact: true; kind: "ghost"; text: qsTr("Clear"); onClicked: root.setTracks(App.grayboxClearStrokes(root.tracks, root.currentTrack)) }
                            }
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                color: Theme.textFaint
                                font.pixelSize: Theme.fontSmall
                                text: qsTr("Paint the shape, then turn painting off and move or resize the box at other times: the painted shape follows the box's keyframes.")
                            }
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
                                            model: [qsTr("Rect"), qsTr("Ellipse"), qsTr("Brush")]
                                            currentIndex: ["rect", "ellipse", "brush"].indexOf(trackCard.modelData.shape || "rect")
                                            onActivated: (i) => root.patchTrack(trackCard.modelData.id, { shape: ["rect", "ellipse", "brush"][i] })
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
                            key: root.scene + "/" + root.editId
                            value: root.edit ? (root.edit.instruction || "") : ""
                            onEdited: (t, k) => { const i = k.indexOf("/"); App.updateEdit(k.slice(0, i), k.slice(i + 1), { instruction: t }) }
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
                                onClicked: { App.updateEdit(root.scene, root.editId, { tracks: root.tracks }); App.renderEdit(root.scene, root.editId, false); root.view = "rendered" }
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
                            text: root.hasSection ? qsTr("The edited section comes back here for review. Approving it stitches it into a new take; the original stays as it is.")
                                                  : qsTr("The edited take comes back here for review. Approving it makes it a new take; the original stays as it is.")
                            color: Theme.textFaint; font.pixelSize: Theme.fontSmall; wrapMode: Text.WordWrap; Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }
}
