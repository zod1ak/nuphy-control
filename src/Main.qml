import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1160
    height: 800
    minimumWidth: 850
    minimumHeight: 650
    visible: true
    title: "NuPhy Control" + (backend.dirty ? " *" : "")
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.background: theme.background
    Material.foreground: theme.foreground
    Material.accent: theme.accent
    property int page: 0
    readonly property var records: backend.presets
    property bool sidePage: false
    readonly property bool sideUSB: backend.online && backend.side[0] >= 0
    readonly property var sideColors: ["#ff0000", "#ff4000", "#ffff00", "#00ff00", "#00ffff", "#0000ff", "#8000ff", "#c0c0ff"]
    readonly property var sideKeys: backend.sideKeys
    readonly property var sideModes: [qsTr("Wave"), qsTr("Spectrum"), qsTr("Static"), qsTr("Breathing"), qsTr("Off")]
    property bool keyPicked: false
    property int selected: 0
    property int group: 0
    property bool closingOk: false
    readonly property var keyList: backend.bindings
    readonly property var activeKey: keyList[selected]
    readonly property var physical: backend.layout[selected]
    readonly property color soft: Qt.alpha(theme.foreground, 0.68)
    readonly property color panel: Qt.tint(theme.background, Qt.alpha(theme.foreground, 0.052))
    readonly property color line: Qt.alpha(theme.foreground, 0.14)
    readonly property color led: Qt.hsva(backend.rgb[3] / 255, backend.rgb[4] / 255, 1, 1)
    readonly property bool free: !replaceFile.visible && !confirm.visible && !editor.visible && !help.visible && !backend.busy
    readonly property var layers: ["Mac", "Mac Fn", "Win", "Win Fn", "Fn + M", "L5", "L6", "L7"]
    function readUsb() {
        if (backend.dirty)
            ask(1);
        else
            backend.transfer(false);
    }
    function ask(which) {
        confirm.action = which;
        confirm.open();
    }
    Connections {
        target: backend
        function onReadyToClose() {
            win.closingOk = true;
            Qt.callLater(function () {
                win.close();
            });
        }
    }
    onClosing: event => {
        if (backend.busy || (!closingOk && backend.dirty)) {
            event.accepted = false;
            if (!backend.busy)
                ask(2);
        } else if (!closingOk && backend.previewPending) {
            event.accepted = false;
            backend.finishPreview();
        }
    }
    Shortcut {
        sequence: "Ctrl+5"
        enabled: win.free
        onActivated: win.page = 3
    }
    Shortcut {
        sequence: "Ctrl+4"
        enabled: win.free
        onActivated: {
            win.page = 2;
            win.sidePage = true;
        }
    }
    Shortcut {
        sequence: "Ctrl+1"
        enabled: win.free
        onActivated: win.page = 0
    }
    Shortcut {
        sequence: "Ctrl+2"
        enabled: win.free
        onActivated: win.page = 1
    }
    Shortcut {
        sequence: "Ctrl+3"
        enabled: win.free
        onActivated: win.page = 2
    }
    Shortcut {
        sequence: "Ctrl+Z"
        enabled: win.free && !search.activeFocus
        onActivated: backend.undo()
    }
    Shortcut {
        sequence: "Ctrl+Shift+Z"
        enabled: win.free && !search.activeFocus
        onActivated: backend.redo()
    }
    Shortcut {
        sequence: "Ctrl+S"
        enabled: win.free && backend.dirty && backend.online
        onActivated: win.ask(0)
    }
    Shortcut {
        sequence: "Ctrl+R"
        enabled: win.free
        onActivated: win.readUsb()
    }
    Shortcut {
        sequence: "Ctrl+F"
        enabled: win.free
        onActivated: {
            win.page = 0;
            search.forceActiveFocus();
        }
    }
    Shortcut {
        sequences: ["F1", "Ctrl+?"]
        enabled: win.free
        onActivated: help.open()
    }
    Shortcut {
        sequences: ["Ctrl+Q", "Ctrl+W"]
        enabled: win.free
        onActivated: win.close()
    }

    component Btn: AbstractButton {
        id: b
        property bool hot: false
        property bool faint: false
        hoverEnabled: true
        implicitHeight: 35
        implicitWidth: Math.max(34, caption.implicitWidth + 24)
        opacity: enabled ? 1 : 0.39
        contentItem: Label {
            id: caption
            text: b.text
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: b.hot ? theme.accentForeground : b.faint ? win.soft : theme.foreground
            font.pixelSize: 14
            font.weight: b.hot ? Font.DemiBold : Font.Medium
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: Math.min(5, theme.radius)
            color: b.hot ? theme.accent : Qt.alpha(theme.foreground, b.down ? 0.19 : b.hovered ? 0.13 : b.faint ? 0 : 0.065)
            border.color: b.visualFocus ? theme.accent : "transparent"
        }
    }
    component Note: Label {
        color: win.soft
        font.pixelSize: 13
        textFormat: Text.PlainText
        elide: Text.ElideRight
    }
    component Head: Label {
        font.pixelSize: 18
        font.weight: Font.DemiBold
        textFormat: Text.PlainText
    }
    component Panel: Rectangle {
        radius: theme.radius
        color: win.panel
    }
    component Box: Dialog {
        modal: true
        focus: true
        anchors.centerIn: parent
        background: Rectangle {
            color: win.panel
            radius: theme.radius
            border.color: win.line
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: win.width < 950 || win.height < 705 ? 12 : 20
            spacing: win.height < 705 ? 7 : 13
            RowLayout {
                Layout.fillWidth: true
                spacing: win.width < 950 ? 5 : 10
                Image {
                    visible: win.width >= 950
                    source: "qrc:/nuphy-control.svg"
                    sourceSize.width: 42
                    sourceSize.height: 42
                }
                ColumnLayout {
                    spacing: 0
                    Head {
                        text: "NuPhy Control"
                    }
                    Note {
                        text: win.width < 950 ? "Air96 V2" : "Air96 V2   /   Custom 4.9.2"
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                Repeater {
                    model: [qsTr("Keymap"), qsTr("Macros"), qsTr("Lighting"), qsTr("Presets")]
                    Btn {
                        required property int index
                        required property string modelData
                        text: modelData
                        hot: win.page === index
                        faint: true
                        onClicked: win.page = index
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                Rectangle {
                    width: 8
                    height: 8
                    radius: 4
                    color: backend.online ? "#67c79a" : win.soft
                }
                ColumnLayout {
                    spacing: 1
                    Label {
                        text: backend.online ? "USB  ·  VIA 12" : qsTr("Preview")
                        font.pixelSize: 14
                    }
                    Note {
                        text: !backend.online ? qsTr("No USB data") : backend.battery === -2 ? qsTr("Battery conflict") : qsTr("Battery  %1").arg(backend.battery < 0 ? "—" : backend.battery + "%")
                    }
                }
                Btn {
                    visible: backend.online
                    enabled: !backend.busy
                    text: "↻"
                    onClicked: backend.refreshBattery()
                    ToolTip.visible: hovered
                    ToolTip.text: qsTr("Refresh battery")
                }
                Btn {
                    text: "?"
                    onClicked: help.open()
                }
            }
            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: win.line
            }
            ColumnLayout {
                visible: win.page === 0 || win.page === 2
                Layout.fillWidth: true
                spacing: 11
                RowLayout {
                    visible: win.page === 0
                    Note {
                        text: qsTr("LAYER")
                        Layout.rightMargin: 8
                    }
                    Repeater {
                        model: win.layers
                        Btn {
                            required property int index
                            required property string modelData
                            text: modelData
                            hot: index === backend.layer
                            onClicked: backend.layer = index
                        }
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    Note {
                        text: qsTr("Layer %1").arg(backend.layer)
                    }
                }
                RowLayout {
                    visible: win.page === 2
                    Btn {
                        text: qsTr("Main lighting")
                        hot: !win.sidePage
                        onClicked: win.sidePage = false
                    }
                    Btn {
                        text: qsTr("Side lights")
                        objectName: "sideTab"
                        hot: win.sidePage
                        onClicked: win.sidePage = true
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    Note {
                        visible: win.sidePage
                        text: win.sideUSB ? qsTr("Both bars · USB") : qsTr("Layer 4 · Keyboard controls")
                    }
                }
                Panel {
                    Layout.fillWidth: true
                    Layout.preferredHeight: board.unit * 6 + 22
                    Item {
                        id: board
                        LayoutMirroring.enabled: false
                        property real unit: Math.min((parent.width - 22) / 19, Math.max(win.page === 2 ? 27 : 33, (win.height - (win.page === 2 ? 535 : 466)) / 6), 67)
                        property real pitch: Math.min((parent.width - 22) / 19, unit * 1.35)
                        width: pitch * 19
                        height: unit * 6
                        anchors.centerIn: parent
                        Repeater {
                            model: backend.layout
                            AbstractButton {
                                id: cap
                                required property int index
                                required property var modelData
                                readonly property var binding: win.keyList[index]
                                readonly property bool lit: win.page === 2 && !win.sidePage && backend.rgb[1] !== 0
                                readonly property bool sideKey: win.page === 2 && win.sidePage && win.sideKeys.includes(modelData.base)
                                readonly property bool chosen: win.page === 0 && index === win.selected
                                readonly property string legend: win.page === 2 || binding.code === 1 ? modelData.base : binding.label
                                x: modelData.x * board.pitch + 2
                                y: modelData.y * board.unit + 2
                                width: modelData.w * board.pitch - 4
                                height: modelData.h * board.unit - 4
                                hoverEnabled: true
                                objectName: "key" + index
                                onClicked: {
                                    win.selected = index;
                                    win.keyPicked = true;
                                    win.page = 0;
                                    search.clear();
                                    win.group = 0;
                                    forceActiveFocus();
                                }
                                ToolTip.visible: hovered
                                ToolTip.delay: 420
                                ToolTip.text: modelData.base + "   →   " + (binding.code === 1 ? qsTr("Transparent") : binding.label)
                                background: Rectangle {
                                    radius: Math.min(5, theme.radius)
                                    color: cap.chosen || cap.sideKey ? theme.accent : cap.lit ? Qt.tint(win.panel, Qt.alpha(win.led, 0.04 + backend.rgb[0] / 880)) : Qt.alpha(theme.foreground, cap.hovered ? 0.19 : cap.modelData.y === 0 || cap.modelData.w > 1 || cap.modelData.x >= 15 ? 0.065 : 0.105)
                                    border.color: cap.hovered || cap.visualFocus || (win.page === 0 && cap.binding.changed) ? theme.accent : win.line
                                    Rectangle {
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 4
                                        width: 5
                                        height: 5
                                        radius: 3
                                        visible: win.page === 0 && cap.binding.changed
                                        color: cap.chosen ? theme.accentForeground : theme.accent
                                    }
                                }
                                contentItem: Label {
                                    text: cap.legend.replace("Backspace", "Back").replace("PrintScreen", "PrtSc").replace("ScrollLock", "ScrLk").replace("PageDown", "PgDn").replace("PageUp", "PgU").replace("CapsLock", "Caps").replace("Delete", "Del").replace("Insert", "Ins").replace(/^Num(?=Enter|[0-9+*./-])/, "").replace("NumLock", "Num").replace("Right", "→").replace("Left", "←").replace("Down", "↓").replace("Up", "↑").replace(" ", "\n")
                                    textFormat: Text.PlainText
                                    padding: 2
                                    horizontalAlignment: Text.AlignHCenter
                                    verticalAlignment: Text.AlignVCenter
                                    font.pixelSize: Math.min(16, board.pitch * 0.30)
                                    font.weight: Font.Medium
                                    fontSizeMode: Text.Fit
                                    minimumPixelSize: 8
                                    color: cap.chosen || cap.sideKey ? theme.accentForeground : cap.lit && !theme.light ? win.led : win.page === 0 && cap.binding.code === 1 ? Qt.alpha(theme.foreground, 0.42) : win.page === 0 && cap.binding.code >= 0x7700 ? theme.accent : theme.foreground
                                }
                            }
                        }
                    }
                }
            }

            StackLayout {
                // Hidden pages must not push the shared footer off screen.
                Layout.minimumHeight: 0
                currentIndex: win.page === 3 ? 4 : win.page === 2 && win.sidePage ? 3 : win.page
                Layout.fillHeight: true
                Layout.fillWidth: true
                enabled: !backend.busy && !backend.incomplete
                ColumnLayout {
                    spacing: 8
                    RowLayout {
                        Head {
                            text: win.physical.base + "   →   " + (win.activeKey.code === 1 ? qsTr("Transparent") : win.activeKey.label)
                        }
                        Note {
                            text: "0x" + win.activeKey.code.toString(16).padStart(4, "0").toUpperCase()
                        }
                        Item {
                            Layout.fillWidth: true
                        }
                        Btn {
                            text: qsTr("Transparent")
                            onClicked: backend.bind(win.physical.pos, 1)
                        }
                        Btn {
                            text: qsTr("Disable key")
                            onClicked: backend.bind(win.physical.pos, 0)
                        }
                        TextField {
                            id: search
                            Layout.preferredWidth: 196
                            Layout.preferredHeight: 42
                            placeholderText: qsTr("Find an action")
                            selectByMouse: true
                            onAccepted: if (actionGrid.count === 1)
                                backend.bind(win.physical.pos, actionGrid.model[0].code)
                        }
                    }
                    RowLayout {
                        Repeater {
                            model: [qsTr("Keys"), qsTr("Media & RGB"), "NuPhy", qsTr("Layers"), qsTr("Macros"), qsTr("Presets")]
                            Btn {
                                required property int index
                                required property string modelData
                                text: modelData
                                visible: index !== 5 || backend.onboard
                                hot: !search.text && win.group === index
                                faint: true
                                onClicked: {
                                    search.clear();
                                    win.group = index;
                                }
                            }
                        }
                        Item {
                            Layout.fillWidth: true
                        }
                        Note {
                            text: qsTr("Click an action to assign")
                            visible: win.width > 950
                        }
                    }
                    GridView {
                        id: actionGrid
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 60
                        clip: true
                        cellWidth: Math.floor((width - 10) / Math.max(1, Math.floor((width - 10) / 109)))
                        cellHeight: Math.max(34, Math.floor(height / Math.max(1, Math.round(height / 39))))
                        model: backend.catalog.filter(k => (k.group !== 5 || (backend.onboard && (k.code === 0x7e38 ? presetPage.anyStar : win.records[k.code - 0x7e18].used))) && (search.text ? k.label.toLowerCase().includes(search.text.toLowerCase()) : k.group === win.group))
                        ScrollBar.vertical: ScrollBar {}
                        delegate: Btn {
                            required property var modelData
                            implicitWidth: actionGrid.cellWidth - 5
                            implicitHeight: actionGrid.cellHeight - 5
                            width: actionGrid.cellWidth - 5
                            height: implicitHeight
                            objectName: "action" + modelData.code
                            text: modelData.group === 5 ? modelData.code === 0x7e38 ? "★ ↻" : modelData.label + " " + win.records[modelData.code - 0x7e18].title : modelData.label
                            ToolTip.visible: hovered && modelData.group === 5
                            ToolTip.text: modelData.label
                            hot: modelData.code === win.activeKey.code
                            onClicked: backend.bind(win.physical.pos, modelData.code)
                        }
                        Note {
                            anchors.centerIn: parent
                            visible: parent.count === 0
                            text: qsTr("No matching actions")
                        }
                    }
                }
                RowLayout {
                    spacing: 16
                    Panel {
                        Layout.preferredWidth: 230
                        Layout.fillHeight: true
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 10
                            Head {
                                text: qsTr("Macro slots")
                            }
                            GridLayout {
                                columns: 2
                                rowSpacing: 5
                                columnSpacing: 5
                                Layout.fillHeight: true
                                Layout.fillWidth: true
                                Repeater {
                                    model: backend.bank
                                    Btn {
                                        required property int index
                                        required property var modelData
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        Layout.preferredWidth: 80
                                        text: "M" + index + (modelData.changed ? " *" : modelData.bytes ? "  •" : "")
                                        hot: index === backend.selected
                                        onClicked: backend.selectSlot(index)
                                    }
                                }
                            }
                            ProgressBar {
                                Layout.fillWidth: true
                                value: backend.used
                                to: 2032
                            }
                            Note {
                                text: qsTr("%1 / 2032 bytes").arg(backend.used)
                            }
                        }
                    }
                    ColumnLayout {
                        spacing: 12
                        RowLayout {
                            Head {
                                text: "M" + backend.selected
                            }
                            Note {
                                text: qsTr("Bindings · %1").arg(backend.bank[backend.selected]?.bind ?? 0)
                            }
                            Item {
                                Layout.fillWidth: true
                            }
                            Btn {
                                text: qsTr("Copy")
                                enabled: steps.count > 0
                                onClicked: backend.copySlot()
                            }
                            Btn {
                                text: qsTr("Paste")
                                enabled: backend.canPaste
                                onClicked: backend.pasteSlot()
                            }
                        }
                        RowLayout {
                            Btn {
                                objectName: "newText"
                                text: qsTr("+ Text")
                                onClicked: editor.showStep(-1, 0)
                            }
                            Btn {
                                text: qsTr("+ Shortcut")
                                onClicked: editor.showStep(-1, 1)
                            }
                            Btn {
                                text: qsTr("+ Delay")
                                onClicked: editor.showStep(-1, 2)
                            }
                        }
                        Panel {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            ColumnLayout {
                                anchors.centerIn: parent
                                visible: steps.count === 0
                                Head {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTr("This slot is empty")
                                }
                                Note {
                                    Layout.alignment: Qt.AlignHCenter
                                    text: qsTr("Add text, a shortcut or a delay above.")
                                }
                                Btn {
                                    Layout.alignment: Qt.AlignHCenter
                                    Layout.topMargin: 10
                                    text: qsTr("Try copy → pause → paste")
                                    onClicked: backend.example()
                                }
                            }
                            ListView {
                                id: steps
                                anchors.fill: parent
                                anchors.margins: 12
                                clip: true
                                spacing: 5
                                model: backend.actions
                                ScrollBar.vertical: ScrollBar {}
                                delegate: RowLayout {
                                    required property int index
                                    required property var modelData
                                    width: steps.width - 12
                                    height: 44
                                    Note {
                                        text: String(index + 1).padStart(2, "0")
                                        Layout.preferredWidth: 30
                                    }
                                    Note {
                                        text: [qsTr("Text"), qsTr("Shortcut"), qsTr("Delay"), "VIA"][modelData.kind]
                                        Layout.preferredWidth: 95
                                    }
                                    Label {
                                        text: modelData.label + (modelData.kind === 2 ? " ms" : "")
                                        textFormat: Text.PlainText
                                        Layout.fillWidth: true
                                        elide: Text.ElideRight
                                        font.pixelSize: 15
                                    }
                                    Btn {
                                        text: "↑"
                                        enabled: index > 0
                                        onClicked: backend.move(index, -1)
                                    }
                                    Btn {
                                        text: "↓"
                                        enabled: index < steps.count - 1
                                        onClicked: backend.move(index, 1)
                                    }
                                    Btn {
                                        text: qsTr("Edit")
                                        enabled: modelData.kind !== 3
                                        onClicked: editor.showStep(index, modelData.kind)
                                    }
                                    Btn {
                                        text: "×"
                                        onClicked: backend.edit(index, -1, "", 0, 0)
                                    }
                                }
                            }
                        }
                        RowLayout {
                            Note {
                                Layout.fillWidth: true
                                text: qsTr("Select a key on the Keymap tab first.")
                            }
                            Btn {
                                hot: true
                                text: qsTr("Assign M%1 to %2 · %3").arg(backend.selected).arg(win.layers[backend.layer]).arg(win.physical.base)
                                onClicked: {
                                    backend.bind(win.physical.pos, 0x7700 + backend.selected);
                                    win.page = 0;
                                }
                            }
                        }
                    }
                }
                RowLayout {
                    spacing: 24
                    ColumnLayout {
                        Layout.preferredWidth: 309
                        RowLayout {
                            Rectangle {
                                width: 20
                                height: 20
                                radius: 10
                                color: win.led
                            }
                            Head {
                                text: qsTr("Main lighting")
                            }
                        }
                        ComboBox {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 45
                            model: backend.effects
                            currentIndex: backend.rgb[1]
                            onActivated: i => backend.light(1, i)
                            popup.height: Math.min(300, win.height / 2)
                        }
                        RowLayout {
                            Repeater {
                                model: [theme.accent, "#ff6050", "#ffaa32", "#e6ff76", "#43ffbe", "#3fbaff", "#9c72ff", "#ff6ba1", "#ffffff"]
                                AbstractButton {
                                    required property color modelData
                                    required property int index
                                    implicitWidth: 25
                                    implicitHeight: 25
                                    hoverEnabled: true
                                    background: Rectangle {
                                        radius: 12
                                        color: parent.modelData
                                        border.width: parent.hovered ? 2 : 0
                                        border.color: theme.foreground
                                    }
                                    onClicked: backend.color(Math.max(0, Math.round(modelData.hsvHue * 255)), Math.round(modelData.hsvSaturation * 255))
                                    ToolTip.visible: hovered
                                    ToolTip.text: index === 0 ? qsTr("Omarchy accent") : modelData.toString()
                                }
                            }
                        }
                        Btn {
                            text: qsTr("Use Omarchy accent")
                            Layout.fillWidth: true
                            onClicked: backend.color(Math.max(0, Math.round(theme.accent.hsvHue * 255)), Math.round(theme.accent.hsvSaturation * 255))
                        }
                        Btn {
                            visible: backend.hasService
                            Layout.fillWidth: true
                            text: backend.syncEnabled ? qsTr("Auto sync · On") : qsTr("Auto sync · Off")
                            onClicked: win.ask(3)
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 3
                        RowLayout {
                            Layout.fillWidth: true
                            Btn {
                                objectName: "liveSwitch"
                                enabled: backend.online
                                hot: backend.online && backend.live
                                text: !backend.online ? qsTr("Live preview requires USB") : backend.live ? qsTr("Live preview · On") : qsTr("Live preview · Off")
                                onClicked: backend.live = !backend.live
                            }
                            Note {
                                visible: backend.online && backend.live
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                text: qsTr("Apply to save.")
                            }
                        }
                        Repeater {
                            model: [qsTr("Brightness"), qsTr("Speed"), qsTr("Hue"), qsTr("Saturation")]
                            RowLayout {
                                required property int index
                                required property string modelData
                                property int field: index === 0 ? 0 : index + 1
                                Note {
                                    text: modelData
                                    Layout.preferredWidth: 125
                                }
                                Slider {
                                    id: slide
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 36
                                    from: 0
                                    to: field === 0 ? 254 : 255
                                    stepSize: 1
                                    value: backend.rgb[field]
                                    objectName: "rgbSlider" + field
                                    live: true
                                    onMoved: {
                                        if (pressed)
                                            backend.dragLight(field, Math.round(value));
                                        else
                                            backend.light(field, Math.round(value));
                                    }
                                    onPressedChanged: if (!pressed)
                                        backend.endDrag()
                                }
                                Note {
                                    text: Math.round(slide.value / slide.to * 100) + "%"
                                    Layout.preferredWidth: 52
                                }
                            }
                        }
                        Note {
                            text: backend.syncEnabled && backend.rgb[1] !== 30 && backend.rgb[1] !== 1 ? qsTr("Auto sync can switch this effect to Solid Color. Reactive is preserved.") : qsTr("Some effects use their own colors. Try Solid Color to see the selected hue.")
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                        }
                    }
                }
                ColumnLayout {
                    spacing: 10
                    RowLayout {
                        visible: win.sideUSB
                        Layout.fillWidth: true
                        spacing: 28
                        ColumnLayout {
                            Layout.preferredWidth: 350
                            ComboBox {
                                objectName: "sideMode"
                                Layout.fillWidth: true
                                Layout.preferredHeight: 44
                                model: win.sideModes
                                currentIndex: backend.side[0]
                                onActivated: i => backend.sideSetting(0, i)
                            }
                            RowLayout {
                                spacing: 9
                                enabled: backend.side[0] !== 1 && backend.side[0] !== 4
                                opacity: enabled ? 1 : 0.36
                                Repeater {
                                    model: win.sideColors
                                    AbstractButton {
                                        required property int index
                                        required property color modelData
                                        objectName: "sideColor" + index
                                        implicitWidth: 30
                                        implicitHeight: 30
                                        hoverEnabled: true
                                        property bool chosen: backend.side[3] === index && (backend.side[0] !== 0 || !backend.side[4])
                                        background: Rectangle {
                                            color: parent.modelData
                                            radius: 15
                                            border.color: theme.foreground
                                            border.width: parent.chosen ? 3 : parent.hovered ? 1 : 0
                                        }
                                        onClicked: backend.sideSetting(3, index)
                                    }
                                }
                            }
                            Btn {
                                Layout.fillWidth: true
                                visible: backend.side[0] === 0
                                text: qsTr("Rainbow wave")
                                hot: !!backend.side[4]
                                onClicked: backend.sideSetting(4, backend.side[4] ? 0 : 1)
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Repeater {
                                model: [qsTr("Brightness"), qsTr("Speed")]
                                RowLayout {
                                    required property int index
                                    required property string modelData
                                    enabled: backend.side[0] !== 4 && (index === 0 || backend.side[0] !== 2)
                                    Note {
                                        text: modelData
                                        Layout.preferredWidth: 94
                                    }
                                    Slider {
                                        id: sideSlider
                                        objectName: "sideSlider" + index
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: 38
                                        from: 0
                                        to: index === 0 ? 5 : 4
                                        stepSize: 1
                                        snapMode: Slider.SnapAlways
                                        value: index === 0 ? backend.side[1] : 4 - backend.side[2]
                                        live: true
                                        onMoved: {
                                            const n = index === 0 ? Math.round(value) : 4 - Math.round(value);
                                            if (pressed)
                                                backend.dragSide(index + 1, n);
                                            else
                                                backend.sideSetting(index + 1, n);
                                        }
                                        onPressedChanged: if (!pressed)
                                            backend.endDrag()
                                    }
                                    Note {
                                        text: index === 0 ? sideSlider.value + " / 5" : (sideSlider.value + 1) + " / 5"
                                        Layout.preferredWidth: 48
                                    }
                                }
                            }
                            RowLayout {
                                Btn {
                                    objectName: "sideLiveSwitch"
                                    hot: backend.live
                                    text: backend.live ? qsTr("Live preview · On") : qsTr("Live preview · Off")
                                    onClicked: backend.live = !backend.live
                                }
                                Note {
                                    visible: backend.live
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    text: qsTr("Apply to save.")
                                }
                            }
                        }
                    }
                    RowLayout {
                        visible: !win.sideUSB
                        Head {
                            text: qsTr("Hold Fn, then Shift or M")
                        }
                        Item {
                            Layout.fillWidth: true
                        }
                        Btn {
                            text: qsTr("Edit layer 4")
                            onClicked: {
                                backend.layer = 4;
                                win.page = 0;
                                search.clear();
                                win.group = 2;
                            }
                        }
                    }
                    GridLayout {
                        visible: !win.sideUSB
                        columns: 3
                        columnSpacing: 10
                        rowSpacing: 7
                        Layout.fillWidth: true
                        Repeater {
                            model: [qsTr("Next effect"), qsTr("Next color"), qsTr("Brighter"), qsTr("Dimmer"), qsTr("Slower"), qsTr("Faster")]
                            Panel {
                                required property int index
                                required property string modelData
                                Layout.fillWidth: true
                                Layout.preferredWidth: 215
                                Layout.preferredHeight: 44
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.margins: 9
                                    Note {
                                        text: parent.parent.modelData
                                        Layout.fillWidth: true
                                    }
                                    Head {
                                        text: win.sideKeys[parent.parent.index].replace("Left", "←").replace("Right", "→").replace("Up", "↑").replace("Down", "↓")
                                        color: theme.accent
                                    }
                                }
                            }
                        }
                    }
                    Note {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: win.sideUSB ? qsTr("Both bars share one effect. Caps Lock, connection and battery indicators take priority.") : qsTr("The shortcuts also work wirelessly. USB sliders require Custom 4.9.2 Side.")
                    }
                    Item {
                        Layout.fillHeight: true
                    }
                }
                ColumnLayout {
                    id: presetPage
                    Layout.minimumHeight: 0
                    spacing: win.height < 705 ? 5 : 9
                    property int slot: 0
                    readonly property var active: win.records[slot]
                    readonly property bool anyStar: win.records.some(p => p.favorite)
                    function pick(i) {
                        slot = i;
                        if (active.used)
                            presetName.text = active.title;
                    }
                    RowLayout {
                        Head {
                            text: qsTr("On keyboard")
                        }
                        Note {
                            Layout.fillWidth: true
                            text: backend.onboard ? qsTr("%1 / 32 used · ★ cycles in slot order").arg(win.records.filter(p => p.used).length) : qsTr("Onboard presets require the Presets firmware.")
                        }
                        Btn {
                            text: qsTr("Edit lighting")
                            onClicked: {
                                win.sidePage = false;
                                win.page = 2;
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillHeight: true
                        spacing: 16
                        GridLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            columns: 4
                            rowSpacing: 5
                            columnSpacing: 5
                            enabled: backend.onboard
                            opacity: enabled ? 1 : 0.45
                            Repeater {
                                model: 32
                                AbstractButton {
                                    id: cell
                                    required property int index
                                    readonly property var r: win.records[index]
                                    readonly property bool active: presetPage.slot === index
                                    objectName: "preset" + index
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    Layout.preferredWidth: 100
                                    Layout.preferredHeight: 36
                                    hoverEnabled: true
                                    onClicked: presetPage.pick(index)
                                    background: Rectangle {
                                        radius: Math.min(theme.radius, 6)
                                        color: cell.active ? Qt.alpha(theme.accent, 0.18) : cell.hovered ? win.line : win.panel
                                        border.color: cell.active || cell.visualFocus ? theme.accent : "transparent"
                                    }
                                    contentItem: RowLayout {
                                        spacing: 5
                                        Rectangle {
                                            Layout.leftMargin: 8
                                            width: 9
                                            height: 9
                                            radius: 5
                                            color: !cell.r.used ? "transparent" : !cell.r.effect ? "#000000" : Qt.hsva(cell.r.hue / 255, cell.r.sat / 255, 1, 1)
                                            border.color: win.line
                                        }
                                        Note {
                                            text: cell.r.tag
                                            color: cell.r.changed ? theme.accent : win.soft
                                        }
                                        Note {
                                            text: cell.r.title
                                            font.pixelSize: 12
                                            Layout.fillWidth: true
                                            color: theme.foreground
                                        }
                                        Note {
                                            text: "★"
                                            visible: cell.r.favorite
                                            Layout.rightMargin: 5
                                            color: theme.accent
                                        }
                                    }
                                }
                            }
                        }
                        ColumnLayout {
                            Layout.preferredWidth: Math.min(380, win.width * 0.39)
                            Layout.maximumWidth: Math.min(380, win.width * 0.39)
                            Layout.fillHeight: true
                            spacing: 6
                            RowLayout {
                                Rectangle {
                                    width: 16
                                    height: 16
                                    radius: 8
                                    color: backend.rgb[1] ? win.led : "#000000"
                                    border.color: win.line
                                }
                                Head {
                                    text: qsTr("Current lighting")
                                }
                            }
                            Note {
                                Layout.fillWidth: true
                                text: backend.effects[backend.rgb[1]] + "  ·  " + Math.round(backend.rgb[0] / 255 * 100) + "%" + (win.sideUSB ? "  /  " + win.sideModes[backend.side[0]] : "")
                            }
                            TextField {
                                id: presetName
                                Layout.fillWidth: true
                                Layout.preferredHeight: 45
                                placeholderText: qsTr("Preset name")
                                maximumLength: 80
                                selectByMouse: true
                            }
                            RowLayout {
                                Btn {
                                    objectName: "capturePreset"
                                    enabled: backend.onboard
                                    hot: enabled
                                    Layout.fillWidth: true
                                    text: (presetPage.active.used ? qsTr("Overwrite %1") : qsTr("Save to %1")).arg(presetPage.active.tag)
                                    onClicked: backend.capture(presetPage.slot, presetName.text, presetPage.active.favorite)
                                }
                                Btn {
                                    enabled: backend.onboard && presetPage.active.used
                                    text: presetPage.active.favorite ? "★" : "☆"
                                    hot: presetPage.active.favorite
                                    objectName: "favoritePreset"
                                    onClicked: backend.favorite(presetPage.slot)
                                }
                            }
                            Note {
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                                text: qsTr("Keyboard labels fit 14 UTF-8 bytes. Apply writes the slots and bindings.")
                            }
                            Rectangle {
                                Layout.fillWidth: true
                                height: 1
                                color: win.line
                            }
                            Head {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                text: presetPage.active.tag + "   " + (presetPage.active.used ? presetPage.active.title : qsTr("Empty slot"))
                            }
                            Note {
                                Layout.fillWidth: true
                                text: presetPage.active.used ? backend.effects[presetPage.active.effect] + "  ·  " + Math.round(presetPage.active.brightness / 255 * 100) + "%  /  " + win.sideModes[presetPage.active.side] : qsTr("Save your current main and side lights here.")
                            }
                            RowLayout {
                                enabled: backend.onboard && presetPage.active.used
                                Btn {
                                    objectName: "loadPreset"
                                    text: qsTr("Load")
                                    onClicked: {
                                        backend.loadPreset(presetPage.slot);
                                        presetName.text = presetPage.active.title;
                                    }
                                }
                                Btn {
                                    text: qsTr("Clear slot")
                                    onClicked: backend.clearPreset(presetPage.slot)
                                }
                            }
                            Note {
                                Layout.fillWidth: true
                                text: presetPage.active.bindings || (win.keyPicked ? win.layers[backend.layer] + " · " + win.physical.base + " → " + win.activeKey.label : qsTr("Select a layer and key in Keymap first."))
                            }
                            RowLayout {
                                enabled: backend.onboard && win.keyPicked
                                Btn {
                                    objectName: "bindPreset"
                                    Layout.fillWidth: true
                                    enabled: presetPage.active.used
                                    text: presetPage.active.tag + " → " + win.layers[backend.layer] + " · " + win.physical.base
                                    onClicked: {
                                        backend.bind(win.physical.pos, 0x7e18 + presetPage.slot);
                                        win.page = 0;
                                    }
                                }
                                Btn {
                                    enabled: presetPage.anyStar
                                    text: "★ ↻ → " + win.physical.base
                                    ToolTip.visible: hovered
                                    ToolTip.text: qsTr("Cycle favorites")
                                    onClicked: {
                                        backend.bind(win.physical.pos, 0x7e38);
                                        win.page = 0;
                                    }
                                }
                            }
                            Item {
                                Layout.fillHeight: true
                            }
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: win.line
                    }
                    RowLayout {
                        Head {
                            text: qsTr("On computer")
                        }
                        ComboBox {
                            id: libraryList
                            Layout.fillWidth: true
                            Layout.preferredWidth: 180
                            Layout.preferredHeight: 45
                            model: backend.library
                            displayText: count ? currentText : qsTr("No presets yet")
                        }
                        Btn {
                            text: qsTr("Load")
                            enabled: libraryList.currentIndex >= 0
                            onClicked: {
                                presetName.text = libraryList.currentText;
                                backend.loadLocal(libraryList.currentIndex);
                            }
                        }
                        Btn {
                            text: qsTr("New copy")
                            enabled: win.sideUSB && presetName.text.trim().length > 0
                            onClicked: backend.saveLocal(presetName.text, -1)
                        }
                        Btn {
                            text: qsTr("Replace")
                            enabled: win.sideUSB && libraryList.currentIndex >= 0 && presetName.text.trim().length > 0
                            onClicked: replaceFile.open()
                        }
                        Btn {
                            text: qsTr("JSON folder")
                            onClicked: backend.openLibrary()
                        }
                        Btn {
                            text: "↻"
                            onClicked: backend.refreshLibrary()
                        }
                    }
                    Note {
                        Layout.fillWidth: true
                        text: qsTr("To import, copy JSON files to this folder and click ↻. New copy saves the current lighting.")
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: win.line
            }
            RowLayout {
                Layout.fillWidth: true
                Btn {
                    text: qsTr("Read USB")
                    enabled: !backend.busy
                    onClicked: win.readUsb()
                }
                Btn {
                    text: qsTr("Restore")
                    enabled: !backend.busy && backend.canRestore
                    onClicked: win.ask(4)
                }
                Item {
                    Layout.fillWidth: true
                }
                Btn {
                    text: qsTr("Undo")
                    enabled: backend.canUndo && !backend.busy
                    onClicked: backend.undo()
                }
                Btn {
                    text: qsTr("Redo")
                    enabled: backend.canRedo && !backend.busy
                    onClicked: backend.redo()
                }
                Btn {
                    objectName: "applyButton"
                    text: qsTr("Apply")
                    hot: true
                    enabled: backend.online && backend.dirty && !backend.busy
                    onClicked: win.ask(0)
                }
            }
            Note {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: (backend.status || (backend.online ? "" : qsTr("Preview only. Read via USB to start editing the keyboard."))) + (backend.dirty ? "   •   " + backend.changes : "")
                color: backend.dirty ? theme.accent : win.soft
            }
        }
    }

    Box {
        id: replaceFile
        width: 420
        title: qsTr("Replace local preset?")
        ColumnLayout {
            width: parent.width
            Note {
                Layout.fillWidth: true
                text: libraryList.currentText
            }
            RowLayout {
                Btn {
                    text: qsTr("Cancel")
                    onClicked: replaceFile.close()
                }
                Btn {
                    text: qsTr("Replace")
                    hot: true
                    onClicked: {
                        replaceFile.close();
                        backend.saveLocal(presetName.text, libraryList.currentIndex);
                    }
                }
            }
        }
    }
    Box {
        id: confirm
        property int action: 0
        title: [qsTr("Write to keyboard?"), qsTr("Read again?"), qsTr("Exit without saving?"), qsTr("Change Omarchy sync?"), qsTr("Load the latest backup?")][action]
        width: 490
        ColumnLayout {
            width: parent.width
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
                text: [backend.changes + "\n\n" + qsTr("A local backup will be saved before writing. Keep USB connected until verification finishes."), qsTr("Reading will replace all local edits."), qsTr("Discard changes and restore the previous lighting?"), qsTr("This changes the local theme service immediately. Automatic sync can replace your RGB color on USB."), qsTr("This replaces the current draft. Review it before applying.")][confirm.action]
            }
            RowLayout {
                Layout.topMargin: 16
                Item {
                    Layout.fillWidth: true
                }
                Btn {
                    text: qsTr("Cancel")
                    onClicked: confirm.close()
                }
                Btn {
                    text: [qsTr("Apply"), qsTr("Read USB"), qsTr("Discard"), backend.syncEnabled ? qsTr("Turn off") : qsTr("Turn on"), qsTr("Restore")][confirm.action]
                    hot: true
                    onClicked: {
                        confirm.close();
                        if (confirm.action === 2) {
                            backend.finishPreview();
                        } else if (confirm.action === 3)
                            backend.setSync(!backend.syncEnabled);
                        else if (confirm.action === 4)
                            backend.restore();
                        else
                            backend.transfer(confirm.action === 0);
                    }
                }
            }
        }
    }
    Box {
        id: editor
        property int row: -1
        property int kind: 0
        function showStep(n, k) {
            row = n;
            kind = k;
            let step = backend.actions[n];
            valueField.text = step ? step.label : k === 2 ? "250" : "";
            combo.currentIndex = step ? step.key : 0;
            for (let i = 0; i < 4; i++)
                mods.itemAt(i).checked = !!(step && (step.mods & (1 << i)));
            problem.visible = false;
            open();
        }
        function submit() {
            let mask = 0;
            for (let i = 0; i < 4; i++)
                if (mods.itemAt(i).checked)
                    mask |= 1 << i;
            if (backend.edit(row, kind, valueField.text, combo.currentIndex, mask))
                close();
            else
                problem.visible = true;
        }
        title: [qsTr("Text"), qsTr("Shortcut"), qsTr("Delay")][kind]
        width: 470
        onOpened: if (kind !== 1) {
            valueField.forceActiveFocus();
            valueField.selectAll();
        }
        ColumnLayout {
            width: parent.width
            TextField {
                id: valueField
                objectName: "valueField"
                visible: editor.kind !== 1
                Layout.fillWidth: true
                selectByMouse: true
                placeholderText: editor.kind === 0 ? qsTr("Printable ASCII text") : "1–9999 ms"
                onAccepted: editor.submit()
            }
            ComboBox {
                id: combo
                visible: editor.kind === 1
                model: backend.keys
                Layout.fillWidth: true
                popup.height: 300
            }
            RowLayout {
                visible: editor.kind === 1
                Repeater {
                    id: mods
                    model: ["Ctrl", "Shift", "Alt", "Super"]
                    CheckBox {
                        required property string modelData
                        text: modelData
                    }
                }
            }
            Note {
                visible: editor.kind !== 1
                text: editor.kind === 0 ? qsTr("ASCII only. Use a US layout when playing.") : qsTr("From 1 to 9999 ms")
            }
            Note {
                id: problem
                color: theme.accent
                text: qsTr("Check the value and available memory.")
            }
            RowLayout {
                Item {
                    Layout.fillWidth: true
                }
                Btn {
                    text: qsTr("Cancel")
                    onClicked: editor.close()
                }
                Btn {
                    text: qsTr("Done")
                    hot: true
                    onClicked: editor.submit()
                }
            }
        }
    }
    Box {
        id: help
        objectName: "help"
        width: 510
        title: qsTr("Keyboard shortcuts")
        ColumnLayout {
            width: parent.width
            Repeater {
                model: [["Ctrl + 1 / 2 / 3", qsTr("Keymap, macros, lighting")], ["Ctrl + 4", qsTr("Side lights")], ["Ctrl + 5", qsTr("Presets")], ["Ctrl + F", qsTr("Find an action")], ["Ctrl + R", qsTr("Read USB")], ["Ctrl + S", qsTr("Apply")], ["Ctrl + Z / Ctrl + Shift + Z", qsTr("Undo / Redo")], ["Ctrl + Q / Ctrl + W", qsTr("Quit")], ["F1 / Ctrl + ?", qsTr("Keyboard shortcuts")]]
                RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    Label {
                        text: modelData[0]
                        Layout.preferredWidth: 210
                    }
                    Note {
                        text: modelData[1]
                    }
                }
            }
            Label {
                Layout.fillWidth: true
                Layout.topMargin: 12
                wrapMode: Text.Wrap
                text: qsTr("Transparent keys fall through to a lower layer. A dash disables the key. Dots mark local edits. USB is required for reading and writing.")
            }
            Btn {
                Layout.alignment: Qt.AlignRight
                text: qsTr("Close")
                onClicked: help.close()
            }
        }
    }
}
