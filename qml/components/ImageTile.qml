import QtQuick
import QtQuick.Controls
import Director

// A clickable image thumbnail with an optional badge and hover actions.
Rectangle {
    id: root
    property string source: ""
    property string badge: ""
    property bool selected: false
    property bool showDelete: true
    property bool showSelect: false
    property string selectText: qsTr("Use")
    property int fill: Image.PreserveAspectFit
    signal clicked()
    signal deleteRequested()
    signal selectRequested()

    width: 180
    height: 104
    radius: Theme.radius
    color: Theme.sunken
    border.width: selected ? 2 : 1
    border.color: selected ? Theme.accent : Theme.border
    clip: true

    Image {
        id: img
        anchors.fill: parent
        anchors.margins: 2
        source: root.source
        fillMode: root.fill
        asynchronous: true
        sourceSize.width: 640
        cache: false
    }
    Text {
        anchors.centerIn: parent
        visible: img.status !== Image.Ready
        text: img.status === Image.Loading ? qsTr("Loading…") : qsTr("No image")
        color: Theme.textFaint
        font.pixelSize: Theme.fontSmall
    }
    Rectangle {
        visible: root.badge !== ""
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: 6
        radius: 4
        color: "#cc000000"
        width: badgeText.implicitWidth + 10
        height: badgeText.implicitHeight + 4
        Text { id: badgeText; anchors.centerIn: parent; text: root.badge; color: "white"; font.pixelSize: Theme.fontSmall; font.weight: Font.DemiBold }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }
    Row {
        visible: mouse.containsMouse || delBtn.hovered || useBtn.hovered
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 6
        spacing: 4
        AppButton { id: useBtn; visible: root.showSelect && !root.selected; compact: true; kind: "primary"; text: root.selectText; onClicked: root.selectRequested() }
        AppButton { id: delBtn; visible: root.showDelete; compact: true; kind: "danger"; glyph: "✕"; onClicked: root.deleteRequested() }
    }
}
