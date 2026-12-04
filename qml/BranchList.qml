pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

import Rask.Controls
import Rask.Platform

import KodePlugins.Git

// The Git page's Branches section (docs/GIT.md, "The Git page"): the local
// branches, the current one first and checked, each against its upstream;
// then the remotes' (shown by their title). A click switches to one; a
// right click: Switch (Open Its Worktree when checked out in another),
// Merge into Current, Rebase Current onto, Compare with Current (the files
// that differ, under the title, each a click to its diff), Pull, Push (or
// Publish), New Branch From…, Set Upstream…, Rename…, Delete….
Column {
    id: section

    required property Branches branches
    property bool collapsed: false

    // The page asks: a name for a new branch from `from` (empty: HEAD),
    // another name for `name`, whether to delete `name`.
    signal newBranchAsked(string from)
    signal renameAsked(string name)
    signal upstreamAsked(string name, string upstream)
    signal deleteAsked(string name)
    signal rebaseAsked(string name)

    SectionTitle {
        width: section.width
        gap: 8
        text: qsTr("Branches")
        iconName: "arrow.triangle.branch"
        iconColor: "#a371f7"
        count: section.branches.localCount
        collapsed: section.collapsed
        onToggled: section.collapsed = !section.collapsed

        BarButton {
            implicitWidth: 22
            implicitHeight: 22
            icon.name: "plus"
            icon.width: 16
            icon.height: 16
            toolTip: qsTr("New Branch…")
            onClicked: section.newBranchAsked("")
        }
    }

    // Compare with Current: the branch compared, its files.
    Loader {
        active: !section.collapsed && section.branches.compared !== ""
        visible: active
        width: section.width

        sourceComponent: Column {
            width: section.width
            bottomPadding: 4

            Item {
                width: section.width
                height: 24

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 8
                    spacing: 5

                    IconImage {
                        name: "arrow.left.arrow.right"
                        sourceSize: Qt.size(11, 11)
                        color: SystemColors.secondaryLabel
                    }
                    Label {
                        Layout.fillWidth: true
                        text: section.branches.comparing ? qsTr("Comparing with “%1”…").arg(section.branches.compared) : (section.branches.comparedFiles.length === 0 ? qsTr("Same files as “%1”").arg(section.branches.compared) : qsTr("%1 files differ from “%2”").arg(section.branches.comparedFiles.length).arg(section.branches.compared))
                        elide: Text.ElideMiddle
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        color: SystemColors.secondaryLabel
                    }
                    BarButton {
                        implicitWidth: 20
                        implicitHeight: 20
                        icon.name: "xmark"
                        icon.width: 10
                        icon.height: 10
                        toolTip: qsTr("Close the Comparison")
                        onClicked: section.branches.compareWithCurrent("")
                    }
                }
            }

            Repeater {
                model: section.branches.comparedFiles

                delegate: ChangedFileRow {
                    required property var modelData

                    width: section.width
                    path: modelData.path
                    oldPath: modelData.oldPath
                    status: modelData.status
                    onClicked: section.branches.compareFile(modelData.path, modelData.oldPath, modelData.status)
                }
            }
        }
    }

    Repeater {
        model: section.collapsed ? null : section.branches

        delegate: Item {
            id: row

            required property string name
            required property string upstream
            required property string worktree
            required property int ahead
            required property int behind
            required property bool current
            required property bool remote
            required property bool gone
            required property bool isTitle

            width: section.width
            height: 24

            HoverHandler {
                id: hover
            }

            TapHandler {
                onTapped: {
                    if (row.isTitle)
                        section.branches.remotesShown = !section.branches.remotesShown;
                    else if (row.worktree !== "" && !row.current)
                        section.branches.openWorktree(row.name);
                    else if (!row.current)
                        section.branches.switchTo(row.name);
                }
            }

            TapHandler {
                acceptedButtons: Qt.RightButton
                enabled: !row.isTitle
                onTapped: {
                    branchMenu.name = row.name;
                    branchMenu.upstream = row.upstream;
                    branchMenu.remote = row.remote;
                    branchMenu.current = row.current;
                    branchMenu.worktree = row.worktree;
                    branchMenu.popup();
                }
            }

            Rectangle {
                anchors.fill: parent
                anchors.leftMargin: 6
                anchors.rightMargin: 6
                radius: 5
                color: hover.hovered && !row.isTitle && !row.current ? Qt.alpha(SystemColors.label, 0.08) : "transparent"
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: row.isTitle ? 20 : 26
                anchors.rightMargin: 12
                spacing: 5

                IconImage {
                    name: row.isTitle ? (section.branches.remotesShown ? "chevron.down" : "chevron.right") : (row.current ? "checkmark" : (row.remote ? "cloud" : "arrow.triangle.branch"))
                    sourceSize: row.isTitle ? Qt.size(10, 10) : Qt.size(11, 11)
                    color: row.current ? SystemColors.controlAccent : SystemColors.secondaryLabel
                }
                Label {
                    Layout.fillWidth: true
                    text: row.isTitle ? qsTr("Remote Branches") : row.name
                    elide: Text.ElideMiddle
                    font.pixelSize: row.isTitle ? 11 : 12
                    font.weight: row.current || row.isTitle ? Font.DemiBold : Font.Normal
                    color: row.isTitle ? SystemColors.secondaryLabel : SystemColors.label
                }
                // Checked out in another worktree; its upstream gone; against it.
                Label {
                    visible: !row.isTitle && (row.worktree !== "" && !row.current || row.gone || row.ahead > 0 || row.behind > 0)
                    text: row.gone ? qsTr("gone") : (row.worktree !== "" && !row.current ? qsTr("worktree") : [row.ahead > 0 ? `↑${row.ahead}` : "", row.behind > 0 ? `↓${row.behind}` : ""].filter(part => part !== "").join(" "))
                    font.pixelSize: 11
                    color: SystemColors.tertiaryLabel
                }
                Label {
                    visible: row.isTitle
                    Layout.preferredWidth: 16
                    horizontalAlignment: Text.AlignRight
                    text: section.branches.remoteCount
                    font.pixelSize: 11
                    color: SystemColors.secondaryLabel
                }
            }
        }
    }

    Menu {
        id: branchMenu

        property string name
        property string upstream
        property bool remote
        property bool current
        // Checked out in another worktree: opened there, not switched to.
        property string worktree
        readonly property bool elsewhere: branchMenu.worktree !== "" && !branchMenu.current

        popupType: Popup.Native

        MenuItem {
            text: branchMenu.elsewhere ? qsTr("Open Its Worktree") : qsTr("Switch to “%1”").arg(branchMenu.name)
            enabled: !branchMenu.current
            onTriggered: {
                if (branchMenu.elsewhere)
                    section.branches.openWorktree(branchMenu.name);
                else
                    section.branches.switchTo(branchMenu.name);
            }
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Merge “%1” into Current").arg(branchMenu.name)
            enabled: !branchMenu.current
            onTriggered: section.branches.merge(branchMenu.name)
        }
        MenuItem {
            text: qsTr("Rebase Current onto “%1”…").arg(branchMenu.name)
            enabled: !branchMenu.current
            onTriggered: section.rebaseAsked(branchMenu.name)
        }
        MenuItem {
            text: qsTr("Compare with Current")
            enabled: !branchMenu.current
            onTriggered: section.branches.compareWithCurrent(branchMenu.name)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Pull")
            enabled: !branchMenu.remote && branchMenu.upstream !== ""
            onTriggered: section.branches.pull(branchMenu.name)
        }
        MenuItem {
            text: branchMenu.upstream !== "" ? qsTr("Push") : qsTr("Publish Branch")
            enabled: !branchMenu.remote
            onTriggered: section.branches.push(branchMenu.name)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("New Branch From “%1”…").arg(branchMenu.name)
            onTriggered: section.newBranchAsked(branchMenu.name)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Set Upstream…")
            enabled: !branchMenu.remote
            onTriggered: section.upstreamAsked(branchMenu.name, branchMenu.upstream)
        }
        MenuItem {
            text: qsTr("Rename…")
            enabled: !branchMenu.remote
            onTriggered: section.renameAsked(branchMenu.name)
        }
        MenuItem {
            text: qsTr("Delete…")
            enabled: !branchMenu.remote && !branchMenu.current
            onTriggered: section.deleteAsked(branchMenu.name)
        }
    }
}
