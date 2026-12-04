pragma ComponentBehavior: Bound

import QtQml

import Rask.Dialogs

import Kode.Sdk
import KodePlugins.Git

// The plugin's service, made once when a folder with a .git opens: who
// changed each line (Blamer) and the commands.
PluginService {
    id: service

    readonly property Blamer blamer: blames
    // The active document's conflicts (the status bar counts them).
    readonly property Conflicts conflicts: conflictBlocks

    function on(key: string): bool {
        const value = service.Plugin.setting(key);
        return value === true || value === "true";
    }

    function load() {
        changed.enabled = service.on("gutterChanges");
        blames.lineBlame = service.on("lineBlame");
        blames.ignoreWhitespace = service.on("ignoreWhitespace");
        Options.blameFormat = service.Plugin.setting("blameFormat") || "${author}, ${ago} • ${summary}";
        Options.absoluteDates = service.Plugin.setting("blameDates") === "absolute";
        Options.treeStatus = service.on("treeStatus");
        Options.dimIgnored = service.on("dimIgnored");
        Options.fetchMinutes = Number(service.Plugin.setting("fetchMinutes")) || 0;
        Options.confirmDiscard = service.on("confirmDiscard");
        Options.pullRebase = service.Plugin.setting("pull") === "rebase";
        Options.updateByRebase = service.Plugin.setting("updateFromBase") === "rebase";
        Options.worktreesFolder = service.Plugin.setting("worktreesFolder") ?? "";
        Options.conflictActions = service.on("conflictActions");
        Options.mergeEditorFirst = service.on("mergeEditorFirst");
    }

    Component.onCompleted: service.load()
    Plugin.onSettingChanged: service.load()

    // The changed lines in the gutter.
    Changes {
        id: changed

        tip: changeTip
    }

    Component {
        id: changeTip

        ChangeTip {
            changes: changed
        }
    }

    Blamer {
        id: blames

        tip: blameTip
    }

    // Over a label: the commit.
    Component {
        id: blameTip

        BlameTip {
            blamer: blames
        }
    }

    Command {
        name: "git.toggleFileBlame"
        onTriggered: blames.toggleFileBlame()
    }

    Command {
        name: "git.toggleLineBlame"
        onTriggered: service.Plugin.setSetting("lineBlame", !blames.lineBlame)
    }

    Command {
        name: "git.lineHistory"
        onTriggered: changed.lineHistory()
    }

    Command {
        name: "git.stageFile"
        onTriggered: changed.stageFile()
    }

    Command {
        name: "git.stageSelectedLines"
        onTriggered: changed.stageSelection()
    }

    Conflicts {
        id: conflictBlocks

        // The editor's right-click menu offers Accept while the caret is in a block.
        onAtConflictChanged: service.Plugin.setContext("atConflict", atConflict ? "true" : "")
    }

    Command {
        name: "git.acceptCurrentHere"
        onTriggered: conflictBlocks.acceptCurrent()
    }

    Command {
        name: "git.acceptIncomingHere"
        onTriggered: conflictBlocks.acceptIncoming()
    }

    Command {
        name: "git.acceptBothHere"
        onTriggered: conflictBlocks.acceptBoth()
    }

    Command {
        name: "git.acceptCurrent"
        onTriggered: conflictBlocks.acceptCurrent()
    }

    Command {
        name: "git.acceptIncoming"
        onTriggered: conflictBlocks.acceptIncoming()
    }

    Command {
        name: "git.acceptBoth"
        onTriggered: conflictBlocks.acceptBoth()
    }

    Command {
        name: "git.acceptAllCurrent"
        onTriggered: conflictBlocks.acceptAllCurrent()
    }

    Command {
        name: "git.acceptAllIncoming"
        onTriggered: conflictBlocks.acceptAllIncoming()
    }

    Command {
        name: "git.acceptAllBoth"
        onTriggered: conflictBlocks.acceptAllBoth()
    }

    Command {
        name: "git.resolveInMergeEditor"
        onTriggered: {
            if (Workspace.activeDocument)
                MergeEditor.resolve(Workspace.activeDocument.url);
        }
    }

    Command {
        name: "git.nextConflict"
        onTriggered: conflictBlocks.next()
    }

    Command {
        name: "git.previousConflict"
        onTriggered: conflictBlocks.previous()
    }

    Command {
        name: "git.compareWithHead"
        onTriggered: changed.compareWith("HEAD")
    }

    Command {
        name: "git.compareWithIndex"
        onTriggered: changed.compareWith("")
    }

    Command {
        name: "git.compareWith"
        onTriggered: {
            revisionPrompt.window = changed.focusWindow();
            // After the menu that asked for it has gone: the sheet then becomes key.
            Qt.callLater(revisionPrompt.open);
        }
    }

    // Compare With…'s revision; the last one asked offered again.
    TextPrompt {
        id: revisionPrompt

        text: qsTr("Compare With")
        informativeText: qsTr("A branch, a tag or a commit (HEAD~1, main, v1.0).")
        value: "HEAD~1"
        buttons: [qsTr("Compare"), qsTr("Cancel")]
        onFinished: (button, value) => {
            revisionPrompt.value = value;
            if (button === 0 && value.trim() !== "")
                changed.compareWith(value);
        }
    }

    // Stage File's failure, for a moment.
    Notification {
        id: failure

        active: failureShown.running
    }

    Timer {
        id: failureShown

        interval: 6000
    }

    Connections {
        target: changed

        // Line History (the editor's menu, blame's tip): on the Git page.
        function onLinesAsked() {
            service.Plugin.showPage("GitPage");
        }

        function onFailed(message: string) {
            failure.text = qsTr("Git: %1").arg(message === "" ? qsTr("the change could not be staged.") : message);
            failureShown.restart();
        }
    }
}
