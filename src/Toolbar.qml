import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// The title, where the results came from, the ways to get results in, and
// how they're shown.
Item {
    id: bar
    // The choices of how results are shown move to a row of their own when
    // the window is too narrow for one row, as when tiled beside another.
    readonly property bool wrapped: width < mainRow.anchors.leftMargin + mainRow.anchors.rightMargin
                                          + brand.implicitWidth + actions.implicitWidth
                                          + choices.implicitWidth + 3 * mainRow.spacing + 120
    implicitHeight: wrapped ? 100 : 56

    signal openRequested()
    signal pasteRequested()
    signal addRequested()

    RowLayout {
        id: mainRow
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 56
        anchors.leftMargin: 16
        anchors.rightMargin: 12
        spacing: 6

        RowLayout {
            id: brand
            spacing: 10
            // Narrower still, the name gives its room to the buttons.
            visible: bar.width >= mainRow.anchors.leftMargin + mainRow.anchors.rightMargin + implicitWidth
                                 + actions.implicitWidth + 2 * mainRow.spacing + 40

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
            }
        }

        Label {
            objectName: "source"
            text: backend.source
            color: theme.colors.muted
            elide: Text.ElideMiddle
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.leftMargin: 8
            Layout.rightMargin: 4
        }

        RowLayout {
            id: actions
            spacing: 6
            BarButton { objectName: "openButton"; text: qsTr("Open report"); onClicked: bar.openRequested() }
            BarButton { text: qsTr("Paste"); onClicked: bar.pasteRequested() }
            BarButton { objectName: "addButton"; text: qsTr("Add result"); onClicked: bar.addRequested() }
        }

        Rectangle {
            visible: !bar.wrapped
            Layout.preferredWidth: 1
            Layout.preferredHeight: 28
            Layout.leftMargin: 6
            Layout.rightMargin: 6
            color: theme.colors.selection
        }
    }

    // The second row, when wrapped.
    RowLayout {
        id: secondRow
        anchors.top: mainRow.bottom
        anchors.topMargin: -8
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 8
        anchors.rightMargin: 12
        height: 44
        visible: bar.wrapped
    }

    RowLayout {
        id: choices
        parent: bar.wrapped ? secondRow : mainRow
        spacing: 6
        // In a row of their own they share it, shrinking when they must.
        Layout.fillWidth: bar.wrapped

        BarComboBox {
            objectName: "units"
            Layout.fillWidth: bar.wrapped
            Layout.maximumWidth: implicitWidth
            Layout.minimumWidth: 80
            model: [qsTr("Units as reported"), qsTr("SI units"), qsTr("US units")]
            currentIndex: backend.unitSystem
            onActivated: i => backend.unitSystem = i
        }

        BarComboBox {
            objectName: "ranges"
            Layout.fillWidth: bar.wrapped
            Layout.maximumWidth: implicitWidth
            Layout.minimumWidth: 80
            model: [qsTr("Ranges for any adult"), qsTr("Ranges for women"), qsTr("Ranges for men")]
            currentIndex: backend.sex
            onActivated: i => backend.sex = i
        }
    }

    // A choice that looks like the toolbar's buttons, not a form field.
    component BarComboBox: ComboBox {
        id: combo
        focusPolicy: Qt.NoFocus
        Material.roundedScale: theme.radius
        // As wide as its longest choice, so picking one doesn't move the others.
        TextMetrics {
            id: widest
            font: combo.font
            text: combo.model ? combo.model.reduce((a, b) => b.length > a.length ? b : a, "") : ""
        }
        // A label that ends in an ellipsis when the menu has to shrink.
        contentItem: Item {
            implicitWidth: Math.ceil(widest.advanceWidth) + 16
            implicitHeight: comboLabel.implicitHeight
            Label {
                id: comboLabel
                anchors.fill: parent
                leftPadding: 12
                rightPadding: 4
                text: combo.displayText
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
                font: combo.font
            }
        }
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
