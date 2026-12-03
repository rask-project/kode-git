pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

import Rask.Controls
import Rask.Dialogs
import Rask.Platform

import KodePlugins.Git

// The sidebar's Git page (docs/GIT.md, "The Git page"), as VS Code's Source
// Control: Commit… (its message in a native sheet), then the changed files
// by group (Conflicts, Staged, Changes, Untracked), each staged, unstaged or
// discarded on its own or by group; then the branches (BranchList). Made
// while it shows.
Item {
    id: page

    // The window's folder (Kode's).
    property url folder

    // The commit's options (Repository's Amend, SignOff).
    property bool amend: false
    property bool signOff: false

    // The message typed and not committed yet (the sheet cancelled, the commit failed).
    property string draft

    readonly property var titles: [qsTr("Merge Changes"), qsTr("Staged Changes"), qsTr("Changes"), qsTr("Untracked")]

    // With nothing staged, Commit All is asked first; an amend starts from the last message.
    function commit(all: bool) {
        if (!all && !page.amend && repository.stagedCount === 0) {
            commitAllQuestion.open();
            return;
        }
        commitPrompt.all = all;
        if (page.amend && page.draft === "") {
            repository.readLastMessage();
            return;
        }
        commitPrompt.value = page.draft;
        // After the alert or menu that asked for it has gone: the sheet then becomes key.
        Qt.callLater(commitPrompt.open);
    }

    function askDiscard(paths: list<string>) {
        discardQuestion.paths = paths;
        discardQuestion.text = paths.length === 1 ? qsTr("Discard the changes in “%1”?").arg(paths[0].split("/").pop()) : qsTr("Discard the changes in %1 files?").arg(paths.length);
        discardQuestion.open();
    }

    Repository {
        id: repository

        folder: page.folder

        onCommitted: {
            page.draft = "";
            page.amend = false;
        }
        onLastMessageRead: text => {
            commitPrompt.value = text;
            Qt.callLater(commitPrompt.open);
        }
        onFailed: text => {
            failure.informativeText = text;
            failure.open();
        }
    }

    // The commit's message: a native sheet, as long as it needs (Return breaks the line, ⌘↩ commits).
    TextPrompt {
        id: commitPrompt

        property bool all: false

        window: page.Window.window
        multiline: true
        text: page.amend ? qsTr("Amend the Last Commit") : qsTr("Commit to “%1”").arg(repository.branch)
        informativeText: (commitPrompt.all ? qsTr("Every change to tracked files.") : (repository.stagedCount === 1 ? qsTr("1 staged file.") : qsTr("%1 staged files.").arg(repository.stagedCount))) + " " + qsTr("The first line is the summary; ⌘↩ commits.")
        buttons: [page.amend ? qsTr("Amend") : qsTr("Commit"), qsTr("Cancel")]
        onFinished: (button, value) => {
            page.draft = value;
            if (button === 0)
                repository.commit(value, (page.amend ? 1 : 0) | (page.signOff ? 2 : 0) | (commitPrompt.all ? 4 : 0));
        }
    }

    Alert {
        id: failure

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("Git could not do it.")
    }

    Alert {
        id: discardQuestion

        property list<string> paths

        window: page.Window.window
        style: Alert.Warning
        informativeText: qsTr("The changes are lost; untracked files go to the Trash.")
        buttons: [qsTr("Discard"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                repository.discard(discardQuestion.paths);
        }
    }

    Branches {
        id: branchModel

        root: repository.root

        onFailed: text => {
            failure.informativeText = text;
            failure.open();
        }
        onNotMerged: name => {
            forceDeleteQuestion.name = name;
            forceDeleteQuestion.text = qsTr("“%1” is not fully merged.").arg(name);
            Qt.callLater(forceDeleteQuestion.open);
        }
    }

    // New Branch…: its name, from HEAD or the branch it was asked on.
    TextPrompt {
        id: newBranchPrompt

        property string from

        window: page.Window.window
        text: newBranchPrompt.from === "" ? qsTr("New Branch") : qsTr("New Branch From “%1”").arg(newBranchPrompt.from)
        informativeText: qsTr("It is checked out once made.")
        buttons: [qsTr("Create"), qsTr("Cancel")]
        onFinished: (button, value) => {
            if (button === 0 && value.trim() !== "")
                branchModel.create(value, newBranchPrompt.from);
        }
    }

    Worktrees {
        id: worktreeModel

        root: repository.root

        onFailed: text => {
            failure.informativeText = text;
            failure.open();
        }
        onDirty: path => {
            forceRemoveQuestion.path = path;
            Qt.callLater(forceRemoveQuestion.open);
        }
    }

    // New Worktree…: a branch, an existing one or a new one from HEAD; beside the repository, opened once made.
    TextPrompt {
        id: newWorktreePrompt

        window: page.Window.window
        text: qsTr("New Worktree")
        informativeText: qsTr("A branch: an existing one, or a new one from HEAD. Its folder goes beside the repository (%1); it opens in a new window.").arg(worktreeModel.newFolders + "<branch>")
        buttons: [qsTr("Create"), qsTr("Cancel")]
        onFinished: (button, value) => {
            if (button === 0 && value.trim() !== "")
                worktreeModel.add(value, "");
        }
    }

    TextPrompt {
        id: lockPrompt

        property string path

        window: page.Window.window
        text: qsTr("Lock “%1”").arg(lockPrompt.path.split("/").pop())
        informativeText: qsTr("Prune and remove leave it alone. Why (optional)?")
        buttons: [qsTr("Lock"), qsTr("Cancel")]
        onFinished: (button, value) => {
            if (button === 0)
                worktreeModel.lock(lockPrompt.path, value);
        }
    }

    Alert {
        id: removeWorktreeQuestion

        property string path

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("Remove the worktree “%1”?").arg(removeWorktreeQuestion.path.split("/").pop())
        informativeText: qsTr("Its folder is deleted; its branch stays.")
        buttons: [qsTr("Remove"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                worktreeModel.remove(removeWorktreeQuestion.path, false);
        }
    }

    Alert {
        id: forceRemoveQuestion

        property string path

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("“%1” has changes or untracked files.").arg(forceRemoveQuestion.path.split("/").pop())
        informativeText: qsTr("They are lost with its folder.")
        buttons: [qsTr("Remove Anyway"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                worktreeModel.remove(forceRemoveQuestion.path, true);
        }
    }

    // Set Upstream…: a remote's branch; emptied, none.
    TextPrompt {
        id: upstreamPrompt

        property string name

        window: page.Window.window
        text: qsTr("Upstream of “%1”").arg(upstreamPrompt.name)
        informativeText: qsTr("A remote's branch (origin/main); empty for none.")
        buttons: [qsTr("Set"), qsTr("Cancel")]
        onFinished: (button, value) => {
            if (button === 0)
                branchModel.setUpstream(upstreamPrompt.name, value);
        }
    }

    TextPrompt {
        id: renamePrompt

        property string name

        window: page.Window.window
        text: qsTr("Rename “%1”").arg(renamePrompt.name)
        buttons: [qsTr("Rename"), qsTr("Cancel")]
        onFinished: (button, value) => {
            if (button === 0 && value.trim() !== "" && value.trim() !== renamePrompt.name)
                branchModel.rename(renamePrompt.name, value);
        }
    }

    Alert {
        id: deleteQuestion

        property string name

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("Delete the branch “%1”?").arg(deleteQuestion.name)
        buttons: [qsTr("Delete"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                branchModel.remove(deleteQuestion.name, false);
        }
    }

    Alert {
        id: forceDeleteQuestion

        property string name

        window: page.Window.window
        style: Alert.Warning
        informativeText: qsTr("Its commits not merged elsewhere are lost.")
        buttons: [qsTr("Delete Anyway"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                branchModel.remove(forceDeleteQuestion.name, true);
        }
    }

    Alert {
        id: commitAllQuestion

        window: page.Window.window
        text: qsTr("There are no staged changes.")
        informativeText: qsTr("Stage all the changes to tracked files and commit them?")
        buttons: [qsTr("Commit All"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                page.commit(true);
        }
    }

    Label {
        anchors.centerIn: parent
        width: parent.width - 32
        visible: !repository.known
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: qsTr("The folder is not in a git repository.")
        color: SystemColors.secondaryLabel
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: 6
        visible: repository.known
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            spacing: 4

            Button {
                Layout.fillWidth: true
                text: page.amend ? qsTr("Amend Commit…") : qsTr("Commit…")
                enabled: !repository.busy && (page.amend || repository.changeCount > 0)
                onClicked: page.commit(false)
            }

            BarButton {
                id: optionsButton

                icon.name: "ellipsis.circle"
                toolTip: qsTr("Commit Options")
                onClicked: optionsMenu.popup(optionsButton, 0, optionsButton.height)
            }
        }

        // A fetch, pull or push under way; else the branch against its upstream.
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 10
            visible: repository.activity !== "" || repository.ahead > 0 || repository.behind > 0
            spacing: 6

            BusyIndicator {
                Layout.preferredWidth: 14
                Layout.preferredHeight: 14
                visible: repository.activity !== ""
                running: visible
            }
            Label {
                Layout.fillWidth: true
                text: repository.activity !== "" ? repository.activity : [repository.behind > 0 ? qsTr("%n to pull", "", repository.behind) : "", repository.ahead > 0 ? qsTr("%n to push", "", repository.ahead) : ""].filter(part => part !== "").join(", ")
                elide: Text.ElideRight
                font.pixelSize: 11
                color: SystemColors.secondaryLabel
            }
            BarButton {
                visible: repository.activity === "" && repository.behind > 0
                implicitWidth: 22
                implicitHeight: 20
                icon.name: "arrow.down"
                icon.width: 12
                icon.height: 12
                toolTip: qsTr("Pull")
                onClicked: repository.pull()
            }
            BarButton {
                visible: repository.activity === "" && repository.ahead > 0
                implicitWidth: 22
                implicitHeight: 20
                icon.name: "arrow.up"
                icon.width: 12
                icon.height: 12
                toolTip: qsTr("Push")
                onClicked: repository.push()
            }
        }

        Label {
            Layout.fillWidth: true
            Layout.topMargin: 8
            visible: repository.changeCount === 0
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("No changes")
            color: SystemColors.secondaryLabel
            font.pixelSize: 12
        }

        ListView {
            id: list

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: repository

            ScrollBar.vertical: OverlayScrollBar {}

            footer: Column {
                width: list.width
                topPadding: 6

                BranchList {
                    width: parent.width
                    branches: branchModel
                    onNewBranchAsked: from => {
                        newBranchPrompt.from = from;
                        newBranchPrompt.value = "";
                        Qt.callLater(newBranchPrompt.open);
                    }
                    onUpstreamAsked: (name, upstream) => {
                        upstreamPrompt.name = name;
                        upstreamPrompt.value = upstream !== "" ? upstream : `origin/${name}`;
                        Qt.callLater(upstreamPrompt.open);
                    }
                    onRenameAsked: name => {
                        renamePrompt.name = name;
                        renamePrompt.value = name;
                        Qt.callLater(renamePrompt.open);
                    }
                    onDeleteAsked: name => {
                        deleteQuestion.name = name;
                        Qt.callLater(deleteQuestion.open);
                    }
                }
                WorktreeList {
                    width: parent.width
                    worktrees: worktreeModel
                    onNewWorktreeAsked: {
                        newWorktreePrompt.value = "";
                        Qt.callLater(newWorktreePrompt.open);
                    }
                    onLockAsked: path => {
                        lockPrompt.path = path;
                        lockPrompt.value = "";
                        Qt.callLater(lockPrompt.open);
                    }
                    onRemoveAsked: path => {
                        removeWorktreeQuestion.path = path;
                        Qt.callLater(removeWorktreeQuestion.open);
                    }
                }
            }

            delegate: Item {
                id: row

                required property string path
                required property string name
                required property string folder
                required property string letter
                required property string color
                required property int count
                required property int group
                required property bool isGroup
                required property bool collapsed

                readonly property bool staged: row.group === 1
                readonly property bool discardable: row.group === 2 || row.group === 3

                width: ListView.view.width
                height: 24

                HoverHandler {
                    id: hover
                }

                TapHandler {
                    onTapped: row.isGroup ? repository.toggle(row.group) : repository.compare(row.path, row.group)
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    radius: 5
                    color: hover.hovered && !row.isGroup ? Qt.alpha(SystemColors.label, 0.08) : "transparent"
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: row.isGroup ? 10 : 26
                    anchors.rightMargin: 12
                    spacing: 4

                    IconImage {
                        visible: row.isGroup
                        name: row.collapsed ? "chevron.right" : "chevron.down"
                        sourceSize: Qt.size(10, 10)
                        color: SystemColors.secondaryLabel
                    }

                    // Its whole width first; the folder takes what is left.
                    Label {
                        Layout.preferredWidth: implicitWidth
                        Layout.minimumWidth: Math.min(implicitWidth, 48)
                        Layout.fillWidth: false
                        text: row.isGroup ? page.titles[row.group] : row.name
                        elide: Text.ElideMiddle
                        font.pixelSize: row.isGroup ? 11 : 12
                        font.weight: row.isGroup ? Font.DemiBold : Font.Normal
                        color: row.isGroup ? SystemColors.secondaryLabel : SystemColors.label
                    }

                    Label {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.preferredWidth: 0
                        visible: !row.isGroup
                        text: row.folder
                        elide: Text.ElideLeft
                        font.pixelSize: 11
                        color: SystemColors.tertiaryLabel
                    }

                    Item {
                        Layout.fillWidth: true
                        visible: row.isGroup
                    }

                    // A row's actions while the pointer is on it.
                    BarButton {
                        visible: hover.hovered && !row.isGroup && (row.group === 1 || row.group === 2)
                        implicitWidth: 22
                        implicitHeight: 20
                        icon.name: "doc.text"
                        icon.width: 12
                        icon.height: 12
                        toolTip: qsTr("Open File")
                        onClicked: repository.open(row.path)
                    }
                    BarButton {
                        visible: hover.hovered && row.discardable
                        implicitWidth: 22
                        implicitHeight: 20
                        icon.name: "arrow.uturn.backward"
                        icon.width: 12
                        icon.height: 12
                        toolTip: row.isGroup ? qsTr("Discard All Changes") : qsTr("Discard Changes")
                        onClicked: page.askDiscard(row.isGroup ? repository.pathsIn(row.group) : [row.path])
                    }
                    BarButton {
                        visible: hover.hovered
                        implicitWidth: 22
                        implicitHeight: 20
                        icon.name: row.staged ? "minus" : "plus"
                        icon.width: 12
                        icon.height: 12
                        toolTip: row.staged ? (row.isGroup ? qsTr("Unstage All Changes") : qsTr("Unstage Changes")) : (row.group === 0 ? qsTr("Mark as Resolved") : (row.isGroup ? qsTr("Stage All Changes") : qsTr("Stage Changes")))
                        onClicked: {
                            const paths = row.isGroup ? repository.pathsIn(row.group) : [row.path];
                            if (row.staged)
                                repository.unstage(paths);
                            else
                                repository.stage(paths);
                        }
                    }

                    // A group's count, a file's letter.
                    Label {
                        Layout.preferredWidth: 16
                        horizontalAlignment: Text.AlignRight
                        text: row.isGroup ? row.count : row.letter
                        font.pixelSize: 11
                        font.weight: row.isGroup ? Font.Normal : Font.DemiBold
                        color: row.isGroup ? SystemColors.secondaryLabel : row.color
                    }
                }
            }
        }
    }

    Menu {
        id: optionsMenu

        popupType: Popup.Native

        MenuItem {
            text: qsTr("Amend Last Commit")
            checkable: true
            checked: page.amend
            onTriggered: page.amend = !page.amend
        }
        MenuItem {
            text: qsTr("Sign Off")
            checkable: true
            checked: page.signOff
            onTriggered: page.signOff = !page.signOff
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Commit All…")
            enabled: !repository.busy && repository.changeCount > 0
            onTriggered: page.commit(true)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Fetch")
            enabled: repository.activity === ""
            onTriggered: repository.fetch()
        }
        MenuItem {
            text: qsTr("Pull")
            enabled: repository.activity === "" && repository.hasUpstream
            onTriggered: repository.pull()
        }
        MenuItem {
            text: repository.hasUpstream ? qsTr("Push") : qsTr("Publish Branch")
            enabled: repository.activity === ""
            onTriggered: repository.push()
        }
        MenuItem {
            text: qsTr("Sync")
            enabled: repository.activity === "" && repository.hasUpstream
            onTriggered: repository.sync()
        }
    }
}
