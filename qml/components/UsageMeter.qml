import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Director
import Director.Core

// Credits left on the most used linked service. Hover for every linked account; click to refresh.
Rectangle {
    id: root
    readonly property var all: App.balances
    // The most used service that reports a balance (App.balances is sorted most used first).
    readonly property var main: {
        for (const b of all) if (b.supported) return b
        return null
    }
    readonly property bool busy: all.some(b => b.loading)

    visible: all.length > 0
    implicitWidth: row.implicitWidth + 20
    implicitHeight: 28
    radius: 14
    color: hover.hovered ? Theme.hover : Theme.raised
    border.width: 1
    border.color: main && main.low ? Theme.warning : Theme.border

    HoverHandler { id: hover }
    TapHandler { onTapped: App.refreshBalances() }

    function line(b) {
        if (b.text) return b.text
        if (!b.supported) return qsTr("not reported")
        if (b.loading) return qsTr("checking…")
        return b.error ? qsTr("unavailable") : "—"
    }

    RowLayout {
        id: row
        anchors.centerIn: parent
        spacing: 6
        Rectangle {
            Layout.preferredWidth: 8; Layout.preferredHeight: 8; radius: 4
            color: !root.main || !root.main.text ? Theme.textFaint : root.main.low ? Theme.warning : Theme.success
            SequentialAnimation on opacity {
                running: root.busy
                loops: Animation.Infinite
                alwaysRunToEnd: true
                NumberAnimation { to: 0.3; duration: 500 }
                NumberAnimation { to: 1; duration: 500 }
            }
        }
        Text {
            text: root.main ? root.main.name : (root.all.length ? root.all[0].name : "")
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
        }
        Text {
            text: root.main ? root.line(root.main) : qsTr("balance not reported")
            color: root.main && root.main.low ? Theme.warning : Theme.text
            font.pixelSize: Theme.fontSmall
            font.weight: Font.DemiBold
        }
    }

    Popup {
        id: details
        visible: hover.hovered && root.visible
        y: root.height + 6
        x: root.width - width
        width: 320
        padding: 12
        closePolicy: Popup.NoAutoClose
        background: Rectangle { color: Theme.panel; radius: Theme.radius; border.color: Theme.border }
        contentItem: ColumnLayout {
            spacing: 8
            Text { text: qsTr("Linked accounts"); color: Theme.text; font.pixelSize: Theme.fontBody; font.weight: Font.DemiBold }
            Repeater {
                model: root.all
                delegate: ColumnLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 1
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: modelData.name; color: Theme.text; font.pixelSize: Theme.fontSmall + 1; Layout.fillWidth: true; elide: Text.ElideRight }
                        Text {
                            text: root.line(modelData)
                            color: modelData.low ? Theme.warning : modelData.text ? Theme.text : Theme.textFaint
                            font.pixelSize: Theme.fontSmall + 1
                            font.weight: modelData.text ? Font.DemiBold : Font.Normal
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: text !== ""
                        wrapMode: Text.WordWrap
                        color: modelData.error && !modelData.text ? Theme.danger : Theme.textFaint
                        font.pixelSize: Theme.fontSmall
                        text: !modelData.supported ? qsTr("This service does not report a balance to its API key. Check it on the service's website.")
                            : modelData.error && !modelData.text ? modelData.error
                            : (modelData.detail || "")
                    }
                }
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.textFaint
                font.pixelSize: Theme.fontSmall
                text: qsTr("Most used first. Refreshes every 10 minutes and after each job; click to refresh now.")
            }
        }
    }
}
