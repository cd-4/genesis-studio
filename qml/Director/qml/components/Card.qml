import QtQuick
import Director
import QtQuick.Layouts

Rectangle {
    id: card
    default property alias content: column.data
    property alias spacing: column.spacing
    property int padding: Theme.pad
    property string title: ""
    property string subtitle: ""

    color: Theme.panel
    radius: Theme.radiusLarge
    border.color: Theme.border
    implicitHeight: column.implicitHeight + padding * 2
    implicitWidth: column.implicitWidth + padding * 2

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: card.padding
        spacing: Theme.gap

        Text {
            visible: card.title !== ""
            text: card.title
            color: Theme.text
            font.pixelSize: Theme.fontLarge
            font.weight: Font.DemiBold
            Layout.fillWidth: true
        }
        Text {
            visible: card.subtitle !== ""
            text: card.subtitle
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall + 1
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }
    }
}
