pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

import Rask.Controls
import Rask.Platform

import KodePlugins.Git

// The Git page's Worktrees section (docs/GIT.md, "Worktrees"): each
// worktree's folder and branch, a dot while it has changes, ↑ ↓ against its
// upstream, the main one marked and the window's checked; a click opens it
// in its window (a new one), a right click: Open in This Window, Reveal in
// Finder, Copy Path, Lock…/Unlock, Remove…. The title: + (New Worktree…),
// Prune and Repair in its menu.
Column {
    id: section

    required property Worktrees worktrees
    property bool collapsed: false

    signal newWorktreeAsked
    signal lockAsked(string path)
    signal removeAsked(string path)

    SectionTitle {
        width: section.width
        gap: 8
        text: qsTr("Worktrees")
        iconName: "square.stack.3d.up"
        iconColor: "#3aa8c1"
        count: section.worktrees.count
        collapsed: section.collapsed
        onToggled: section.collapsed = !section.collapsed

        BarButton {
            id: moreButton

            implicitWidth: 22
            implicitHeight: 22
            icon.name: "ellipsis"
            icon.width: 16
            icon.height: 16
            toolTip: qsTr("More")
            onClicked: titleMenu.popup(moreButton, 0, moreButton.height)
        }
        BarButton {
            implicitWidth: 22
            implicitHeight: 22
            icon.name: "plus"
            icon.width: 16
            icon.height: 16
            toolTip: qsTr("New Worktree…")
            onClicked: section.newWorktreeAsked()
        }
    }

    Repeater {
        model: section.collapsed ? null : section.worktrees

        delegate: Item {
            id: row

            required property string path
            required property string name
            required property string branch
            required property int ahead
            required property int behind
            required property bool changed
            required property bool current
            required property bool main
            required property bool locked
            required property string lockReason
            required property bool missing
            required property bool hasUpstream
            required property bool busy

            width: section.width
            height: 24
            opacity: row.missing ? 0.5 : 1

            HoverHandler {
                id: hover
            }

            HelpTag {
                text: row.path + (row.locked && row.lockReason !== "" ? "\n" + qsTr("Locked: %1").arg(row.lockReason) : "")
            }

            TapHandler {
                enabled: !row.missing && !row.current
                onTapped: section.worktrees.open(row.path, false)
            }

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: {
                    worktreeMenu.path = row.path;
                    worktreeMenu.current = row.current;
                    worktreeMenu.main = row.main;
                    worktreeMenu.locked = row.locked;
                    worktreeMenu.missing = row.missing;
                    worktreeMenu.hasUpstream = row.hasUpstream;
                    worktreeMenu.busy = row.busy;
                    worktreeMenu.popup();
                }
            }

            Rectangle {
                anchors.fill: parent
                anchors.leftMargin: 6
                anchors.rightMargin: 6
                radius: 5
                color: hover.hovered && !row.current && !row.missing ? Qt.alpha(SystemColors.label, 0.08) : "transparent"
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 26
                anchors.rightMargin: 12
                spacing: 5

                IconImage {
                    name: row.current ? "checkmark" : (row.main ? "house" : "folder")
                    sourceSize: Qt.size(11, 11)
                    color: row.current ? SystemColors.controlAccent : SystemColors.secondaryLabel
                }
                Label {
                    Layout.preferredWidth: implicitWidth
                    Layout.minimumWidth: Math.min(implicitWidth, 48)
                    text: row.name + (row.changed ? " •" : "")
                    elide: Text.ElideMiddle
                    font.pixelSize: 12
                    font.weight: row.current ? Font.DemiBold : Font.Normal
                    color: SystemColors.label
                }
                Label {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.preferredWidth: 0
                    text: row.branch
                    elide: Text.ElideRight
                    font.pixelSize: 11
                    color: SystemColors.tertiaryLabel
                }
                IconImage {
                    visible: row.locked
                    name: "lock"
                    sourceSize: Qt.size(10, 10)
                    color: SystemColors.secondaryLabel
                }
                BusyIndicator {
                    visible: row.busy
                    running: row.busy
                    Layout.preferredWidth: 14
                    Layout.preferredHeight: 14
                }
                Label {
                    visible: !row.busy && (row.missing || row.ahead > 0 || row.behind > 0)
                    text: row.missing ? qsTr("missing") : [row.ahead > 0 ? `↑${row.ahead}` : "", row.behind > 0 ? `↓${row.behind}` : ""].filter(part => part !== "").join(" ")
                    font.pixelSize: 11
                    color: SystemColors.tertiaryLabel
                }
            }
        }
    }

    Menu {
        id: worktreeMenu

        property string path
        property bool current
        property bool main
        property bool locked
        property bool missing
        property bool hasUpstream
        property bool busy
        readonly property bool remoteReady: !worktreeMenu.missing && !worktreeMenu.busy

        popupType: Popup.Native

        MenuItem {
            text: qsTr("Open in New Window")
            enabled: !worktreeMenu.missing && !worktreeMenu.current
            onTriggered: section.worktrees.open(worktreeMenu.path, false)
        }
        MenuItem {
            text: qsTr("Open in This Window")
            enabled: !worktreeMenu.missing && !worktreeMenu.current
            onTriggered: section.worktrees.open(worktreeMenu.path, true)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Sync")
            enabled: worktreeMenu.remoteReady && worktreeMenu.hasUpstream
            onTriggered: section.worktrees.sync(worktreeMenu.path)
        }
        MenuItem {
            text: qsTr("Pull")
            enabled: worktreeMenu.remoteReady && worktreeMenu.hasUpstream
            onTriggered: section.worktrees.pull(worktreeMenu.path)
        }
        MenuItem {
            text: worktreeMenu.hasUpstream ? qsTr("Push") : qsTr("Publish Branch")
            enabled: worktreeMenu.remoteReady
            onTriggered: section.worktrees.push(worktreeMenu.path)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Reveal in Finder")
            enabled: section.worktrees.local && !worktreeMenu.missing
            onTriggered: section.worktrees.reveal(worktreeMenu.path)
        }
        MenuItem {
            text: qsTr("Copy Path")
            onTriggered: section.worktrees.copyPath(worktreeMenu.path)
        }
        MenuSeparator {}
        MenuItem {
            text: worktreeMenu.locked ? qsTr("Unlock") : qsTr("Lock…")
            enabled: !worktreeMenu.main
            onTriggered: {
                if (worktreeMenu.locked)
                    section.worktrees.unlock(worktreeMenu.path);
                else
                    section.lockAsked(worktreeMenu.path);
            }
        }
        MenuItem {
            text: qsTr("Remove…")
            enabled: !worktreeMenu.main && !worktreeMenu.current && !worktreeMenu.locked
            onTriggered: section.removeAsked(worktreeMenu.path)
        }
    }

    Menu {
        id: titleMenu

        popupType: Popup.Native

        MenuItem {
            text: qsTr("New Worktree…")
            onTriggered: section.newWorktreeAsked()
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Prune Missing")
            enabled: section.worktrees.missingCount > 0
            onTriggered: section.worktrees.prune()
        }
        MenuItem {
            text: qsTr("Repair")
            onTriggered: section.worktrees.repair()
        }
    }
}
