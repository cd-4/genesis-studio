import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Director
import Director.Core

Item {
    id: root
    property string selected: ""
    readonly property var loc: {
        App.revision
        for (const l of App.locations) if (l.slug === selected) return l
        return null
    }
    onLocChanged: if (!loc) Qt.callLater(() => { if (!root.loc && App.locations.length > 0) root.selected = App.locations[0].slug })
    Component.onCompleted: if (App.locations.length > 0) selected = App.locations[0].slug

    FileDialog {
        id: importDialog
        title: qsTr("Add location reference images")
        fileMode: FileDialog.OpenFiles
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.webp)")]
        onAccepted: { for (const f of selectedFiles) App.importLocationRef(root.selected, f) }
    }
    PromptPreview {
        id: preview
        onGenerate: (key, text) => App.generateLocationImage(root.selected, key, text)
    }
    Popup {
        id: viewer
        property string source: ""
        anchors.centerIn: Overlay.overlay
        width: Overlay.overlay ? Overlay.overlay.width - 80 : 800
        height: Overlay.overlay ? Overlay.overlay.height - 80 : 600
        modal: true
        background: Rectangle { color: "#ee000000"; radius: Theme.radiusLarge }
        Image { anchors.fill: parent; anchors.margins: 10; source: viewer.source; fillMode: Image.PreserveAspectFit }
        MouseArea { anchors.fill: parent; onClicked: viewer.close() }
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
                Text { text: qsTr("Locations"); color: Theme.text; font.pixelSize: Theme.fontLarge; font.weight: Font.Bold }
                RowLayout {
                    Layout.fillWidth: true
                    Field {
                        id: newName
                        Layout.fillWidth: true
                        placeholder: qsTr("New location")
                        onAccepted: add()
                        function add() { const s = App.addLocation(text); if (s) { root.selected = s; text = "" } }
                    }
                    AppButton { kind: "primary"; glyph: "+"; onClicked: newName.add() }
                }
                ListView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    model: App.locations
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
                                Image { anchors.fill: parent; source: (modelData.refs || []).length ? App.url(modelData.refs[0]) : ""; fillMode: Image.PreserveAspectCrop; sourceSize.width: 160; asynchronous: true }
                                Text { anchors.centerIn: parent; visible: !(modelData.refs || []).length; text: "⌂"; color: Theme.textFaint; font.pixelSize: 20 }
                            }
                            Text { text: modelData.name; color: Theme.text; font.pixelSize: Theme.fontBody; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true }
                        }
                    }
                }
            }
        }

        EmptyState {
            visible: root.loc === null
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignCenter
            glyph: "⌂"
            title: qsTr("No locations yet")
            text: qsTr("Locations are the \"setting\" of your scenes. Describe each place and generate or import reference images; they are attached whenever a scene takes place there.")
        }

        ScrollView {
            id: scroll
            visible: root.loc !== null
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                width: scroll.availableWidth
                spacing: Theme.pad

                SectionHeader {
                    Layout.fillWidth: true
                    Layout.margins: 24
                    Layout.bottomMargin: 0
                    title: root.loc ? root.loc.name : ""
                    subtitle: qsTr("Setting reference for scenes.")
                    AppButton { kind: "danger"; text: qsTr("Delete"); onClicked: App.removeLocation(root.selected) }
                }

                Card {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    title: qsTr("Description")
                    Field {
                        Layout.fillWidth: true
                        label: qsTr("Name")
                        key: root.selected
                        value: root.loc ? root.loc.name : ""
                        onEdited: (t, k) => App.updateLocation(k, { name: t })
                    }
                    TextArea2 {
                        Layout.fillWidth: true
                        minHeight: 120
                        dictationField: "location:" + root.selected
                        placeholder: qsTr("Architecture, time of day, weather, props, colors, mood…")
                        key: root.selected
                        value: root.loc ? (root.loc.description || "") : ""
                        onEdited: (t, k) => App.updateLocation(k, { description: t })
                    }
                }

                Card {
                    Layout.fillWidth: true
                    Layout.leftMargin: 24
                    Layout.rightMargin: 24
                    Layout.bottomMargin: 24
                    title: qsTr("Reference images")
                    subtitle: qsTr("All of these are attached to scenes set here (as many as the video model accepts).")
                    RowLayout {
                        AppButton {
                            kind: "primary"; glyph: "✦"; text: qsTr("Generate image")
                            onClicked: preview.openWith("image", ["image", "imageEdit"], "", (k) => App.composeLocationImage(root.selected, k))
                        }
                        AppButton { text: qsTr("Import images…"); onClicked: importDialog.open() }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: root.loc ? (root.loc.refs || []) : []
                            delegate: ImageTile {
                                required property string modelData
                                required property int index
                                width: 260; height: 146
                                badge: "#" + (index + 1)
                                source: App.url(modelData)
                                fill: Image.PreserveAspectCrop
                                onDeleteRequested: App.removeLocationRef(root.selected, modelData)
                                onClicked: { viewer.source = source; viewer.open() }
                            }
                        }
                    }
                }
            }
        }
    }
}
