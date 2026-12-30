import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import "ui"

ApplicationWindow {
    id: win
    width: 1160; height: 720
    minimumWidth: 760; minimumHeight: 500
    title: qsTr("Configure Scapes") + (dirty ? " *" : "")
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    font.family: "monospace"
    font.pixelSize: theme.textSize
    color: theme.background
    readonly property var style: theme.style
    readonly property color rule: Qt.alpha(theme.foreground, .18)
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property var numberLocale: Qt.locale(typeof translator === "undefined" ? "" : translator.language)
    property var options: backend.options
    property var panels: backend.panels
    readonly property var panel: panels[stage.selected] || {}
    readonly property string unit: panel.unit || "px"
    readonly property alias camera: navigation
    readonly property var sceneControls: controls.item
    readonly property var description: backend.catalog[options.scene]
    readonly property rect canvas: stage.canvas
    property string message
    property bool error: false
    readonly property bool typing: activeFocusItem instanceof TextInput
    readonly property bool modalOpen: help.visible || confirm.visible
    readonly property string snapshot: JSON.stringify([options, panels])
    property string saved
    readonly property bool dirty: saved !== "" && saved !== snapshot
    property var previous: []
    property var following: []
    property string group
    Component.onCompleted: saved = snapshot

    // Coalesce consecutive movements of the same slider or panel.
    Timer { id: batch; interval: 400; onTriggered: win.group = "" }
    function record(key) {
        message = ""
        if (!key || key !== group)
            previous = previous.slice(-79).concat(snapshot)
        group = key
        batch.restart()
        following = []
    }
    function restore(state) {
        group = ""
        message = ""
        const data = JSON.parse(state)
        const phaseChanged = options.phase !== data[0].phase
        options = data[0]
        panels = data[1]
        if (description.still && tabs.currentIndex === 2) tabs.currentIndex = 0
        backend.setTiming(options.duration, options.fps)
        if (phaseChanged) backend.seek(options.phase)
    }
    function undo() {
        if (!previous.length) return
        following = following.concat(snapshot)
        const state = previous[previous.length-1]
        previous = previous.slice(0,-1)
        restore(state)
    }
    function redo() {
        if (!following.length) return
        previous = previous.concat(snapshot)
        const state = following[following.length-1]
        following = following.slice(0,-1)
        restore(state)
    }
    function change(fields, gesture) {
        const keys = Object.keys(fields)
        if (keys.every(k => fields[k] === options[k])) return
        record(gesture || (keys.length === 1 && keys[0] !== "scene" ? keys[0] : ""))
        options = Object.assign({}, options, fields)
    }
    function editPanel(fields) {
        if (Object.keys(fields).every(k => panel[k] === fields[k])) return
        record(panel.name + "/" + Object.keys(fields).join())
        const list = panels.slice()
        list[stage.selected] = Object.assign({}, panel, fields)
        panels = list
    }
    function reset(list) {
        record("")
        stage.selected = 0
        panels = list
    }
    function targetFps(rate) {
        if (rate === options.fps) return
        change({fps: rate})
        backend.setTiming(options.duration, rate)
    }
    function save() {
        if (targetRate.activeFocus && !targetRate.validRate) {
            targetRate.selectAll()
            error = true
            message = qsTr("Enter a whole number from 1 to 60 FPS.")
            return false
        }
        toolbar.forceActiveFocus()
        group = ""
        const problem = win.sceneControls?.validate?.() || backend.save(options, panels)
        error = Boolean(problem)
        message = problem || qsTr("Settings saved.")
        if (!problem) saved = snapshot
        return !problem
    }
    Connections {
        target: backend
        function onDisplaysChanged() {
            const wasDirty = win.dirty
            stage.selected = 0
            win.panels = backend.panels
            win.previous = []
            win.following = []
            if (!wasDirty) win.saved = win.snapshot
        }
    }

    onClosing: event => {
        if (typing) toolbar.forceActiveFocus()
        if (dirty) {
            event.accepted = false
            confirm.open()
        }
    }
    Shortcut { sequence: "Ctrl+S"; enabled: !win.modalOpen; onActivated: win.save() }
    Shortcut { sequence: "Ctrl+Z"; enabled: !win.modalOpen && !win.typing; onActivated: win.undo() }
    Shortcut { sequence: "Ctrl+Shift+Z"; enabled: !win.modalOpen && !win.typing; onActivated: win.redo() }
    Shortcut { sequences: ["Ctrl+Q","Ctrl+W"]; enabled: !win.modalOpen; onActivated: win.close() }
    Shortcut { sequence: "F1"; enabled: !confirm.visible; onActivated: help.visible ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+1"; enabled: !win.modalOpen; onActivated: tabs.currentIndex = 0 }
    Shortcut { sequence: "Ctrl+2"; enabled: !win.modalOpen; onActivated: tabs.currentIndex = 1 }
    Shortcut { sequence: "Ctrl+3"; enabled: !win.modalOpen && !win.description.still; onActivated: tabs.currentIndex = 2 }
    Shortcut { sequence: "Ctrl+Space"; enabled: !win.modalOpen && !win.description.still; onActivated: backend.togglePause() }

    component Sheet: Popup {
        Overlay.modal: Rectangle { color: Qt.alpha(theme.background, .72) }
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: win.style.panel
        background: Rectangle {
            color: theme.style.popup
            border.color: theme.style.popupBorder
            border.width: theme.style.popupWidth
            radius: theme.radius
        }
        Material.foreground: theme.style.popupText
        contentItem.LayoutMirroring.enabled: win.rtl
        contentItem.LayoutMirroring.childrenInherit: true
    }
    Sheet {
        id: confirm
        objectName: "confirm"
        ColumnLayout {
            spacing: win.style.section
            Label { text: qsTr("Save changes before closing?"); font.bold: true }
            RowLayout {
                spacing: win.style.gap
                ActionButton { text: qsTr("Cancel"); onClicked: confirm.close() }
                ActionButton { text: qsTr("Discard"); onClicked: { win.saved = win.snapshot; win.close() } }
                ActionButton { text: qsTr("Save"); highlighted: true; onClicked: { confirm.close(); if (win.save()) win.close() } }
            }
        }
    }
    Sheet {
        id: help
        objectName: "help"
        ColumnLayout {
            spacing: win.style.gap
            Label { text: qsTr("Keyboard shortcuts"); font.bold: true; font.pixelSize: win.style.heading }
            Repeater {
                model: [["Ctrl+1 / 2 / 3", qsTr("Scene, displays, playback")],
                        ["Ctrl+Space", qsTr("Pause or resume")],
                        ["Ctrl+Z", qsTr("Undo")], ["Ctrl+Shift+Z", qsTr("Redo")],
                        ["Ctrl+S", qsTr("Save")], ["Ctrl+W / Q", qsTr("Close")],
                        ["F1", qsTr("Show or hide the shortcuts")]].concat(win.description.camera ?
                               [["H", qsTr("Horizon")], ["R", qsTr("Reset view")]] : [])
                delegate: RowLayout {
                    required property var modelData
                    Label { text: modelData[0]; Layout.preferredWidth: theme.textSize*11; font.bold: true }
                    Label { text: modelData[1] }
                }
            }
            ActionButton { Layout.alignment: Qt.AlignRight; text: qsTr("Close"); onClicked: help.close() }
        }
    }

    component Dimension: ColumnLayout {
        id: dimension
        required property string key
        required property string caption
        Layout.fillWidth: true
        Layout.preferredWidth: 120
        Label { text: dimension.caption }
        Field {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Accessible.name: dimension.caption
            text: String(win.panel[dimension.key])
            validator: IntValidator {
                bottom: dimension.key === "x" || dimension.key === "y" ? -100000 : 1
                top: 100000
                locale: "C"
            }
            onEditingFinished: if (acceptableInput) win.editPanel({[dimension.key]: Number(text)})
            onActiveFocusChanged: if (!activeFocus && !acceptableInput) text = Qt.binding(() => String(win.panel[dimension.key]))
        }
    }
    component Heading: Label {
        font.bold: true
        font.pixelSize: win.style.heading
        Layout.fillWidth: true
        wrapMode: Text.Wrap
    }
    component Line: Rectangle { color: win.rule; implicitHeight: 1; Layout.fillWidth: true }

    ColumnLayout {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rtl
        LayoutMirroring.childrenInherit: true
        spacing: 0
        RowLayout {
            id: toolbar
            Layout.fillWidth: true
            Layout.leftMargin: win.style.panel
            Layout.rightMargin: win.style.panel
            Layout.topMargin: win.style.section
            Layout.bottomMargin: win.style.section
            spacing: win.style.gap
            Label { text: qsTr("Scapes"); font.pixelSize: win.style.heading; font.bold: true; Layout.rightMargin: win.style.gap }
            Picker {
                objectName: "picker"
                Layout.preferredWidth: Math.max(152, theme.textSize * 13)
                Accessible.name: qsTr("Scene")
                readonly property var ids: Object.keys(backend.catalog)
                model: ids.map(id => backend.catalog[id].name)
                currentIndex: ids.indexOf(win.options.scene)
                onActivated: i => { win.change({scene: ids[i]}); tabs.currentIndex = 0 }
            }
            ActionButton { visible: !win.description.still; text: backend.paused ? qsTr("Resume") : qsTr("Pause"); onClicked: backend.togglePause() }
            Item { Layout.fillWidth: true }
            ActionButton { visible: win.width > 54*theme.textSize; flat: true; text: qsTr("Undo"); enabled: win.previous.length > 0; onClicked: win.undo() }
            ActionButton { visible: win.width > 54*theme.textSize; flat: true; text: qsTr("Redo"); enabled: win.following.length > 0; onClicked: win.redo() }
            ActionButton {
                objectName: "save"
                text: qsTr("Save")
                highlighted: true
                Layout.preferredWidth: Math.max(84, implicitWidth)
                onClicked: win.save()
            }
        }
        Line {}
        RowLayout {
            spacing: 0
            Layout.fillHeight: true
            Layout.fillWidth: true
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: Qt.tint(theme.background, theme.style.normal)
                PanelCanvas {
                    id: stage
                    objectName: "stage"
                    anchors.fill: parent
                    LayoutMirroring.enabled: false
                    LayoutMirroring.childrenInherit: true
                    panels: win.panels
                    accent: theme.accent
                    maskColor: parent.color
                    arranging: tabs.currentIndex === 1
                    reveal: gaps.checked
                    onMoved: (index, left, top) => win.editPanel({x:left, y:top})
                    onPanned: (dx, dy) => win.sceneControls?.pan?.(dx,dy)
                    onZoomed: factor => win.sceneControls?.zoom?.(factor)
                    content: Scene {
                        anchors.fill: parent
                        panels: win.panels
                        options: win.options
                        canvas: stage.canvas
                        panel: stage.canvas
                    }
                }
                CelestialCamera {
                    id: navigation
                    composition: stage.composition
                    opts: win.options
                    description: win.description
                    interactive: !stage.arranging && !win.modalOpen && !win.typing
                    onEdited: (fields,gesture) => win.change(fields,gesture)
                }
                RowLayout {
                    anchors { top: parent.top; left: parent.left; right: parent.right; leftMargin: win.style.panel; rightMargin: win.style.panel }
                    height: win.style.height + win.style.gap
                    Label { text: win.canvas.width + " × " + win.canvas.height + " " + win.unit; color: Qt.alpha(theme.foreground,.76) }
                    Item { Layout.fillWidth: true }
                    CheckBox {
                        id: gaps
                        visible: win.panels.length > 1
                        text: qsTr("Reveal gaps")
                        font.pixelSize: theme.textSize
                        Material.roundedScale: theme.radius
                    }
                }
            }
            Rectangle { color: win.rule; implicitWidth: 1; Layout.fillHeight: true }
            ColumnLayout {
                Layout.preferredWidth: Math.min(win.width*.46, Math.max(328, theme.textSize*27))
                Layout.maximumWidth: Layout.preferredWidth
                Layout.fillHeight: true
                spacing: 0
                TabBar {
                    id: tabs
                    objectName: "tabs"
                    Layout.fillWidth: true
                    spacing: 0
                    background: Rectangle { color: theme.background }
                    Repeater {
                        model: [qsTr("Scene"), qsTr("Displays"), qsTr("Playback")]
                        delegate: TabButton {
                            id: tab
                            required property int index
                            required property string modelData
                            text: modelData
                            enabled: index !== 2 || !win.description.still
                            implicitHeight: win.style.height + win.style.section
                            topInset: 0; bottomInset: 0
                            background: Chrome {
                                control: tab
                                selected: tab.checked
                                subtle: true
                                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 2; visible: tab.checked; color: theme.accent }
                            }
                            contentItem: Label {
                                text: tab.text
                                font.pixelSize: theme.textSize
                                font.bold: tab.checked
                                opacity: tab.enabled ? 1 : .4
                                verticalAlignment: Text.AlignVCenter
                                horizontalAlignment: Text.AlignHCenter
                            }
                        }
                    }
                    onCurrentIndexChanged: {
                        if (scroll?.contentItem instanceof Flickable)
                            (scroll.contentItem as Flickable).contentY = 0
                    }
                }
                Line {}
                ScrollView {
                    id: scroll
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    padding: win.style.panel
                    contentWidth: availableWidth
                    clip: true
                    ColumnLayout {
                        width: scroll.availableWidth
                        spacing: win.style.section
                        Loader {
                            id: controls
                            property var editor: win
                            visible: tabs.currentIndex === 0
                            Layout.fillWidth: true
                            source: win.description.url + "Controls.qml"
                        }
                        ColumnLayout {
                            visible: tabs.currentIndex === 1
                            Layout.fillWidth: true
                            spacing: win.style.gap
                            Picker {
                                Layout.fillWidth: true
                                model: win.panels.map((p,i) => p.name || qsTr("Display %1").arg(i+1))
                                currentIndex: stage.selected
                                onActivated: index => stage.selected = index
                            }
                            Note { text: qsTr("Visible area and position (%1)").arg(win.unit) }
                            RowLayout {
                                Dimension { key: "width"; caption: qsTr("Width") }
                                Dimension { key: "height"; caption: qsTr("Height") }
                            }
                            RowLayout {
                                Dimension { key: "x"; caption: qsTr("Left") }
                                Dimension { key: "y"; caption: qsTr("Top") }
                            }
                            ActionButton {
                                text: qsTr("Rotate 90°")
                                Layout.fillWidth: true
                                onClicked: win.editPanel({width: win.panel.height, height: win.panel.width, rotation: (win.panel.rotation+90)%360})
                            }
                            Line { Layout.topMargin: win.style.gap; Layout.bottomMargin: win.style.gap }
                            Heading { text: qsTr("Physical spacing") }
                            Note { text: qsTr("Measure between the lit edges, including both bezels. Refine the estimated sizes in millimetres.") }
                            RowLayout {
                                Label { text: qsTr("Gap (mm)") }
                                Field {
                                    id: gap
                                    Layout.fillWidth: true
                                    text: "25"
                                    validator: IntValidator { bottom: 0; top: 9999; locale: "C" }
                                }
                            }
                            ActionButton { Layout.fillWidth: true; enabled: gap.acceptableInput; text: qsTr("Build measured row"); onClicked: win.reset(backend.measuredRow(Number(gap.text))) }
                            ActionButton { Layout.fillWidth: true; flat: true; text: qsTr("Use detected layout"); onClicked: win.reset(backend.detected) }
                        }
                        ColumnLayout {
                            visible: tabs.currentIndex === 2
                            Layout.fillWidth: true
                            spacing: win.style.gap
                            Label { text: qsTr("Cycle length (seconds)") }
                            Field {
                                Layout.fillWidth: true
                                text: String(win.options.duration)
                                onEditingFinished: {
                                    const seconds = Number(text)
                                    if (seconds >= 1 && seconds <= 31536000) {
                                        win.change({duration: seconds})
                                        backend.setTiming(seconds, win.options.fps)
                                    } else text = Qt.binding(() => String(win.options.duration))
                                }
                            }
                            RowLayout {
                                Layout.topMargin: win.style.gap
                                Label {
                                    id: fpsLabel
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    text: qsTr("Target frame rate (FPS)")
                                }
                                Field {
                                    id: targetRate
                                    objectName: "targetFps"
                                    readonly property bool validRate: /^([1-9]|[1-5][0-9]|60)$/.test(text)
                                    Layout.preferredWidth: theme.textSize * 5
                                    Accessible.name: fpsLabel.text
                                    horizontalAlignment: Text.AlignHCenter
                                    text: String(win.options.fps)
                                    onEditingFinished: {
                                        if (validRate) {
                                            win.targetFps(Number(text))
                                        } else {
                                            win.error = true
                                            win.message = qsTr("Enter a whole number from 1 to 60 FPS.")
                                        }
                                        text = Qt.binding(() => String(win.options.fps))
                                    }
                                }
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: win.style.gap
                                Repeater {
                                    model: [12, 24, 30, 60]
                                    delegate: ActionButton {
                                        required property int modelData
                                        Layout.fillWidth: true
                                        objectName: "fps" + modelData
                                        text: String(modelData)
                                        highlighted: win.options.fps === modelData
                                        onClicked: win.targetFps(modelData)
                                    }
                                }
                            }
                            Note { text: qsTr("Choose 1–60 FPS. Lower rates save power. The display and GPU can limit the actual rate.") }
                            Label { text: qsTr("Render resolution per display"); Layout.topMargin: win.style.gap }
                            Field {
                                Layout.fillWidth: true
                                text: win.options.resolution
                                onTextEdited: win.change({resolution: text})
                            }
                            Note { text: qsTr("Use native or a size such as 1920x1080.") }
                        }
                    }
                }
            }
        }
        Line {}
        RowLayout {
            Layout.leftMargin: win.style.panel
            Layout.rightMargin: win.style.panel
            Layout.topMargin: win.style.gap
            Layout.bottomMargin: win.style.gap
            Note {
                color: win.message && win.error ? theme.colors.red : theme.foreground
                text: win.message || (stage.arranging ? qsTr("Drag displays to match their physical positions.") : win.description.hint)
            }
            ActionButton { flat: true; text: qsTr("Shortcuts  F1"); onClicked: help.open() }
        }
    }
}
