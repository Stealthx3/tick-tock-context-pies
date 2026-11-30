# Status

## Milestone M5 (context pies): in progress

Brief: Prompt 9 of `tick-tock-shell/docs/handoff/starting-prompts.md`, with task 5 (the dynamic fallback pie, maintainer decision of 2026-11-30).

| Task | State |
|---|---|
| 1. Check first: the Qt platform theme bridge, the KWin title bar hook | Reported below, from the Qt 6.8 and KWin 6.8 sources. To measure in the lab with a prototype. |
| 2. Translating readable menus, with stable ids per app | Done: core (`m5-translation`), and the DBusMenu, QMenu and KFileItemActions readers with the pie host (`m5-readers`). |
| 3. Slice count, anchored verbs, sections and states; the classic list; the hollow ring | Core done for slice count, anchors, states, check items, radio groups and pulls. Sections wait on the menu format (Interface needs). The list and the hollow ring: not started. |
| 4. The window pie's model; the menu-bar pie | Model done. **For tick-tock-windows:** see "The window pie model" below. |
| 5. The dynamic fallback pie | Works for DBusMenu (`ShowMenu`, `m5-readers`). Qt menus follow with the bridge prototype. |

**Exit check (Prompt 9): passes in the lab** (branch `m5-readers`, 2026-11-30), in a headless nested KWin, on Arch with Plasma 6.8.3 (8/8 tests) and Ubuntu 26.04 with Plasma 6.6.7 LTS (7/7):

- **`e2e.tray`:** a KStatusNotifierItem tray app's menu opens as a pie over DBusMenu.
  - Mute flips, and the pie stays open; Open reaches the app.
  - Quit sits at the bottom, as a pull slice.
  - The app then runs again with its menu built in another order and without Mute, so it has new DBusMenu ids. Every slice is at the same angle, Mute is dimmed in its slot, and Settings still reaches the app.
- **`e2e.files`:** a text file's KFileItemActions open as a pie: "Open with TT Viewer" at the top, Open With…, the service menu "TT Hello" and Activities.
  - TT Hello runs.
  - A second opening keeps every angle, and Open with runs the viewer.
- **`e2e.menu`:** the dynamic fallback, `ShowMenu` on an element's DBusMenu, opens and runs.

The tests run only when the container has the render node (Lab finding below). Plasma-free build: 3/3.

## Check first (task 1), from the sources (2026-11-30)

### The Qt platform theme bridge

**Result: possible for Qt Widgets and for Qt Quick menus that ask to be native. It needs a proxy platform theme plugin that uses Qt's private API. To be built and measured.**

- **Qt Widgets never asks the platform theme for a popup menu.** In Qt 6.8, `QMenu::popup()` and `QMenu::exec()` always draw the menu as a widget (`qmenu.cpp`, `QMenuPrivate::popup`). `QPlatformTheme::createPlatformMenu()` is called only for native menu bars and tray icons. The case study was right to say the plugin "would have to catch them as they open" (p. 44).
  - The bridge can catch them in the app's process. It installs an application event filter, and connects to `QMenu::aboutToShow`, which is emitted before the window exists.
  - On a context menu (a QMenu with no QMenuBar or QMenu parent chain), it sets `Qt::WA_DontShowOnScreen`, so `exec()`'s event loop runs and no popup surface appears.
  - It exports the QMenu's actions over DBusMenu, adding each QAction's `objectName` (KXMLGUI action names are the best stable ids, p. 44). It then asks the shell to open the pie.
  - The choice comes back as `QMenu::setActiveAction()` plus a Return key event, so `exec()` returns the chosen action as the app expects. A cancel is `QMenu::close()`.
- **Qt Quick Controls and Kirigami:** a `Menu` with `popupType: Popup.Native` (Qt 6.8 and later) calls the platform theme's `createPlatformMenu()` and shows it with `QPlatformMenu::showPopup()` (`qquickmenu.cpp`). On Linux no theme supplies one today, so Qt falls back to its own popup. The bridge supplies a `QPlatformMenu` that exports over DBusMenu and opens the pie.
  - Menus with the default popup type (most of Kirigami and the qqc2-desktop-style) are not seen.
  - Upstream route: ask qqc2-desktop-style to make its Menu `Popup.Native` where the theme offers native menus. That would be a KDE merge request, not done.
