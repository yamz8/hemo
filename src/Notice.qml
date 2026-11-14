import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Says what went wrong, until dismissed or a while has passed.
Rectangle {
    id: notice
    property string text
    signal dismissed()

    visible: text !== ""
    width: Math.min(row.implicitWidth + 32, (parent ? parent.width : 600) - 32)
    height: row.implicitHeight + 20
    radius: theme.radius
    color: theme.colors.selection
    border.color: theme.colors.red

    onTextChanged: if (text !== "") hide.restart()
    Timer { id: hide; interval: 10000; onTriggered: notice.dismissed() }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 8
        spacing: 8
        Label {
            objectName: "noticeText"
            text: notice.text
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Layout.maximumWidth: 560
        }
        ToolButton {
            text: "✕"
            focusPolicy: Qt.NoFocus
            onClicked: notice.dismissed()
        }
    }
}
