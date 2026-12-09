import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Director
import Director.Core

Rectangle {
    id: root
    color: Theme.panel
    signal closeRequested()
    signal revealRequested(string jobId) // double-click: show what the job made

    Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: Theme.border }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            Text { text: qsTr("Jobs"); color: Theme.text; font.pixelSize: Theme.fontLarge; font.weight: Font.Bold }
            Text { text: qsTr("%1 active").arg(App.activeJobs); color: Theme.textDim; font.pixelSize: Theme.fontSmall; Layout.fillWidth: true }
            AppButton { compact: true; kind: "ghost"; text: qsTr("Clear finished"); onClicked: App.clearFinishedJobs() }
            AppButton { compact: true; kind: "ghost"; glyph: "✕"; onClicked: root.closeRequested() }
        }

        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 4
            model: App.jobs
            delegate: Rectangle {
                id: job
                required property var modelData
                width: ListView.view.width
                height: row.implicitHeight + 12
                radius: Theme.radius
                color: rowHover.hovered ? Theme.hover : Theme.raised
                HoverHandler { id: rowHover }
                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    onDoubleTapped: root.revealRequested(job.modelData.id)
                }
                ToolTip.visible: rowHover.hovered
                ToolTip.delay: 900
                ToolTip.text: qsTr("Double-click to show the result")
                RowLayout {
                    id: row
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 10
                    Rectangle { Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 4; color: Theme.statusColor(job.modelData.status) }
                    ColumnLayout {
                        spacing: 2
                        Layout.fillWidth: true
                        RowLayout {
                            Text { text: job.modelData.label; color: Theme.text; font.pixelSize: Theme.fontBody; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true }
                            Text { text: job.modelData.provider + ":" + job.modelData.model; color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: job.modelData.status === "failed" ? job.modelData.error
                                : job.modelData.active ? (job.modelData.message || job.modelData.status)
                                : job.modelData.status + " · " + (job.modelData.finishedAt || "").replace("T", " ").substring(0, 19)
                            color: job.modelData.status === "failed" ? Theme.danger : Theme.textDim
                            font.pixelSize: Theme.fontSmall
                            wrapMode: Text.WordWrap
                            maximumLineCount: 3
                            elide: Text.ElideRight
                        }
                        ProgressBar {
                            visible: job.modelData.active
                            Layout.fillWidth: true
                            indeterminate: job.modelData.progress < 0
                            value: Math.max(0, job.modelData.progress)
                        }
                    }
                    AppButton { visible: job.modelData.active; compact: true; text: qsTr("Cancel"); onClicked: App.cancelJob(job.modelData.id) }
                    AppButton { visible: job.modelData.status === "failed" || job.modelData.status === "canceled"; compact: true; text: qsTr("Retry"); onClicked: App.retryJob(job.modelData.id) }
                    AppButton { visible: !job.modelData.active; compact: true; kind: "ghost"; glyph: "✕"; onClicked: App.removeJob(job.modelData.id) }
                }
            }
            Text {
                anchors.centerIn: parent
                visible: parent.count === 0
                text: qsTr("Nothing generating. Jobs keep running in the background and resume after a restart.")
                color: Theme.textFaint
            }
        }
    }
}
