# Merge request text: scripting: let a script show the window menu itself

Ready to file on invent.kde.org against `plasma/kwin` (`master`; the patch here is against `Plasma/6.8` and is expected to apply there with small offsets). Patch: `0001-scripting-windowMenuRequested.patch`.

**Status: draft, not built.** It still has to be built and tried in a nested KWin before filing. `useractions.cpp` may need `#include <algorithm>` for `std::max`.

---

**Title:** scripting: add workspace.windowMenuOverridden and windowMenuRequested

**Description:**

Shells built on KWin scripting sometimes draw their own window menu: a pie menu, a touch-friendly sheet, or a launcher-style overlay. Today a script cannot tell that the window menu was asked for, and cannot keep KWin's own menu from opening. The only ways around that are a decoration plugin, which does not cover client-side decorations or the shortcut, or a compiled plugin.

This change adds two things to the scripting `workspace` object:

- `windowMenuOverridden` (bool, read and write). While a script sets it to true, `Workspace::showWindowMenu()` no longer opens the user actions menu. It emits `windowMenuRequested` instead. The setting is counted per script and is undone when the script is unloaded, so a crashed or removed script gives KWin's menu back.
- `windowMenuRequested(Window window, point position)`. Emitted for every way into the window menu, all of which already go through `Workspace::showWindowMenu()`:
  - a title bar click (`DecoratedWindowImpl::requestShowWindowMenu`);
  - the mouse commands (`Options::MouseOperationsMenu`);
  - the "Window Operations Menu" shortcut;
  - clients asking through `xdg_toplevel.show_window_menu`.

The kiosk restriction `kwin_rmb` still applies: while it is denied, nothing is emitted. Desktop and dock windows are left alone, as in `UserActionsMenu::show()`.

Example:

```js
workspace.windowMenuOverridden = true;
workspace.windowMenuRequested.connect((window, pos) => {
    callDBus("org.example.Shell", "/WindowMenu", "org.example.Shell", "Show",
             window.internalId.toString(), pos.x, pos.y);
});
```

**Testing:** to do before filing. Planned checks, in a nested `kwin_wayland`:

- a script sets the property, and a title bar right-click, Alt+F3 and a client's `show_window_menu` each emit the signal, with no menu opening;
- unloading the script brings the menu back.

---

Context for Tick-Tock (not part of the MR text): the window pie opens in place of the title bar menu (case study p. 44, the one KWin exception). Tick-Tock's KWin script will pass the window and position to the window pie host over D-Bus, the way tick-tock-input's first-test script passes Meta. See `docs/status.md`, "The KWin title bar hook".
