import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Director
import Director.Core

// Clip length from 1 s to the model's longest. Models that only make certain lengths round
// the request up to the next one they support, and the slider says so.
ColumnLayout {
    id: root
    property string label: qsTr("Duration")
    property string model: ""   // model key
    property int value: 8
    signal moved(int seconds)   // once, when the user lets go

    readonly property var info: { App.providersRevision; return App.modelInfo(model) }
    readonly property int maxSeconds: { App.providersRevision; return App.maxDuration(model) }
    readonly property int shown: Math.round(slider.value)
    readonly property int actual: { App.providersRevision; return App.fitDuration(model, shown) }

    spacing: 4

    RowLayout {
        Layout.fillWidth: true
        Text { text: root.label; color: Theme.textDim; font.pixelSize: Theme.fontSmall; Layout.fillWidth: true }
        Text { text: qsTr("%1 s").arg(root.shown); color: Theme.text; font.pixelSize: Theme.fontSmall; font.weight: Font.DemiBold }
    }
    Slider {
        id: slider
        Layout.preferredWidth: 200
        Layout.fillWidth: true
        from: 1
        to: Math.max(2, root.maxSeconds)
        stepSize: 1
        snapMode: Slider.SnapAlways
        value: Math.min(root.value, to)
        onPressedChanged: if (!pressed) root.commit()
        onMoved: if (!pressed) root.commit() // keyboard
    }
    Text {
        visible: root.actual !== root.shown
        Layout.fillWidth: true
        Layout.maximumWidth: slider.width
        wrapMode: Text.WordWrap
        color: Theme.textFaint
        font.pixelSize: Theme.fontSmall
        text: qsTr("%1 makes %2 s clips: you get %3 s. Trim the take with Set in/out.")
              .arg(root.info.name || root.info.id || qsTr("This model"))
              .arg((root.info.durations || []).join(", "))
              .arg(root.actual)
    }

    function commit() {
        const s = Math.round(slider.value)
        if (s !== value) moved(s)
    }
}
