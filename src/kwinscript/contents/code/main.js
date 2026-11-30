// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The title bar's context trigger, the scripting way: where KWin carries the
// windowMenuRequested signal (patches/kwin/0001, filed upstream), this script
// takes the window menu and hands it to the window pie host
// (org.ticktock.WindowPie, docs/window-pie.md). The compiled stopgap
// (src/kwin, ticktock-titlebar) stands down there. KWin does not say which
// input asked, so the input is "unknown"; the host opens the pie for it.

if (typeof overrideWindowMenu === "function") {
    overrideWindowMenu(true);
    workspace.windowMenuRequested.connect(function (window, position) {
        const desktops = workspace.desktops.map(function (d) {
            return d.id + "\t" + d.name;
        });
        const center = window.frameGeometry;
        const others = workspace.screens.filter(function (s) {
            const g = s.geometry;
            const x = center.x + center.width / 2, y = center.y + center.height / 2;
            return !(x >= g.x && x < g.x + g.width && y >= g.y && y < g.y + g.height);
        }).map(function (s) {
            return s.name;
        });
        const state = {
            title: window.caption,
            app: window.resourceClass,
            appId: window.desktopFileName,
            maximized: window.maximizeMode === 3,
            canMaximize: window.maximizable,
            fullscreen: window.fullScreen,
            canFullscreen: window.fullScreenable,
            noBorder: window.noBorder,
            keepBelow: window.keepBelow,
            keepOnTop: window.keepAbove,
            canTile: window.resizeable,
            canClose: window.closeable,
            canMinimize: window.minimizable,
            onAllDesktops: window.onAllDesktops,
            desktops: desktops,
            currentDesktop: window.desktops.length > 0 ? window.desktops[0].id : "",
            otherScreens: others,
        };
        callDBus("org.ticktock.WindowPie", "/WindowPie", "org.ticktock.WindowPie", "ContextTrigger",
                 window.internalId.toString(), "unknown", position.x, position.y, state);
    });
}
