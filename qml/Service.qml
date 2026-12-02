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
        blames.lineBlame = service.Plugin.setting("lineBlame");
        blames.ignoreWhitespace = service.Plugin.setting("ignoreWhitespace");
    }

    Component.onCompleted: service.load()
    Plugin.onSettingChanged: service.load()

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
}
