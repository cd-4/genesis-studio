import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Director
import Director.Core

// Shows exactly what will be sent (prompt text, numbered references, warnings) before a
// generation, lets the user change the model or edit the text, then emits generate().
Dialog {
    id: root
    property string capability: "video"
    property var capabilities: [capability]
    property string modelKey: ""
    property var bundle: ({})
    property var composer: null // function(modelKey) -> bundle
    signal generate(string modelKey, string promptText)

    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(parent ? parent.width - 80 : 900, 980)
    height: Math.min(parent ? parent.height - 80 : 700, 760)
    padding: Theme.pad
    title: qsTr("Review prompt")

    function openWith(cap, caps, key, composeFn) {
        capability = cap
        capabilities = caps
        modelKey = key
        composer = composeFn
        refresh()
        open()
    }
    function refresh() {
        if (composer) {
            bundle = composer(modelKey)
            promptEdit.text = bundle.text || ""
        }
    }

    background: Rectangle { color: Theme.panel; radius: Theme.radiusLarge; border.color: Theme.borderStrong }
    header: Item {
        implicitHeight: 52
        Text {
            anchors.left: parent.left; anchors.leftMargin: Theme.pad
            anchors.verticalCenter: parent.verticalCenter
            text: root.title; color: Theme.text; font.pixelSize: Theme.fontLarge + 2; font.weight: Font.Bold
        }
    }

    contentItem: ColumnLayout {
        spacing: Theme.gap
        RowLayout {
            Layout.fillWidth: true
            ModelPicker {
                Layout.fillWidth: true
                label: qsTr("Model")
                capability: root.capability
                capabilities: root.capabilities
                value: root.modelKey
                onPicked: (k) => { root.modelKey = k; root.refresh() }
            }
            ColumnLayout {
                visible: !!root.bundle.modelInfo
                spacing: 2
                Text { text: qsTr("Accepts"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                Text {
                    color: Theme.text; font.pixelSize: Theme.fontSmall
                    text: root.bundle.modelInfo ? qsTr("%1 reference image(s)%2").arg(root.bundle.modelInfo.maxRefImages)
                                                   .arg(root.bundle.modelInfo.acceptsRefVideo ? qsTr(" + a video") : "") : ""
                }
            }
        }
        WarningList { Layout.fillWidth: true; warnings: root.bundle.warnings || [] }

        Text {
            visible: (root.bundle.refs || []).length > 0 || !!root.bundle.refVideo
            text: qsTr("References sent with the prompt")
            color: Theme.textDim; font.pixelSize: Theme.fontSmall; font.weight: Font.Medium
        }
        ScrollView {
            visible: (root.bundle.refs || []).length > 0 || !!root.bundle.refVideo
            Layout.fillWidth: true
            Layout.preferredHeight: 118
            ScrollBar.vertical.policy: ScrollBar.AlwaysOff
            Row {
                spacing: 8
                Repeater {
                    model: root.bundle.refs || []
                    delegate: Column {
                        required property var modelData
                        spacing: 2
                        ImageTile { width: 150; height: 86; source: modelData.url; badge: "#" + modelData.index; showDelete: false }
                        Text { width: 150; text: modelData.label; color: Theme.textDim; font.pixelSize: Theme.fontSmall; elide: Text.ElideRight }
                    }
                }
                Column {
                    visible: !!root.bundle.refVideo
                    spacing: 2
                    Rectangle {
                        width: 150; height: 86; radius: Theme.radius; color: Theme.sunken; border.color: Theme.border
                        Image { anchors.fill: parent; anchors.margins: 2; fillMode: Image.PreserveAspectFit; source: root.bundle.refVideo ? App.thumbnail(root.bundle.refVideo, App.thumbRevision) : "" }
                        Text { anchors.centerIn: parent; text: "🎞"; font.pixelSize: 24; color: "white" }
                    }
                    Text { width: 150; text: root.bundle.refVideoRole === "graybox" ? qsTr("Grayboxed video") : qsTr("Performance video"); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                }
            }
        }

        TextArea2 {
            id: promptEdit
            Layout.fillWidth: true
            Layout.fillHeight: true
            label: qsTr("Prompt (edit freely; changes apply to this generation only)")
            monospace: true
            minHeight: 200
        }
    }

    footer: DialogButtonBox {
        background: Rectangle { color: "transparent" }
        padding: Theme.pad
        AppButton { text: qsTr("Cancel"); DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
        AppButton {
            kind: "primary"
            text: qsTr("Generate")
            glyph: "✦"
            DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
        }
    }
    onAccepted: {
        const edited = promptEdit.text !== (bundle.text || "") ? promptEdit.text : ""
        root.generate(modelKey, edited)
    }
}
