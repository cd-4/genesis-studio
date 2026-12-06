import QtQuick
import Director
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    property string label: ""
    property alias text: input.text
    property string value: "" // model binding; applied only while not focused
    property alias placeholder: input.placeholderText
    property alias input: input
    property bool password: false
    signal edited(string text)
    signal accepted(string text)

    spacing: 4

    Text {
        visible: root.label !== ""
        text: root.label
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall
        font.weight: Font.Medium
    }
    TextField {
        id: input
        Layout.fillWidth: true
        color: Theme.text
        placeholderTextColor: Theme.textFaint
        selectByMouse: true
        echoMode: root.password ? TextInput.Password : TextInput.Normal
        font.pixelSize: Theme.fontBody
        background: Rectangle {
            radius: Theme.radius
            color: Theme.sunken
            border.color: input.activeFocus ? Theme.accent : Theme.border
        }
        onEditingFinished: if (text !== root.value) root.edited(text)
        onAccepted: root.accepted(text)
    }

    Binding {
        target: input
        property: "text"
        value: root.value
        when: !input.activeFocus
        restoreMode: Binding.RestoreNone
    }
}