- **One theme plugin per app:** Plasma apps load the `kde` theme (plasma-integration). Tick-Tock's bridge must therefore be a **proxy** (`QT_QPA_PLATFORMTHEME=ticktock`). It loads `kde` through `QPlatformThemeFactory`, forwards every call to it, and adds only the menu parts.
  - This uses Qt's private Gui API, as plasma-integration itself does, so the plugin is built per Qt version.
  - The session script would set the variable. It reaches only Qt apps started in the Tick-Tock session; Flatpak apps carry their own Qt.
- **Shared with DBusMenu:** the bridge hands the shell a DBusMenu, so tray menus, global menus and Qt menus share one reader. That is task 5's "Qt menu through the platform theme bridge".
- **Still to measure** (prototype in the lab):
  - `WA_DontShowOnScreen` on an `exec()`'d QMenu under Wayland;
  - that a pie surface takes input while the app's `exec()` loop runs;
  - submenus filled late (`aboutToShow`);
  - KXMLGUI's object names.

### The KWin title bar hook

**Result: there is no shell-side way. The smallest hook is one new KWin scripting signal, raised as an upstream merge request.**

- Every way into KWin's window menu ends in one function, `UserActionsMenu::show(rect, window)` (`useractions.cpp`):
  - a title bar click (decoration `requestShowWindowMenu`, `decoratedwindow.cpp`);
  - KWin's mouse commands (`Options::MouseOperationsMenu`, `window.cpp`);
  - Alt+F3 (`Workspace::slotWindowOperations`);
  - an app with client-side decorations asking through `xdg_toplevel.show_window_menu` (`XdgToplevelWindow::handleWindowMenuRequested`).
- KWin scripting has **no signal** for it (`workspace_wrapper.h`), and a QML scene effect cannot see decoration clicks.
- Without code changes, KWin's own menu can be switched off with the kiosk restriction `kwin_rmb` (`[KDE Action Restrictions] action/kwin_rmb=false`), which `show()` checks. Nothing would then tell the shell the menu was asked for.
- A shell-supplied decoration does not help:
  - KDecoration plugins are compiled KWin plugins;
  - Aurorae QML themes cannot reach the shell without a compiled QML plugin loaded into KWin;
  - neither covers client-side decorations or Alt+F3.
- **Proposal** (needs the maintainer, since it means a KDE merge request; see Interface needs): add `windowMenuRequested(window, position)` to `Workspace` and to scripting's `workspace`. Emit it in `UserActionsMenu::show()` before the kiosk check, and return when a script asks KWin to leave the menu to it. About 20 lines.
  - Tick-Tock's KWin script calls the window pie host over D-Bus with the window and the position, the way tick-tock-input's first-test script passes Meta and the pointer.
  - Until it merges, the patch sits in `patches/` with a link to its request (standing rules).
  - The window pie is opened by tick-tock-windows; this project supplies the model.

## The title bar hook (maintainer decision 2026-11-30): branch `m5-titlebar`, stacked on `m5-readers`

**Decision:** the window pie is the title bar's context pie. It opens on the title bar's context trigger for the input in use, as the matrix says. The rules allow this one compiled KWin exception (CLAUDE.md, "No forks"; case study p. 44).

**Choice (maintainer decision, 2026-11-30): the upstream merge request plus a stopgap plugin.**
- The maintainer files the KWin merge request (`patches/kwin/0001`, the `windowMenuRequested` scripting signal) under their own KDE account.
- Until KWin carries it, a small KWin plugin, `ticktock-titlebar` (`src/kwin`, about 250 lines), does the same job without patching KWin.
- The plugin is built only with `-DTICKTOCK_BUILD_KWIN_HOOK=ON` (off by default; the integration build turns it on).
- When KWin has the signal, the host takes the scripting signal and the plugin is dropped.

Why a plugin rather than a shell-side way:

1. **There is no shell-side way.**
   - KWin scripting has no signal for title bar clicks or for the window menu.
   - Changing the title bar's mouse binding in kwinrc only changes what KWin does; nothing tells the shell.
   - Client-side title bars (`xdg_toplevel.show_window_menu`) bypass the bindings and always run KWin's own window menu.
   - KWin opens nothing on a touch hold over a title bar: a touch there is a left press that starts a move.
