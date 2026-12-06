import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Director
import Director.Core

Rectangle {
    id: root
    color: Theme.panel
    signal closeRequested()
    signal openPreferences()

    Rectangle { anchors.left: parent.left; width: 1; height: parent.height; color: Theme.border }

    readonly property var chatModel: { App.providersRevision; return App.modelInfo(App.defaultModel("chat")) }

    function toolLabel(name) {
        const labels = {
            get_project: qsTr("Read the project"),
            set_vibe: qsTr("Set the vibe"),
            create_character: qsTr("Create character"),
            update_character: qsTr("Update character"),
            add_outfit: qsTr("Add outfit"),
            create_location: qsTr("Create location"),
            update_location: qsTr("Update location"),
            create_scene: qsTr("Create scene"),
            update_scene: qsTr("Update scene"),
            preview_scene_prompt: qsTr("Preview scene prompt"),
            generate_character_sheet: qsTr("Generate character sheet"),
            generate_outfit_sheet: qsTr("Generate outfit sheet"),
            generate_location_image: qsTr("Generate location image"),
            generate_take: qsTr("Generate video take")
        }
        return labels[name] || name
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        anchors.leftMargin: 13
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Text { text: "✦"; color: Theme.accent; font.pixelSize: 16 }
            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                Text { text: qsTr("Assistant"); color: Theme.text; font.pixelSize: Theme.fontLarge; font.weight: Font.Bold }
                Text {
                    text: root.chatModel && root.chatModel.id ? root.chatModel.providerName + " · " + (root.chatModel.name || root.chatModel.id) : qsTr("No chat model set")
                    color: Theme.textFaint; font.pixelSize: Theme.fontSmall; elide: Text.ElideRight; Layout.fillWidth: true
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.openPreferences() }
                }
            }
            AppButton { compact: true; kind: "ghost"; text: qsTr("Clear"); onClicked: App.chatClear() }
            AppButton { compact: true; kind: "ghost"; glyph: "✕"; onClicked: root.closeRequested() }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: App.chatMessages
            onCountChanged: Qt.callLater(() => list.positionViewAtEnd())
            footer: Column {
                width: list.width
                spacing: 8
                topPadding: 8
                // streaming reply
                Rectangle {
                    visible: App.chatBusy
                    width: parent.width
                    height: streamText.implicitHeight + 16
                    radius: Theme.radius
                    color: Theme.raised
                    Text {
                        id: streamText
                        anchors.fill: parent; anchors.margins: 8
                        text: App.chatStreaming.length ? App.chatStreaming : qsTr("Thinking…")
                        color: App.chatStreaming.length ? Theme.text : Theme.textDim
                        wrapMode: Text.WordWrap
                        textFormat: Text.MarkdownText
                        font.pixelSize: Theme.fontBody
                    }
                }
                // tool calls awaiting confirmation
                Repeater {
                    model: App.chatPending
                    delegate: Rectangle {
                        required property var modelData
                        width: list.width
                        height: pendCol.implicitHeight + 16
                        radius: Theme.radius
                        color: Theme.accentSoft
                        border.color: Theme.accent
                        ColumnLayout {
                            id: pendCol
                            anchors.fill: parent; anchors.margins: 8
                            Text { text: qsTr("The assistant wants to: %1").arg(root.toolLabel(modelData.name)); color: Theme.text; font.weight: Font.DemiBold; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                            Text { text: qsTr("This calls a paid generation API."); color: Theme.textDim; font.pixelSize: Theme.fontSmall }
                            Text { text: modelData.args; color: Theme.textDim; font.family: Theme.mono; font.pixelSize: Theme.fontSmall; wrapMode: Text.WrapAnywhere; Layout.fillWidth: true }
                            RowLayout {
                                AppButton { kind: "primary"; compact: true; text: qsTr("Approve"); onClicked: App.chatConfirm(modelData.id, true) }
                                AppButton { compact: true; text: qsTr("Decline"); onClicked: App.chatConfirm(modelData.id, false) }
                            }
                        }
                    }
                }
                Text {
                    visible: App.chatError !== ""
                    width: parent.width
                    text: "⚠ " + App.chatError
                    color: Theme.danger
                    wrapMode: Text.WordWrap
                    font.pixelSize: Theme.fontSmall + 1
                }
            }
            delegate: Item {
                id: msg
                required property var modelData
                width: list.width
                height: bubble.height
                readonly property bool isUser: modelData.role === "user"
                readonly property bool isTool: modelData.role === "tool"
                visible: !(modelData.role === "assistant" && modelData.text === "" && (modelData.toolCalls || []).length === 0)

                Rectangle {
                    id: bubble
                    anchors.right: msg.isUser ? parent.right : undefined
                    width: msg.isTool ? parent.width : Math.min(parent.width * (msg.isUser ? 0.85 : 1), content.implicitWidth + 18)
                    height: content.implicitHeight + 14
                    radius: Theme.radius
                    color: msg.isUser ? "#2b2440" : msg.isTool ? "transparent" : Theme.raised
                    border.color: msg.isTool ? Theme.border : "transparent"

                    ColumnLayout {
                        id: content
                        anchors.fill: parent
                        anchors.margins: 7
                        anchors.leftMargin: 9
                        spacing: 4
                        Text {
                            visible: !msg.isTool && msg.modelData.text !== ""
                            text: msg.modelData.text
                            color: Theme.text
                            wrapMode: Text.WordWrap
                            textFormat: msg.isUser ? Text.PlainText : Text.MarkdownText
                            font.pixelSize: Theme.fontBody
                            Layout.fillWidth: true
                            Layout.maximumWidth: list.width - 18
                            onLinkActivated: (l) => Qt.openUrlExternally(l)
                        }
                        Repeater {
                            model: msg.modelData.toolCalls || []
                            delegate: Text {
                                required property var modelData
                                text: "⚙ " + root.toolLabel(modelData.name)
                                color: Theme.info
                                font.pixelSize: Theme.fontSmall
                            }
                        }
                        Text {
                            visible: msg.isTool
                            text: {
                                let ok = true
                                try { const r = JSON.parse(msg.modelData.text); ok = r.ok !== false && !r.declined } catch (e) {}
                                return (ok ? "✓ " : "✗ ") + root.toolLabel(msg.modelData.name)
                            }
                            color: Theme.textDim
                            font.pixelSize: Theme.fontSmall
                        }
                    }
                }
            }

            Text {
                anchors.centerIn: parent
                width: parent.width - 20
                visible: list.count === 0 && !App.chatBusy
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                color: Theme.textFaint
                font.pixelSize: Theme.fontBody
                text: qsTr("Brainstorm your story, then ask me to set the vibe, create characters and outfits, or write scenes. I can also start generations; you approve anything that costs money.")
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: inputCol.implicitHeight + 12
            radius: Theme.radius
            color: Theme.sunken
            border.color: input.activeFocus ? Theme.accent : Theme.border

            ColumnLayout {
                id: inputCol
                anchors.fill: parent
                anchors.margins: 6
                spacing: 4
                ScrollView {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(140, Math.max(40, input.implicitHeight))
                    TextArea {
                        id: input
                        wrapMode: TextEdit.Wrap
                        color: Theme.text
                        placeholderText: qsTr("Message the assistant…  (Enter to send, Shift+Enter for a new line)")
                        placeholderTextColor: Theme.textFaint
                        background: null
                        font.pixelSize: Theme.fontBody
                        Keys.onReturnPressed: (e) => {
                            if (e.modifiers & Qt.ShiftModifier) { e.accepted = false; return }
                            send()
                        }
                        function send() {
                            if (text.trim().length === 0 || App.chatBusy) return
                            App.chatSend(text)
                            text = ""
                        }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    DictateButton {
                        field: "chat"
                        onTranscribed: (t) => input.text = input.text.length ? input.text + " " + t : t
                    }
                    Item { Layout.fillWidth: true }
                    AppButton {
                        compact: true
                        kind: App.chatBusy ? "danger" : "primary"
                        text: App.chatBusy ? qsTr("Stop") : qsTr("Send")
                        onClicked: App.chatBusy ? App.chatStop() : input.send()
                    }
                }
            }
        }
    }
}
