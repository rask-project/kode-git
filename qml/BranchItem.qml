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
}
