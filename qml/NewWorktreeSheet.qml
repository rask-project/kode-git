pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Rask.Controls
import Rask.Platform

import KodePlugins.Git

// New Worktree (docs/GIT.md, "Worktrees"): on a new branch (its name, where
// it starts: HEAD, a branch or a commit typed) or an existing one (a local
// branch checked out nowhere, a remote's tracked by a new local one); the
// folder, beside the repository by default; opened in a new window or not.
Sheet {
    id: sheet

    required property Worktrees worktrees
    readonly property bool newBranch: kind.currentIndex === 0
    readonly property string branch: sheet.newBranch ? nameField.text.trim() : existingBox.currentText
    // The folder follows the branch until it is typed.
    property bool folderTyped: false
    // Create was pressed: the worktree is being made (`worktrees.finished()` ends it).
    property bool creating: false

    maximumWidth: 480
    onOpened: {
        sheet.worktrees.readBranches();
        nameField.forceActiveFocus();
    }
    onBranchChanged: {
        if (!sheet.folderTyped)
            folderField.text = sheet.branch !== "" ? sheet.worktrees.folderFor(sheet.branch) : "";
    }

    contentItem: ColumnLayout {
        spacing: 12

        Label {
            text: qsTr("New Worktree")
            font.bold: true
            color: SystemColors.label
        }
        SegmentedControl {
            id: kind

            segments: [qsTr("New Branch"), qsTr("Existing Branch")]
            onActivated: index => kind.currentIndex = index
        }
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: 10
            rowSpacing: 8

            Label {
                visible: sheet.newBranch
                text: qsTr("Name")
            }
            TextField {
                id: nameField

                visible: sheet.newBranch
                Layout.fillWidth: true
                placeholderText: qsTr("feature/name")
            }
            Label {
                visible: sheet.newBranch
                text: qsTr("From")
            }
            ComboBox {
                id: startBox

                visible: sheet.newBranch
                Layout.fillWidth: true
                editable: true
                model: sheet.worktrees.startPoints
                Accessible.name: qsTr("Start point: a branch or a commit")
            }
            Label {
                visible: !sheet.newBranch
                text: qsTr("Branch")
            }
            ComboBox {
                id: existingBox

                visible: !sheet.newBranch
                Layout.fillWidth: true
                model: sheet.worktrees.freeBranches.concat(sheet.worktrees.remoteBranches)
            }
            Label {
                text: qsTr("Folder")
            }
            TextField {
                id: folderField

                Layout.fillWidth: true
                onTextEdited: sheet.folderTyped = true
            }
        }
        Label {
            visible: !sheet.newBranch && existingBox.count === 0
            text: qsTr("Every local branch is checked out in a worktree already.")
            color: SystemColors.secondaryLabel
            font.pixelSize: 11
        }
        CheckBox {
            id: openBox

            text: qsTr("Open in a new window")
            checked: true
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Item {
                Layout.fillWidth: true
            }
            Button {
                text: qsTr("Cancel")
                onClicked: sheet.close()
            }
            Button {
                text: qsTr("Create")
                highlighted: true
                enabled: sheet.branch !== "" && folderField.text.trim() !== ""
                onClicked: {
                    sheet.creating = true;
                    sheet.worktrees.add(sheet.newBranch, sheet.branch, folderField.text, startBox.editText, openBox.checked);
                    sheet.close();
                }
            }
        }
    }
}
