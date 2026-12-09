import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import Director
import Director.Core

ApplicationWindow {
    id: window
    width: 1440
    height: 900
    minimumWidth: 1000
    minimumHeight: 640
    visible: true
    title: App.projectOpen ? App.projectName + " — Genesis Studio" : "Genesis Studio"
    color: Theme.bg

    palette {
        window: Theme.bg
        windowText: Theme.text
        base: Theme.sunken
        alternateBase: Theme.panel
        text: Theme.text
        button: Theme.raised
        buttonText: Theme.text
        highlight: Theme.accent
        highlightedText: "#1a0e0a"
        placeholderText: Theme.textFaint
        mid: Theme.border
        dark: Theme.sunken
        light: Theme.hover
        midlight: Theme.raised
        shadow: "black"
        toolTipBase: Theme.raised
        toolTipText: Theme.text
    }

    property string section: initialView && initialView !== "" ? initialView : "vibe"
    property bool chatOpen: true
    property bool jobsOpen: false

    readonly property var sections: [
        { id: "vibe", label: qsTr("Vibe"), glyph: "◐" },
        { id: "characters", label: qsTr("Characters"), glyph: "☺" },
        { id: "locations", label: qsTr("Locations"), glyph: "⌂" },
        { id: "performances", label: qsTr("Performances"), glyph: "◉" },
        { id: "scenes", label: qsTr("Scenes"), glyph: "▣" },
        { id: "timeline", label: qsTr("Timeline"), glyph: "▤" }
    ]

    function countFor(id) {
        switch (id) {
        case "characters": return App.characters.length
        case "locations": return App.locations.length
        case "performances": return App.performances.length
        case "scenes": return App.scenes.length
        }
        return -1
    }

    function openPreferences() { prefs.open() }

    // Used by `GenesisStudio --smoke-test` to exercise views that only load on demand.
    function smokeStep(name) {
        if (name === "preview") { section = "scenes"; scenesView.previewPrompt() }
        else if (name === "graybox") {
            section = "scenes"
            const scene = App.scenes.find(s => s.slug === App.currentScene) || App.scenes[0]
            if (!scene) return
            App.currentScene = scene.slug
            const edits = scene.edits || []
            scenesView.editing = edits.length ? edits[0].id : App.createEdit(scene.slug, scene.selectedTake || "")
        }
        else if (name === "closeGraybox") scenesView.editing = ""
        else if (name === "prefs") prefs.open()
    }

    function openScene(slug) {
        section = "scenes"
        App.currentScene = slug
    }

    Shortcut { sequence: "Ctrl+,"; onActivated: prefs.open() }
    // Text fields handle their own undo while focused; these act on the project.
    Shortcut { sequences: [StandardKey.Undo]; enabled: App.projectOpen && App.canUndo; onActivated: App.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Y"]; enabled: App.projectOpen && App.canRedo; onActivated: App.redo() }
    // Projects save automatically. Ctrl+S commits the text field being edited (fields save when
    // they lose focus) and confirms.
    Shortcut {
        sequences: [StandardKey.Save]
        enabled: App.projectOpen
        onActivated: {
            window.contentItem.forceActiveFocus()
            toast.show(qsTr("All changes saved. Projects save automatically."), "success")
        }
    }
    Shortcut { sequence: "Ctrl+J"; onActivated: window.jobsOpen = !window.jobsOpen }
    Shortcut { sequence: "Ctrl+E"; enabled: App.projectOpen; onActivated: window.exportFilm() }

    // Jumps to what a job made: its take (playing), graybox edit, character or location.
    function revealJob(id) {
        const r = App.revealJob(id)
        if (!r.section) { App.toast(qsTr("That result is no longer in the project."), "warning"); return }
        window.section = r.section
        if (r.section === "characters") charactersView.selected = r.character
        else if (r.section === "locations") locationsView.selected = r.location
        else if (r.section === "scenes") scenesView.reveal(r.edit || "", !!r.take)
    }

    // The whole film: every scene's chosen cuts, trimmed, in order, as one video.
    function exportFilm() {
        if (!App.ffmpegAvailable) { App.toast(qsTr("Export needs ffmpeg."), "warning"); return }
        if (App.exporting) return
        if (!App.timeline().some(s => (s.clips || []).length > 0)) { App.toast(qsTr("Nothing to export yet: no scene has a chosen take."), "warning"); return }
        filmDialog.selectedFile = App.url(App.projectPath + "/" + (App.projectName || "film") + ".mp4")
        filmDialog.open()
    }
    FileDialog {
        id: filmDialog
        title: qsTr("Export film")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "mp4"
        nameFilters: [qsTr("MP4 video (*.mp4)")]
        currentFolder: App.url(App.projectPath)
        onAccepted: App.exportTimeline(selectedFile)
    }
    Shortcut { sequence: "Ctrl+Shift+C"; onActivated: window.chatOpen = !window.chatOpen }

    Loader {
        anchors.fill: parent
        active: !App.projectOpen
        sourceComponent: WelcomeView { onOpenPreferences: prefs.open() }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        visible: App.projectOpen

        // ------------------------------------------------------------------ sidebar
        Rectangle {
            Layout.fillHeight: true
            Layout.preferredWidth: Theme.sidebarWidth
            color: Theme.panel
            Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: Theme.border }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 12
                spacing: 4

                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 10
                    spacing: 8
                    Image { source: "qrc:/qt/qml/Director/resources/icons/director.svg"; sourceSize.width: 28; sourceSize.height: 28 }
                    ColumnLayout {
                        spacing: 0
                        Layout.fillWidth: true
                        // Click to rename the project.
                        TextField {
                            id: projectNameField
                            Layout.fillWidth: true
                            leftPadding: 4; rightPadding: 4; topPadding: 2; bottomPadding: 2
                            color: Theme.text
                            font.pixelSize: Theme.fontLarge
                            font.weight: Font.Bold
                            selectByMouse: true
                            hoverEnabled: true
                            ToolTip.visible: hovered && !activeFocus
                            ToolTip.delay: 600
                            ToolTip.text: qsTr("Click to rename the project")
                            background: Rectangle {
                                radius: Theme.radius
                                color: projectNameField.activeFocus ? Theme.sunken : projectNameField.hovered ? Theme.hover : "transparent"
                                border.width: projectNameField.activeFocus ? 1 : 0
                                border.color: Theme.accent
                            }
                            onEditingFinished: App.setProjectName(text)
                            Keys.onEscapePressed: { text = App.projectName; window.contentItem.forceActiveFocus() }
                            onAccepted: window.contentItem.forceActiveFocus()
                            Binding on text { value: App.projectName; when: !projectNameField.activeFocus; restoreMode: Binding.RestoreNone }
                        }
                        Text { text: "Genesis Studio " + App.version; color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                    }
                }

                Repeater {
                    model: window.sections
                    delegate: ItemDelegate {
                        required property var modelData
                        Layout.fillWidth: true
                        height: 38
                        highlighted: window.section === modelData.id
                        onClicked: window.section = modelData.id
                        background: Rectangle {
                            radius: Theme.radius
                            color: parent.highlighted ? Theme.accentSoft : parent.hovered ? Theme.hover : "transparent"
                        }
                        contentItem: RowLayout {
                            spacing: 10
                            Text { text: modelData.glyph; color: parent.parent.highlighted ? Theme.accent : Theme.textDim; font.pixelSize: 16; Layout.preferredWidth: 18 }
                            Text { text: modelData.label; color: Theme.text; font.pixelSize: Theme.fontBody; font.weight: parent.parent.highlighted ? Font.DemiBold : Font.Normal; Layout.fillWidth: true }
                            Text {
                                readonly property int n: window.countFor(modelData.id)
                                visible: n >= 0
                                text: n
                                color: Theme.textFaint
                                font.pixelSize: Theme.fontSmall
                            }
                        }
                    }
                }

                Item { Layout.fillHeight: true }

                ItemDelegate {
                    Layout.fillWidth: true
                    height: 36
                    onClicked: App.exporting ? App.cancelExport() : window.exportFilm()
                    background: Rectangle { radius: Theme.radius; color: parent.hovered ? Theme.hover : "transparent" }
                    ToolTip.visible: hovered
                    ToolTip.delay: 600
                    ToolTip.text: App.exporting ? qsTr("Click to cancel the export")
                                                : qsTr("One video of every scene's chosen cuts, trimmed, in order (arrange it on the Timeline)")
                    contentItem: RowLayout {
                        spacing: 10
                        Text { text: "⇪"; color: App.exporting ? Theme.accent : Theme.textDim; font.pixelSize: 16; Layout.preferredWidth: 18 }
                        Text {
                            text: App.exporting ? qsTr("Exporting %1%").arg(Math.round(App.exportProgress * 100)) : qsTr("Export film")
                            color: Theme.text; font.pixelSize: Theme.fontBody; Layout.fillWidth: true
                        }
                        Text { text: App.exporting ? qsTr("Cancel") : "Ctrl+E"; color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                    }
                }
                ItemDelegate {
                    Layout.fillWidth: true
                    height: 36
                    onClicked: window.jobsOpen = !window.jobsOpen
                    background: Rectangle { radius: Theme.radius; color: parent.hovered || window.jobsOpen ? Theme.hover : "transparent" }
                    contentItem: RowLayout {
                        spacing: 10
                        BusyIndicator { running: App.activeJobs > 0; visible: running; Layout.preferredWidth: 18; Layout.preferredHeight: 18 }
                        Text { visible: App.activeJobs === 0; text: "≡"; color: Theme.textDim; font.pixelSize: 16; Layout.preferredWidth: 18 }
                        Text { text: App.activeJobs > 0 ? qsTr("%1 generating").arg(App.activeJobs) : qsTr("Jobs"); color: Theme.text; font.pixelSize: Theme.fontBody; Layout.fillWidth: true }
                        Text { text: "Ctrl+J"; color: Theme.textFaint; font.pixelSize: Theme.fontSmall }
                    }
                }
                ItemDelegate {
                    Layout.fillWidth: true
                    height: 36
                    onClicked: window.chatOpen = !window.chatOpen
                    background: Rectangle { radius: Theme.radius; color: parent.hovered || window.chatOpen ? Theme.hover : "transparent" }
                    contentItem: RowLayout {
                        spacing: 10
                        Text { text: "✦"; color: Theme.accent; font.pixelSize: 16; Layout.preferredWidth: 18 }
                        Text { text: qsTr("Assistant"); color: Theme.text; font.pixelSize: Theme.fontBody; Layout.fillWidth: true }
                    }
                }
                ItemDelegate {
                    Layout.fillWidth: true
                    height: 36
                    onClicked: prefs.open()
                    background: Rectangle { radius: Theme.radius; color: parent.hovered ? Theme.hover : "transparent" }
                    contentItem: RowLayout {
                        spacing: 10
                        Text { text: "⚙"; color: Theme.textDim; font.pixelSize: 16; Layout.preferredWidth: 18 }
                        Text { text: qsTr("Preferences"); color: Theme.text; font.pixelSize: Theme.fontBody; Layout.fillWidth: true }
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    AppButton {
                        Layout.fillWidth: true
                        compact: true
                        glyph: "↶"
                        text: qsTr("Undo")
                        enabled: App.canUndo
                        onClicked: App.undo()
                        ToolTip.visible: hovered
                        ToolTip.text: (App.undoLabel ? qsTr("Undo %1").arg(App.undoLabel) : qsTr("Undo")) + "  (Ctrl+Z)"
                    }
                    AppButton {
                        Layout.fillWidth: true
                        compact: true
                        glyph: "↷"
                        text: qsTr("Redo")
                        enabled: App.canRedo
                        onClicked: App.redo()
                        ToolTip.visible: hovered
                        ToolTip.text: (App.redoLabel ? qsTr("Redo %1").arg(App.redoLabel) : qsTr("Redo")) + "  (Ctrl+Shift+Z)"
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 6
                    AppButton { compact: true; kind: "ghost"; text: qsTr("Show folder"); onClicked: App.revealInFileManager("") }
                    Item { Layout.fillWidth: true }
                    AppButton { compact: true; kind: "ghost"; text: qsTr("Close"); onClicked: App.activeJobs > 0 ? confirmClose.open() : App.closeProject() }
                }
            }
        }

        // Everything right of the sidebar: a slim top bar (balance meter), then the views and the assistant.
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 40
                color: Theme.bg
                visible: meter.visible
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: Theme.border }
                UsageMeter {
                    id: meter
                    anchors.right: parent.right
                    anchors.rightMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // ------------------------------------------------------------------ main area
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 0

                    Rectangle {
                        visible: !App.ffmpegAvailable
                        Layout.fillWidth: true
                        implicitHeight: 34
                        color: "#2a2414"
                        Text {
                            anchors.centerIn: parent
                            text: qsTr("ffmpeg was not found: video thumbnails, grayboxing and export are disabled. Install ffmpeg or set DIRECTOR_FFMPEG_DIR.")
                            color: Theme.warning
                            font.pixelSize: Theme.fontSmall + 1
                        }
                    }

                    StackLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        currentIndex: window.sections.findIndex(s => s.id === window.section)
                        VibeView {}
                        CharactersView { id: charactersView }
                        LocationsView { id: locationsView }
                        PerformancesView {}
                        ScenesView { id: scenesView; onOpenPreferences: prefs.open() }
                        TimelineView { onOpenScene: (slug) => window.openScene(slug) }
                    }

                    JobsPanel {
                        Layout.fillWidth: true
                        Layout.preferredHeight: window.jobsOpen ? 260 : 0
                        visible: window.jobsOpen
                        onCloseRequested: window.jobsOpen = false
                        onRevealRequested: (id) => window.revealJob(id)
                    }
                }

                ChatPanel {
                    visible: window.chatOpen
                    Layout.fillHeight: true
                    Layout.preferredWidth: window.width > 1500 ? 380 : 330
                    onCloseRequested: window.chatOpen = false
                    onOpenPreferences: prefs.open()
                }
            }
        }
    }

    Toast {
        id: toast
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 16
        z: 100
    }

    PreferencesDialog { id: prefs }

    Dialog {
        id: confirmClose
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Generations are still running")
        standardButtons: Dialog.Close | Dialog.Cancel
        Text {
            width: 380
            wrapMode: Text.WordWrap
            color: Theme.text
            text: qsTr("%n job(s) are still running. Video jobs on OpenRouter, xAI and Runway resume when you reopen the project; other jobs will be stopped and need to be run again.", "", App.activeJobs)
        }
        onRejected: {}
        onAccepted: App.closeProject()
        Component.onCompleted: standardButton(Dialog.Close).clicked.connect(() => { confirmClose.close(); App.closeProject() })
    }
}
