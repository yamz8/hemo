import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The title, where the results came from, the ways to get results in, and
// how they're shown.
Item {
    id: bar
    implicitHeight: 56

    signal openRequested()
    signal pasteRequested()
    signal addRequested()

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        anchors.rightMargin: 12
        spacing: 6

        Image {
            source: "qrc:/hemo.svg"
            sourceSize: Qt.size(26, 26)
            Layout.preferredWidth: 26
            Layout.preferredHeight: 26
        }

        Label {
            text: "Hemo"
            font.pixelSize: 18
            font.bold: true
            Layout.leftMargin: 4
        }

        Label {
            objectName: "source"
            text: backend.source
            color: theme.colors.muted
            elide: Text.ElideMiddle
            Layout.fillWidth: true
            Layout.leftMargin: 8
        }

        BarButton { objectName: "openButton"; text: qsTr("Open report"); onClicked: bar.openRequested() }
        BarButton { text: qsTr("Paste"); onClicked: bar.pasteRequested() }
        BarButton { objectName: "addButton"; text: qsTr("Add result"); onClicked: bar.addRequested() }

        Rectangle {
            Layout.preferredWidth: 1
            Layout.preferredHeight: 28
            Layout.leftMargin: 6
            Layout.rightMargin: 6
            color: theme.colors.selection
        }

        BarComboBox {
            objectName: "units"
            model: [qsTr("Units as reported"), qsTr("SI units"), qsTr("US units")]
            currentIndex: backend.unitSystem
            onActivated: i => backend.unitSystem = i
            implicitContentWidthPolicy: ComboBox.WidestText
        }

        BarComboBox {
            objectName: "ranges"
            model: [qsTr("Ranges for any adult"), qsTr("Ranges for women"), qsTr("Ranges for men")]
            currentIndex: backend.sex
            onActivated: i => backend.sex = i
            implicitContentWidthPolicy: ComboBox.WidestText
        }
    }

    // A choice that looks like the toolbar's buttons, not a form field.
    component BarComboBox: ComboBox {
        id: combo
        focusPolicy: Qt.NoFocus
        Material.roundedScale: theme.radius
        background: Rectangle {
            implicitWidth: 120
            implicitHeight: 36
            radius: Math.min(4, theme.radius)
            color: combo.pressed || combo.popup.visible ? theme.colors.selection
                 : combo.hovered ? Qt.alpha(theme.colors.selection, 0.6) : "transparent"
        }
    }

    component BarButton: Button {
        flat: true
        focusPolicy: Qt.NoFocus
        Material.roundedScale: theme.radius
    }
}
