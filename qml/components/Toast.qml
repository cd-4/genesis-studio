import QtQuick
import QtQuick.Layouts
import Director
import Director.Core

// Stack of transient notifications fed by App.toast().
Item {
    id: root
    width: 380
    height: column.implicitHeight

    ListModel { id: toasts }

    Connections {
        target: App
        function onToast(message, kind) { root.show(message, kind) }
    }
    function show(message, kind) {
        toasts.append({ message: message, kind: kind, stamp: Date.now() })
        if (toasts.count > 5) toasts.remove(0)
    }
    Timer {
        interval: 1000; repeat: true; running: toasts.count > 0
        onTriggered: {
            const now = Date.now()
            for (let i = toasts.count - 1; i >= 0; --i) {
                const t = toasts.get(i)
                if (now - t.stamp > (t.kind === "error" ? 9000 : 4500)) toasts.remove(i)
            }
        }
    }

    ColumnLayout {
        id: column
        width: parent.width
        spacing: 6
        Repeater {
            model: toasts
            delegate: Rectangle {
                required property string message
                required property string kind
                required property int index
                Layout.fillWidth: true
                implicitHeight: txt.implicitHeight + 18
                radius: Theme.radius
                color: Theme.raised
                border.color: kind === "error" ? Theme.danger : kind === "success" ? Theme.success : kind === "warning" ? Theme.warning : Theme.borderStrong
                Rectangle { width: 4; radius: 2; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.margins: 6; color: parent.border.color }
                Text {
                    id: txt
                    anchors.fill: parent
                    anchors.leftMargin: 18; anchors.rightMargin: 10; anchors.topMargin: 9
                    text: message
                    color: Theme.text
                    wrapMode: Text.WordWrap
                    font.pixelSize: Theme.fontBody
                }
                MouseArea { anchors.fill: parent; onClicked: toasts.remove(index) }
            }
        }
    }
}
