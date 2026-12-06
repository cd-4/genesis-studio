import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Director
import Director.Core

// Pick a model for a capability. `value` is "provider:model"; empty = use the default.
ColumnLayout {
    id: root
    property string capability: "image"
    property var capabilities: [capability]    // models with any of these
    property string value: ""
    property string label: ""
    property bool allowDefault: true
    signal picked(string key)

    spacing: 4

    readonly property var entries: {
        App.providersRevision // re-evaluate when providers change
        const seen = {}
        const out = []
        if (allowDefault) {
            const def = App.defaultModel(capability)
            const info = def ? App.modelInfo(def) : null
            out.push({ key: "", text: qsTr("Default") + (info ? " · " + (info.name || info.id) : qsTr(" (none set)")), ready: true })
        }
        for (const cap of capabilities) {
            for (const m of App.modelsFor(cap)) {
                if (seen[m.key]) continue
                seen[m.key] = true
                out.push({ key: m.key, text: m.providerName + " · " + (m.name || m.id) + (m.ready ? "" : qsTr("  (needs key)")), ready: m.ready })
            }
        }
        if (value !== "" && !seen[value] && !(allowDefault && value === ""))
            out.push({ key: value, text: value + qsTr("  (unknown)"), ready: false })
        return out
    }

    Text {
        visible: root.label !== ""
        text: root.label
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        font.weight: Font.Medium
    }
    ComboBox {
        id: combo
        Layout.fillWidth: true
        Layout.minimumWidth: 120
        model: root.entries
        textRole: "text"
        valueRole: "key"
        currentIndex: Math.max(0, root.entries.findIndex(e => e.key === root.value))
        onActivated: (i) => root.picked(root.entries[i].key)
        font.pixelSize: Theme.fontBody
    }
}
