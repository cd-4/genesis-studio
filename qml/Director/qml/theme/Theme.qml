pragma Singleton
import QtQuick

QtObject {
    // Surfaces
    readonly property color bg: "#111116"
    readonly property color panel: "#17171e"
    readonly property color raised: "#1f1f28"
    readonly property color sunken: "#0c0c10"
    readonly property color hover: "#262632"
    readonly property color border: "#2c2c38"
    readonly property color borderStrong: "#3b3b4a"

    // Text
    readonly property color text: "#ececf1"
    readonly property color textDim: "#a3a3b2"
    readonly property color textFaint: "#6f6f80"

    // Accents
    readonly property color accent: "#ff7a59"
    readonly property color accent2: "#c2338a"
    readonly property color accentSoft: "#3a2420"
    readonly property color success: "#4cc38a"
    readonly property color warning: "#f0b54a"
    readonly property color danger: "#ef5b5b"
    readonly property color info: "#6aa7ff"
    readonly property color gray: "#808080" // graybox fill

    // Metrics
    readonly property int radius: 8
    readonly property int radiusLarge: 12
    readonly property int pad: 16
    readonly property int gap: 10
    readonly property int sidebarWidth: 220

    readonly property int fontSmall: 11
    readonly property int fontBody: 13
    readonly property int fontLarge: 16
    readonly property int fontTitle: 22
    readonly property string mono: Qt.platform.os === "windows" ? "Consolas" : (Qt.platform.os === "osx" ? "Menlo" : "monospace")

    function capLabel(cap) {
        switch (cap) {
        case "chat": return qsTr("Chat")
        case "image": return qsTr("Image")
        case "imageEdit": return qsTr("Image edit")
        case "video": return qsTr("Video")
        case "videoEdit": return qsTr("Video edit")
        case "motionRef": return qsTr("Performance (motion reference)")
        case "voice": return qsTr("Voice")
        case "stt": return qsTr("Dictation (speech to text)")
        }
        return cap
    }

    function statusColor(status) {
        switch (status) {
        case "succeeded": return success
        case "failed": return danger
        case "canceled": return textFaint
        case "running": return info
        }
        return textDim
    }

    function formatTime(seconds) {
        if (!isFinite(seconds) || seconds < 0) seconds = 0
        const m = Math.floor(seconds / 60)
        const s = seconds - m * 60
        return m + ":" + (s < 10 ? "0" : "") + s.toFixed(1)
    }
}
