import QtQuick
import QtQuick.Layouts
import Director

ColumnLayout {
    id: root
    property string glyph: "✦"
    property string title: ""
    property string text: ""
    default property alias actions: actionRow.data
    spacing: 10

    Text { text: root.glyph; color: Theme.accent; font.pixelSize: 40; Layout.alignment: Qt.AlignHCenter }
    Text {
        text: root.title
        color: Theme.text
        font.pixelSize: Theme.fontLarge + 2
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        Layout.alignment: Qt.AlignHCenter
    }
    Text {
        text: root.text
        color: Theme.textDim
        font.pixelSize: Theme.fontBody
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
        Layout.maximumWidth: 460
        Layout.alignment: Qt.AlignHCenter
    }
    Row { id: actionRow; spacing: 8; Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 6 }
}
