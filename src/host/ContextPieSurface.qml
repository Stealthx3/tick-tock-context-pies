// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The context pie's surface: one full-screen layer-shell window per opening
// (main.cpp sets the layer), holding the renderer's ContextPie. `host` is the
// program's ContextPieHost, which runs the chosen actions.

import QtQuick
import org.ticktock.contextpies

Window {
    id: win
    color: "transparent"
    flags: Qt.FramelessWindowHint
    visible: false

    required property QtObject host
    readonly property alias pie: cp.controller
    property alias contextPie: cp

    ContextPie {
        id: cp
        anchors.fill: parent
        onActivated: (path, actionType, args) => win.host.run(path, actionType, args, false, false)
        onToggled: (path, checked, actionType, args) => {
            win.host.run(path, actionType, args, true, checked)
            for (const same of win.host.sameSwitches(path, args)) {
                cp.controller.setChecked(same, checked)
            }
        }
        onClosed: reason => win.host.pieClosed(win, reason)
        onCloseFinished: win.host.pieFolded(win)
        onHomeRequested: (x, y) => win.host.goHome(x, y)
    }
    // Typing into the pie opens tick-tock-home-search's search overlay in its
    // place (rules 2.44, 2.48), when that module is installed.
    Loader {
        id: searchLoader
        objectName: "search"
        anchors.fill: parent
        Component.onCompleted: setSource("qrc:/qt/qml/org/ticktock/contextpieshost/ContextPieSearch.qml", {contextPie: cp, host: win.host})
        onStatusChanged: {
            if (status === Loader.Error) {
                console.info("tick-tock-context-pies: no org.ticktock.homesearch; typing into a pie goes to the pie")
            }
        }
    }
    readonly property bool searchActive: searchLoader.item ? searchLoader.item.controller.active : false
    readonly property string searchChip: searchLoader.item ? searchLoader.item.controller.chip : ""

    // The shared animation speed ([Animation] AllEffects, or [Controls]
    // ControlsSpeed, in ticktockrc) from tick-tock-controls' host module
    // org.ticktock.controls.desktop, when it is installed; without it, the
    // standard speed.
    Component.onCompleted: {
        try {
            const speed = Qt.createQmlObject("import QtQml\nimport org.ticktock.controls.desktop\nQtObject { readonly property real scale: AnimationSpeed.motionScale }",
                                             win, "AnimationSpeed")
            cp.motionScale = Qt.binding(() => speed.scale)
        } catch (e) {
            console.info("tick-tock-context-pies: no org.ticktock.controls.desktop; the standard animation speed")
        }
    }
}
