import QtQuick
import QtQuick.Controls
import Director
import Director.Core

// Records from the microphone and transcribes into the field identified by `field`.
AppButton {
    id: root
    property string field: ""
    signal transcribed(string text)

    readonly property bool active: App.dictating && App.dictationField === field
    kind: active ? "danger" : "ghost"
    compact: true
    glyph: active ? "■" : "🎙"
    text: active ? qsTr("Stop") : ""
    ToolTip.visible: hovered
    ToolTip.text: active ? qsTr("Stop and transcribe") : qsTr("Dictate (speech to text)")

    onClicked: active ? App.stopDictation() : App.startDictation(field)

    Connections {
        target: App
        function onTranscriptionReady(f, text) {
            if (f === root.field && text.length > 0)
                root.transcribed(text)
        }
    }
}
