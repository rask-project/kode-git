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
// in its window (a new one), a right click: Open in This Window, Compare
// Document, Switch Branch, Move…, Update from / Merge into / Squash into its
// base, Sync, Pull, Push, Reveal in Finder, Open in Terminal, Copy Path,
// Lock…/Unlock, Remove…. The title: + (New Worktree…), Sync All,
// Prune and Repair in its menu.
Column {
    id: section

    required property Worktrees worktrees
    property bool collapsed: false

    signal newWorktreeAsked
    signal lockAsked(string path)
    signal removeAsked(string path, string branch)
    signal moveAsked(string path)
    signal baseAsked(string path, string branch, string base)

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
            required property string base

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
                    menuTarget.path = row.path;
                    menuTarget.branch = row.branch;
                    menuTarget.base = row.base;
                    menuTarget.current = row.current;
                    menuTarget.main = row.main;
                    menuTarget.locked = row.locked;
                    menuTarget.missing = row.missing;
                    menuTarget.hasUpstream = row.hasUpstream;
                    menuTarget.busy = row.busy;
                    worktreeMenuLoader.active = true;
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

    // The row right-clicked, for its menu.
    QtObject {
        id: menuTarget

        property string path
        property string branch
        property string base
        property bool current
        property bool main
        property bool locked
        property bool missing
        property bool hasUpstream
        property bool busy
    }

    // A worktree's menu, made when right-clicked (its Switch Branch list as it is then), gone when closed.
    Loader {
        id: worktreeMenuLoader

        active: false
        sourceComponent: Item {
            Menu {
                id: worktreeMenu

                readonly property bool remoteReady: !menuTarget.missing && !menuTarget.busy

                function indexOf(item: MenuItem): int {
                    for (let i = 0; i < worktreeMenu.count; ++i) {
                        if (worktreeMenu.itemAt(i) === item)
                            return i;
                    }
                    return worktreeMenu.count;
                }

                popupType: Popup.Native
                onClosed: Qt.callLater(() => worktreeMenuLoader.active = false)
                Component.onCompleted: worktreeMenu.popup()

                MenuItem {
                    text: qsTr("Open in New Window")
                    enabled: !menuTarget.missing && !menuTarget.current
                    onTriggered: section.worktrees.open(menuTarget.path, false)
                }
                MenuItem {
                    text: qsTr("Open in This Window")
                    enabled: !menuTarget.missing && !menuTarget.current
                    onTriggered: section.worktrees.open(menuTarget.path, true)
                }
                MenuItem {
                    text: qsTr("Compare Document with This Worktree")
                    enabled: !menuTarget.missing && !menuTarget.current
                    onTriggered: section.worktrees.compareActive(menuTarget.path)
                }
                MenuSeparator {}
                Menu {
                    id: switchMenu

                    title: qsTr("Switch Branch")
                    enabled: !menuTarget.missing && section.worktrees.freeBranches.length > 0

                    Instantiator {
                        model: section.worktrees.freeBranches

                        delegate: MenuItem {
                            required property string modelData

                            text: modelData
                            onTriggered: section.worktrees.switchBranch(menuTarget.path, modelData)
                        }

                        onObjectAdded: (index, object) => switchMenu.insertItem(index, object)
                        onObjectRemoved: (index, object) => switchMenu.removeItem(object)
                    }
                }
                MenuItem {
                    text: qsTr("Move…")
                    enabled: !menuTarget.main && !menuTarget.locked && !menuTarget.missing
                    onTriggered: section.moveAsked(menuTarget.path)
                }
                MenuSeparator {}
                // Its base: brought in, or its work merged into it.
                MenuItem {
                    text: menuTarget.base !== "" ? qsTr("Update from “%1”").arg(menuTarget.base) : qsTr("Update from Base")
                    enabled: !menuTarget.missing && menuTarget.base !== ""
                    onTriggered: section.worktrees.updateFromBase(menuTarget.path)
                }
                MenuItem {
                    text: menuTarget.base !== "" ? qsTr("Merge into “%1”").arg(menuTarget.base) : qsTr("Merge into Base")
                    enabled: !menuTarget.missing && menuTarget.base !== ""
                    onTriggered: section.worktrees.mergeIntoBase(menuTarget.path, false)
                }
                MenuItem {
                    text: menuTarget.base !== "" ? qsTr("Squash into “%1”").arg(menuTarget.base) : qsTr("Squash into Base")
                    enabled: !menuTarget.missing && menuTarget.base !== ""
                    onTriggered: section.worktrees.mergeIntoBase(menuTarget.path, true)
                }
                MenuItem {
                    text: qsTr("Set Base…")
                    enabled: !menuTarget.missing && !menuTarget.main && menuTarget.branch !== ""
                    onTriggered: section.baseAsked(menuTarget.path, menuTarget.branch, menuTarget.base)
                }
                MenuSeparator {}
                MenuItem {
                    text: qsTr("Sync")
                    enabled: worktreeMenu.remoteReady && menuTarget.hasUpstream
                    onTriggered: section.worktrees.sync(menuTarget.path)
                }
                MenuItem {
                    text: qsTr("Pull")
                    enabled: worktreeMenu.remoteReady && menuTarget.hasUpstream
                    onTriggered: section.worktrees.pull(menuTarget.path)
                }
                MenuItem {
                    text: menuTarget.hasUpstream ? qsTr("Push") : qsTr("Publish Branch")
                    enabled: worktreeMenu.remoteReady
                    onTriggered: section.worktrees.push(menuTarget.path)
                }
                MenuSeparator {}
                // Here only: a native menu ignores an item's visible.
                Instantiator {
                    model: section.worktrees.local ? [qsTr("Reveal in Finder"), qsTr("Open in Terminal")] : []

                    delegate: MenuItem {
                        required property int index
                        required property string modelData

                        text: modelData
                        enabled: !menuTarget.missing
                        onTriggered: {
                            if (index === 0)
                                section.worktrees.reveal(menuTarget.path);
                            else
                                section.worktrees.openTerminal(menuTarget.path);
                        }
                    }

                    onObjectAdded: (index, object) => worktreeMenu.insertItem(worktreeMenu.indexOf(copyPathItem), object)
                    onObjectRemoved: (index, object) => worktreeMenu.removeItem(object)
                }
                MenuItem {
                    id: copyPathItem

                    text: qsTr("Copy Path")
                    onTriggered: section.worktrees.copyPath(menuTarget.path)
                }
                MenuSeparator {}
                MenuItem {
                    text: menuTarget.locked ? qsTr("Unlock") : qsTr("Lock…")
                    enabled: !menuTarget.main
                    onTriggered: {
                        if (menuTarget.locked)
                            section.worktrees.unlock(menuTarget.path);
                        else
                            section.lockAsked(menuTarget.path);
                    }
                }
                MenuItem {
                    text: qsTr("Remove…")
                    enabled: !menuTarget.main && !menuTarget.current && !menuTarget.locked
                    onTriggered: section.removeAsked(menuTarget.path, menuTarget.branch)
                }
            }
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
            text: qsTr("Sync All")
            onTriggered: section.worktrees.syncAll()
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
