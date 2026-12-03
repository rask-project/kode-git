import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Layouts

import Rask.Platform

// A Git page section's title, as the Finder's sidebar and Xcode's
// navigators: a chevron turning as it opens, the section's symbol in its
// color, the title, its buttons while the pointer is on it (`actions`), the
// count in a capsule. A click opens or closes it.
Item {
    id: title

    required property string text
    required property string iconName
    required property color iconColor
    property int count
    property bool collapsed
    // Room above it, apart from the section before.
    property int gap
    readonly property bool hovered: hover.hovered
    default property alias actions: actionRow.data
    readonly property bool dark: Application.styleHints.colorScheme === Qt.ColorScheme.Dark

    signal toggled

    implicitHeight: 28 + title.gap

    HoverHandler {
        id: hover
    }

    TapHandler {
        id: tap

        onTapped: title.toggled()
    }

    // A button's face, as the SegmentedControl's track.
    Rectangle {
        id: face

        readonly property real lift: tap.pressed ? 0.1 : (hover.hovered ? 0.05 : 0)

        anchors.fill: parent
        anchors.leftMargin: 6
        anchors.rightMargin: 6
        anchors.topMargin: 2 + title.gap
        anchors.bottomMargin: 2
        radius: height / 2
        border.width: 1
        border.color: title.dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.09)
        gradient: Gradient {
            GradientStop {
                position: 0
                color: title.dark ? Qt.rgba(1, 1, 1, 0.09 + face.lift) : Qt.rgba(1, 1, 1, 0.75 - face.lift)
            }
            GradientStop {
                position: 1
                color: title.dark ? Qt.rgba(1, 1, 1, 0.05 + face.lift) : Qt.rgba(1, 1, 1, 0.55 - face.lift)
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.topMargin: title.gap
        anchors.leftMargin: 14
        anchors.rightMargin: 10
        spacing: 6

        IconImage {
            name: "chevron.right"
            sourceSize: Qt.size(9, 9)
            color: SystemColors.secondaryLabel
            rotation: title.collapsed ? 0 : 90

            Behavior on rotation {
                NumberAnimation {
                    duration: 150
                    easing.type: Easing.OutCubic
                }
            }
        }
        IconImage {
            name: title.iconName
            sourceSize: Qt.size(13, 13)
            color: title.iconColor
        }
        Label {
            Layout.fillWidth: true
            text: title.text
            elide: Text.ElideRight
            font.pixelSize: 12
            font.weight: Font.DemiBold
            color: SystemColors.label
        }
        RowLayout {
            id: actionRow

            visible: hover.hovered
            spacing: 0
        }
        Rectangle {
            visible: title.count > 0
            Layout.preferredWidth: Math.max(18, countLabel.implicitWidth + 10)
            Layout.preferredHeight: 16
            radius: 8
            color: Qt.alpha(SystemColors.label, 0.1)

            Label {
                id: countLabel

                anchors.centerIn: parent
                text: title.count
                font.pixelSize: 10
                font.weight: Font.DemiBold
                font.features: {
                    "tnum": 1
                }
                color: SystemColors.secondaryLabel
            }
        }
    }
}
