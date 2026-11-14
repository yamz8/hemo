import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Adds a result by hand, or corrects one read from a report.
Popup {
    id: dialog
    property bool rightToLeft: false
    // The result being edited, or -1 when adding.
    property int editing: -1
    readonly property var marker: markerBox.currentIndex >= 0 ? backend.markers[markerBox.currentIndex] : null

    modal: true
    focus: true
    padding: 24
    width: Math.min(460, parent ? parent.width - 32 : 460)
    Material.roundedScale: theme.radius
    Overlay.modal: Rectangle { color: Qt.rgba(0, 0, 0, 0.55) }
    background: Rectangle {
        color: theme.background
        border.color: theme.colors.selection
        radius: theme.radius
    }

    function indexOf(id) {
        for (let i = 0; i < backend.markers.length; ++i)
            if (backend.markers[i].id === id)
                return i
        return 0
    }

    function startAdd() {
        editing = -1
        backend.clearProblem()
        markerBox.currentIndex = 0
        unitBox.currentIndex = marker ? marker.unit : 0
        valueField.text = ""
        lowField.text = ""
        highField.text = ""
        open()
        markerBox.forceActiveFocus()
    }

    function startEdit(result) {
        editing = result.index
        backend.clearProblem()
        markerBox.currentIndex = indexOf(result.marker)
        unitBox.currentIndex = result.enteredUnit
        valueField.text = result.enteredValue
        lowField.text = result.labLow
        highField.text = result.labHigh
        open()
        valueField.forceActiveFocus()
        valueField.selectAll()
    }

    function submit() {
        if (!marker)
            return
        const ok = editing >= 0
            ? backend.updateResult(editing, marker.id, valueField.text, unitBox.currentIndex, lowField.text, highField.text)
            : backend.addResult(marker.id, valueField.text, unitBox.currentIndex, lowField.text, highField.text)
        if (ok)
            close()
    }

    onClosed: backend.clearProblem()

    contentItem: ColumnLayout {
        spacing: 12
        // A popup is not an Item and doesn't inherit the window's mirroring,
        // so its content opts in.
        LayoutMirroring.enabled: dialog.rightToLeft
        LayoutMirroring.childrenInherit: true

        Label {
            text: dialog.editing >= 0 ? qsTr("Edit result") : qsTr("Add a result")
            font.pixelSize: 18
            font.bold: true
        }

        ComboBox {
            id: markerBox
            objectName: "markerBox"
            Layout.fillWidth: true
            Material.roundedScale: theme.radius
            model: backend.markers
            textRole: "name"
            valueRole: "id"
            onActivated: unitBox.currentIndex = dialog.marker ? dialog.marker.unit : 0
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            TextField {
                id: valueField
                onAccepted: dialog.submit()
                objectName: "valueField"
                Layout.fillWidth: true
                placeholderText: qsTr("Result")
                Material.roundedScale: theme.radius
                inputMethodHints: Qt.ImhFormattedNumbersOnly
            }
            ComboBox {
                id: unitBox
                objectName: "unitBox"
                Layout.preferredWidth: 170
                Material.roundedScale: theme.radius
                model: dialog.marker ? dialog.marker.units : []
            }
        }

        Label {
            text: qsTr("The lab's range, if the report gives one")
            color: theme.colors.muted
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            TextField {
                id: lowField
                onAccepted: dialog.submit()
                objectName: "lowField"
                Layout.fillWidth: true
                placeholderText: qsTr("From")
                Material.roundedScale: theme.radius
                inputMethodHints: Qt.ImhFormattedNumbersOnly
            }
            TextField {
                id: highField
                onAccepted: dialog.submit()
                objectName: "highField"
                Layout.fillWidth: true
                placeholderText: qsTr("To")
                Material.roundedScale: theme.radius
                inputMethodHints: Qt.ImhFormattedNumbersOnly
            }
        }

        Label {
            objectName: "editorProblem"
            visible: text !== ""
            text: dialog.opened ? backend.problem : ""
            color: theme.colors.red
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            Layout.topMargin: 4
            spacing: 8
            Button {
                text: qsTr("Cancel")
                flat: true
                Material.roundedScale: theme.radius
                onClicked: dialog.close()
            }
            Button {
                id: saveButton
                objectName: "saveButton"
                text: dialog.editing >= 0 ? qsTr("Save") : qsTr("Add")
                highlighted: true
                Material.roundedScale: theme.radius
                onClicked: dialog.submit()
                // Drawn here rather than by Material, whose shadow layer doesn't
                // render everywhere, so the accent always shows.
                background: Rectangle {
                    implicitWidth: 96
                    implicitHeight: 40
                    radius: theme.radius
                    color: saveButton.pressed ? Qt.darker(theme.accent, 1.15)
                         : saveButton.hovered ? Qt.lighter(theme.accent, 1.08) : theme.accent
                }
                contentItem: Label {
                    text: saveButton.text
                    font: saveButton.font
                    color: theme.accentForeground
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
    }
}
