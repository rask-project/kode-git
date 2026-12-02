import QtQml

import Kode.Sdk
import KodePlugins.SortLines

// The plugin's service (the manifest's "service"): made when it activates,
// on its command; it handles the commands the manifest contributes.
PluginService {
    Command {
        name: "sort-lines.sort"
        onTriggered: Lines.sort(Workspace.activeDocument)
    }
}
