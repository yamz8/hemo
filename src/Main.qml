import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1080
    height: 720
    minimumWidth: 360
    minimumHeight: 400
    visible: true
    title: backend.source ? backend.source + " — Hemo" : "Hemo"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool hasResults: backend.results.length > 0
    // Too narrow for the list and the result side by side.
    readonly property bool stacked: width < 600
    // Single keys belong to whatever text field has focus, and to an open dialog.
    readonly property bool keysFree: !editor.opened && !help.opened && !confirm.opened
                                     && !(activeFocusItem && activeFocusItem.hasOwnProperty("cursorPosition"))
    property int selected: 0
    readonly property var current: hasResults ? backend.results[Math.min(selected, backend.results.length - 1)] : null
    property bool closeConfirmed: false

    function statusColor(status) {
        if (status === "high") return theme.colors.red
        if (status === "low") return theme.colors.blue
        if (status === "normal") return theme.colors.green
        return theme.colors.muted
    }

    // Runs an action that replaces the results, asking first when there are
    // results the user added or changed.
    function guarded(action) {
        if (backend.modified) {
            confirm.action = action
            confirm.open()
        } else {
            action()
        }
    }

    function openReport() { guarded(() => backend.openReport()) }
    function paste() { guarded(() => backend.pasteFromClipboard()) }
    function addResult() { editor.startAdd() }
    function editResult() { if (current) editor.startEdit(current) }
    function removeResult() { if (current) backend.removeResult(current.index) }
    function select(i) { if (hasResults) selected = Math.max(0, Math.min(backend.results.length - 1, i)) }

    onClosing: close => {
        if (backend.modified && !closeConfirmed) {
            close.accepted = false
            confirm.action = () => { win.closeConfirmed = true; win.close() }
            confirm.open()
        }
    }

    Connections {
        target: backend
        function onLoaded() { win.selected = 0 }
    }

    Shortcut { sequence: "?"; enabled: !editor.opened && !confirm.opened; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: win.keysFree; onActivated: win.close() }
    Shortcut { sequence: "Space"; enabled: win.keysFree; onActivated: win.openReport() }
    Shortcut { sequence: "O"; enabled: win.keysFree; onActivated: win.openReport() }
    Shortcut { sequences: [StandardKey.Open]; enabled: win.keysFree; onActivated: win.openReport() }
    Shortcut { sequences: [StandardKey.Paste]; enabled: win.keysFree; onActivated: win.paste() }
    Shortcut { sequence: "A"; enabled: win.keysFree; onActivated: win.addResult() }
    Shortcut { sequence: "E"; enabled: win.keysFree && win.hasResults; onActivated: win.editResult() }
    Shortcut { sequence: "Return"; enabled: win.keysFree && win.hasResults; onActivated: win.editResult() }
    Shortcut { sequence: "Delete"; enabled: win.keysFree && win.hasResults; onActivated: win.removeResult() }
    Shortcut { sequence: "U"; enabled: win.keysFree; onActivated: backend.unitSystem = (backend.unitSystem + 1) % 3 }
    Shortcut { sequence: "R"; enabled: win.keysFree; onActivated: backend.sex = (backend.sex + 1) % 3 }
    Shortcut { sequences: ["Down", "J"]; enabled: win.keysFree; onActivated: win.select(win.selected + 1) }
    Shortcut { sequences: ["Up", "K"]; enabled: win.keysFree; onActivated: win.select(win.selected - 1) }
    Shortcut { sequence: "Home"; enabled: win.keysFree; onActivated: win.select(0) }
    Shortcut { sequence: "End"; enabled: win.keysFree; onActivated: win.select(backend.results.length - 1) }
    Shortcut { sequences: [StandardKey.Undo]; enabled: win.keysFree; onActivated: backend.undo() }
    // StandardKey.Redo is Ctrl+Shift+Z here; naming it twice would make it ambiguous.
    Shortcut { sequences: [StandardKey.Redo]; enabled: win.keysFree; onActivated: backend.redo() }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        id: content
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        DropArea {
            id: drop
            anchors.fill: parent
            keys: ["text/uri-list"]
            onDropped: drop => {
                if (drop.hasUrls && drop.urls.length > 0) {
                    const url = drop.urls[0].toString()
                    win.guarded(() => backend.load(url))
                    drop.acceptProposedAction()
                }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            Toolbar {
                Layout.fillWidth: true
                onOpenRequested: win.openReport()
                onPasteRequested: win.paste()
                onAddRequested: win.addResult()
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: theme.colors.selection
            }

            EmptyState {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: !win.hasResults
                onOpenRequested: win.openReport()
                onPasteRequested: win.paste()
                onAddRequested: win.addResult()
            }

            // Side by side, or the list above the result where the window is
            // too narrow for both, as when tiled in a column.
            GridLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: win.hasResults
                columns: win.stacked ? 1 : 3
                rowSpacing: 0
                columnSpacing: 0

                ResultList {
                    id: list
                    objectName: "resultList"
                    Layout.preferredWidth: win.stacked ? -1 : Math.max(Math.min(340, win.width * 0.5), win.width * 0.42)
                    Layout.fillWidth: win.stacked
                    Layout.preferredHeight: win.stacked ? win.height * 0.4 : -1
                    Layout.fillHeight: !win.stacked
                    currentIndex: win.selected
                    onPicked: i => win.selected = i
                    statusColor: win.statusColor
                }

                Rectangle {
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 1
                    Layout.fillHeight: !win.stacked
                    Layout.fillWidth: win.stacked
                    color: theme.colors.selection
                }

                ResultDetail {
                    objectName: "detail"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    result: win.current
                    statusColor: win.current ? win.statusColor(win.current.status) : theme.colors.muted
                    onEditRequested: win.editResult()
                    onRemoveRequested: win.removeResult()
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: theme.colors.selection
            }

            Label {
                objectName: "disclaimer"
                Layout.fillWidth: true
                Layout.margins: 10
                Layout.leftMargin: 16
                Layout.rightMargin: 16
                text: qsTr("Hemo explains results in general terms and isn't medical advice. Talk to your doctor about your results. Nothing leaves this computer.")
                color: theme.colors.muted
                font.pixelSize: 12
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignLeft
            }
        }

        // Shows a drop is welcome.
        Rectangle {
            anchors.fill: parent
            anchors.margins: 8
            visible: drop.containsDrag
            color: "transparent"
            border.color: theme.accent
            border.width: 2
            radius: theme.radius
        }

        Notice {
            objectName: "notice"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 56
            text: backend.problem
            onDismissed: backend.clearProblem()
        }

        BusyIndicator {
            anchors.centerIn: parent
            running: backend.busy
            visible: running
        }
    }

    EditDialog {
        id: editor
        objectName: "editor"
        anchors.centerIn: Overlay.overlay
        rightToLeft: win.rightToLeft
    }

    HelpOverlay {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        rightToLeft: win.rightToLeft
    }

    ConfirmDialog {
        id: confirm
        objectName: "confirm"
        anchors.centerIn: Overlay.overlay
        rightToLeft: win.rightToLeft
    }
}