2. **A plugin can do it without patching anything.**
   - KWin 6.8.3 and 6.6.7 install the plugin headers (`plugin.h`, `workspace.h`, `input.h`, `input_event_spy.h`).
   - `UserActionsMenu`'s `isMenuWindow()` and `close()` are exported members of libkwin in both, as checked with `nm`.
3. **The patch (`patches/kwin/0001`) is the lasting fix.** The plugin goes away once KWin carries it.

**How it works:**
- **Following KWin's menu:** the plugin follows every top-level QMenu KWin builds. When one is about to show for a window (`isMenuWindow`), it keeps the menu off screen (`WA_DontShowOnScreen`), closes it, and calls the window pie host with the window, the input, the position and the window's state.
- **Which input:** an input event spy records the last event's device (mouse, touchpad, pen, touch, keyboard). Touch and pen-tip presses on a server-side title bar go to the host as raw presses, and the host applies the matrix's press and hold.
- **What it never does:** run window actions. Those are tick-tock-windows'.
- **Interface:** `org.ticktock.WindowPie`, see `docs/window-pie.md`.

**Building and loading:**
- KWin's CMake package also asks for the Vulkan headers, which the lab images lack, so the build falls back to KWin's installed headers and library.
- KWin's installed `useractions.h` includes headers KWin does not install, so `src/kwin/useractionsmenu.h` declares just the three members called.
- The plugin is built per KWin release (KWin's plugin interface carries its version), and only with `-DTICKTOCK_BUILD_KWIN_HOOK=ON`. With the option on and KWin's files missing, configuring fails.
- At run time it is off by default (`EnabledByDefault: false`); the session enables it with kwinrc `[Plugins] ticktock-titlebarEnabled=true`.

**Test `e2e.titlebar`** (lab, Arch with Plasma 6.8.3 9/9 and Ubuntu with Plasma 6.6.7 8/8):
- A right-click on a window's title bar opens the eight-slice window pie, with the window's title in the hub.
- Alt+F3 opens it too, reported as the keyboard.
- With the host stopped, KWin's own menu opens again.
- Not tested end to end: touch hold and client-side title bars, since the test's fake input sends no touch and the test window is server-side decorated.

## The window pie model (task 4): for tick-tock-windows

- **Where:** `src/core/windowpie.h` in this project's core, `TickTock::ContextPiesCore` (C++ standard library only). Use `find_package(TickTockContextPies 0.1)` and `windowPieDocument(WindowState)`.
- **Format:** a menu document in tick-tock-pie-engine's format version 2. The ids, labels, action types (`window.maximize`, `window.keep-on-top`, `window.tile` with `side`, `window.close`, `window.minimize`, `window.new-window`, `window.all-desktops`, `window.to-screen`, `window.to-desktop`, `window.to-new-desktop`, `window.ungroup`, `window.group-with`), args and dimming rules are documented in **`docs/window-pie.md`**.
- Eight slices clockwise from the top, as rule 2.40 orders them. Keep on top and All desktops are flip slices; Close is pulled past the rim. Nothing ever moves or disappears.

## Readers and the pie host (tasks 2 and 5): `m5-readers`, stacked on `m5-translation`

- **Readers** (`src/host/menureaders.h`, target `TickTock::ContextPiesHost`, not installed yet):
  - DBusMenu over D-Bus: `AboutToShow`, then the whole layout. Submenus that fill in late are asked again. Labels lose `_`, and shortcuts become Qt's text. Each item's ref is its DBusMenu id, which the click goes back with.
  - A StatusNotifierItem's `Id`, `Title`, `Status` and `Menu`.
  - QMenu: object names as keys, the default action, exclusive groups as radio, priorities, and `aboutToShow` for late submenus.
  - KFileItemActions into a QMenu. The preferred "Open with" is the default action. KIO's generic `menuaction` object name is cleared, so service menus are keyed by their labels.
- **The pie** (`src/renderer/ContextPie.qml`, in `org.ticktock.contextpies`): the engine's `PieController` and `PieView`, with tick-tock-controls' `ControlHost` and `ControlLayer` and tick-tock-input's `PieInputArea`, as the home pie and The Timepiece wire them. It opens as if clicked (PLACEHOLDER, as in the Table).
- **The host** `tick-tock-context-pies`: D-Bus `org.ticktock.ContextPies` with `ShowMenu` (the dynamic fallback), `ShowTrayMenu`, `ShowFileActions` and `Dismiss`. Each opening gets a new full-screen layer-shell overlay. The slot memory is saved under `$XDG_STATE_HOME/tick-tock/`. **API: `docs/dbus-api.md`.**
- **Tests:**
  - `host.readers`: DBusMenu and QMenu without D-Bus;
  - `e2e.tray`, `e2e.files` and `e2e.menu`, with a test tray app (KStatusNotifierItem), a minimal StatusNotifierWatcher of the test's own, and KWin's fake input;
  - `tests/e2e/lab-deps.sh` builds pie-engine, controls and input for a standalone lab run.

### Lab finding: the nested KWin now quits without the render node (affects every project's e2e tests)

The guest now boots Debian's standard kernel (virtio-gpu, LAB.md log of 2026-11-29), so `/dev/dri/renderD128` exists in the guest. The containers still do not get it: `scripts/in-container.sh` passes it only with `TICKTOCK_LAB_WINDOWS=1`.

KWin 6.8.3 `--virtual` sees the node through sysfs, cannot open it, and after its second attempt logs "The used windowing system requires compositing" and quits a few seconds after start. A session with no clients at all shows it too.

With `--device /dev/dri/renderD128 --group-add keep-groups` on `podman run`, KWin composites on llvmpipe ("OpenGL compositing has been successfully initialized"). Every test here passes, and the "first frame only" limit from the Timepiece's finding goes away as well. Remaining harmless noise: `DRM_IOCTL_MODE_CREATE_DUMB failed: Permission denied`.

**Proposed for tick-tock-shell:** `in-container.sh` always passes the render node when the guest has one, not only for windows. This project's lab runs call podman with that flag directly until then.

## Translation (task 2, core): `m5-translation`

`src/core/contextmenu.h`, `slotmemory.h`; rules in **`docs/translation.md`**.

- **Stable ids:** `action:` + slug(key). The key is the source's name (objectName, action name), else the label without its mnemonic; repeats are numbered `#2`. This is the Table's widget-action scheme (tick-tock-table#15). Ids never come from DBusMenu's own numbers, which change on every run.
- **Placement:**
  - anchored verbs (default at 12, Copy at 9, Paste at 3, destructive at 6) take the nearest free slot;
  - important items come next, then the app's order;
  - a fan puts the default first and destructive at the far end;
  - past eight, the app's order (the engine's reel is A to Z).
- **States:** disabled and hidden items are dimmed in place. Check items are flip slices. A run of radio options is one slice with its options inside. Destructive leaves are `pull` slices.
- **Slot memory** (rule 2.30): per app, target kind and submenu, every slice seen. A missing one stays dimmed in its slot, so slices keep their places across uses and restarts. The text format is in docs/translation.md.
- **Menu-bar pie** (rule 2.36): `menuBarPie()`, one slice per menu in the app's order.
- **Tests:** `core.translation` and `core.windowpie`. With the pie engine available, every document also goes through the engine's `readMenu` and `validate` with no warnings.
- **Lab (2026-11-30):** 3/3 on Arch with no Plasma. 3/3 against tick-tock-pie-engine main (format 2) installed beside it.

## Milestone M0 (Groundwork): done

CMake skeleton with the layer split, the exported package `TickTockContextPies`, CI (plasma-free and REUSE), workstation standards. See git history.

## Next

1. The Qt bridge prototype (a proxy platform theme), to measure the check-first points; then Qt menus through `ShowMenu` (task 5's second source).
2. The menu-bar pie from the appmenu protocol (Alt tapped alone, rule 2.36).
3. The themed list (rule 2.41), the hollow ring (rule 2.32), the file and folder pies (atlas pp. 65 and 66).
4. The section and separator fields for the menu format, proposed to tick-tock-pie-engine.

## Open points

1. **Sections and separators** (rule 2.25) cannot be drawn: menu format 2 has no field for them. The translator keeps them (`separatorBefore`, `section`) and does not write them. See Interface needs.
2. **Radio groups** (rule 2.27): DBusMenu and QMenu do not name a group, so radio options in a row with no separator between them count as one group (interpretation). An unnamed group shows its current choice as its label (PLACEHOLDER). Its options are flip slices with the current one checked, so the look can draw the amber dot.
3. **Hidden items** (DBusMenu `visible` false) are dimmed in their slot instead of left out (interpretation of rules 2.28 and 2.30: the app offers them for this kind of target).
4. **Labels that change**, such as "Pause sync" and "Resume sync" with no object name, are two keys: each keeps its own slot, and one is always dimmed. Avoidable only where the source names its items.
5. **Fans do not anchor Copy and Paste**: a fan has no left and right of a hub (interpretation; rule 2.31 speaks of rings).
6. **Verb roles from English labels** are a fallback only; names and icons come first.
7. **Where the slot memory is stored** waits on the settings storage decision (plan section 10).
8. **The Timepiece's tray app pie** (tick-tock-timepiece `src/host/dbusmenu.cpp`) uses ids `m<DBusMenu id>`, which change when the app restarts. It should use this translator once the DBusMenu reader lands here (Interface needs).
9. **Where KWin's leftover window-menu items go** (Fullscreen, No border, Shortcut, Window rules): still open (plan section 10).
10. **Where the file actions sit.** The atlas's file pie (p. 65) has eight fixed slices: Open, Open with…, Share, Rename, Move to trash, Info, Copy and Cut. It has no place for service menu actions. For now `ShowFileActions` opens KFileItemActions' own menu as a pie (the dynamic fallback). To decide: where service menus go in the atlas's file pie (for example inside Open with…, or in the themed list).
11. **The tray app's pie opens as a ring at the given point.** Rule 2.37's fan from the icon belongs to The Timepiece, which places it.
12. **The pie opens as if clicked** (the mouse row's node chain), as in the Table, until the input layer reports how it was summoned (tick-tock-table open point 1).
13. Placeholder names from M0 still stand: package `TickTockContextPies`, target `TickTock::ContextPiesCore`, QML URI `org.ticktock.contextpies`.

## Interface needs

- **tick-tock-pie-engine (menu format):**
  - sections and separators (rule 2.25), for example `"separatorBefore": true` and `"section": "<name>"` on an item;
  - possibly a role hint for the look (default, destructive).
  - To propose as a pull request there once the readers show what real menus need.
- **KWin (upstream, needs the maintainer):** the `windowMenuRequested` scripting signal (above). The draft patch and the merge request text are in `patches/kwin/` (`0001-scripting-windowMenuRequested`). The patch is not built yet. The integration session is taking the filing to the maintainer, since it needs a KDE account.
- **tick-tock-windows:** the window pie model is ready (`docs/window-pie.md`). Tell this project if the overview needs more state in `WindowState`.
- **tick-tock-timepiece:** switch its tray app pie to this project's translator and DBusMenu reader (`TickTock::ContextPiesHost`, or `ShowTrayMenu` over D-Bus) for stable ids, slot memory and Quit pulled at the fan's far end (`Shape::Fan`).
- **tick-tock-input:** the press-and-hold time and the movement that cancels it, in the matrix. The title bar's touch hold uses PLACEHOLDERS of 500 ms and 8 px.
- **tick-tock-windows:** run the window pie's actions (`window.*`). It may take over `org.ticktock.WindowPie` (`docs/window-pie.md`).
- **tick-tock-shell (lab and integration):**
  - the session enables the plugin (kwinrc `[Plugins] ticktock-titlebarEnabled=true`) and installs it into KWin's plugin folder;
  - the images lack the Vulkan headers that KWin's CMake package asks for (`vulkan-headers` on Arch, `libvulkan-dev` on Ubuntu); worked around here.
  - `in-container.sh` should pass the render node (Lab finding above);
  - the integration build needs KF6 KIO, KF6 StatusNotifierItem and layer-shell-qt for this host and its e2e tests;
  - the session should start `tick-tock-context-pies`, or let it be D-Bus-activated (not set up yet).
- **tick-tock-table:** none. The widget actions' ids already match (`action:<slug(key)>`).
