import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Director
import Director.Core

ScrollView {
    id: root
    contentWidth: availableWidth
    clip: true

    FileDialog {
        id: refDialog
        title: qsTr("Add vibe reference images")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.webp)")]
        onAccepted: { for (const f of selectedFiles) App.addVibeRef(f) }
    }

    ColumnLayout {
        width: root.availableWidth
        spacing: Theme.pad + 4

        SectionHeader {
            Layout.fillWidth: true
            Layout.margins: 28
            Layout.bottomMargin: 0
            title: qsTr("Vibe")
            subtitle: qsTr("The look and feel of the whole film. It is included in every prompt: character sheets, locations, scenes and edits.")
        }

        Card {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            title: qsTr("Describe the vibe")
            subtitle: qsTr("Style, era, palette, lighting, camera and texture. Speak it or type it. Pick a preset to start.")

            Flow {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: App.vibePresets
                    delegate: AppButton {
                        required property var modelData
                        compact: true
                        text: modelData.name
                        onClicked: {
                            const cur = vibeText.text.trim()
                            vibeText.text = cur.length ? cur + "\n" + modelData.text : modelData.text
                            App.setVibeText(vibeText.text)
                        }
                    }
                }
            }
            TextArea2 {
                id: vibeText
                Layout.fillWidth: true
                minHeight: 160
                dictationField: "vibe"
                placeholder: qsTr("e.g. Gritty 1970s crime drama shot on 16mm, warm sodium-vapor streetlights, heavy grain, handheld camera…")
                value: App.vibe.text || ""
                onEdited: (t) => App.setVibeText(t)
            }
        }

        Card {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            title: qsTr("Reference images")
            subtitle: qsTr("Optional mood boards and style frames. They are attached (with the lowest priority) when the model has room for them.")

            Flow {
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: App.vibe.refs || []
                    delegate: ImageTile {
                        required property string modelData
                        width: 200; height: 120
                        source: App.url(modelData)
                        fill: Image.PreserveAspectCrop
                        onDeleteRequested: App.removeVibeRef(modelData)
                    }
                }
                Rectangle {
                    width: 200; height: 120; radius: Theme.radius
                    color: "transparent"; border.color: Theme.borderStrong
                    Text { anchors.centerIn: parent; text: qsTr("+ Add images"); color: Theme.textDim }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: refDialog.open() }
                }
            }
        }

        Card {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            Layout.rightMargin: 28
            Layout.bottomMargin: 28
            title: qsTr("Project format")
            RowLayout {
                spacing: 20
                ColumnLayout {
                    Text { text: qsTr("Aspect ratio"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                    ComboBox {
                        model: ["16:9", "9:16", "1:1"]
                        currentIndex: Math.max(0, model.indexOf(App.meta.aspectRatio || "16:9"))
                        onActivated: (i) => App.setProjectSetting("aspectRatio", model[i])
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Used for scenes, locations and export. Character sheets are always landscape.")
                    color: Theme.textFaint
                    wrapMode: Text.WordWrap
                    font.pixelSize: Theme.fontSmall
                }
            }
        }
    }
}
