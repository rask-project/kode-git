pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Rask.Controls
import Rask.Platform

// A file a commit or a comparison changed: its name, its folder, its status
// letter (A, M, D, R…) in its color; a click asks for its diff.
Item {
    id: row

    required property string path
    property string oldPath
    property string status
    property real indent: 27

    readonly property string name: row.path.split("/").pop()
    readonly property string folder: row.path.substring(0, row.path.length - row.name.length - 1)
    readonly property var statusColors: ({
            "A": "#3aa856",
            "M": "#d8a032",
            "D": "#e0504a",
            "R": "#3a8ad8",
            "C": "#3a8ad8",
            "T": "#d8a032"
        })

    signal clicked

    height: 22

    HoverHandler {
        id: hover
    }

    HelpTag {
        text: row.oldPath !== "" ? `${row.oldPath} → ${row.path}` : row.path
    }

    TapHandler {
        onTapped: row.clicked()
    }

    Rectangle {
        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        radius: 5
        color: hover.hovered ? Qt.alpha(SystemColors.label, 0.08) : "transparent"
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: row.indent
        anchors.rightMargin: 12
        spacing: 4

        Label {
            Layout.preferredWidth: implicitWidth
            Layout.minimumWidth: Math.min(implicitWidth, 48)
            text: row.name
            elide: Text.ElideMiddle
            font.pixelSize: 12
            color: SystemColors.label
        }
        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: 0
            text: row.folder
            elide: Text.ElideLeft
            font.pixelSize: 11
            color: SystemColors.tertiaryLabel
        }
        Label {
            text: row.status
            font.pixelSize: 11
            font.weight: Font.DemiBold
            color: row.statusColors[row.status] ?? SystemColors.secondaryLabel
        }
    }
}
