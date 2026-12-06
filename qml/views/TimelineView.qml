import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Director
import Director.Core

// Scenes in order using their selected takes, voice lines underneath, play-through preview
// and export to a single MP4.
Item {
    id: root
    signal openScene(string slug)

    readonly property var clips: { App.revision; return App.timeline() }
    readonly property real total: clips.length ? clips[clips.length - 1].start + clips[clips.length - 1].length : 0
    property int playing: -1
    property real pxPerSec: Math.max(40, Math.min(160, (width - 80) / Math.max(1, total)))

    FileDialog {
        id: exportDialog
        title: qsTr("Export film")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "mp4"
        nameFilters: [qsTr("MP4 video (*.mp4)")]
        currentFile: "file:///" + App.projectName.replace(/[^\w\- ]/g, "") + ".mp4"
        onAccepted: App.exportTimeline(selectedFile)
    }

    function playFrom(i) {
        while (i < clips.length && !clips[i].video) i++
        if (i >= clips.length) { playing = -1; return }
        playing = i
        player.source = App.url(clips[i].video)
        player.player.play()
        player.seek(clips[i]["in"] || 0)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: Theme.pad

        SectionHeader {
            Layout.fillWidth: true
            title: qsTr("Timeline")
            subtitle: qsTr("%n scene(s) · %1 total. Each scene uses its selected take, trimmed to its in/out points.", "", root.clips.length).arg(Theme.formatTime(root.total))
            AppButton { text: qsTr("Play all"); glyph: "▶"; enabled: root.total > 0; onClicked: root.playFrom(0) }
            AppButton {
                kind: "primary"; glyph: "⤓"
                text: App.exporting ? qsTr("Exporting %1%").arg(Math.round(App.exportProgress * 100)) : qsTr("Export MP4…")
                enabled: App.ffmpegAvailable && root.total > 0 && !App.exporting
                onClicked: exportDialog.open()
            }
            AppButton { visible: App.exporting; kind: "danger"; text: qsTr("Cancel"); onClicked: App.cancelExport() }
        }

        VideoPlayer {
            id: player
            Layout.fillWidth: true
            Layout.fillHeight: true
            onEnded: if (root.playing >= 0) root.playFrom(root.playing + 1)
            Connections {
                target: player.player
                function onPositionChanged() {
                    if (root.playing < 0) return
                    const c = root.clips[root.playing]
                    if (c && c.out > 0 && player.position >= c.out) root.playFrom(root.playing + 1)
                }
            }
        }

        ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: 170
            ScrollBar.vertical.policy: ScrollBar.AlwaysOff
            contentWidth: Math.max(availableWidth, root.total * root.pxPerSec + 40)

            Item {
                width: Math.max(parent.width, root.total * root.pxPerSec + 40)
                height: 160

                // time ruler
                Repeater {
                    model: Math.ceil(root.total) + 1
                    delegate: Item {
                        required property int index
                        x: index * root.pxPerSec
                        visible: index % (root.pxPerSec < 60 ? 5 : 1) === 0
                        Rectangle { width: 1; height: 8; color: Theme.borderStrong }
                        Text { y: 8; text: index + "s"; color: Theme.textFaint; font.pixelSize: 9 }
                    }
                }

                // video track
                Repeater {
                    model: root.clips
                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        x: modelData.start * root.pxPerSec
                        y: 28
                        width: Math.max(modelData.video ? 40 : 120, modelData.length * root.pxPerSec - 3)
                        height: 80
                        radius: 6
                        color: modelData.video ? Theme.raised : "transparent"
                        border.color: root.playing === index ? Theme.accent : modelData.video ? Theme.borderStrong : Theme.danger
                        clip: true
                        Image {
                            anchors.fill: parent
                            anchors.margins: 1
                            source: modelData.video ? App.thumbnail(modelData.video, App.thumbRevision) : ""
                            fillMode: Image.PreserveAspectCrop
                            opacity: 0.55
                            asynchronous: true
                        }
                        Column {
                            anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 6
                            Text { text: (index + 1) + ". " + modelData.title; color: "white"; font.pixelSize: Theme.fontSmall + 1; font.weight: Font.DemiBold; style: Text.Outline; styleColor: "#80000000" }
                            Text { text: modelData.video ? modelData.take + " · " + modelData.length.toFixed(1) + "s" : qsTr("no take yet"); color: modelData.video ? "#ddd" : Theme.danger; font.pixelSize: Theme.fontSmall }
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.playFrom(index)
                            onDoubleClicked: root.openScene(modelData.scene)
                        }
                    }
                }

                // voice track
                Repeater {
                    model: {
                        const out = []
                        for (const c of root.clips) for (const v of c.voice) out.push(v)
                        return out
                    }
                    delegate: Rectangle {
                        required property var modelData
                        x: modelData.start * root.pxPerSec
                        y: 116
                        width: Math.max(60, lineText.implicitWidth + 12)
                        height: 26
                        radius: 13
                        color: "#203045"
                        border.color: Theme.info
                        Text { id: lineText; anchors.centerIn: parent; text: "🗣 " + modelData.line.substring(0, 40); color: Theme.text; font.pixelSize: Theme.fontSmall }
                    }
                }
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Click a clip to play from there, double-click to open the scene. Reorder scenes in the Scenes list.")
            color: Theme.textFaint; font.pixelSize: Theme.fontSmall
        }
    }
}
