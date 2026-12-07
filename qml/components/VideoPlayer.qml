import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import Director

// Video with transport controls. Children added to `overlay` are positioned over the
// displayed video frame (overlay.width/height = the frame, not the letterboxed area).
ColumnLayout {
    id: root
    // Only hand the player a source that actually changed: MediaPlayer stops and rewinds on every
    // assignment, even of the same URL, and bindings re-assign whenever the model refreshes.
    property url source
    onSourceChanged: if (player.source.toString() !== source.toString()) player.source = source
    property alias player: player
    property alias overlay: overlayItem
    property bool loop: false
    property real fps: 24
    readonly property real position: player.position / 1000
    readonly property real duration: player.duration / 1000
    readonly property bool playing: player.playbackState === MediaPlayer.PlayingState
    signal ended()

    spacing: 6

    function seek(seconds) { player.position = Math.max(0, Math.min(player.duration, seconds * 1000)) }
    function step(frames) {
        player.pause()
        seek(position + frames / fps)
    }
    function toggle() { playing ? player.pause() : player.play() }

    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumHeight: 160
        color: "black"
        radius: Theme.radius
        clip: true

        VideoOutput {
            id: output
            anchors.fill: parent
        }
        Item {
            id: overlayItem
            x: output.contentRect.x
            y: output.contentRect.y
            width: output.contentRect.width
            height: output.contentRect.height
        }
        Text {
            anchors.centerIn: parent
            visible: player.source.toString() === "" || player.error !== MediaPlayer.NoError
            text: player.error !== MediaPlayer.NoError ? player.errorString : qsTr("No video")
            color: Theme.textFaint
            font.pixelSize: Theme.fontBody
        }
        MouseArea {
            anchors.fill: parent
            z: -1
            onClicked: root.toggle()
        }
    }

    MediaPlayer {
        id: player
        videoOutput: output
        audioOutput: AudioOutput { id: audio; volume: volumeSlider.value }
        loops: root.loop ? MediaPlayer.Infinite : 1
        onMediaStatusChanged: {
            if (mediaStatus === MediaPlayer.EndOfMedia) root.ended()
            if (mediaStatus === MediaPlayer.LoadedMedia && position === 0) {
                // Show the first frame instead of black.
                play(); pause()
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 6
        AppButton { compact: true; kind: "ghost"; glyph: "⏮"; onClicked: root.seek(0) }
        AppButton { compact: true; kind: "ghost"; glyph: "◂"; onClicked: root.step(-1); ToolTip.visible: hovered; ToolTip.text: qsTr("Previous frame (,)") }
        AppButton { compact: true; kind: "primary"; glyph: root.playing ? "❚❚" : "▶"; onClicked: root.toggle() }
        AppButton { compact: true; kind: "ghost"; glyph: "▸"; onClicked: root.step(1); ToolTip.visible: hovered; ToolTip.text: qsTr("Next frame (.)") }
        Slider {
            id: scrub
            Layout.fillWidth: true
            from: 0
            to: Math.max(1, player.duration)
            value: player.position
            onMoved: player.position = value
        }
        Text {
            text: Theme.formatTime(root.position) + " / " + Theme.formatTime(root.duration)
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            font.family: Theme.mono
        }
        AppButton {
            compact: true; kind: root.loop ? "secondary" : "ghost"; glyph: "⟲"
            onClicked: root.loop = !root.loop
            ToolTip.visible: hovered; ToolTip.text: qsTr("Loop")
        }
        Slider { id: volumeSlider; from: 0; to: 1; value: 0.8; Layout.preferredWidth: 70 }
    }

    Shortcut { sequence: "Space"; enabled: root.visible && player.source.toString() !== ""; onActivated: root.toggle() }
    Shortcut { sequence: ","; enabled: root.visible; onActivated: root.step(-1) }
    Shortcut { sequence: "."; enabled: root.visible; onActivated: root.step(1) }
}
