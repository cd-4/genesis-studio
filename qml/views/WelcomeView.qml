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

    property string newLocation: App.projectsLocation
    readonly property string newName: nameField.text.trim() || qsTr("Untitled Film")

    FolderDialog {
        id: newFolder
        title: qsTr("Choose where to put the project")
        currentFolder: App.url(root.newLocation)
        onAccepted: root.newLocation = App.localPath(selectedFolder)
    }
    FolderDialog {
        id: openFolder
        title: qsTr("Open a Genesis Studio project folder")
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
            Text { text: "Genesis Studio"; color: Theme.text; font.pixelSize: 40; font.weight: Font.Black }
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
                Text { text: qsTr("Location"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: root.newLocation
                        color: Theme.text
                        elide: Text.ElideMiddle
                        Layout.fillWidth: true
                    }
                    AppButton { compact: true; text: qsTr("Change…"); onClicked: newFolder.open() }
                }
                Text {
                    text: qsTr("Creates the folder %1").arg(App.projectFolderFor(root.newLocation, root.newName))
                    color: Theme.textFaint; font.pixelSize: Theme.fontSmall; elide: Text.ElideMiddle; Layout.fillWidth: true
                }
                RowLayout {
                    AppButton { kind: "primary"; text: qsTr("Create project"); glyph: "+"; onClicked: App.newProject(root.newLocation, root.newName) }
                    AppButton { text: qsTr("Open existing…"); onClicked: openFolder.open() }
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
                id: recentList
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: App.recentProjects
                spacing: 4
                focus: true
                currentIndex: 0
                keyNavigationEnabled: true
                Keys.onReturnPressed: if (currentIndex >= 0 && count > 0) App.openProject(model[currentIndex].path)
                Keys.onEnterPressed: if (currentIndex >= 0 && count > 0) App.openProject(model[currentIndex].path)
                Component.onCompleted: forceActiveFocus()
                delegate: ItemDelegate {
                    id: entry
                    required property var modelData
                    required property int index
                    readonly property bool latest: index === 0
                    width: ListView.view.width
                    height: latest ? 68 : 54
                    onClicked: App.openProject(modelData.path)
                    background: Rectangle {
                        radius: Theme.radius
                        color: entry.hovered ? Theme.hover : entry.latest ? Theme.raised : "transparent"
                        border.width: entry.ListView.isCurrentItem && recentList.activeFocus ? 1 : 0
                        border.color: Theme.accent
                    }
                    contentItem: RowLayout {
                        spacing: 10
                        ColumnLayout {
                            spacing: 2
                            Layout.fillWidth: true
                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: entry.modelData.name
                                    color: Theme.text
                                    font.pixelSize: entry.latest ? Theme.fontLarge : Theme.fontBody
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                                Text { text: entry.modelData.ago; color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                            }
                            Text {
                                text: entry.modelData.path
                                color: Theme.textFaint
                                font.pixelSize: Theme.fontSmall
                                elide: Text.ElideMiddle
                                Layout.fillWidth: true
                            }
                            Text {
                                visible: entry.latest
                                text: qsTr("Last worked on · press Enter to open")
                                color: Theme.accent
                                font.pixelSize: Theme.fontSmall
                            }
                        }
                        AppButton {
                            compact: true; kind: "ghost"; glyph: "✕"
                            onClicked: App.forgetRecent(entry.modelData.path)
                        }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    visible: parent.count === 0
                    text: qsTr("No projects yet. Create one to get started.")
                    color: Theme.textFaint
                }
            }
        }
    }

    Text {
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottomMargin: 16
        text: qsTr("Open source · MIT · github.com/cd-4/genesis-studio")
        color: Theme.textFaint
        font.pixelSize: Theme.fontSmall
    }
}
