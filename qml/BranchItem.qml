import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl

import Rask.Platform

import KodePlugins.Git

// The window's branch in its status bar (docs/GIT.md, section 4): the
// branch (the commit when detached), a dot while the work tree has changes,
// ahead and behind its upstream.
Row {
    id: item

    // The window's, from Kode.
    property url folder

    spacing: 4
    visible: branch.repository

    BranchStatus {
        id: branch

        folder: item.folder
    }

    IconImage {
        anchors.verticalCenter: parent.verticalCenter
        name: branch.detached ? "smallcircle.filled.circle" : "arrow.triangle.branch"
        sourceSize.width: 12
        sourceSize.height: 12
        color: SystemColors.secondaryLabel
    }

    Label {
        anchors.verticalCenter: parent.verticalCenter
        text: branch.name + (branch.hasChanges ? " •" : "") + (branch.ahead > 0 ? ` ↑${branch.ahead}` : "") + (branch.behind > 0 ? ` ↓${branch.behind}` : "")
        color: SystemColors.secondaryLabel
        font.pixelSize: 11
    }
}
