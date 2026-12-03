pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Rask.Platform

import KodePlugins.Git

// A commit over a blame label (docs/GIT.md, section 3): its author, date and
// whole message (selectable), its hash (copied by a click) and, on GitHub,
// GitLab or Bitbucket, its page. Kode makes it with the label's line and key.
ColumnLayout {
    id: tip

    property int line: -1
    // The commit's hash.
    property string key
    property Blamer blamer

    readonly property var commit: blamer?.commit(key) ?? ({})
    readonly property bool uncommitted: commit.uncommitted ?? false
    property string message: commit.summary ?? ""
    property string link
    property bool copied: false

    width: 420
    spacing: 6

    Component.onCompleted: {
        if (!tip.uncommitted && tip.key !== "")
            tip.blamer?.requestDetails(tip.key);
    }

    Connections {
        target: tip.blamer

        function onDetailsFound(hash: string, message: string, link: string) {
            if (hash !== tip.key)
                return;
            if (message !== "")
                tip.message = message;
            tip.link = link;
        }
    }

    Label {
        Layout.fillWidth: true
        text: tip.uncommitted ? qsTr("Uncommitted changes") : tip.commit.author ?? ""
        font.weight: Font.DemiBold
        elide: Text.ElideRight
    }

    Label {
        Layout.fillWidth: true
        visible: !tip.uncommitted
        text: tip.uncommitted ? "" : `${tip.commit.email ?? ""} · ${new Date(tip.commit.time ?? 0).toLocaleString(Qt.locale(), Locale.ShortFormat)}`
        color: SystemColors.secondaryLabel
        font.pixelSize: 11
        elide: Text.ElideRight
    }

    TextEdit {
        Layout.fillWidth: true
        Layout.maximumHeight: 220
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

    Label {
        Layout.fillWidth: true
        visible: tip.uncommitted
        text: qsTr("These lines changed since the last commit.")
        color: SystemColors.secondaryLabel
        font.pixelSize: 11
        wrapMode: Text.Wrap
    }

    RowLayout {
        visible: !tip.uncommitted
        spacing: 12

        // The short hash; a click copies the whole one.
        Label {
            text: tip.copied ? qsTr("Copied") : tip.key.slice(0, 8)
            font.family: "Menlo"
            font.pixelSize: 11
            color: hashHover.hovered ? SystemColors.controlAccent : SystemColors.secondaryLabel

            HoverHandler {
                id: hashHover

                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: {
                    hashCopy.text = tip.key;
                    hashCopy.selectAll();
                    hashCopy.copy();
                    tip.copied = true;
                    copiedTimer.restart();
                }
            }

            TextEdit {
                id: hashCopy

                visible: false
            }

            Timer {
                id: copiedTimer

                interval: 1500
                onTriggered: tip.copied = false
            }
        }

        Label {
            visible: !tip.uncommitted && tip.line >= 0
            text: qsTr("Line History")
            font.pixelSize: 11
            font.underline: historyHover.hovered
            color: SystemColors.controlAccent

            HoverHandler {
                id: historyHover

                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: tip.blamer?.lineHistory(tip.line)
            }
        }

        Label {
            visible: tip.link !== ""
            text: qsTr("Open Commit on the Web")
            font.pixelSize: 11
            font.underline: linkHover.hovered
            color: SystemColors.controlAccent

            HoverHandler {
                id: linkHover

                cursorShape: Qt.PointingHandCursor
            }

            TapHandler {
                onTapped: Qt.openUrlExternally(tip.link)
            }
        }
    }
}
