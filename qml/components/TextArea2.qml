import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Director
import Director.Core

// Multi-line text with an optional dictation button and @mention autocomplete for characters.
ColumnLayout {
    id: root
    property string label: ""
    property alias text: area.text
    // Bind model data here (not to `text`): it only updates the editor while it is not focused,
    // so background project changes never clobber what the user is typing.
    property string value: ""
    property alias placeholder: area.placeholderText
    property alias area: area
    property string dictationField: ""   // non-empty enables dictation
    property bool mentions: false        // @character autocomplete
    property int minHeight: 90
    property bool monospace: false
    signal edited(string text)

    spacing: 4

    RowLayout {
        visible: root.label !== "" || root.dictationField !== ""
        Layout.fillWidth: true
        Text {
            text: root.label
            color: Theme.textDim
            font.pixelSize: Theme.fontSmall
            font.weight: Font.Medium
            Layout.fillWidth: true
        }
        Text {
            visible: root.mentions
            text: qsTr("Type @ to reference a character")
            color: Theme.textFaint
            font.pixelSize: Theme.fontSmall
        }
        DictateButton {
            visible: root.dictationField !== ""
            field: root.dictationField
            onTranscribed: (t) => {
                area.text = area.text.length > 0 ? area.text.trimEnd() + " " + t : t
                root.edited(area.text)
            }
        }
    }

    ScrollView {
        id: scroll
        Layout.fillWidth: true
        Layout.preferredHeight: Math.max(root.minHeight, Math.min(area.implicitHeight + 4, 340))
        clip: true
        background: Rectangle {
            radius: Theme.radius
            color: Theme.sunken
            border.color: area.activeFocus ? Theme.accent : Theme.border
        }
        TextArea {
            id: area
            wrapMode: TextEdit.Wrap
            color: Theme.text
            placeholderTextColor: Theme.textFaint
            selectByMouse: true
            font.pixelSize: Theme.fontBody
            font.family: root.monospace ? Theme.mono : font.family
            background: null
            property bool dirty: false
            onTextChanged: {
                if (activeFocus) dirty = true
                if (root.mentions) mentionPopup.update()
            }
            onActiveFocusChanged: {
                if (!activeFocus && dirty) {
                    dirty = false
                    root.edited(text)
                }
            }
            Keys.onPressed: (event) => {
                if (!mentionPopup.visible) return
                if (event.key === Qt.Key_Down) { list.incrementCurrentIndex(); event.accepted = true }
                else if (event.key === Qt.Key_Up) { list.decrementCurrentIndex(); event.accepted = true }
                else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter || event.key === Qt.Key_Tab) {
                    mentionPopup.choose(list.currentIndex); event.accepted = true
                } else if (event.key === Qt.Key_Escape) { mentionPopup.close(); event.accepted = true }
            }
        }
    }

    Binding {
        target: area
        property: "text"
        value: root.value
        when: !area.activeFocus
        restoreMode: Binding.RestoreNone
    }

    Popup {
        id: mentionPopup
        property int tokenStart: -1
        property var items: []
        parent: area
        y: area.cursorRectangle.y + area.cursorRectangle.height + 4
        x: Math.min(area.cursorRectangle.x, Math.max(0, area.width - width))
        width: 280
        height: Math.min(list.contentHeight + 8, 240)
        padding: 4
        focus: false
        closePolicy: Popup.CloseOnPressOutside
        background: Rectangle { color: Theme.raised; radius: Theme.radius; border.color: Theme.borderStrong }

        function update() {
            const pos = area.cursorPosition
            const before = area.text.substring(0, pos)
            const m = before.match(/@([\w\-:]*)$/)
            if (!m) { close(); return }
            tokenStart = pos - m[0].length
            items = App.mentionSuggestions(m[1].split(":")[0])
            if (items.length === 0) { close(); return }
            list.currentIndex = 0
            open()
        }
        function choose(i) {
            if (i < 0 || i >= items.length) return
            const insert = items[i].insert + " "
            const pos = area.cursorPosition
            area.remove(tokenStart, pos)
            area.insert(tokenStart, insert)
            area.cursorPosition = tokenStart + insert.length
            close()
        }

        ListView {
            id: list
            anchors.fill: parent
            model: mentionPopup.items
            clip: true
            highlightMoveDuration: 0
            delegate: ItemDelegate {
                required property var modelData
                required property int index
                width: list.width
                height: 34
                highlighted: ListView.isCurrentItem
                background: Rectangle { color: highlighted || hovered ? Theme.hover : "transparent"; radius: 6 }
                contentItem: Row {
                    spacing: 8
                    Rectangle {
                        width: 24; height: 24; radius: 4; color: Theme.sunken
                        anchors.verticalCenter: parent.verticalCenter
                        Image { anchors.fill: parent; source: modelData.sheet; fillMode: Image.PreserveAspectCrop; sourceSize.height: 48 }
                    }
                    Text { text: modelData.label; color: Theme.text; font.pixelSize: Theme.fontBody; anchors.verticalCenter: parent.verticalCenter }
                    Text { text: modelData.insert; color: Theme.textFaint; font.pixelSize: Theme.fontSmall; anchors.verticalCenter: parent.verticalCenter }
                }
                onClicked: mentionPopup.choose(index)
            }
        }
    }
}
