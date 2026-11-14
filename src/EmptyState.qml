import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// What to do before there are any results.
Item {
    id: empty

    signal openRequested()
    signal pasteRequested()
    signal addRequested()

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, 520)
        spacing: 14

        Image {
            source: "qrc:/hemo.svg"
            sourceSize: Qt.size(72, 72)
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 72
            Layout.preferredHeight: 72
        }

        Label {
            text: qsTr("Understand your blood test results")
            font.pixelSize: 22
            font.bold: true
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }

        Label {
            text: qsTr("Open the PDF your lab sent, drop it here, or paste its text. Hemo finds each result, says whether it's in range, and explains what it measures.")
            color: theme.colors.muted
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 8
            spacing: 10

            Button {
                id: openButton
                objectName: "emptyOpen"
                text: qsTr("Open report")
                highlighted: true
                focusPolicy: Qt.NoFocus
                Material.roundedScale: theme.radius
                onClicked: empty.openRequested()
                // A highlighted button colors its caption by Material's own
                // rule, not Material.foreground, so it can't read on every accent.
                // Drawn here rather than by Material, whose shadow layer doesn't
                // render everywhere, so the accent always shows.
                background: Rectangle {
                    implicitWidth: 96
                    implicitHeight: 40
                    radius: theme.radius
                    color: openButton.pressed ? Qt.darker(theme.accent, 1.15)
                         : openButton.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                }
                contentItem: Label {
                    text: openButton.text
                    font: openButton.font
                    color: theme.accentForeground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
            Button {
                text: qsTr("Paste text")
                focusPolicy: Qt.NoFocus
                Material.roundedScale: theme.radius
                onClicked: empty.pasteRequested()
            }
            Button {
                text: qsTr("Add by hand")
                focusPolicy: Qt.NoFocus
                Material.roundedScale: theme.radius
                onClicked: empty.addRequested()
            }
        }

        Label {
            text: qsTr("Press ? for keyboard shortcuts")
            color: theme.colors.muted
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
            Layout.topMargin: 8
        }
    }
}
