import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtMultimedia
import Director
import Director.Core

// Face/body mapping: reference videos of the user acting out what a character should do.
Item {
    id: root
    property string selected: ""
    readonly property var perf: {
        App.revision
        for (const p of App.performances) if (p.slug === selected) return p
        return null
    }
    onPerfChanged: if (!perf) Qt.callLater(() => { if (!root.perf && App.performances.length > 0) root.selected = App.performances[0].slug })
    Component.onCompleted: if (App.performances.length > 0) selected = App.performances[0].slug

    FileDialog {
        id: importDialog
        title: qsTr("Import a performance video")
        nameFilters: [qsTr("Videos (*.mp4 *.mov *.webm *.mkv *.m4v)")]
        onAccepted: {
            const s = App.addPerformance("", selectedFile)
            if (s) root.selected = s
        }
    }

    // ---------------------------------------------------------------- webcam recorder
    Dialog {
        id: recordDialog
        anchors.centerIn: Overlay.overlay
        width: 760
        height: 600
        modal: true
        title: qsTr("Record a performance")
        background: Rectangle { color: Theme.panel; radius: Theme.radiusLarge; border.color: Theme.borderStrong }
        property string outputUrl: ""
        onOpened: { camera.active = true; elapsed.seconds = 0 }
        onClosed: { if (mediaRecorder.recorderState !== MediaRecorder.StoppedState) mediaRecorder.stop(); camera.active = false }

        MediaDevices { id: devices }
        CaptureSession {
            id: capture
            camera: Camera { id: camera; active: false; cameraDevice: devices.videoInputs.length > cameraCombo.currentIndex && cameraCombo.currentIndex >= 0 ? devices.videoInputs[cameraCombo.currentIndex] : devices.defaultVideoInput }
            audioInput: AudioInput {}
            videoOutput: preview
            recorder: MediaRecorder {
                id: mediaRecorder
                quality: MediaRecorder.HighQuality
                onRecorderStateChanged: {
                    if (recorderState === MediaRecorder.StoppedState && recordDialog.outputUrl !== "") {
                        const url = actualLocation.toString() || recordDialog.outputUrl
                        const s = App.addPerformance(nameField.text.trim() || qsTr("Take"), url)
                        if (s) root.selected = s
                        recordDialog.outputUrl = ""
                        recordDialog.close()
                    }
                }
                onErrorOccurred: (error, message) => errorText.text = message
            }
        }

        contentItem: ColumnLayout {
            spacing: 8
            RowLayout {
                Layout.fillWidth: true
                ComboBox {
                    id: cameraCombo
                    Layout.fillWidth: true
                    model: devices.videoInputs.map(d => d.description)
                    currentIndex: 0
                }
                Field { id: nameField; Layout.preferredWidth: 220; placeholder: qsTr("Name, e.g. Bill shrugs") }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "black"
                radius: Theme.radius
                VideoOutput { id: preview; anchors.fill: parent }
                Text {
                    anchors.centerIn: parent
                    visible: devices.videoInputs.length === 0
                    text: qsTr("No camera found")
                    color: Theme.textDim
                }
                Rectangle {
                    visible: mediaRecorder.recorderState === MediaRecorder.RecordingState
                    anchors.top: parent.top; anchors.left: parent.left; anchors.margins: 12
                    width: recText.implicitWidth + 20; height: 26; radius: 13; color: "#cc000000"
                    Text { id: recText; anchors.centerIn: parent; text: "● REC " + elapsed.seconds + "s"; color: Theme.danger; font.weight: Font.Bold }
                }
            }
            Text { id: errorText; color: Theme.danger; visible: text !== ""; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            Text {
                text: qsTr("Tip: frame yourself like the character's shot, keep it short (3–15 s), and act out the expressions and movement you want.")
                color: Theme.textFaint; font.pixelSize: Theme.fontSmall; wrapMode: Text.WordWrap; Layout.fillWidth: true
            }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                AppButton { text: qsTr("Cancel"); onClicked: { recordDialog.outputUrl = ""; recordDialog.close() } }
                AppButton {
                    kind: mediaRecorder.recorderState === MediaRecorder.RecordingState ? "danger" : "primary"
                    text: mediaRecorder.recorderState === MediaRecorder.RecordingState ? qsTr("Stop & save") : qsTr("Start recording")
                    enabled: devices.videoInputs.length > 0
                    onClicked: {
                        if (mediaRecorder.recorderState === MediaRecorder.RecordingState) {
                            mediaRecorder.stop()
                        } else {
                            errorText.text = ""
                            recordDialog.outputUrl = App.newRecordingPath()
                            mediaRecorder.outputLocation = recordDialog.outputUrl
                            elapsed.seconds = 0
                            mediaRecorder.record()
                        }
                    }
                }
            }
        }
        Timer {
            id: elapsed
            property int seconds: 0
            interval: 1000; repeat: true
            running: mediaRecorder.recorderState === MediaRecorder.RecordingState
            onTriggered: seconds++
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: 250
            color: Theme.bg
            Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.border }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                Text { text: qsTr("Performances"); color: Theme.text; font.pixelSize: Theme.fontLarge; font.weight: Font.Bold }
                RowLayout {
                    AppButton { kind: "primary"; glyph: "●"; text: qsTr("Record"); onClicked: recordDialog.open() }
                    AppButton { text: qsTr("Import…"); onClicked: importDialog.open() }
                }
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    model: App.performances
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
                                Image { anchors.fill: parent; source: App.thumbnail(modelData.video, App.thumbRevision); fillMode: Image.PreserveAspectCrop; asynchronous: true }
                            }
                            ColumnLayout {
                                spacing: 2
                                Layout.fillWidth: true
                                Text { text: modelData.name; color: Theme.text; font.pixelSize: Theme.fontBody; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true }
                                Text { text: Theme.formatTime(modelData.duration || 0); color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                            }
                        }
                    }
                }
            }
        }

        EmptyState {
            visible: root.perf === null
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignCenter
            glyph: "◉"
            title: qsTr("Face and body mapping")
            text: qsTr("Record yourself (or import a clip) doing the action or expression a character should perform. Attach it to a scene: models that accept a driving video use it directly; for others, Genesis Studio sends extracted pose frames.")
            AppButton { kind: "primary"; text: qsTr("Record with webcam"); onClicked: recordDialog.open() }
            AppButton { text: qsTr("Import video…"); onClicked: importDialog.open() }
        }

        ColumnLayout {
            visible: root.perf !== null
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.margins: 24
            spacing: Theme.pad

            SectionHeader {
                Layout.fillWidth: true
                title: root.perf ? root.perf.name : ""
                subtitle: qsTr("Trim to the part that matters; scenes use this range.")
                AppButton { kind: "danger"; text: qsTr("Delete"); onClicked: App.removePerformance(root.selected) }
            }

            VideoPlayer {
                id: player
                Layout.fillWidth: true
                Layout.fillHeight: true
                source: root.perf ? App.url(root.perf.video) : ""
            }

            Card {
                Layout.fillWidth: true
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.pad
                    Field {
                        Layout.preferredWidth: 220
                        label: qsTr("Name")
                        key: root.selected
                        value: root.perf ? root.perf.name : ""
                        onEdited: (t, k) => App.updatePerformance(k, { name: t })
                    }
                    ColumnLayout {
                        spacing: 4
                        Text { text: qsTr("Usually performed by"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                        ComboBox {
                            Layout.preferredWidth: 200
                            readonly property var opts: [{ slug: "", name: qsTr("(anyone)") }].concat(App.characters)
                            model: opts
                            textRole: "name"
                            currentIndex: Math.max(0, opts.findIndex(c => root.perf && c.slug === (root.perf.character || "")))
                            onActivated: (i) => App.updatePerformance(root.selected, { character: opts[i].slug })
                        }
                    }
                    ColumnLayout {
                        spacing: 4
                        Text { text: qsTr("In / out"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                        RowLayout {
                            AppButton { compact: true; text: qsTr("Set in"); onClicked: App.updatePerformance(root.selected, { "in": player.position }) }
                            Text { text: root.perf ? Theme.formatTime(root.perf["in"] || 0) : ""; color: Theme.text; font.family: Theme.mono }
                            AppButton { compact: true; text: qsTr("Set out"); onClicked: App.updatePerformance(root.selected, { out: player.position }) }
                            Text { text: root.perf && root.perf.out > 0 ? Theme.formatTime(root.perf.out) : qsTr("end"); color: Theme.text; font.family: Theme.mono }
                        }
                    }
                    Item { Layout.fillWidth: true }
                    AppButton {
                        text: qsTr("Extract pose frames")
                        enabled: App.ffmpegAvailable
                        onClicked: App.extractPerformanceFrames(root.selected, 4)
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("For video models that cannot take a reference video, these stills are sent as pose references instead.")
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    visible: root.perf && (root.perf.frames || []).length > 0
                    Repeater {
                        model: root.perf ? (root.perf.frames || []) : []
                        delegate: ImageTile {
                            required property string modelData
                            width: 120; height: 68
                            source: App.url(modelData)
                            showDelete: false
                        }
                    }
                }
            }
        }
    }
}
