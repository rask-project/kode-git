pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

import Rask.Controls
import Rask.Platform

import KodePlugins.Git

// The Git page's bar while git is stopped in the middle of a merge, rebase,
// cherry-pick or revert (docs/GIT.md, "Conflicts"): what it is, how far, the
// conflicts left; Continue (once none is left), Skip, Abort (asked, the title's ×).
Rectangle {
    id: bar

    required property RepositoryState operation
    required property int conflicts

    signal abortAsked

    readonly property var icons: ({
            [RepositoryState.Merge]: "arrow.triangle.merge",
            [RepositoryState.Rebase]: "arrow.triangle.branch",
            [RepositoryState.CherryPick]: "arrow.right.circle",
            [RepositoryState.Revert]: "arrow.uturn.backward.circle"
        })

    implicitHeight: content.implicitHeight + 16
    radius: 8
    color: Qt.alpha("#e0903a", 0.16)
    border.width: 1
    border.color: Qt.alpha("#e0903a", 0.45)

    ColumnLayout {
        id: content

        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            IconImage {
                name: bar.icons[bar.operation.operation] ?? "exclamationmark.triangle"
                sourceSize: Qt.size(14, 14)
                color: "#e0903a"
            }
            Label {
                Layout.fillWidth: true
                text: bar.operation.title
                elide: Text.ElideMiddle
                font.pixelSize: 12
                font.weight: Font.DemiBold
                color: SystemColors.label
            }
            BusyIndicator {
                visible: bar.operation.busy
                running: visible
                Layout.preferredWidth: 14
                Layout.preferredHeight: 14
            }
            BarButton {
                implicitWidth: 22
                implicitHeight: 22
                enabled: !bar.operation.busy
                icon.name: "xmark.circle"
                icon.width: 16
                icon.height: 16
                toolTip: qsTr("Abort…")
                onClicked: bar.abortAsked()
            }
        }
        Label {
            Layout.fillWidth: true
            text: [bar.operation.progress, bar.conflicts > 1 ? qsTr("%1 files with conflicts").arg(bar.conflicts) : bar.conflicts === 1 ? qsTr("1 file with conflicts") : qsTr("No conflicts left")].filter(part => part !== "").join(" · ")
            elide: Text.ElideRight
            font.pixelSize: 11
            color: bar.conflicts > 0 ? "#e0504a" : SystemColors.secondaryLabel
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            // They share the row alike: the sidebar can be narrow.
            Button {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: qsTr("Continue")
                enabled: bar.conflicts === 0 && !bar.operation.busy
                onClicked: bar.operation.continueOperation()
            }
            Button {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                visible: bar.operation.canSkip
                text: qsTr("Skip")
                enabled: !bar.operation.busy
                onClicked: bar.operation.skip()
            }
        }
    }
}
