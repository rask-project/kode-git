pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

import KodePlugins.Git

// The status bar's branch menu (docs/GIT.md, "The status bar"): the local
// branches (the current one checked), New Branch…, Worktrees ▸ (each one,
// to open; New Worktree…), Fetch, Pull, Push, Sync.
// Made when the branch is clicked (shown once the branches are read), gone
// when it closes; what it starts runs on `status`, which outlives it.
Item {
    id: branchMenu

    required property BranchStatus status

    signal newBranchAsked
    signal newWorktreeAsked
    signal closed

    Branches {
        id: branches

        root: branchMenu.status.root

        onReadyChanged: branchMenu.popupWhenRead()
    }

    Worktrees {
        id: worktrees

        root: branchMenu.status.root

        onChanged: branchMenu.popupWhenRead()
    }

    // Once its items are in: a native menu shown is not changed.
    function popupWhenRead() {
        if (branches.ready && worktrees.count > 0 && !menu.visible)
            Qt.callLater(menu.popup);
    }

    Menu {
        id: menu

        popupType: Popup.Native

        onClosed: branchMenu.closed()

        Instantiator {
            model: branches.localNames

            delegate: MenuItem {
                required property string modelData

                text: modelData
                checkable: true
                checked: modelData === branchMenu.status.name
                onTriggered: {
                    if (modelData !== branchMenu.status.name)
                        branchMenu.status.switchTo(modelData);
                }
            }

            onObjectAdded: (index, object) => menu.insertItem(index, object)
            onObjectRemoved: (index, object) => menu.removeItem(object)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("New Branch…")
            onTriggered: branchMenu.newBranchAsked()
        }
        Menu {
            id: worktreeMenu

            title: qsTr("Worktrees")

            Instantiator {
                model: worktrees

                delegate: MenuItem {
                    required property string path
                    required property string name
                    required property string branch
                    required property bool current
                    required property bool missing

                    text: `${name} — ${branch}`
                    checkable: true
                    checked: current
                    enabled: !missing
                    onTriggered: {
                        if (!current)
                            worktrees.open(path, false);
                    }
                }

                onObjectAdded: (index, object) => worktreeMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => worktreeMenu.removeItem(object)
            }
            MenuSeparator {}
            MenuItem {
                text: qsTr("New Worktree…")
                onTriggered: branchMenu.newWorktreeAsked()
            }
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Fetch")
            enabled: branchMenu.status.activity === ""
            onTriggered: branchMenu.status.fetch()
        }
        MenuItem {
            text: qsTr("Pull")
            enabled: branchMenu.status.activity === "" && branchMenu.status.hasUpstream
            onTriggered: branchMenu.status.pull()
        }
        MenuItem {
            text: branchMenu.status.hasUpstream ? qsTr("Push") : qsTr("Publish Branch")
            enabled: branchMenu.status.activity === ""
            onTriggered: branchMenu.status.push()
        }
        MenuItem {
            text: qsTr("Sync")
            enabled: branchMenu.status.activity === "" && branchMenu.status.hasUpstream
            onTriggered: branchMenu.status.sync()
        }
    }
}
