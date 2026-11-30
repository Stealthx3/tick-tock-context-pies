# Status

## Milestone M5 (context pies): in progress

Brief: Prompt 9 of `tick-tock-shell/docs/handoff/starting-prompts.md`, with task 5 (the dynamic fallback pie, maintainer decision of 2026-11-30).

| Task | State |
|---|---|
| 1. Check first: the Qt platform theme bridge, the KWin title bar hook | Reported below, from the Qt 6.8 and KWin 6.8 sources. To measure in the lab with a prototype. |
| 2. Translating readable menus, with stable ids per app | Core done (branch `m5-translation`). DBusMenu and KFileItemActions readers: next pull request. |
| 3. Slice count, anchored verbs, sections and states; the classic list; the hollow ring | Core done for slice count, anchors, states, check items, radio groups and pulls. Sections wait on the menu format (Interface needs). The list and the hollow ring: not started. |
| 4. The window pie's model; the menu-bar pie | Model done. **For tick-tock-windows:** see "The window pie model" below. |
| 5. The dynamic fallback pie | Next pull request (DBusMenu first, then the Qt bridge). |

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

## The window pie model (task 4): for tick-tock-windows

- **Where:** `src/core/windowpie.h` in this project's core, `TickTock::ContextPiesCore` (C++ standard library only). Use `find_package(TickTockContextPies 0.1)` and `windowPieDocument(WindowState)`.
- **Format:** a menu document in tick-tock-pie-engine's format version 2. The ids, labels, action types (`window.maximize`, `window.keep-on-top`, `window.tile` with `side`, `window.close`, `window.minimize`, `window.new-window`, `window.all-desktops`, `window.to-screen`, `window.to-desktop`, `window.to-new-desktop`, `window.ungroup`, `window.group-with`), args and dimming rules are documented in **`docs/window-pie.md`**.
- Eight slices clockwise from the top, as rule 2.40 orders them. Keep on top and All desktops are flip slices; Close is pulled past the rim. Nothing ever moves or disappears.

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

1. **Readers and the pie host** (next pull request):
   - DBusMenu (a tray app's `Menu`, any service and path) and KFileItemActions into `SourceMenu`;
   - a QML context pie routed through tick-tock-input's `PieInputArea` and tick-tock-controls' `ControlHost`, as the home pie and the Timepiece do;
   - a host with a D-Bus service that opens a pie from a DBusMenu (the dynamic fallback, task 5) or for files;
   - the slot memory on disk;
   - an end-to-end test in the nested KWin: a tray app's menu and a file's actions open as pies, and slices keep their places across two runs of the app.
2. The Qt bridge prototype, to measure the points above.
3. The themed list (rule 2.41), the hollow ring (rule 2.32), the file and folder pies (atlas pp. 65 and 66).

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
10. Placeholder names from M0 still stand: package `TickTockContextPies`, target `TickTock::ContextPiesCore`, QML URI `org.ticktock.contextpies`.

## Interface needs

- **tick-tock-pie-engine (menu format):**
  - sections and separators (rule 2.25), for example `"separatorBefore": true` and `"section": "<name>"` on an item;
  - possibly a role hint for the look (default, destructive).
  - To propose as a pull request there once the readers show what real menus need.
- **KWin (upstream, needs the maintainer):** the `windowMenuRequested` scripting signal (above). The draft patch and the merge request text are in `patches/kwin/` (`0001-scripting-windowMenuRequested`). The patch is not built yet. The integration session is taking the filing to the maintainer, since it needs a KDE account.
- **tick-tock-windows:** the window pie model is ready (`docs/window-pie.md`). Tell this project if the overview needs more state in `WindowState`.
- **tick-tock-timepiece:** switch its tray app pie to this project's translator and DBusMenu reader when they land (stable ids, slot memory, Quit pulled at the fan's far end).
- **tick-tock-table:** none. The widget actions' ids already match (`action:<slug(key)>`).
