import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Every shortcut, on ?.
Popup {
    id: help
    property bool rightToLeft: false
    modal: true
    focus: true
    padding: 24
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
    background: Rectangle {
        color: theme.background
        border.color: theme.colors.selection
        radius: theme.radius
    }

    ColumnLayout {
        spacing: 8
        // A popup is not an Item and doesn't inherit the window's
        // mirroring, so its content opts in.
        LayoutMirroring.enabled: help.rightToLeft
        LayoutMirroring.childrenInherit: true

        Label {
            text: qsTr("Keyboard shortcuts")
            font.pixelSize: 18
            font.bold: true
            Layout.bottomMargin: 8
        }

        Repeater {
            model: [
                { keys: "Space / O", action: qsTr("Open a lab report") },
                { keys: "Ctrl+V", action: qsTr("Read results from pasted text") },
                { keys: "A", action: qsTr("Add a result by hand") },
                { keys: "E / Enter", action: qsTr("Edit the selected result") },
                { keys: "Delete", action: qsTr("Remove the selected result") },
                { keys: "↑ ↓ / K J", action: qsTr("Move through the results") },
                { keys: "U", action: qsTr("Switch units: as reported, SI, or US") },
                { keys: "R", action: qsTr("Switch typical ranges: any adult, women, or men") },
                { keys: "Ctrl+Z", action: qsTr("Undo") },
                { keys: "Ctrl+Shift+Z", action: qsTr("Redo") },
                { keys: "?", action: qsTr("Show or hide the shortcuts") },
                { keys: "Q", action: qsTr("Quit") }
            ]
            delegate: RowLayout {
                required property var modelData
                spacing: 24

                Label {
                    Layout.preferredWidth: 110
                    text: modelData.keys
                    color: theme.accent
                    font.bold: true
                }
                Label { text: modelData.action }
            }
        }
    }
}
