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
    // Items parented here line up with the scrubber: x = 0 is the start of the video and
    // width is its end (see ScenesView's edited-section dropdowns).
    property alias scrubBand: band
    property real scrubBandHeight: 0
    readonly property real scrubHandle: scrub.handle ? scrub.handle.implicitWidth : 0
    property bool loop: false
    // The video's own frame rate when it reports one, so frame steps land on real frames.
    readonly property real fps: {
        const r = player.metaData.value(MediaMetaData.VideoFrameRate)
        return r > 0 ? r : 24
    }
    readonly property real position: player.position / 1000
    readonly property real duration: player.duration / 1000
    readonly property bool playing: player.playbackState === MediaPlayer.PlayingState
    signal ended()

    spacing: 6

    function seek(seconds) { player.position = Math.max(0, Math.min(player.duration, seconds * 1000)) }
    function step(frames) {
        player.pause()
        // Go to the middle of the target frame so rounding to whole milliseconds can't
        // leave the player on the frame it started from.
        const frame = Math.floor(position * fps + 0.001) + frames
        seek((Math.max(0, frame) + 0.5) / fps)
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

    Item {
        Layout.fillWidth: true
        Layout.preferredHeight: root.scrubBandHeight
        visible: root.scrubBandHeight > 0
        Item {
            id: band
            x: scrub.x + scrub.leftPadding + scrubHandle / 2
            width: Math.max(0, scrub.availableWidth - scrubHandle)
            height: root.scrubBandHeight
        }
    }

    Shortcut { sequence: "Space"; enabled: root.visible && player.source.toString() !== ""; onActivated: root.toggle() }
    Shortcut { sequence: ","; enabled: root.visible; onActivated: root.step(-1) }
    Shortcut { sequence: "."; enabled: root.visible; onActivated: root.step(1) }
}
