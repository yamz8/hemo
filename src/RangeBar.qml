import QtQuick

// Where a value sits: the range is the middle half of the bar, and the dot is
// the value, so below, inside, and above read at a glance.
Item {
    id: bar
    property real position: -1
    property color color: theme.accent
    property bool hasLow: true
    property bool hasHigh: true
    implicitHeight: 10

    Rectangle {
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: 4
        radius: 2
        color: theme.colors.selection
    }

    // The range. Its position is computed, so it mirrors itself.
    Rectangle {
        readonly property real start: bar.hasLow ? 0.25 : 0
        readonly property real end: bar.hasHigh ? 0.75 : 1
        anchors.verticalCenter: parent.verticalCenter
        x: (bar.LayoutMirroring.enabled ? 1 - end : start) * bar.width
        width: (end - start) * bar.width
        height: 4
        radius: 2
        color: theme.colors.green
        opacity: 0.55
    }

    Rectangle {
        visible: bar.position >= 0
        anchors.verticalCenter: parent.verticalCenter
        readonly property real at: bar.LayoutMirroring.enabled ? 1 - bar.position : bar.position
        x: at * bar.width - width / 2
        width: bar.height
        height: bar.height
        radius: width / 2
        color: bar.color
        border.color: theme.background
        border.width: 2
    }
}
