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
        onToggled: (path, checked, actionType, args) => win.host.run(path, actionType, args, true, checked)
        onClosed: win.host.pieClosed()
    }
}
