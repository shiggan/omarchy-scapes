import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1190; height: 740
    minimumWidth: 800; minimumHeight: 540
    title: qsTr("Configure Moonscape")
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    color: theme.background

    property var options: backend.options
    property var panels: backend.panels
    readonly property var panel: panels[stage.selected] || {}
    readonly property string unit: panel.unit || "px"
    property string message
    function change(fields) {
        message = ""
        options = Object.assign({}, options, fields)
    }
    function editPanel(fields) {
        message = ""
        const list = panels.slice()
        list[stage.selected] = Object.assign({}, panel, fields)
        panels = list
    }
    function reset(list) {
        message = ""
        stage.selected = 0
        panels = list
    }
    function zoom(factor) {
        change({diameter: Math.max(.05, Math.min(32, options.diameter*factor))})
    }
    Connections {
        target: backend
        function onDisplaysChanged() { win.reset(backend.panels) }
    }

    component Adjust: ColumnLayout {
        id: adjust
        required property string caption
        required property string key
        required property real low
        required property real high
        property real step: .01
        Layout.fillWidth: true
        spacing: 0
        RowLayout {
            Label { text: adjust.caption; Layout.fillWidth: true }
            Label { text: Number(win.options[adjust.key]).toFixed(adjust.step === 1 ? 0 : 2); color: theme.accent }
        }
        Slider {
            Layout.fillWidth: true
            from: parent.low; to: parent.high; stepSize: parent.step
            value: win.options[parent.key]
            onMoved: {
                win.change({[parent.key]: value})
                if (parent.key === "phase") backend.seek(value)
                if (parent.key === "fps") backend.setTiming(win.options.duration, value)
            }
        }
    }

    component Dimension: TextField {
        required property string key
        Layout.fillWidth: true
        Layout.preferredWidth: 130
        text: String(win.panel[key])
        validator: IntValidator { bottom: key === "x" || key === "y" ? -100000 : 1; top: 100000 }
        onEditingFinished: {
            if (acceptableInput) win.editPanel({[key]: Number(text)})
            text = Qt.binding(() => String(win.panel[key]))
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 22
        spacing: 22
        ColumnLayout {
            Layout.fillHeight: true
            Layout.fillWidth: true
            RowLayout {
                Label { text: qsTr("Moonscape"); font.pixelSize: 24; font.bold: true; Layout.fillWidth: true }
                Button { flat: true; text: backend.paused ? qsTr("Resume") : qsTr("Pause"); onClicked: backend.togglePause() }
                Button {
                    objectName: "save"
                    text: qsTr("Save")
                    highlighted: true
                    contentItem: Label { text: parent.text; color: theme.accentForeground; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    onClicked: win.message = backend.save(win.options, win.panels) || qsTr("Saved. Restart the wallpaper to apply.")
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: Qt.tint(theme.background, Qt.alpha(theme.foreground, .06))
                radius: theme.radius
                PanelCanvas {
                    id: stage
                    objectName: "stage"
                    anchors.fill: parent
                    panels: win.panels
                    accent: theme.accent
                    maskColor: parent.color
                    arranging: tabs.currentIndex === 1
                    reveal: gaps.checked
                    onMoved: (index, left, top) => win.editPanel({x:left, y:top})
                    onPanned: (dx, dy) => win.change({
                        centerX: Math.max(-10, Math.min(10, win.options.centerX+dx)),
                        centerY: Math.max(-10, Math.min(10, win.options.centerY+dy))})
                    onZoomed: factor => win.zoom(factor)
                    content: Scene {
                        anchors.fill: parent
                        options: win.options
                        canvas: stage.canvas
                        panel: stage.canvas
                    }
                }
            }
            RowLayout {
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: win.message || (stage.arranging ? qsTr("Drag displays to match their physical positions.") : qsTr("Drag the Moon to move it. Scroll to zoom."))
                }
                CheckBox { id: gaps; text: qsTr("Reveal gaps") }
            }
        }
        ColumnLayout {
            Layout.preferredWidth: 310
            Layout.maximumWidth: 310
            Layout.fillHeight: true
            TabBar {
                id: tabs
                objectName: "tabs"
                Layout.fillWidth: true
                TabButton { text: qsTr("Moon") }
                TabButton { text: qsTr("Displays") }
                TabButton { text: qsTr("Playback") }
            }
            ScrollView {
                Layout.fillHeight: true
                Layout.fillWidth: true
                contentWidth: availableWidth
                clip: true
                ColumnLayout {
                    width: parent.width
                    spacing: 12
                    ColumnLayout {
                        visible: tabs.currentIndex === 0
                        Layout.fillWidth: true
                        RowLayout {
                            Button { text: qsTr("Centre"); onClicked: win.change({centerX:.5, centerY:.5, diameter:.64, angle:0}) }
                            Button {
                                objectName: "half"
                                text: qsTr("Top half")
                                onClicked: win.change({centerX:.5, centerY:1, diameter: Math.min(32, stage.canvas.width/Math.min(stage.canvas.width,stage.canvas.height))})
                            }
                        }
                        Adjust { caption: qsTr("Diameter"); key: "diameter"; low: .05; high: Math.max(5, win.options.diameter) }
                        Adjust { caption: qsTr("Rotation (°)"); key: "angle"; low: -360; high: 360; step: 1 }
                        Adjust { caption: qsTr("Starting phase"); key: "phase"; low: 0; high: 1 }
                        Adjust { caption: qsTr("Earthshine"); key: "earthshine"; low: 0; high: 1 }
                        Adjust { caption: qsTr("Stars"); key: "stars"; low: 0; high: 3 }
                    }
                    ColumnLayout {
                        visible: tabs.currentIndex === 1
                        Layout.fillWidth: true
                        ComboBox {
                            Layout.fillWidth: true
                            model: win.panels.map(p => p.name)
                            currentIndex: stage.selected
                            onActivated: index => stage.selected = index
                        }
                        Label { text: qsTr("Visible area and position (%1)").arg(win.unit) }
                        RowLayout {
                            Dimension { key: "width"; placeholderText: qsTr("Width") }
                            Dimension { key: "height"; placeholderText: qsTr("Height") }
                        }
                        RowLayout {
                            Dimension { key: "x"; placeholderText: qsTr("Left") }
                            Dimension { key: "y"; placeholderText: qsTr("Top") }
                        }
                        Button {
                            text: qsTr("Rotate 90°")
                            onClicked: win.editPanel({width: win.panel.height, height: win.panel.width, rotation: (win.panel.rotation+90)%360})
                        }
                        MenuSeparator { Layout.fillWidth: true }
                        Label { text: qsTr("Physical spacing"); font.bold: true }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            text: qsTr("Measure between the lit edges, including both bezels. Start a row using estimated screen sizes, then refine each panel in millimetres.")
                        }
                        RowLayout {
                            Label { text: qsTr("Gap (mm)") }
                            SpinBox { id: gap; from: 0; to: 9999; value: 25; editable: true }
                        }
                        Button { text: qsTr("Build measured row"); onClicked: win.reset(backend.measuredRow(gap.value)) }
                        Button { flat: true; text: qsTr("Use detected layout"); onClicked: win.reset(backend.detected) }
                    }
                    ColumnLayout {
                        visible: tabs.currentIndex === 2
                        Layout.fillWidth: true
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: qsTr("Cycle length (seconds)")
                            text: String(win.options.duration)
                            onEditingFinished: {
                                const seconds = Number(text)
                                if (seconds >= 1 && seconds <= 31536000) {
                                    win.change({duration: seconds})
                                    backend.setTiming(seconds, win.options.fps)
                                } else text = String(win.options.duration)
                            }
                        }
                        Adjust { caption: qsTr("Frames per second"); key: "fps"; low: 1; high: 60; step: 1 }
                        TextField {
                            Layout.fillWidth: true
                            placeholderText: qsTr("Render resolution per display")
                            text: win.options.resolution
                            onTextEdited: win.change({resolution: text})
                        }
                        Label { text: qsTr("Use native or a size such as 1920x1080."); wrapMode: Text.Wrap; Layout.fillWidth: true }
                    }
                }
            }
        }
    }
}
