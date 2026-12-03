pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import Rask.Controls
import Rask.Platform

import KodePlugins.Git

// The Git page's Stashes section (docs/GIT.md, "Stash"): each stash's
// message, its branch and age; a click shows its changes, a right click:
// Apply, Pop, Drop… (asked). The title: + (Stash…).
Column {
    id: section

    required property Stashes stashes
    property bool collapsed: false

    signal stashAsked
    signal dropAsked(string ref, string message)

    SectionTitle {
        width: section.width
        gap: 8
        text: qsTr("Stashes")
        iconName: "tray.full"
        iconColor: "#a77bd6"
        count: section.stashes.count
        collapsed: section.collapsed
        onToggled: section.collapsed = !section.collapsed

        BarButton {
            implicitWidth: 22
            implicitHeight: 22
            enabled: !section.stashes.busy
            icon.name: "plus"
            icon.width: 16
            icon.height: 16
            toolTip: qsTr("Stash…")
            onClicked: section.stashAsked()
        }
    }

    Repeater {
        model: section.collapsed ? null : section.stashes

        delegate: Item {
            id: row

            required property string ref
            required property string message
            required property string branch
            required property string ago

            width: section.width
            height: 24

            HoverHandler {
                id: hover
            }

            HelpTag {
                text: `${row.ref} · ${row.message}`
            }

            TapHandler {
                onTapped: section.stashes.show(row.ref)
            }

            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: {
                    stashMenu.ref = row.ref;
                    stashMenu.message = row.message;
                    stashMenu.popup();
                }
            }

            Rectangle {
                anchors.fill: parent
                anchors.leftMargin: 6
                anchors.rightMargin: 6
                radius: 5
                color: hover.hovered ? Qt.alpha(SystemColors.label, 0.08) : "transparent"
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 26
                anchors.rightMargin: 12
                spacing: 5

                // The message takes the room; its branch and age keep theirs while they fit.
                Label {
                    Layout.fillWidth: true
                    Layout.minimumWidth: Math.min(implicitWidth, 60)
                    Layout.preferredWidth: 0
                    text: row.message
                    elide: Text.ElideRight
                    font.pixelSize: 12
                    color: SystemColors.label
                }
                Label {
                    Layout.minimumWidth: 0
                    Layout.preferredWidth: implicitWidth
                    text: `${row.branch} · ${row.ago}`
                    elide: Text.ElideLeft
                    font.pixelSize: 11
                    color: SystemColors.tertiaryLabel
                }
            }
        }
    }

    // A stash's menu (three items: made with the section).
    Menu {
        id: stashMenu

        property string ref
        property string message

        popupType: Popup.Native

        MenuItem {
            text: qsTr("Show Changes")
            onTriggered: section.stashes.show(stashMenu.ref)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Apply")
            enabled: !section.stashes.busy
            onTriggered: section.stashes.apply(stashMenu.ref)
        }
        MenuItem {
            text: qsTr("Pop")
            enabled: !section.stashes.busy
            onTriggered: section.stashes.pop(stashMenu.ref)
        }
        MenuSeparator {}
        MenuItem {
            text: qsTr("Drop…")
            enabled: !section.stashes.busy
            onTriggered: section.dropAsked(stashMenu.ref, stashMenu.message)
        }
    }
}
