pragma ComponentBehavior: Bound

import QtQml

import Kode.Sdk
import KodePlugins.Git

// The plugin's service, made once when a folder with a .git opens: who
// changed each line (Blamer) and the commands.
PluginService {
    id: service

    readonly property Blamer blamer: blames

    function load() {
        changed.enabled = service.Plugin.setting("gutterChanges");
        blames.lineBlame = service.Plugin.setting("lineBlame");
        blames.ignoreWhitespace = service.Plugin.setting("ignoreWhitespace");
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
        name: "git.stageFile"
        onTriggered: changed.stageFile()
    }

    Command {
        name: "git.compareWithHead"
        onTriggered: changed.compareWith(true)
    }

    Command {
        name: "git.compareWithIndex"
        onTriggered: changed.compareWith(false)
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

        function onFailed(message: string) {
            failure.text = qsTr("Git: %1").arg(message === "" ? qsTr("the file could not be staged.") : message);
            failureShown.restart();
        }
    }
}
