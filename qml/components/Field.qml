import QtQuick
import Director
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    property string label: ""
    property alias text: input.text
    property string value: "" // model binding; applied only while not focused
    // Set once `value` is assigned, i.e. the field mirrors model data.
    property bool tracksValue: false
    onValueChanged: { tracksValue = true; sync() }
    // Shows the model value unless the user has uncommitted typing here.
    function sync() {
        if ((tracksValue || key !== undefined) && !dirty && input.text !== value) input.text = value
    }
    onDirtyChanged: sync()
    Component.onCompleted: sync()
    // Identity of the record this field shows (e.g. a scene slug). When it changes, an edit in
    // progress is committed to the record it was typed for (passed as edited's second argument)
    // and the field then shows the new record's value.
    property var key: undefined
    property var editKey: undefined
    property bool dirty: false
    onKeyChanged: { if (dirty) commit(); sync() }
    property alias placeholder: input.placeholderText
    property alias input: input
    property bool password: false
    signal edited(string text, var key)
    signal accepted(string text)

    spacing: 4

    function commit() {
        const wasDirty = dirty
        const k = wasDirty ? editKey : key
        const t = input.text
        const changed = t !== value || (wasDirty && k !== key)
        if (changed) edited(t, k)
        dirty = false // after emitting: clearing it re-syncs the text from the model
    }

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
        onTextEdited: {
            if (!root.dirty) root.editKey = root.key
            root.dirty = true
        }
        onEditingFinished: root.commit()
        onAccepted: root.accepted(text)
    }

}
