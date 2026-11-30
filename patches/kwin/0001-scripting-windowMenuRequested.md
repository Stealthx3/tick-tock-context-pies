# Merge request text: scripting: let a script show the window menu itself

Ready to file on invent.kde.org against `plasma/kwin` (`master`; the patch here is against `Plasma/6.8` and is expected to apply there with small offsets). Patch: `0001-scripting-windowMenuRequested.patch`.

**Status:** see `patches/README.md`.

---

**Title:** scripting: let a script show the window menu itself (overrideWindowMenu, windowMenuRequested)

**Description:**

Shells built on KWin scripting sometimes draw their own window menu: a pie menu, a touch-friendly sheet, or a launcher-style overlay. Today a script cannot tell that the window menu was asked for, and cannot keep KWin's own menu from opening. The only ways around that are a decoration plugin, which does not cover client-side decorations or the shortcut, or a compiled plugin.

This change adds two things to scripting:

- `overrideWindowMenu(bool)`, a global function like `registerShortcut`. While a script holds it, `Workspace::showWindowMenu()` no longer opens the user actions menu and emits `windowMenuRequested` instead. Each script holds its own claim and `~Script` releases it, so an unloaded or crashed script gives KWin's menu back. Workspace counts the claims (`setWindowMenuOverridden`, `isWindowMenuOverridden`).
- `workspace.windowMenuRequested(Window window, point position)`. It is emitted for every way into the window menu, all of which already go through `Workspace::showWindowMenu()`: a title bar click (`DecoratedWindowImpl::requestShowWindowMenu`), the mouse commands (`Options::MouseOperationsMenu`), the "Window Operations Menu" shortcut, and clients asking through `xdg_toplevel.show_window_menu`. The position is where KWin would have opened its own menu.

The kiosk restriction `kwin_rmb` still applies: while it is denied, nothing is emitted. Desktop and dock windows are left alone, as in `UserActionsMenu::show()`.

Example:

```js
overrideWindowMenu(true);
workspace.windowMenuRequested.connect((window, pos) => {
    callDBus("org.example.Shell", "/WindowMenu", "org.example.Shell", "Show",
             window.internalId.toString(), pos.x, pos.y);
});
```

**Testing:** `autotests/integration/scripting/windowmenu_test.cpp` (new). A script calls `overrideWindowMenu(true)`. `showWindowMenu()` then emits `windowMenuRequested` with the window and the position, KWin's menu stays closed, and the script receives the request. After the script is unloaded, the override is gone and KWin's menu opens again.

---

Context for Tick-Tock (not part of the MR text): the window pie opens in place of the title bar menu (case study p. 44, the one KWin exception). Tick-Tock's KWin script will pass the window and position to the window pie host over D-Bus, the way tick-tock-input's first-test script passes Meta. See `docs/status.md`, "The KWin title bar hook".
