pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Rask.Controls
import Rask.Platform

import KodePlugins.Git

// A changed line's mark, clicked (docs/GIT.md, section 4): what the change
// replaced in the index, and Revert (the index's lines back) or Stage (this
// change alone into the index); Previous and Next show the other changes
// here, the caret taken to each. Kode makes it with the mark's line.
ColumnLayout {
    id: tip

    property int line: -1
    property string key
    property Changes changes

    readonly property var change: tip.changes?.changeAt(tip.line) ?? ({})
    // What was done: "reverted", "staged", or a failure's message.
    property string done

    function step(by: int) {
        const line = tip.changes.changeLine(tip.line, by);
        if (line < 0)
            return;
        tip.line = line;
        tip.done = "";
        tip.changes.goTo(line);
    }

    width: 460
    spacing: 8

    Connections {
        target: tip.changes

        function onStaged(line: int) {
            if (line === tip.line)
                tip.done = qsTr("Staged.");
        }
        function onFailed(message: string) {
            tip.done = message === "" ? qsTr("The change could not be staged.") : message;
        }
    }

    RowLayout {
        Layout.fillWidth: true

        Label {
            Layout.fillWidth: true
            text: tip.change.kind === "added" ? qsTr("Added Lines") : (tip.change.kind === "removed" ? qsTr("Removed Lines") : qsTr("Changed Lines"))
            font.weight: Font.DemiBold
        }

        Label {
            visible: tip.change.total !== undefined
            text: qsTr("%1 of %2").arg(tip.change.index).arg(tip.change.total)
            color: SystemColors.secondaryLabel
            font.pixelSize: 11
        }

        BarButton {
            implicitWidth: 20
            implicitHeight: 20
            enabled: (tip.change.total ?? 0) > 1
            icon.name: "chevron.up"
            icon.width: 11
            icon.height: 11
            toolTip: qsTr("Previous Change")
            onClicked: tip.step(-1)
        }

        BarButton {
            implicitWidth: 20
            implicitHeight: 20
            enabled: (tip.change.total ?? 0) > 1
            icon.name: "chevron.down"
            icon.width: 11
            icon.height: 11
            toolTip: qsTr("Next Change")
            onClicked: tip.step(1)
        }
    }

    // The index's lines it replaced.
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(removedText.implicitHeight + 12, 260)
        visible: (tip.change.removed ?? "") !== ""
        radius: 4
        color: Qt.alpha("#f85149", 0.12)
        clip: true

        Flickable {
            anchors.fill: parent
            anchors.margins: 6
            contentWidth: removedText.implicitWidth
            contentHeight: removedText.implicitHeight
            boundsBehavior: Flickable.StopAtBounds

            TextEdit {
                id: removedText

                text: (tip.change.removed ?? "").replace(/\n$/, "")
                textFormat: TextEdit.PlainText
                readOnly: true
                selectByMouse: true
                font.family: "Menlo"
                font.pixelSize: 11
                color: SystemColors.label
                selectionColor: Qt.alpha(SystemColors.controlAccent, 0.4)
                selectedTextColor: color
            }
        }
    }

    Label {
        Layout.fillWidth: true
        visible: tip.change.kind === "added"
        text: tip.change.count === 1 ? qsTr("1 line not in the index.") : qsTr("%1 lines not in the index.").arg(tip.change.count)
        color: SystemColors.secondaryLabel
        font.pixelSize: 11
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8

        Label {
            Layout.fillWidth: true
            text: tip.done
            color: SystemColors.secondaryLabel
            font.pixelSize: 11
            elide: Text.ElideRight
        }

        Button {
            text: qsTr("Revert")
            enabled: tip.done === "" && tip.change.kind !== undefined
            onClicked: {
                if (tip.changes.revert(tip.line))
                    tip.done = qsTr("Reverted.");
            }
        }

        Button {
            text: qsTr("Stage")
            enabled: tip.done === "" && tip.change.kind !== undefined
            onClicked: tip.changes.stage(tip.line)
        }
    }
}
