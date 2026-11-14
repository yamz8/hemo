import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// One result in full: the value against its range, what the test measures,
// what a high or low value commonly goes with, and the report's own line.
Item {
    id: root
    property var result: null
    property color statusColor: theme.colors.muted
    signal editRequested()
    signal removeRequested()

    readonly property bool isHigh: result && result.status === "high"
    readonly property bool isLow: result && result.status === "low"

    ScrollView {
        id: scroll
        anchors.fill: parent
        contentWidth: availableWidth
        visible: root.result !== null

        ColumnLayout {
            width: scroll.availableWidth
            spacing: 6

            Label {
                Layout.fillWidth: true
                Layout.topMargin: 24
                Layout.leftMargin: 28
                Layout.rightMargin: 28
                text: root.result ? root.result.categoryName : ""
                color: theme.colors.muted
                font.pixelSize: 12
                font.capitalization: Font.AllUppercase
            }

            Label {
                objectName: "detailName"
                Layout.fillWidth: true
                Layout.leftMargin: 28
                Layout.rightMargin: 28
                text: root.result ? root.result.name : ""
                font.pixelSize: 24
                font.bold: true
                wrapMode: Text.Wrap
            }

            RowLayout {
                Layout.leftMargin: 28
                Layout.rightMargin: 28
                Layout.topMargin: 6
                spacing: 12

                Label {
                    objectName: "detailValue"
                    text: root.result ? root.result.value : ""
                    font.pixelSize: 36
                    font.bold: true
                    color: root.isHigh || root.isLow ? root.statusColor : theme.foreground
                }
                Label {
                    text: root.result ? root.result.unit : ""
                    font.pixelSize: 16
                    color: theme.colors.muted
                    Layout.alignment: Qt.AlignBaseline
                }
                Rectangle {
                    Layout.leftMargin: 6
                    Layout.alignment: Qt.AlignVCenter
                    implicitWidth: statusLabel.implicitWidth + 20
                    implicitHeight: statusLabel.implicitHeight + 8
                    radius: Math.min(4, theme.radius)
                    color: Qt.alpha(root.statusColor, 0.18)
                    Label {
                        id: statusLabel
                        objectName: "detailStatus"
                        anchors.centerIn: parent
                        text: root.result ? root.result.statusText : ""
                        color: root.statusColor
                        font.bold: true
                    }
                }
            }

            RangeBar {
                Layout.fillWidth: true
                Layout.leftMargin: 28
                Layout.rightMargin: 28
                Layout.topMargin: 10
                Layout.maximumWidth: 520
                visible: root.result && root.result.position >= 0
                position: root.result ? root.result.position : -1
                hasLow: root.result ? root.result.hasLow : true
                hasHigh: root.result ? root.result.hasHigh : true
                color: root.statusColor
            }

            Label {
                objectName: "detailRange"
                Layout.fillWidth: true
                Layout.leftMargin: 28
                Layout.rightMargin: 28
                visible: text !== ""
                text: root.result && root.result.range ? qsTr("%1: %2").arg(root.result.rangeNote).arg(root.result.range) : ""
                color: theme.colors.muted
                wrapMode: Text.Wrap
            }

            Label {
                objectName: "unitNote"
                Layout.fillWidth: true
                Layout.leftMargin: 28
                Layout.rightMargin: 28
                visible: text !== ""
                text: root.result ? root.result.unitNote : ""
                color: theme.colors.yellow
                wrapMode: Text.Wrap
            }

            Section {
                title: qsTr("What it measures")
                body: root.result ? root.result.about : ""
            }
            Section {
                title: qsTr("When it's high")
                body: root.result ? root.result.high : ""
                emphasized: root.isHigh
            }
            Section {
                title: qsTr("When it's low")
                body: root.result ? root.result.low : ""
                emphasized: root.isLow
            }
            Section {
                title: qsTr("From the report")
                body: !root.result ? "" : root.result.manual ? qsTr("Added by hand.") : root.result.line
                monospace: root.result && !root.result.manual
            }

            RowLayout {
                Layout.leftMargin: 20
                Layout.rightMargin: 28
                Layout.topMargin: 12
                Layout.bottomMargin: 24
                spacing: 4
                Button {
                    objectName: "editButton"
                    text: qsTr("Edit")
                    flat: true
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    onClicked: root.editRequested()
                }
                Button {
                    text: qsTr("Remove")
                    flat: true
                    focusPolicy: Qt.NoFocus
                    Material.roundedScale: theme.radius
                    onClicked: root.removeRequested()
                }
            }
        }
    }

    component Section: ColumnLayout {
        id: section
        property string title
        property string body
        property bool emphasized: false
        property bool monospace: false
        Layout.fillWidth: true
        Layout.leftMargin: 28
        Layout.rightMargin: 28
        Layout.topMargin: 14
        spacing: 4
        visible: body !== ""

        Label {
            text: section.title
            font.bold: true
            color: section.emphasized ? root.statusColor : theme.foreground
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        Label {
            text: section.body
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Layout.maximumWidth: 640
            color: section.emphasized ? theme.foreground : Qt.alpha(theme.foreground, 0.8)
            font.family: section.monospace ? "monospace" : Qt.application.font.family
            font.pixelSize: section.monospace ? 12 : 14
            lineHeight: 1.15
        }
    }
}
