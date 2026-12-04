pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Rask.Controls
import Rask.Dialogs
import Rask.Platform

import Kode.Sdk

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
    // Its window's content, for the sheets' blur.
    readonly property ApplicationWindow window: page.Window.window as ApplicationWindow

    // The message typed and not committed yet (the sheet cancelled, the commit failed).
    property string draft

    readonly property var titles: [qsTr("Merge Changes"), qsTr("Staged Changes"), qsTr("Changes"), qsTr("Untracked")]
    // Each group's symbol and color, as the tree's letters: conflicts red, staged green, changes orange, untracked teal.
    readonly property var groupIcons: ["exclamationmark.triangle.fill", "checkmark.circle.fill", "pencil.circle.fill", "plus.circle.fill"]
    readonly property var groupColors: ["#e5534b", "#57ab5a", "#d4a72c", "#3fb950"]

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
        if (!Options.confirmDiscard) {
            repository.discard(paths);
            return;
        }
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
        onMarkersLeft: (files, paths) => {
            markersQuestion.paths = paths;
            markersQuestion.text = files.length === 1 ? qsTr("“%1” still has conflict markers.").arg(files[0].split("/").pop()) : qsTr("%1 files still have conflict markers.").arg(files.length);
            Qt.callLater(markersQuestion.open);
        }
    }

    // Marked as resolved with <<<<<<< or >>>>>>> left in a file.
    Alert {
        id: markersQuestion

        property list<string> paths

        window: page.Window.window
        style: Alert.Warning
        informativeText: qsTr("Staged so, the markers are committed with the file.")
        buttons: [qsTr("Stage Anyway"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                repository.stage(markersQuestion.paths);
        }
    }

    // The commit's message: a native sheet, as long as it needs (Return breaks the line, ⌘↩ commits).
    TextPrompt {
        id: commitPrompt

        property bool all: false

        window: page.Window.window
        multiline: true
        // The summary's length counted, past 50 tinted (git's convention, as VS Code's).
        firstLineLimit: 50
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
        onChangesInTheWay: name => {
            stashSwitchQuestion.name = name;
            Qt.callLater(stashSwitchQuestion.open);
        }
        onNotMerged: name => {
            forceDeleteQuestion.name = name;
            forceDeleteQuestion.text = qsTr("“%1” is not fully merged.").arg(name);
            Qt.callLater(forceDeleteQuestion.open);
        }
    }

    // A switch git refused for local changes: brought along through a stash.
    Alert {
        id: stashSwitchQuestion

        property string name

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("Your changes are in the way of “%1”.").arg(stashSwitchQuestion.name)
        informativeText: qsTr("Stash them, switch, and bring them back on that branch?")
        buttons: [qsTr("Stash and Switch"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                branchModel.switchWithStash(stashSwitchQuestion.name);
        }
    }

    Alert {
        id: rebaseQuestion

        property string name

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("Rebase “%1” onto “%2”?").arg(repository.branch).arg(rebaseQuestion.name)
        informativeText: qsTr("Its commits are replayed on top of “%1” and get new hashes: a branch already pushed then needs a forced push.").arg(rebaseQuestion.name)
        buttons: [qsTr("Rebase"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                branchModel.rebaseOnto(rebaseQuestion.name);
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

    History {
        id: historyModel

        root: repository.root

        onFailed: text => {
            failure.informativeText = text;
            failure.open();
        }
    }

    Alert {
        id: checkoutQuestion

        property string hash

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("Check Out “%1”?").arg(checkoutQuestion.hash.substring(0, 7))
        informativeText: qsTr("HEAD is detached at that commit: new commits belong to no branch until one is made.")
        buttons: [qsTr("Check Out"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                historyModel.checkout(checkoutQuestion.hash);
        }
    }

    Stashes {
        id: stashModel

        root: repository.root

        onFailed: text => {
            failure.informativeText = text;
            failure.open();
        }
    }

    TextPrompt {
        id: stashPrompt

        window: page.Window.window
        text: qsTr("Stash Changes")
        informativeText: qsTr("A message for it (optional). New files stay unless included.")
        buttons: [qsTr("Stash"), qsTr("Cancel"), qsTr("Include New Files")]
        onFinished: (button, value) => {
            if (button === 0 || button === 2)
                stashModel.stash(value, button === 2);
        }
    }

    Alert {
        id: dropQuestion

        property string ref

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("Drop the stash?")
        buttons: [qsTr("Drop"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                stashModel.drop(dropQuestion.ref);
        }
    }

    Worktrees {
        id: worktreeModel

        root: repository.root

        onFailed: text => {
            failure.informativeText = text;
            failure.open();
        }
        onSyncedAll: summary => {
            syncSummary.informativeText = summary;
            syncSummary.open();
        }
        onDirty: path => {
            forceRemoveQuestion.path = path;
            Qt.callLater(forceRemoveQuestion.open);
        }
        onMergedIntoBase: path => {
            removeWorktreeQuestion.path = path;
            removeWorktreeQuestion.branch = worktreeModel.branchOf(path);
            removeWorktreeQuestion.merged = true;
            Qt.callLater(removeWorktreeQuestion.open);
        }
        onConflictsIn: path => {
            conflictsQuestion.path = path;
            Qt.callLater(conflictsQuestion.open);
        }
    }

    Connections {
        target: MergeEditor

        function onFailed(text: string) {
            failure.informativeText = text;
            failure.open();
        }
    }

    // A worktree's update or merge stopped on conflicts: resolved in its window.
    Alert {
        id: conflictsQuestion

        property string path

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("Conflicts in “%1”.").arg(conflictsQuestion.path.split("/").pop())
        informativeText: qsTr("Resolve them in its window, then Continue (or Abort) on its Git page.")
        buttons: [qsTr("Open"), qsTr("Later")]
        onFinished: button => {
            if (button === 0)
                worktreeModel.open(conflictsQuestion.path, false);
        }
    }

    TextPrompt {
        id: basePrompt

        property string path
        property string branch

        window: page.Window.window
        text: qsTr("The Base of “%1”").arg(basePrompt.branch)
        informativeText: qsTr("The branch it comes from: Update from Base brings it in, Merge into Base takes the work back. Empty: the main worktree's branch.")
        buttons: [qsTr("Set"), qsTr("Cancel")]
        onFinished: (button, value) => {
            if (button === 0)
                worktreeModel.setBase(basePrompt.path, value);
        }
    }

    // New Worktree…, made when asked, gone when closed.
    Loader {
        id: newWorktreeLoader

        active: false
        sourceComponent: NewWorktreeSheet {
            worktrees: worktreeModel
            behind: page.window?.contentItem ?? null
            onClosed: Qt.callLater(() => newWorktreeLoader.active = false)
            Component.onCompleted: open()
        }
    }

    // Move…: the worktree's new folder; open windows follow.
    TextPrompt {
        id: movePrompt

        property string path

        window: page.Window.window
        text: qsTr("Move “%1”").arg(movePrompt.path.split("/").pop())
        informativeText: qsTr("Its new folder (it must not exist yet).")
        buttons: [qsTr("Move"), qsTr("Cancel")]
        onFinished: (button, value) => {
            if (button === 0)
                worktreeModel.move(movePrompt.path, value);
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
        id: syncSummary

        window: page.Window.window
        text: qsTr("Sync All")
    }

    Alert {
        id: removeWorktreeQuestion

        property string path
        property string branch
        // Asked after Merge into Base.
        property bool merged

        window: page.Window.window
        style: Alert.Warning
        text: removeWorktreeQuestion.merged ? qsTr("Merged. Remove the worktree “%1”?").arg(removeWorktreeQuestion.path.split("/").pop()) : qsTr("Remove the worktree “%1”?").arg(removeWorktreeQuestion.path.split("/").pop())

        informativeText: removeWorktreeQuestion.branch !== "" ? qsTr("Its folder is deleted; its branch “%1” stays, or goes too when merged.").arg(removeWorktreeQuestion.branch) : qsTr("Its folder is deleted.")
        buttons: removeWorktreeQuestion.branch !== "" ? [qsTr("Remove"), qsTr("Remove with Its Branch"), qsTr("Cancel")] : [qsTr("Remove"), qsTr("Cancel")]
        onFinished: button => {
            removeWorktreeQuestion.merged = false;
            const withBranch = removeWorktreeQuestion.branch !== "" && button === 1;
            if (button === 0 || withBranch) {
                forceRemoveQuestion.withBranch = withBranch;
                worktreeModel.remove(removeWorktreeQuestion.path, false, withBranch);
            }
        }
    }

    Alert {
        id: forceRemoveQuestion

        property string path
        // Remove with Its Branch was asked.
        property bool withBranch

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("“%1” has changes or untracked files.").arg(forceRemoveQuestion.path.split("/").pop())
        informativeText: qsTr("They are lost with its folder.")
        buttons: [qsTr("Remove Anyway"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                worktreeModel.remove(forceRemoveQuestion.path, true, forceRemoveQuestion.withBranch);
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

    RepositoryState {
        id: operationState

        root: repository.root

        onFailed: text => {
            failure.informativeText = text;
            failure.open();
        }
    }

    Alert {
        id: abortQuestion

        window: page.Window.window
        style: Alert.Warning
        text: qsTr("Abort?")
        informativeText: qsTr("The repository goes back to how it was before it started: the conflicts resolved so far are lost.")
        buttons: [qsTr("Abort"), qsTr("Cancel")]
        onFinished: button => {
            if (button === 0)
                operationState.abort();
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

        OperationBar {
            Layout.fillWidth: true
            Layout.leftMargin: 10
            Layout.rightMargin: 10
            visible: operationState.operation !== RepositoryState.None
            operation: operationState
            conflicts: repository.conflictCount
            onAbortAsked: abortQuestion.open()
        }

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
                implicitHeight: 22
                icon.name: "arrow.down"
                icon.width: 16
                icon.height: 16
                toolTip: qsTr("Pull")
                onClicked: repository.pull()
            }
            BarButton {
                visible: repository.activity === "" && repository.ahead > 0
                implicitWidth: 22
                implicitHeight: 22
                icon.name: "arrow.up"
                icon.width: 16
                icon.height: 16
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
                    onRebaseAsked: name => {
                        rebaseQuestion.name = name;
                        Qt.callLater(rebaseQuestion.open);
                    }
                }
                WorktreeList {
                    width: parent.width
                    worktrees: worktreeModel
                    onNewWorktreeAsked: newWorktreeLoader.active = true
                    onLockAsked: path => {
                        lockPrompt.path = path;
                        lockPrompt.value = "";
                        Qt.callLater(lockPrompt.open);
                    }
                    onMoveAsked: path => {
                        movePrompt.path = path;
                        movePrompt.value = path;
                        Qt.callLater(movePrompt.open);
                    }
                    onRemoveAsked: (path, branch) => {
                        removeWorktreeQuestion.merged = false;
                        removeWorktreeQuestion.path = path;
                        removeWorktreeQuestion.branch = branch;
                        Qt.callLater(removeWorktreeQuestion.open);
                    }
                    onBaseAsked: (path, branch, base) => {
                        basePrompt.path = path;
                        basePrompt.branch = branch;
                        basePrompt.value = base;
                        Qt.callLater(basePrompt.open);
                    }
                }
                StashList {
                    width: parent.width
                    stashes: stashModel
                    onStashAsked: {
                        stashPrompt.value = "";
                        Qt.callLater(stashPrompt.open);
                    }
                    onDropAsked: (ref, message) => {
                        dropQuestion.ref = ref;
                        dropQuestion.informativeText = qsTr("“%1” is deleted.").arg(message);
                        Qt.callLater(dropQuestion.open);
                    }
                }
                HistoryList {
                    width: parent.width
                    history: historyModel
                    onBranchAsked: hash => {
                        newBranchPrompt.from = hash;
                        newBranchPrompt.value = "";
                        Qt.callLater(newBranchPrompt.open);
                    }
                    onCheckoutAsked: hash => {
                        checkoutQuestion.hash = hash;
                        Qt.callLater(checkoutQuestion.open);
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
                required property bool deletion
                required property int index

                readonly property bool staged: row.group === 1
                readonly property bool discardable: row.group === 2 || row.group === 3

                width: ListView.view.width
                height: row.isGroup ? (row.index > 0 ? 40 : 32) : 28

                SectionTitle {
                    anchors.fill: parent
                    visible: row.isGroup
                    gap: row.index > 0 ? 12 : 0
                    text: page.titles[row.group]
                    iconName: page.groupIcons[row.group]
                    iconColor: page.groupColors[row.group]
                    count: row.count
                    collapsed: row.collapsed
                    onToggled: repository.toggle(row.group)

                    BarButton {
                        visible: row.discardable
                        implicitWidth: 22
                        implicitHeight: 22
                        icon.name: "arrow.uturn.backward"
                        icon.width: 16
                        icon.height: 16
                        toolTip: qsTr("Discard All Changes")
                        onClicked: page.askDiscard(repository.pathsIn(row.group))
                    }
                    BarButton {
                        implicitWidth: 22
                        implicitHeight: 22
                        icon.name: row.staged ? "minus" : "plus"
                        icon.width: 16
                        icon.height: 16
                        toolTip: row.staged ? qsTr("Unstage All Changes") : (row.group === 0 ? qsTr("Mark as Resolved") : qsTr("Stage All Changes"))
                        onClicked: {
                            if (row.staged)
                                repository.unstage(repository.pathsIn(row.group));
                            else if (row.group === 0)
                                repository.markResolved(repository.pathsIn(row.group));
                            else
                                repository.stage(repository.pathsIn(row.group));
                        }
                    }
                }

                HoverHandler {
                    id: hover
                }

                TapHandler {
                    enabled: !row.isGroup
                    onTapped: {
                        if (row.group === 0 && !row.deletion && Options.mergeEditorFirst)
                            MergeEditor.resolve(repository.urlOf(row.path));
                        else
                            repository.compare(row.path, row.group);
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    radius: 5
                    color: hover.hovered && !row.isGroup ? Qt.alpha(SystemColors.label, 0.08) : "transparent"
                }

                RowLayout {
                    visible: !row.isGroup
                    anchors.fill: parent
                    anchors.leftMargin: 26
                    anchors.rightMargin: 12
                    spacing: 4

                    // Its whole width first; the folder takes what is left.
                    Label {
                        Layout.preferredWidth: implicitWidth
                        Layout.minimumWidth: Math.min(implicitWidth, 48)
                        Layout.fillWidth: false
                        text: row.name
                        elide: Text.ElideMiddle
                        font.pixelSize: 12
                        color: SystemColors.label
                    }

                    Label {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        Layout.preferredWidth: 0
                        text: row.folder
                        elide: Text.ElideLeft
                        font.pixelSize: 11
                        color: SystemColors.tertiaryLabel
                    }

                    // A row's actions while the pointer is on it.
                    BarButton {
                        visible: hover.hovered && row.deletion
                        implicitWidth: 22
                        implicitHeight: 22
                        icon.name: "trash"
                        icon.width: 15
                        icon.height: 15
                        toolTip: qsTr("Delete File")
                        onClicked: repository.remove([row.path])
                    }
                    BarButton {
                        visible: hover.hovered && row.group === 0 && !row.deletion
                        implicitWidth: 22
                        implicitHeight: 22
                        icon.name: "arrow.triangle.merge"
                        icon.width: 16
                        icon.height: 16
                        toolTip: qsTr("Resolve in Merge Editor")
                        onClicked: MergeEditor.resolve(repository.urlOf(row.path))
                    }
                    BarButton {
                        visible: hover.hovered && (row.group === 1 || row.group === 2)
                        implicitWidth: 22
                        implicitHeight: 22
                        icon.name: "doc.text"
                        icon.width: 16
                        icon.height: 16
                        toolTip: qsTr("Open File")
                        onClicked: repository.open(row.path)
                    }
                    BarButton {
                        visible: hover.hovered && row.discardable
                        implicitWidth: 22
                        implicitHeight: 22
                        icon.name: "arrow.uturn.backward"
                        icon.width: 16
                        icon.height: 16
                        toolTip: qsTr("Discard Changes")
                        onClicked: page.askDiscard([row.path])
                    }
                    BarButton {
                        visible: hover.hovered
                        implicitWidth: 22
                        implicitHeight: 22
                        icon.name: row.staged ? "minus" : "plus"
                        icon.width: 16
                        icon.height: 16
                        toolTip: row.staged ? qsTr("Unstage Changes") : (row.deletion ? qsTr("Keep File") : row.group === 0 ? qsTr("Mark as Resolved") : qsTr("Stage Changes"))
                        onClicked: {
                            if (row.staged)
                                repository.unstage([row.path]);
                            else if (row.group === 0 && !row.deletion)
                                repository.markResolved([row.path]);
                            else
                                repository.stage([row.path]);
                        }
                    }

                    // Its letter.
                    Label {
                        Layout.preferredWidth: 16
                        horizontalAlignment: Text.AlignRight
                        text: row.letter
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        color: row.color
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
            text: qsTr("Stash…")
            enabled: !stashModel.busy && repository.changeCount > 0
            onTriggered: {
                stashPrompt.value = "";
                Qt.callLater(stashPrompt.open);
            }
        }
        MenuItem {
            text: qsTr("Pop Latest Stash")
            enabled: !stashModel.busy && stashModel.count > 0
            onTriggered: stashModel.pop("stash@{0}")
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
        MenuSeparator {}
        MenuItem {
            text: qsTr("Show Git Output")
            onTriggered: page.Plugin.showPage("OutputPage")
        }
    }
}
