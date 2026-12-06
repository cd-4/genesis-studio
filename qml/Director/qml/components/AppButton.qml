import QtQuick
import Director
import QtQuick.Controls

// kind: "primary" | "secondary" | "ghost" | "danger"
Button {
    id: control
    property string kind: "secondary"
    property string glyph: ""
    property bool compact: false

    implicitHeight: compact ? 26 : 32
    leftPadding: compact ? 8 : 14
    rightPadding: compact ? 8 : 14
    font.pixelSize: compact ? Theme.fontSmall : Theme.fontBody
    hoverEnabled: true

    contentItem: Row {
        spacing: 6
        Text {
            visible: control.glyph !== ""
            text: control.glyph
            color: label.color
            font.pixelSize: control.font.pixelSize + 1
            anchors.verticalCenter: parent.verticalCenter
        }
        Text {
            id: label
            visible: control.text !== ""
            text: control.text
            font: control.font
            anchors.verticalCenter: parent.verticalCenter
            color: !control.enabled ? Theme.textFaint
                 : control.kind === "primary" ? "#1a0e0a"
                 : control.kind === "danger" ? Theme.danger
                 : Theme.text
        }
    }

    background: Rectangle {
        radius: Theme.radius
        border.width: control.kind === "ghost" ? 0 : 1
        border.color: control.kind === "primary" ? "transparent"
                    : control.kind === "danger" ? Qt.darker(Theme.danger, 1.6)
                    : Theme.border
        gradient: control.kind === "primary" && control.enabled ? primaryGradient : null
        color: control.kind === "primary" ? (control.enabled ? Theme.accent : Theme.raised)
             : control.down ? Theme.sunken
             : control.hovered ? Theme.hover
             : control.kind === "ghost" ? "transparent" : Theme.raised
        opacity: control.down ? 0.85 : 1

        Gradient {
            id: primaryGradient
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: control.hovered ? Qt.lighter(Theme.accent, 1.08) : Theme.accent }
            GradientStop { position: 1; color: control.hovered ? Qt.lighter("#f0566e", 1.08) : "#f0566e" }
        }
    }
}
