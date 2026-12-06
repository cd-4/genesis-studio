import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Director
import Director.Core

Rectangle {
    id: root
    color: Theme.bg
    signal openPreferences()

    FolderDialog {
        id: newFolder
        title: qsTr("Choose where to create the project")
        onAccepted: App.newProject(selectedFolder, nameField.text.trim() || qsTr("Untitled Film"))
    }
    FolderDialog {
        id: openFolder
        title: qsTr("Open a Director project folder")
        onAccepted: App.openProject(selectedFolder)
    }

    RowLayout {
        anchors.centerIn: parent
        spacing: 40
        width: Math.min(parent.width - 80, 980)

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            spacing: 14

            Image { source: "qrc:/qt/qml/Director/resources/icons/director.svg"; sourceSize.width: 72; sourceSize.height: 72 }
            Text { text: "Director"; color: Theme.text; font.pixelSize: 40; font.weight: Font.Black }
            Text {
                text: qsTr("Make films with generative AI. Define the vibe, design your characters and locations once, and every scene prompt is assembled for you with the right reference sheets.")
                color: Theme.textDim
                font.pixelSize: Theme.fontLarge
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Card {
                Layout.fillWidth: true
                Layout.topMargin: 10
                title: qsTr("New project")
                Field { id: nameField; Layout.fillWidth: true; label: qsTr("Name"); placeholder: qsTr("Untitled Film") }
                RowLayout {
                    AppButton { kind: "primary"; text: qsTr("Choose folder & create"); glyph: "+"; onClicked: newFolder.open() }
                    AppButton { text: qsTr("Open existing…"); onClicked: openFolder.open() }
                }
                Text {
                    text: qsTr("A project is a plain folder of JSON and media files, easy to back up or put in git.")
                    color: Theme.textFaint; font.pixelSize: Theme.fontSmall; wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
            }
            RowLayout {
                AppButton { kind: "ghost"; text: qsTr("Preferences and API keys"); glyph: "⚙"; onClicked: root.openPreferences() }
                Text {
                    visible: !App.ffmpegAvailable
                    text: qsTr("⚠ ffmpeg not found")
                    color: Theme.warning
                    font.pixelSize: Theme.fontSmall
                }
            }
        }

        Card {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.preferredHeight: 460
            title: qsTr("Recent projects")

            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: App.recentProjects
                spacing: 4
                delegate: ItemDelegate {
                    required property string modelData
                    width: ListView.view.width
                    height: 52
                    onClicked: App.openProject(modelData)
                    background: Rectangle { radius: Theme.radius; color: parent.hovered ? Theme.hover : "transparent" }
                    contentItem: RowLayout {
                        ColumnLayout {
                            spacing: 2
                            Layout.fillWidth: true
                            Text { text: modelData.split(/[\\/]/).pop(); color: Theme.text; font.pixelSize: Theme.fontBody; font.weight: Font.DemiBold }
                            Text { text: modelData; color: Theme.textFaint; font.pixelSize: Theme.fontSmall; elide: Text.ElideMiddle; Layout.fillWidth: true }
                        }
                        AppButton { compact: true; kind: "ghost"; glyph: "✕"; onClicked: App.forgetRecent(modelData) }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    visible: parent.count === 0
                    text: qsTr("No recent projects yet.")
                    color: Theme.textFaint
                }
            }
        }
    }

    Text {
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 16
        text: qsTr("Open source · MIT · github.com/cd-4/director")
        color: Theme.textFaint
        font.pixelSize: Theme.fontSmall
    }
}
