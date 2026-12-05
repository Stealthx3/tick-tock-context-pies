// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Typing into a context pie (rules 2.44 to 2.49): tick-tock-home-search's
// search overlay takes the pie's place, the hub's field at the hub, with the
// pie's target as a chip, the target's own actions first (rule 2.48), and
// for files "Open with" (their URLs). The surface (ContextPieSurface.qml)
// loads this with a Loader, so without org.ticktock.homesearch installed
// the pies still open; typing then goes to the pie as before.

import QtQuick
import org.ticktock.homesearch

Item {
    id: root

    /// The surface's ContextPie and the host (ContextPieHost).
    required property Item contextPie
    required property QtObject host

    readonly property alias controller: search
    // The newest level's hub: where the field goes.
    readonly property var hub: {
        const levels = contextPie.controller.levels
        return levels.length > 0 ? levels[levels.length - 1] : null
    }

    function back() {
        contextPie.held = false
        contextPie.focusInput()
    }

    Component.onCompleted: {
        contextPie.isSearchKey = (text, modifiers) => root.host.typeToSearch() && search.isSearchKey(text, modifiers)
        // The overlay sizes itself from the pie it replaced (rule 2.44: as
        // tall as the pie, with the plate's aspect) through `pieLevel`
        // (tick-tock-home-search#50). An older overlay has no such property:
        // it keeps its own size.
        if (overlay.pieLevel !== undefined) {
            overlay.pieLevel = Qt.binding(() => root.hub)
        }
    }

    Connections {
        target: root.contextPie
        function onTyped(text) {
            // The chip names the target, the hub's label; the search lists
            // its own actions from the pie's menu first (rule 2.48).
            // "Slice of this file's pie" (plate p. 62); an older controller has no such property.
            if (search.targetNoun !== undefined) {
                search.targetNoun = root.host.targetNoun()
            }
            search.start(text, root.host.targetLabel(), root.host.menuDocumentText(), root.host.targetUrls())
            root.contextPie.held = true
            overlay.forceActiveFocus()
        }
        function onClosed() {
            search.reset()
            root.contextPie.held = false
        }
    }
    SearchController {
        id: search
        // Esc, or Backspace on an empty field: the pie comes back with its aim (rule 2.49).
        onRestoreRequested: root.back()
        onCloseRequested: root.contextPie.dismiss()
        // One of the target's own actions: run as if chosen in the pie.
        onSliceRequested: (path, actionType, args) => root.host.runFromSearch(path, actionType, args)
        // "Open with" an app, for files (KService's desktop name).
        onOpenWithRequested: (app, urls) => root.host.openWith(app, urls)
        onRan: (group, text) => console.info("tick-tock-context-pies: search ran", group, text)
    }
    SearchOverlay {
        id: overlay
        anchors.fill: parent
        controller: search
        hubX: root.hub ? root.hub.x : width / 2
        hubY: root.hub ? root.hub.y : height / 2
        // A quick-select still selects the pie's slices (rule 2.44): a leaf
        // runs and the pie closes; a submenu opens, so the pie comes back.
        onQuickSelect: (combination) => {
            if (root.contextPie.controls.quickSelect(combination) && root.contextPie.open) {
                search.reset()
                root.back()
            }
        }
    }
}
