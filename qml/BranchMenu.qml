pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls

import KodePlugins.Git

// The status bar's branch menu (docs/GIT.md, "The status bar"): the local
// branches (the current one checked), New Branch…, Fetch, Pull, Push, Sync.
// Made when the branch is clicked (shown once the branches are read), gone
// when it closes; what it starts runs on `status`, which outlives it.
Item {
    id: branchMenu

    required property BranchStatus status

    signal newBranchAsked
    signal closed

    Branches {
        id: branches

        root: branchMenu.status.root

        onReadyChanged: {
            // Once its items are in: a native menu shown is not changed.
            if (branches.ready)
                Qt.callLater(menu.popup);
        }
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
