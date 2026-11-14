import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Asks before results the user added or changed are replaced or closed away.
// Escape, or closing it any other way, keeps them.
Popup {
    id: confirm
    property bool rightToLeft: false
    property var action: null
    modal: true
    focus: true
    padding: 24
    width: Math.min(420, parent ? parent.width - 32 : 420)
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
    background: Rectangle {
        color: theme.background
        border.color: theme.colors.selection
        radius: theme.radius
    }

    onClosed: action = null

    contentItem: ColumnLayout {
        spacing: 12
        LayoutMirroring.enabled: confirm.rightToLeft
        LayoutMirroring.childrenInherit: true

        Label {
            text: qsTr("Discard your changes?")
            font.pixelSize: 18
            font.bold: true
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        Label {
            text: qsTr("You added or changed results by hand. Hemo doesn't keep them once they're replaced or the window closes.")
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            Layout.topMargin: 4
            spacing: 8
            Button {
                objectName: "keepButton"
                text: qsTr("Keep them")
                flat: true
                Material.roundedScale: theme.radius
                onClicked: confirm.close()
            }
            Button {
                objectName: "discardButton"
                text: qsTr("Discard")
                flat: true
                Material.foreground: theme.colors.red
                Material.roundedScale: theme.radius
                onClicked: {
                    const run = confirm.action
                    confirm.close()
                    if (run)
                        run()
                }
            }
        }
    }
}
