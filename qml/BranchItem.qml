pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl

import Rask.Dialogs
import Rask.Platform

import Kode.Sdk

import KodePlugins.Git

// The window's branch in its status bar (docs/GIT.md, section 4): the
// branch (the commit when detached), a dot while the work tree has changes,
// ahead and behind its upstream; a click: the branch menu (BranchMenu).
Row {
    id: item

    // The window's, from Kode.
    property url folder
    // Its window's content, for the sheet's blur.
    readonly property ApplicationWindow window: item.Window.window as ApplicationWindow

    spacing: 4
    visible: branch.repository

    BranchStatus {
        id: branch

        folder: item.folder
    }

    // The count on the Git page's button, for this window's folder (none left on the folder before).
    readonly property string badge: branch.changeCount > 0 ? String(branch.changeCount) : ""
    property url badgeFolder

    function showBadge() {
        if (item.badgeFolder !== item.folder)
            item.Plugin.setBadge("GitPage", item.badgeFolder, "");
        item.badgeFolder = item.folder;
        item.Plugin.setBadge("GitPage", item.folder, item.badge);
    }

    TapHandler {
        onTapped: menuLoader.active = true
    }

    // Made when clicked, gone when closed.
    Loader {
        id: menuLoader

        active: false
        sourceComponent: BranchMenu {
            status: branch
            onClosed: Qt.callLater(() => menuLoader.active = false)
            onNewBranchAsked: Qt.callLater(newBranchPrompt.open)
            onNewWorktreeAsked: Qt.callLater(() => worktreeSheetLoader.active = true)
        }
    }

    // New Worktree…, made when asked, gone when closed.
    Loader {
        id: worktreeSheetLoader

        active: false
        sourceComponent: Item {
            // Kept until what it runs ends: the git it started goes with it.
            Worktrees {
                id: sheetWorktrees

                root: branch.root

                onFailed: message => branch.failed(message)
                onFinished: Qt.callLater(() => worktreeSheetLoader.active = false)
            }
            NewWorktreeSheet {
                worktrees: sheetWorktrees
                behind: item.window?.contentItem ?? null
                onClosed: {
                    if (!creating)
                        Qt.callLater(() => worktreeSheetLoader.active = false);
                }
                Component.onCompleted: open()
            }
        }
    }

    TextPrompt {
        id: newBranchPrompt

        window: item.Window.window
        text: qsTr("New Branch")
        informativeText: qsTr("It is checked out once made.")
        buttons: [qsTr("Create"), qsTr("Cancel")]
        onFinished: (button, value) => {
            if (button === 0 && value.trim() !== "")
                branch.create(value);
        }
    }

    Alert {
        id: failure

        window: item.Window.window
        style: Alert.Warning
        text: qsTr("Git could not do it.")
    }

    Connections {
        target: branch

        function onFailed(message: string) {
            failure.informativeText = message;
            failure.open();
        }
    }

    onBadgeChanged: item.showBadge()
    onFolderChanged: item.showBadge()
    Component.onDestruction: item.Plugin.setBadge("GitPage", item.badgeFolder, "")

    // Not the repository's main worktree: its name first.
    IconImage {
        visible: branch.worktreeName !== ""
        anchors.verticalCenter: parent.verticalCenter
        name: "square.stack.3d.up"
        sourceSize.width: 12
        sourceSize.height: 12
        color: SystemColors.secondaryLabel
    }
    Label {
        visible: branch.worktreeName !== ""
        anchors.verticalCenter: parent.verticalCenter
        rightPadding: 4
        text: branch.worktreeName
        color: SystemColors.secondaryLabel
        font.pixelSize: 11
    }

    IconImage {
        anchors.verticalCenter: parent.verticalCenter
        name: branch.detached ? "smallcircle.filled.circle" : "arrow.triangle.branch"
        sourceSize.width: 12
        sourceSize.height: 12
        color: SystemColors.secondaryLabel
    }

    Label {
        anchors.verticalCenter: parent.verticalCenter
        text: branch.name + (branch.hasChanges ? " •" : "") + (branch.ahead > 0 ? ` ↑${branch.ahead}` : "") + (branch.behind > 0 ? ` ↓${branch.behind}` : "")
        color: SystemColors.secondaryLabel
        font.pixelSize: 11
    }

    // A merge, rebase… stopped midway.
    RepositoryState {
        id: operationState

        root: branch.root
    }
    Rectangle {
        visible: operationState.badge !== ""
        anchors.verticalCenter: parent.verticalCenter
        implicitWidth: badgeLabel.implicitWidth + 10
        implicitHeight: 15
        radius: 7.5
        color: Qt.alpha("#e0903a", 0.25)

        Label {
            id: badgeLabel

            anchors.centerIn: parent
            text: operationState.badge
            color: SystemColors.label
            font.pixelSize: 10
            font.weight: Font.DemiBold
        }
    }
}
