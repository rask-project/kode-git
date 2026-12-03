pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Rask.Controls
import Rask.Platform

import KodePlugins.Git

// Git Output, a panel page (docs/GIT.md, "Output"): each git command the
// plugin ran, as typed, its folder and time, its output; errors in red.
// Follows the newest while the list is at its end.
Item {
    id: page

    // The window's, from Kode.
    property url folder

    readonly property font mono: Qt.font({
        family: "Menlo",
        pixelSize: 11
    })

    ListView {
        id: list

        // At the end before a new entry: it follows.
        property bool following: true

        anchors.fill: parent
        anchors.margins: 6
        // The Clear button's column.
        anchors.rightMargin: 34
        clip: true
        model: OutputLog
        spacing: 8
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: OverlayScrollBar {}

        onMovementEnded: list.following = list.atYEnd
        // An entry's output arrives when its command ends: its height changes too.
        onContentHeightChanged: {
            if (list.following && !list.moving)
                Qt.callLater(list.positionViewAtEnd);
        }
        Component.onCompleted: list.positionViewAtEnd()

        delegate: Column {
            id: entry

            required property string command
            required property string folder
            required property string time
            required property string output
            required property string error
            required property bool failed
            required property bool running

            width: ListView.view.width - 8
            spacing: 2

            RowLayout {
                width: parent.width
                spacing: 8

                Label {
                    Layout.fillWidth: true
                    text: "$ " + entry.command
                    elide: Text.ElideRight
                    font: page.mono
                    color: entry.failed ? "#e0504a" : SystemColors.label
                }
                BusyIndicator {
                    visible: entry.running
                    running: visible
                    Layout.preferredWidth: 12
                    Layout.preferredHeight: 12
                }
                Label {
                    text: `${entry.folder} · ${entry.time}`
                    elide: Text.ElideLeft
                    Layout.maximumWidth: entry.width / 2
                    font.pixelSize: 11
                    color: SystemColors.tertiaryLabel
                }
            }
            TextEdit {
                width: parent.width
                visible: text !== ""
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                textFormat: TextEdit.PlainText
                text: entry.output
                font: page.mono
                color: SystemColors.secondaryLabel
            }
            TextEdit {
                width: parent.width
                visible: text !== ""
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                textFormat: TextEdit.PlainText
                text: entry.error
                font: page.mono
                color: entry.failed ? "#e0504a" : SystemColors.secondaryLabel
            }
        }
    }

    Label {
        anchors.centerIn: parent
        visible: list.count === 0
        text: qsTr("No git commands run yet.")
        color: SystemColors.secondaryLabel
    }

    BarButton {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 6
        visible: list.count > 0
        implicitWidth: 22
        implicitHeight: 22
        icon.name: "trash"
        icon.width: 14
        icon.height: 14
        toolTip: qsTr("Clear")
        onClicked: OutputLog.clear()
    }
}
