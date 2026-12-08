import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Director
import Director.Core

Dialog {
    id: root
    modal: true
    anchors.centerIn: Overlay.overlay
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 60 : 1000, 1060)
    height: Math.min(Overlay.overlay ? Overlay.overlay.height - 60 : 760, 800)
    padding: 0
    background: Rectangle { color: Theme.panel; radius: Theme.radiusLarge; border.color: Theme.borderStrong }

    header: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.pad
            Text { text: qsTr("Preferences"); color: Theme.text; font.pixelSize: Theme.fontTitle; font.weight: Font.Bold; Layout.fillWidth: true }
            AppButton { kind: "ghost"; glyph: "✕"; onClicked: root.close() }
        }
        TabBar {
            id: tabs
            Layout.fillWidth: true
            Layout.leftMargin: Theme.pad
            background: null
            Repeater {
                model: [qsTr("Providers and keys"), qsTr("Default models"), qsTr("Prompt templates"), qsTr("General"), qsTr("About")]
                delegate: TabButton {
                    required property string modelData
                    text: modelData
                    width: implicitWidth + 20
                }
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Theme.border }
    }

    contentItem: StackLayout {
        currentIndex: tabs.currentIndex

        // ================================================================ providers
        ScrollView {
            id: provScroll
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                width: provScroll.availableWidth
                spacing: Theme.gap

                Text {
                    Layout.fillWidth: true
                    Layout.margins: Theme.pad
                    Layout.bottomMargin: 0
                    text: qsTr("Keys are stored in your %1 and never written into project folders. Keys in the usual environment variables (RUNWARE_API_KEY, OPENROUTER_API_KEY, GEMINI_API_KEY…) are picked up too.").arg(App.keyStorage)
                    color: Theme.textDim; wrapMode: Text.WordWrap; font.pixelSize: Theme.fontSmall + 1
                }

                Repeater {
                    model: App.providers
                    delegate: Card {
                        id: provCard
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.leftMargin: Theme.pad
                        Layout.rightMargin: Theme.pad
                        property bool expanded: false

                        RowLayout {
                            Layout.fillWidth: true
                            Rectangle { width: 10; height: 10; radius: 5; color: provCard.modelData.ready ? Theme.success : Theme.textFaint }
                            Text { text: provCard.modelData.name; color: Theme.text; font.pixelSize: Theme.fontLarge; font.weight: Font.DemiBold }
                            Text {
                                text: provCard.modelData.ready ? qsTr("ready") : provCard.modelData.kind === "mcp" ? qsTr("needs sign-in") : qsTr("needs key")
                                color: provCard.modelData.ready ? Theme.success : Theme.textFaint
                                font.pixelSize: Theme.fontSmall
                            }
                            Item { Layout.fillWidth: true }
                            AppButton { visible: provCard.modelData.keyUrl !== ""; compact: true; kind: "ghost"; text: qsTr("Get a key ↗"); onClicked: Qt.openUrlExternally(provCard.modelData.keyUrl) }
                            AppButton { compact: true; kind: "ghost"; text: provCard.expanded ? qsTr("Hide models") : qsTr("Models (%1)").arg(provCard.modelData.models.length); onClicked: provCard.expanded = !provCard.expanded }
                            AppButton {
                                visible: provCard.modelData.custom; compact: true; kind: "danger"; text: qsTr("Remove")
                                onClicked: provCard.modelData.kind === "mcp" ? App.removeMcpServer(provCard.modelData.id) : App.removeCustomProvider(provCard.modelData.id)
                            }
                        }
                        Text { text: provCard.modelData.description; color: Theme.textDim; wrapMode: Text.WordWrap; Layout.fillWidth: true; font.pixelSize: Theme.fontSmall + 1 }
                        // MCP servers sign in with OAuth in the browser instead of an API key.
                        ColumnLayout {
                            visible: provCard.modelData.kind === "mcp"
                            Layout.fillWidth: true
                            spacing: 6
                            RowLayout {
                                Layout.fillWidth: true
                                AppButton {
                                    visible: !provCard.modelData.signedIn
                                    kind: "primary"
                                    text: qsTr("Sign in with browser")
                                    onClicked: App.mcpSignIn(provCard.modelData.id)
                                }
                                AppButton {
                                    visible: !!provCard.modelData.signedIn
                                    text: qsTr("Refresh tools")
                                    onClicked: App.refreshModels()
                                }
                                AppButton {
                                    visible: !!provCard.modelData.signedIn
                                    kind: "ghost"
                                    text: qsTr("Sign out")
                                    onClicked: App.mcpSignOut(provCard.modelData.id)
                                }
                                Text {
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    color: Theme.textDim
                                    font.pixelSize: Theme.fontSmall
                                    text: (provCard.modelData.authStatus || (provCard.modelData.signedIn ? qsTr("Signed in") : qsTr("Not signed in")))
                                          + (provCard.modelData.toolCount ? qsTr(" · %n tool(s)", "", provCard.modelData.toolCount) : "")
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                Field {
                                    id: tokenField
                                    Layout.fillWidth: true
                                    password: true
                                    placeholder: qsTr("Or paste an access token (advanced)")
                                }
                                AppButton { text: qsTr("Use token"); enabled: tokenField.text.length > 0; onClicked: { App.mcpSetToken(provCard.modelData.id, tokenField.text); tokenField.text = "" } }
                            }
                            Text {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                color: Theme.textFaint
                                font.pixelSize: Theme.fontSmall
                                text: qsTr("Tools appear as models (pick them in Default models or per scene) and the assistant can call them; every call asks for your confirmation. Server: %1").arg(provCard.modelData.url || "")
                            }
                        }
                        RowLayout {
                            visible: provCard.modelData.needsKey && provCard.modelData.kind !== "mcp"
                            Layout.fillWidth: true
                            Field {
                                id: keyField
                                Layout.fillWidth: true
                                password: true
                                placeholder: provCard.modelData.keyFromEnv ? qsTr("Set by environment variable")
                                           : provCard.modelData.hasKey ? qsTr("•••••••• (saved, type to replace)") : qsTr("Paste API key")
                                onAccepted: saveKey()
                                function saveKey() { App.setApiKey(provCard.modelData.id, text); text = "" }
                            }
                            AppButton { text: qsTr("Save"); enabled: keyField.text.length > 0; onClicked: keyField.saveKey() }
                            AppButton { visible: provCard.modelData.hasKey && !provCard.modelData.keyFromEnv; kind: "ghost"; text: qsTr("Forget"); onClicked: App.setApiKey(provCard.modelData.id, "") }
                        }

                        ColumnLayout {
                            visible: provCard.expanded
                            Layout.fillWidth: true
                            spacing: 2
                            Repeater {
                                model: provCard.modelData.models
                                delegate: RowLayout {
                                    required property var modelData
                                    Layout.fillWidth: true
                                    Text { text: modelData.name || modelData.id; color: Theme.text; font.pixelSize: Theme.fontSmall + 1; Layout.preferredWidth: 280; elide: Text.ElideRight }
                                    Text { text: modelData.id; color: Theme.textFaint; font.family: Theme.mono; font.pixelSize: Theme.fontSmall; Layout.preferredWidth: 260; elide: Text.ElideRight }
                                    Text { text: modelData.caps.map(c => Theme.capLabel(c)).join(", "); color: Theme.textDim; font.pixelSize: Theme.fontSmall; Layout.fillWidth: true; elide: Text.ElideRight }
                                    AppButton { visible: modelData.custom; compact: true; kind: "ghost"; glyph: "✕"; onClicked: App.removeCustomModel(provCard.modelData.id, modelData.id) }
                                }
                            }
                            Text { text: qsTr("Add a model id this provider offers:"); color: Theme.textDim; font.pixelSize: Theme.fontSmall; Layout.topMargin: 8 }
                            RowLayout {
                                Layout.fillWidth: true
                                Field { id: newModelId; Layout.fillWidth: true; placeholder: qsTr("model id") }
                                ComboBox {
                                    id: newModelCap
                                    model: App.capabilities.map(c => Theme.capLabel(c))
                                    Layout.preferredWidth: 220
                                }
                                SpinBox { id: newModelRefs; from: 0; to: 20; value: 4; ToolTip.visible: hovered; ToolTip.text: qsTr("Max reference images") }
                                CheckBox { id: newModelVideo; text: qsTr("takes a video") }
                                AppButton {
                                    text: qsTr("Add")
                                    enabled: newModelId.text.trim().length > 0
                                    onClicked: {
                                        const cap = App.capabilities[newModelCap.currentIndex]
                                        const caps = cap === "image" ? ["image", "imageEdit"] : [cap]
                                        if (App.addCustomModel(provCard.modelData.id, newModelId.text, caps, newModelRefs.value, newModelVideo.checked))
                                            newModelId.text = ""
                                    }
                                }
                            }
                        }
                    }
                }

                Card {
                    Layout.fillWidth: true
                    Layout.margins: Theme.pad
                    title: qsTr("Add an OpenAI-compatible provider")
                    subtitle: qsTr("For OpenAI itself, local servers (Ollama, LM Studio, vLLM) and any gateway that speaks the OpenAI REST API. Supports chat, images, voice and transcription.")
                    RowLayout {
                        Layout.fillWidth: true
                        Field { id: cpName; Layout.preferredWidth: 200; label: qsTr("Name"); placeholder: "OpenAI" }
                        Field { id: cpUrl; Layout.fillWidth: true; label: qsTr("Base URL"); placeholder: "https://api.openai.com/v1" }
                        CheckBox { id: cpKey; text: qsTr("Needs key"); checked: true; Layout.alignment: Qt.AlignBottom }
                        AppButton {
                            Layout.alignment: Qt.AlignBottom
                            kind: "primary"; text: qsTr("Add")
                            enabled: cpName.text.trim().length > 0 && cpUrl.text.trim().length > 0
                            onClicked: if (App.addCustomProvider(cpName.text, cpUrl.text, cpKey.checked)) { cpName.text = ""; cpUrl.text = "" }
                        }
                    }
                }
                Card {
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.pad
                    Layout.rightMargin: Theme.pad
                    title: qsTr("Add an MCP server")
                    subtitle: qsTr("Any generation service with a remote MCP server (Streamable HTTP). Genesis Studio signs in with OAuth when the server asks for it.")
                    RowLayout {
                        Layout.fillWidth: true
                        Field { id: mcpName; Layout.preferredWidth: 200; label: qsTr("Name") }
                        Field { id: mcpUrl; Layout.fillWidth: true; label: qsTr("Server URL"); placeholder: "https://example.com/mcp" }
                        AppButton {
                            Layout.alignment: Qt.AlignBottom
                            kind: "primary"; text: qsTr("Add")
                            enabled: mcpName.text.trim().length > 0 && mcpUrl.text.trim().length > 0
                            onClicked: if (App.addMcpServer(mcpName.text, mcpUrl.text)) { mcpName.text = ""; mcpUrl.text = "" }
                        }
                    }
                }
                AppButton { Layout.leftMargin: Theme.pad; Layout.bottomMargin: Theme.pad; text: qsTr("Refresh model lists"); onClicked: App.refreshModels() }
            }
        }

        // ================================================================ defaults
        ScrollView {
            id: defScroll
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                width: defScroll.availableWidth
                spacing: Theme.gap
                Text {
                    Layout.fillWidth: true
                    Layout.margins: Theme.pad
                    text: qsTr("The model used for each kind of task unless a scene or dialog picks another. Tick “this project only” to override just for the open project.")
                    color: Theme.textDim; wrapMode: Text.WordWrap
                }
                Repeater {
                    model: App.capabilities
                    delegate: RowLayout {
                        required property string modelData
                        Layout.fillWidth: true
                        Layout.leftMargin: Theme.pad
                        Layout.rightMargin: Theme.pad
                        Text { text: Theme.capLabel(modelData); color: Theme.text; Layout.preferredWidth: 240 }
                        ModelPicker {
                            Layout.fillWidth: true
                            capability: modelData
                            allowDefault: false
                            value: { App.providersRevision; App.revision; return App.defaultModel(modelData) }
                            onPicked: (k) => App.setDefaultModel(modelData, k, projectOnly.checked)
                        }
                        CheckBox {
                            id: projectOnly
                            enabled: App.projectOpen
                            text: qsTr("this project only")
                            checked: App.projectOpen && App.meta.defaults && !!App.meta.defaults[modelData]
                        }
                    }
                }
            }
        }

        // ================================================================ templates
        RowLayout {
            spacing: 0
            ListView {
                id: tmplList
                Layout.preferredWidth: 240
                Layout.fillHeight: true
                Layout.margins: Theme.pad
                model: App.templateNames()
                spacing: 2
                clip: true
                currentIndex: 0
                delegate: ItemDelegate {
                    required property string modelData
                    required property int index
                    width: ListView.view.width
                    highlighted: ListView.isCurrentItem
                    onClicked: tmplList.currentIndex = index
                    background: Rectangle { radius: Theme.radius; color: parent.highlighted ? Theme.accentSoft : parent.hovered ? Theme.hover : "transparent" }
                    contentItem: ColumnLayout {
                        spacing: 0
                        Text { text: modelData.replace(".tmpl", ""); color: Theme.text; font.pixelSize: Theme.fontBody }
                        Text {
                            text: { App.revision; return App.templateSource(modelData) }
                            color: Theme.textFaint
                            font.pixelSize: Theme.fontSmall
                        }
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: Theme.pad
                readonly property string name: tmplList.currentIndex >= 0 ? tmplList.model[tmplList.currentIndex] : ""
                id: tmplPane
                Text {
                    text: qsTr("Mustache-style: {{vibe}}, {{#cast}}…{{/cast}}, {{^cast}}…{{/cast}}. Variables are listed in the first comment of each template.")
                    color: Theme.textDim; font.pixelSize: Theme.fontSmall; wrapMode: Text.WordWrap; Layout.fillWidth: true
                }
                TextArea2 {
                    id: tmplText
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    monospace: true
                    minHeight: 380
                    value: { App.revision; return tmplPane.name ? App.templateText(tmplPane.name) : "" }
                }
                RowLayout {
                    AppButton { kind: "primary"; text: qsTr("Save for me"); onClicked: App.saveTemplate(tmplPane.name, tmplText.text, false) }
                    AppButton { text: qsTr("Save for this project"); enabled: App.projectOpen; onClicked: App.saveTemplate(tmplPane.name, tmplText.text, true) }
                    Item { Layout.fillWidth: true }
                    AppButton { kind: "ghost"; text: qsTr("Reset project copy"); enabled: App.projectOpen; onClicked: App.resetTemplate(tmplPane.name, true) }
                    AppButton { kind: "ghost"; text: qsTr("Reset my copy"); onClicked: App.resetTemplate(tmplPane.name, false) }
                }
            }
        }

        // ================================================================ general
        ColumnLayout {
            spacing: Theme.gap
            Card {
                Layout.fillWidth: true
                Layout.margins: Theme.pad
                title: qsTr("Scrolling")
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    Text { text: qsTr("Scroll speed"); color: Theme.text }
                    Slider {
                        id: scrollSlider
                        Layout.fillWidth: true
                        from: 0.5; to: 8; stepSize: 0.25
                        value: App.scrollSpeed
                        onMoved: App.scrollSpeed = value
                    }
                    Text { text: scrollSlider.value.toFixed(2) + "×"; color: Theme.textDim; Layout.preferredWidth: 50 }
                    AppButton { compact: true; kind: "ghost"; text: qsTr("Reset"); enabled: App.scrollSpeed !== 3; onClicked: App.scrollSpeed = 3 }
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.textFaint
                    font.pixelSize: Theme.fontSmall
                    text: qsTr("Speeds up touchpad and mouse-wheel scrolling everywhere in the app. Takes effect immediately; try scrolling this window.")
                }
            }
            Item { Layout.fillHeight: true }
        }

        // ================================================================ about
        ColumnLayout {
            spacing: Theme.gap
            Item { Layout.preferredHeight: 20 }
            Image { source: "qrc:/qt/qml/Director/resources/icons/director.svg"; sourceSize.width: 80; sourceSize.height: 80; Layout.alignment: Qt.AlignHCenter }
            Text { text: "Genesis Studio " + App.version; color: Theme.text; font.pixelSize: Theme.fontTitle; font.weight: Font.Bold; Layout.alignment: Qt.AlignHCenter }
            Text { text: qsTr("An open-source, AI-forward video editor."); color: Theme.textDim; Layout.alignment: Qt.AlignHCenter }
            Text { text: qsTr("MIT licensed · Built with Qt and FFmpeg"); color: Theme.textFaint; Layout.alignment: Qt.AlignHCenter }
            Text {
                text: App.ffmpegAvailable ? qsTr("ffmpeg: found") : qsTr("ffmpeg: not found")
                color: App.ffmpegAvailable ? Theme.success : Theme.warning
                Layout.alignment: Qt.AlignHCenter
            }
            AppButton { text: qsTr("Project page ↗"); Layout.alignment: Qt.AlignHCenter; onClicked: Qt.openUrlExternally("https://github.com/cd-4/genesis-studio") }
            Item { Layout.fillHeight: true }
        }
    }
}
