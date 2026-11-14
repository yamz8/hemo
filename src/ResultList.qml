import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// Every result, grouped by what it's about, with its value and verdict.
Item {
    id: root
    property alias currentIndex: view.currentIndex
    property var statusColor
    readonly property real statusWidth: Math.min(160, Math.max(56, statusMetrics.width + 4))

    // The verdicts are the same few words for every row; measure the longest.
    TextMetrics {
        id: statusMetrics
        font.pixelSize: 12
        text: {
            const words = backend.results.map(r => r.statusText)
            return words.reduce((a, b) => b.length > a.length ? b : a, "")
        }
    }
    signal picked(int index)

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Label {
            objectName: "summary"
            Layout.fillWidth: true
            Layout.margins: 16
            Layout.bottomMargin: 8
            text: {
                const out = backend.lowCount + backend.highCount
                const total = qsTr("%Ln results", "", backend.results.length)
                return out === 0 ? qsTr("%1, all in range").arg(total)
                                 : qsTr("%1, %2").arg(total).arg(qsTr("%Ln out of range", "", out))
            }
            color: theme.colors.muted
            elide: Text.ElideRight
        }

        ListView {
            id: view
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: backend.results
            boundsBehavior: Flickable.StopAtBounds
            highlightMoveDuration: 0
            ScrollBar.vertical: ScrollBar {}

            section.property: "categoryName"
            section.delegate: Item {
                required property string section
                width: ListView.view.width
                height: 34
                Label {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    anchors.bottomMargin: 6
                    text: section
                    color: theme.accent
                    font.pixelSize: 12
                    font.bold: true
                    font.capitalization: Font.AllUppercase
                    elide: Text.ElideRight
                }
            }

            delegate: Item {
                id: row
                required property var modelData
                required property int index
                width: ListView.view.width
                height: 48

                Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    radius: Math.min(4, theme.radius)
                    color: row.ListView.isCurrentItem ? theme.colors.selection
                         : hover.hovered ? Qt.alpha(theme.colors.selection, 0.5) : "transparent"
                }

                HoverHandler { id: hover }
                TapHandler { onTapped: root.picked(row.index) }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 12

                    Rectangle {
                        Layout.preferredWidth: 8
                        Layout.preferredHeight: 8
                        radius: 4
                        color: root.statusColor(row.modelData.status)
                    }

                    Label {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        elide: Text.ElideRight
                    }

                    Label {
                        text: row.modelData.value + (row.modelData.unit ? " " + row.modelData.unit : "")
                        font.bold: row.modelData.status === "low" || row.modelData.status === "high"
                        color: row.modelData.status === "low" || row.modelData.status === "high"
                               ? root.statusColor(row.modelData.status) : theme.foreground
                    }

                    Label {
                        // As wide as the longest verdict in this language, so
                        // the column lines up and nothing is cut off.
                        Layout.preferredWidth: root.statusWidth
                        text: row.modelData.statusText
                        color: root.statusColor(row.modelData.status)
                        font.pixelSize: 12
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }
}
