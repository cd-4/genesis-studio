import QtQuick
import QtQuick.Layouts
import Director

ColumnLayout {
    id: root
    property var warnings: []
    visible: warnings && warnings.length > 0
    spacing: 4

    Repeater {
        model: root.warnings
        delegate: Rectangle {
            required property string modelData
            Layout.fillWidth: true
            implicitHeight: t.implicitHeight + 12
            radius: 6
            color: "#2a2414"
            border.color: "#5a4a20"
            Text {
                id: t
                anchors.fill: parent
                anchors.margins: 6
                text: "⚠  " + modelData
                color: Theme.warning
                wrapMode: Text.WordWrap
                font.pixelSize: Theme.fontSmall + 1
            }
        }
    }
}
