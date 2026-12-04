pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Rask.Platform

import Kode.Sdk
import KodePlugins.Git

// A commit over a blame label (docs/GIT.md, section 3): its author, date and
// whole message (selectable), what it changed in the line, its hash (copied
// by a click); Show Commit, Line History, Previous Revision (who changed the
// line before it, in the tip; Back returns) and, on GitHub, GitLab or
// Bitbucket, its page and a link to the line. Kode makes it with the label's
// line and key; in the file's column the commit's lines are tinted meanwhile.
ColumnLayout {
    id: tip

    property int line: -1
    // The commit's hash.
    property string key
    property Blamer blamer

    // The commit shown: the label's, or one before it (Previous Revision).
    property var shown: blamer?.commit(key, line) ?? ({})
    // Those stepped back from.
    property var stack: []
    readonly property bool uncommitted: shown.uncommitted ?? false
    property string message: shown.summary ?? ""
    property string link
    property string lineLink
    property string diff
    // Previous Revision asked and none is there.
    property bool first: false
    property bool asking: false
    property string copied

    width: 440
    spacing: 6

    function ask() {
        tip.message = tip.shown.summary ?? "";
        tip.link = "";
        tip.lineLink = "";
        tip.diff = "";
        tip.first = false;
        if (!tip.uncommitted && (tip.shown.hash ?? "") !== "")
            tip.blamer?.requestDetails(tip.shown.hash, tip.shown.path ?? "", tip.shown.origin ?? -1);
    }

    function copy(text: string, what: string) {
        tip.blamer?.copy(text);
        tip.copied = what;
        copiedTimer.restart();
    }

    Component.onCompleted: {
        tip.ask();
        if (Workspace.activeDocument?.labelColumn ?? false)
            tip.blamer?.select(tip.key);
    }
    Component.onDestruction: tip.blamer?.select("")

    Connections {
        target: tip.blamer

        function onDetailsFound(hash: string, message: string, link: string, lineLink: string, diff: string) {
            if (hash !== tip.shown.hash)
                return;
            if (message !== "")
                tip.message = message;
            tip.link = link;
            tip.lineLink = lineLink;
            tip.diff = diff;
        }

        function onPreviousFound(hash: string, previous: var) {
            if (hash !== tip.shown.hash || !tip.asking)
                return;
            tip.asking = false;
            if ((previous.hash ?? "") === "") {
                tip.first = true;
                return;
            }
            tip.stack = tip.stack.concat([tip.shown]);
            tip.shown = previous;
            tip.ask();
        }
    }

    Timer {
        id: copiedTimer

        interval: 1500
        onTriggered: tip.copied = ""
    }

    RowLayout {
        Layout.fillWidth: true

        Label {
            Layout.fillWidth: true
            text: tip.uncommitted ? qsTr("Uncommitted changes") : tip.shown.author ?? ""
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }
        Label {
            visible: tip.stack.length > 0
            text: tip.stack.length === 1 ? qsTr("1 revision back") : qsTr("%1 revisions back").arg(tip.stack.length)
            color: SystemColors.secondaryLabel
            font.pixelSize: 11
        }
    }

    Label {
        Layout.fillWidth: true
        visible: !tip.uncommitted
        text: tip.uncommitted ? "" : `${tip.shown.email ?? ""} · ${new Date(tip.shown.time ?? 0).toLocaleString(Qt.locale(), Locale.ShortFormat)}`
        color: SystemColors.secondaryLabel
        font.pixelSize: 11
        elide: Text.ElideRight
    }

    TextEdit {
        Layout.fillWidth: true
        Layout.maximumHeight: 200
        visible: !tip.uncommitted
        text: tip.message
        textFormat: TextEdit.PlainText
        wrapMode: TextEdit.Wrap
        readOnly: true
        selectByMouse: true
        clip: true
        font.pixelSize: 12
        color: SystemColors.label
        selectionColor: Qt.alpha(SystemColors.controlAccent, 0.4)
        selectedTextColor: color
    }

    // What the commit changed in the line: its hunk, removed lines red, added ones green.
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(diffColumn.implicitHeight + 10, 180)
        visible: tip.diff !== ""
        radius: 4
        color: Qt.alpha(SystemColors.label, 0.05)
        clip: true

        Column {
            id: diffColumn

            x: 6
            y: 5
            width: parent.width - 12

            Repeater {
                model: tip.diff === "" ? [] : tip.diff.split("\n")

                delegate: Label {
                    required property string modelData

                    width: diffColumn.width
                    text: modelData
                    elide: Text.ElideRight
                    font.family: "Menlo"
                    font.pixelSize: 11
                    color: modelData.startsWith("-") ? "#e5534b" : "#3fb950"
                }
            }
        }
    }

    Label {
        Layout.fillWidth: true
        visible: tip.uncommitted
        text: qsTr("These lines changed since the last commit.")
        color: SystemColors.secondaryLabel
        font.pixelSize: 11
        wrapMode: Text.Wrap
    }

    Label {
        Layout.fillWidth: true
        visible: tip.first
        text: qsTr("The line was added by this commit: none before it.")
        color: SystemColors.secondaryLabel
        font.pixelSize: 11
        wrapMode: Text.Wrap
    }

    component TipLink: Label {
        id: tipLink

        signal activated

        font.pixelSize: 11
        font.underline: linkHover.hovered
        color: SystemColors.controlAccent

        HoverHandler {
            id: linkHover

            cursorShape: Qt.PointingHandCursor
        }

        TapHandler {
            onTapped: tipLink.activated()
        }
    }

    Flow {
        Layout.fillWidth: true
        visible: !tip.uncommitted
        spacing: 12

        // The short hash; a click copies the whole one.
        Label {
            text: tip.copied === "hash" ? qsTr("Copied") : (tip.shown.hash ?? "").slice(0, 8)
            font.family: "Menlo"
            font.pixelSize: 11
            color: hashHover.hovered ? SystemColors.controlAccent : SystemColors.secondaryLabel

            HoverHandler {
                id: hashHover

                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: tip.copy(tip.shown.hash, "hash")
            }
        }

        TipLink {
            text: qsTr("Show Commit")
            onActivated: tip.blamer?.showCommit(tip.shown.hash)
        }

        TipLink {
            visible: tip.line >= 0 && tip.stack.length === 0
            text: qsTr("Line History")
            onActivated: tip.blamer?.lineHistory(tip.line)
        }

        TipLink {
            visible: !tip.first && (tip.shown.origin ?? -1) >= 0
            text: tip.asking ? qsTr("Looking…") : qsTr("Previous Revision")
            onActivated: {
                if (tip.asking)
                    return;
                tip.asking = true;
                tip.blamer?.requestPrevious(tip.shown.hash, tip.shown.path ?? "", tip.shown.origin ?? -1);
            }
        }

        TipLink {
            visible: tip.stack.length > 0
            text: qsTr("Back")
            onActivated: {
                tip.shown = tip.stack[tip.stack.length - 1];
                tip.stack = tip.stack.slice(0, -1);
                tip.ask();
            }
        }

        TipLink {
            visible: tip.lineLink !== ""
            text: tip.copied === "link" ? qsTr("Copied") : qsTr("Copy Link to the Line")
            onActivated: tip.copy(tip.lineLink, "link")
        }

        TipLink {
            visible: tip.link !== ""
            text: qsTr("Open Commit on the Web")
            onActivated: Qt.openUrlExternally(tip.link)
        }
    }
}
