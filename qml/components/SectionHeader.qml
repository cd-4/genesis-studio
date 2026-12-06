import QtQuick
import QtQuick.Layouts
import Director

RowLayout {
    id: root
    property string title: ""
    property string subtitle: ""
    default property alias actions: actionRow.data
    spacing: Theme.gap

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2
        Text {
            text: root.title
            color: Theme.text
            font.pixelSize: Theme.fontTitle
            font.weight: Font.Bold
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Text {
            visible: root.subtitle !== ""
            text: root.subtitle
            color: Theme.textDim
            font.pixelSize: Theme.fontBody
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }
    Row {
        id: actionRow
        spacing: 8
        Layout.alignment: Qt.AlignTop
    }
}
