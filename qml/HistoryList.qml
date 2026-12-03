pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

import Rask.Controls
import Rask.Platform

import KodePlugins.Git

// The Git page's History section (docs/GIT.md, "History"): the
// repository's commits, or the file in view's (the title's toggle), or
// Line History's; a filter (message, "@author"); a click opens a commit
// (its message and files: a file's click, its diff), a right click its
// actions; Show More loads the next page.
Column {
    id: section

    required property History history
    property bool collapsed: true

    signal branchAsked(string hash)
    signal checkoutAsked(string hash, string shortHash)

    readonly property var statusColors: ({
            "A": "#3aa856",
            "M": "#d8a032",
            "D": "#e0504a",
            "R": "#3a8ad8",
            "C": "#3a8ad8",
            "T": "#d8a032"
        })

    Connections {
        target: section.history

        function onLinesShown() {
            section.collapsed = false;
        }
    }

    // Open on Line History when the page is made for it.
    Component.onCompleted: section.collapsed = section.history.scope !== History.Lines

    // Read only while open.
    Binding {
        target: section.history
        property: "active"
        value: !section.collapsed
    }

    SectionTitle {
        width: section.width
        gap: 8
        text: qsTr("History")
        iconName: "clock.arrow.circlepath"
        iconColor: "#c47fd5"
        collapsed: section.collapsed
        onToggled: section.collapsed = !section.collapsed

        BarButton {
            implicitWidth: 22
            implicitHeight: 22
            checkable: true
            checked: section.history.scope !== History.Repository
            icon.name: "doc.text"
            icon.width: 16
            icon.height: 16
            toolTip: checked ? qsTr("Show the Repository's History") : qsTr("Show the File's History")
            onClicked: {
                section.history.scope = section.history.scope === History.Repository ? History.File : History.Repository;
                section.collapsed = false;
            }
        }
    }

    Item {
        visible: !section.collapsed
        width: section.width
        height: 34

        FilledTextField {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 12
            anchors.topMargin: 4
            anchors.bottomMargin: 4
            font.pixelSize: 12
            placeholderText: qsTr("Message, or @author")
            onTextEdited: section.history.filter = text
        }
    }

    // What is shown: the file, or its lines.
    RowLayout {
        visible: !section.collapsed && section.history.scope !== History.Repository
        width: section.width
        height: 22
        spacing: 4

        Label {
            Layout.fillWidth: true
            Layout.leftMargin: 14
            text: section.history.path === "" ? qsTr("No file of the repository in view") : section.history.scope === History.Lines ? (section.history.firstLine === section.history.lastLine ? qsTr("Line %1 of %2").arg(section.history.firstLine) : qsTr("Lines %1–%2 of %3").arg(section.history.firstLine).arg(section.history.lastLine)).arg(section.history.path.split("/").pop()) : section.history.path.split("/").pop()
            elide: Text.ElideMiddle
            font.pixelSize: 11
            color: SystemColors.secondaryLabel
        }
        BarButton {
            Layout.rightMargin: 8
            visible: section.history.scope === History.Lines
            implicitWidth: 18
            implicitHeight: 18
            icon.name: "xmark"
            icon.width: 11
            icon.height: 11
            toolTip: qsTr("Show the Repository's History")
            onClicked: section.history.scope = History.Repository
        }
    }

    Label {
        visible: !section.collapsed && !section.history.loading && section.history.count === 0 && (section.history.scope === History.Repository || section.history.path !== "")
        width: section.width
        height: 24
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        text: qsTr("No commits")
        font.pixelSize: 12
        color: SystemColors.secondaryLabel
    }

    Repeater {
        model: section.collapsed ? null : section.history

        delegate: Column {
            id: commit

            required property string hash
            required property string shortHash
            required property string author
            required property string email
            required property string date
            required property string ago
            required property string refs
            required property string summary
            required property bool open

            width: section.width

            Item {
                width: section.width
                height: 38

                HoverHandler {
                    id: hover
                }

                HelpTag {
                    text: `${commit.shortHash} · ${commit.author} <${commit.email}> · ${commit.date}`
                }

                TapHandler {
                    onTapped: section.history.toggle(commit.hash)
                }

                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: {
                        menuTarget.hash = commit.hash;
                        menuTarget.shortHash = commit.shortHash;
                        commitMenuLoader.active = true;
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.leftMargin: 6
                    anchors.rightMargin: 6
                    radius: 5
                    color: commit.open ? Qt.alpha(SystemColors.controlAccent, 0.18) : hover.hovered ? Qt.alpha(SystemColors.label, 0.08) : "transparent"
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 14
                    anchors.rightMargin: 12
                    anchors.topMargin: 3
                    anchors.bottomMargin: 3
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 4

                        IconImage {
                            name: commit.open ? "chevron.down" : "chevron.right"
                            sourceSize: Qt.size(9, 9)
                            color: SystemColors.tertiaryLabel
                        }
                        Label {
                            Layout.fillWidth: true
                            Layout.minimumWidth: 0
                            Layout.preferredWidth: 0
                            text: commit.summary
                            elide: Text.ElideRight
                            font.pixelSize: 12
                            color: SystemColors.label
                        }
                        // Its branches and tags, in a capsule.
                        Rectangle {
                            visible: commit.refs !== ""
                            Layout.maximumWidth: section.width / 3
                            implicitWidth: refsLabel.implicitWidth + 10
                            implicitHeight: 15
                            radius: 7.5
                            color: Qt.alpha(SystemColors.controlAccent, 0.22)

                            Label {
                                id: refsLabel

                                anchors.fill: parent
                                anchors.leftMargin: 5
                                anchors.rightMargin: 5
                                verticalAlignment: Text.AlignVCenter
                                text: commit.refs.replace("HEAD -> ", "")
                                elide: Text.ElideRight
                                font.pixelSize: 10
                                color: SystemColors.label
                            }
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        Layout.leftMargin: 13
                        text: `${commit.author} · ${commit.ago} · ${commit.shortHash}`
                        elide: Text.ElideRight
                        font.pixelSize: 11
                        color: SystemColors.tertiaryLabel
                    }
                }
            }

            // The open commit: its message, then its files.
            Loader {
                active: commit.open
                width: section.width
                visible: active

                sourceComponent: Column {
                    width: section.width
                    bottomPadding: 6

                    Label {
                        visible: section.history.message.includes("\n")
                        x: 27
                        width: section.width - 27 - 12
                        topPadding: 2
                        bottomPadding: 4
                        text: section.history.message.substring(section.history.message.indexOf("\n")).trim()
                        wrapMode: Text.Wrap
                        font.pixelSize: 11
                        color: SystemColors.secondaryLabel
                    }

                    Repeater {
                        model: section.history.files

                        delegate: Item {
                            id: file

                            required property var modelData
                            readonly property string path: file.modelData.path
                            readonly property string name: file.path.split("/").pop()
                            readonly property string folder: file.path.substring(0, file.path.length - file.name.length - 1)

                            width: section.width
                            height: 22

                            HoverHandler {
                                id: fileHover
                            }

                            HelpTag {
                                text: file.modelData.oldPath !== "" ? `${file.modelData.oldPath} → ${file.path}` : file.path
                            }

                            TapHandler {
                                onTapped: section.history.compareFile(file.path, file.modelData.oldPath, file.modelData.status)
                            }

                            Rectangle {
                                anchors.fill: parent
                                anchors.leftMargin: 6
                                anchors.rightMargin: 6
                                radius: 5
                                color: fileHover.hovered ? Qt.alpha(SystemColors.label, 0.08) : "transparent"
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 27
                                anchors.rightMargin: 12
                                spacing: 4

                                Label {
                                    Layout.preferredWidth: implicitWidth
                                    Layout.minimumWidth: Math.min(implicitWidth, 48)
                                    text: file.name
                                    elide: Text.ElideMiddle
                                    font.pixelSize: 12
                                    color: SystemColors.label
                                }
                                Label {
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    Layout.preferredWidth: 0
                                    text: file.folder
                                    elide: Text.ElideLeft
                                    font.pixelSize: 11
                                    color: SystemColors.tertiaryLabel
                                }
                                Label {
                                    text: file.modelData.status
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    color: section.statusColors[file.modelData.status] ?? SystemColors.secondaryLabel
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Item {
        visible: !section.collapsed && (section.history.hasMore || section.history.loading)
        width: section.width
        height: 28

        BusyIndicator {
            anchors.centerIn: parent
            visible: section.history.loading
            running: visible
            width: 16
            height: 16
        }
        Button {
            anchors.centerIn: parent
            visible: !section.history.loading
            flat: true
            text: qsTr("Show More")
            font.pixelSize: 12
            onClicked: section.history.loadMore()
        }
    }

    // The commit right-clicked, for its menu.
    QtObject {
        id: menuTarget

        property string hash
        property string shortHash
    }

    // A commit's menu, made when right-clicked, gone when closed.
    Loader {
        id: commitMenuLoader

        active: false
        sourceComponent: Item {
            Menu {
                id: commitMenu

                readonly property bool aFile: section.history.scope !== History.Repository && section.history.path !== ""

                popupType: Popup.Native
                onClosed: Qt.callLater(() => commitMenuLoader.active = false)
                Component.onCompleted: commitMenu.popup()

                MenuItem {
                    text: qsTr("Copy Hash")
                    onTriggered: section.history.copyHash(menuTarget.hash)
                }
                MenuSeparator {}
                MenuItem {
                    text: qsTr("Open File at This Revision")
                    enabled: commitMenu.aFile
                    onTriggered: section.history.openAtRevision(menuTarget.hash)
                }
                MenuItem {
                    text: qsTr("Compare with Current")
                    enabled: commitMenu.aFile
                    onTriggered: section.history.compareWithCurrent(menuTarget.hash)
                }
                MenuSeparator {}
                MenuItem {
                    text: qsTr("Create Branch Here…")
                    onTriggered: section.branchAsked(menuTarget.shortHash)
                }
                MenuItem {
                    text: qsTr("Checkout (Detached)…")
                    onTriggered: section.checkoutAsked(menuTarget.hash, menuTarget.shortHash)
                }
                MenuItem {
                    text: qsTr("Cherry-Pick")
                    onTriggered: section.history.cherryPick(menuTarget.hash)
                }
                MenuItem {
                    text: qsTr("Revert Commit")
                    onTriggered: section.history.revertCommit(menuTarget.hash)
                }
            }
        }
    }
}
