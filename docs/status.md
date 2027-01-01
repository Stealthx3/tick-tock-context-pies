# Status

Per-PR entries are in docs/status/, newest first by file name.

Newest: `docs/status/2026-12-31-titlebar-hold.md` (a finger's hold on a title bar opens the window pie in an installed session too, and hold, slide and lift choose in one stroke; Esc closes it), then `docs/status/2026-12-31-keyboard-67-check.md` (`e2e.keyboard` failed once more in CI: the test's stand-in for KWin's keyboard asked Qt who has the focus, which is one answer behind KWin; it now goes by KWin's own `wl_keyboard.enter`), then `docs/status/2026-12-31-keyboard-handover.md` (Paste from a Qt app's pie and Show keyboard ran while the closing pie still had the keyboard, with slow animations or on a busy computer: they now wait for its surface to go), then `docs/status/2026-12-31-text-pie-keyboard.md` (Show keyboard in the text pie's More, where KWin has an on-screen keyboard: asked for once the app has the keyboard back from the pie), then `docs/status/2026-12-31-konsole-pie-paste.md` (Paste from a Qt app's pie, Konsole's terminal among them, pasted nothing: the choice ran before the app had the keyboard and the clipboard back), then `docs/status/2026-12-25-files-search-keys.md` (the file pie's search lost a key when the activity manager started under it; a modal dialog of the host blocked every later pie), then `docs/status/2026-12-18-menukey-twice.md` (round 36: the Menu key opened the pie twice in KDE apps), then `docs/status/2026-12-17-menubar-in-window.md` (round 33: the window pie's Menu bar item, through the Qt bridge; what each toolkit allows), then `docs/status/2026-12-17-drop-cancel-close.md`.

## e2e qtbridge Menu key: in review (branch `fix-keyboard-race`)

- Pins round 22 (shell#96, run 48763597095) failed `qtbridge`'s `keyboard-opens` and `keyboard-at-the-focused-item` once, on Ubuntu 26.04 (Plasma 6.6 LTS); Arch and Ubuntu 26.10 passed in the same run. The same pins passed 6.6 LTS in the run before, and in rounds 20 and 21. The Shift+F10 checks right after it passed. On the Dell it passed 8 of 8 runs, and 5 of 5 on two loaded cores. So it is a race, not a Qt version gap.
- The Menu key went 0.3 s after the previous pie's dismissal, with no wait for the pie to close or for the keyboard to settle back in the app, and was checked after a fixed 1.2 s. It now waits for `PieOpen` false and 0.5 s (as the Shift+F10 step already did), then up to 4 s for the pie to open. The Shift+F10 step waits the same bounded way. After the Menu key's pie, the test waits for a new `chose` line; it used to match the earlier one.

## e2e quickbridge on Qt 6.12: done, merged (#111)

- Pins round 20 failed `quickbridge`'s window-menu checks on Arch, which has Qt 6.12.1; the Ubuntu runs, on Qt 6.11, passed. Reproduced in the Dell's `arch-plasma` container. With Qt 6.12, in a nested headless KWin, `popup()` leaves a `Popup.Window` menu hidden: there is no `aboutToShow` and `visible` stays false. That happens with the bridge and with Plasma's own `kde` theme alike, so it isn't the bridge.
- The test app logs `window menu shows` on `aboutToShow`. The window-menu checks run only when Qt opened the menu. Otherwise an info line is logged, and a check confirms that no pie opened.
- Open: whether a live Plasma session on Qt 6.12 opens `Popup.Window` menus. If it does, check that the bridge catches them there.

## Intended test crashes leave no core and no DrKonqi: done, merged (#110)

- The `files` e2e crashes the host twice on purpose (`CrashForTest`: KCrash's restart, then the crash-loop guard). Each crash left a systemd-coredump entry on the Dell, and every entry's DrKonqi notification reached the maintainer's real session.
- Now that host runs under `ulimit -c 0`, with `KDE_DEBUG=1` and with `contextpies-no-core` preloaded (`tests/e2e/no-core.c`, from tick-tock-table#114). The preload sets RLIMIT_CORE to 0 and makes the process undumpable before `main`. KCrash's restart inherits all of this.
- The case checks, for each crashed pid:
  - the preload's log line;
  - root owns its `/proc/PID/status` (unless the test runs as root);
  - where systemd-coredump runs, no `coredumpctl` entry (`run-e2e.sh`).
- Other cases keep their cores: a crash there is a real bug.

## Milestone M5 (context pies): in progress

Brief: Prompt 9 of `tick-tock-shell/docs/handoff/starting-prompts.md`, with task 5 (the dynamic fallback pie, maintainer decision of 2026-11-30).

| Task | State |
|---|---|
| 1. Check first: the Qt platform theme bridge, the KWin title bar hook | Both built and measured in the lab: the Qt bridge prototype (`m5-qtbridge`) and the title bar plugin (`m5-titlebar`). See below. |
| 2. Translating readable menus, with stable ids per app | Done: core (`m5-translation`), and the DBusMenu, QMenu and KFileItemActions readers with the pie host (`m5-readers`). |
| 3. Slice count, anchored verbs, sections and states; the classic list; the hollow ring; categories | Categories: the file, folder and image pies (decisions 3 to 5, 7), and Dolphin's item menu opens as the file pie. The hollow ring: in the pie engine (tick-tock-pie-engine#8). Core done for slice count, anchors, states, check items, radio groups and pulls. Sections wait on the menu format (Interface needs). The themed list (rule 2.41): Shift held on a right-click, through the Qt bridge (`m5-list-form`); per app or system-wide from `ticktockrc` `[ContextMenus]` (decision 45/18, `m5-list-settings`). The file pie as a hollow ring over the icon (rule 2.32): done (#26). |
| 4. The window pie's model; the menu-bar pie | Model done. The menu-bar pie: `ShowMenuBar` (decision 38, `m5-menubar-pie`), for tick-tock-input's Alt-tap (tick-tock-input#17). **For tick-tock-windows:** see "The window pie model" below. |
| 5. The dynamic fallback pie | Works for DBusMenu (`ShowMenu`) and for Qt Widgets menus through the Qt bridge, session-wide (#16), checked with real Dolphin on the Dell. |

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

## The file pie as a hollow ring (rule 2.32): branch `m5-file-ring`

- Over a file's icon, the file pie (and the folder pie) opens as a hollow ring around it, from a right-click or the Menu key. The bridge sends the selected item the menu is for (the current item when it is selected, else the first selected) as the DBusMenu root's `x-ticktock-target`, in its window; the host places it with the window KWin reports and calls `ContextPie.openRing()` (the engine's `summonRingJson`).
- Checked on the Dell with real Dolphin: a right-click on a.txt's icon and the Menu key both open the ring around it (`dolphin-right-click-hollow-ring`, `dolphin-file-hollow-ring`); as a ring, the categories keep their places near the screen's edge.
- **PLACEHOLDERS (kept by decision 35 of 2026-12-01; they stay marked until the artbook prints them):**
  - **Largest content for a ring: 200 by 200 px**, as the Table's widget rings (rule 2.39); larger items (a wide row in Dolphin's details view) get the full pie. Recommended default: keep 200 px; for rows, a ring around the row's icon would need the icon's own rectangle, which accessibility does not give.
  - **The hub's text on a plate below the ring** (as plate p. 123 for widgets), so the opening stays a viewport onto the icon. Recommended default: keep the plate.
- **Near an edge (decision 36 of 2026-12-01):** a ring around an icon next to a screen edge shifts until it fits on screen, even though it is then no longer centred on the icon; child rings follow it. The pie engine does this (tick-tock-pie-engine#27, every edge alike), so nothing changes in this project's calls. Test: `host.pieinvoke`, where an icon at the top edge gets a ring whose top is on screen, level with the icon left to right.

## Keyboard-opened menus at the focused item (rule 2.18): branch `m5-keyboard-menus`

- The Menu key and Shift+F10 open the pie on the focused item, not at the pointer. Qt makes a context menu event of the Menu key only; the bridge gives the focused widget the same keyboard event for Shift+F10 when no shortcut took it (KDE apps such as Dolphin bind it themselves; audit F-03). The bridge sends, as the DBusMenu root's `x-ticktock-anchor`, the text caret when the widget takes text, else the focused accessible item (an item view's current item), else the view's first selected item, else the widget, in its window's coordinates. The host asks KWin where the caller's window is (by process id, the active window first) and opens the pie on the item's middle.
- Tests: `e2e.qtbridge` (`keyboard-at-the-focused-item`: the test app's focused field at (200, 120), 120 by 40). On the Dell, Dolphin's Menu key on a selected file opens the file pie at the file's icon (`dolphin-keyboard-at-the-item`).
- Seen: near a screen edge the engine opens the pie as a fan, so the categories leave their usual angles there. **Decision 34 (2026-12-01):** the edge fan wins (rule 1.6); the categories keep their order, which the engine's fans already do. Nothing to change here.

## The themed classic list (rule 2.41): branch `m5-list-form`

- **Shift held on a right-click** opens a readable menu as the themed list (tick-tock-pie-engine#19's List form) instead of the pie. The Qt bridge sees it when the menu opens: the right button is still down (context menus open on the press) and Shift is held, so Shift+F10 from the keyboard (rule 2.18) still opens the pie. The bridge sends it on the DBusMenu root as `x-ticktock-form` = `"list"`, for QMenus and Qt Quick `Popup.Native` menus.
- **The host** opens the list just beside the pointer, with the button counted as held (a release in place chooses nothing). It never opens as a hollow ring (the List form has none). The list shows the app's own menu, in its order (see below). Its zoom key is `context`. The host calls `ContextPie.openList(json, x, y, zoomKey, buttonHeld)` through `openContextList()` (`src/host/pieinvoke.h`). With a pie engine that has no List form, `openList` opens the pie. Test property: `ListForm`.
- **Not yet:**
  - Other callers of `ShowMenu` can set `x-ticktock-form` themselves.
  - The title bar's window pie through the KWin script (src/kwinscript) has no Shift check: KWin scripting does not report modifiers. Through the KWin plugin it has one (below).
  - A Qt Quick menu opened on release (a `TapHandler`'s `tapped`) has no button down, so it stays a pie.
- **The title bar's window pie** (branch `m5-titlebar-list`): the KWin plugin adds `"form": "list"` to the state when Shift is held on a mouse's right-click. The window pie then opens as the list, counted as summoned by a held press. Test: e2e `titlebar`, with Shift the list (zoom key `window`), without it the pie.
- **Tests:**
  - `renderer.contextpie` (`test_list`), and `host.pieinvoke` (openList resolves and opens);
  - the e2e case `qtbridge`: a plain right-click is a pie; Shift+right-click opens the list with key `context`; dismissing it returns none from `exec()`.

### Per app and system-wide (decision 45/18 of 2026-12-01): branch `m5-list-settings`

- **Where:** `~/.config/ticktockrc`, group `[ContextMenus]`, read through a KConfigXT class (`src/host/contextmenusettings.kcfg`, class `ContextMenuSettings`):
  - `Style=pie|list`: `list` opens every menu as the list. This covers every menu the host opens: the dynamic pie, the file pie, tray menus and the window pie. The shell's "Screen readers: classic list system-wide" sets it.
  - `ListApps=<desktop file ids>`: the menus of these apps open as the list. Ids match with or without `.desktop`.
- **When the host reads them:** before every menu opens, so a change from the shell's settings page applies at once. The rule itself, with no Qt, is `opensAsClassicList()` in the core (`src/core/classiclist.h`).
- **Which menus `ListApps` covers:** only `ShowMenu`, whose caller names its app; the Qt bridge sends the app's desktop file id. Tray menus, the file actions and the window pie name no app, so only `Style` applies to them.
- **Opened from the settings,** the list counts no button as held; only a Shift+right-click does.
- **Tests:** `core.classiclist`; e2e `qtbridge`: with this app in `ListApps`, or with `Style=list`, a plain right-click opens the list; with another app listed, it stays a pie.
- **The list is the app's own menu** (maintainer, 2026-12-01, `docs/decisions.md` 16; branch `m5-list-app-order`). Dolphin's item menu shows Dolphin's own items in its order, not the file pie's categories. Every list (ShowMenu, tray menus, the menu bar) keeps the app's order at every level, with nothing anchored and no slot memory read or written; hidden items are left out (`TranslateOptions::appOrder`). The window pie and `ShowFileActions` have no app menu behind them, so as a list they show their own slices. Tests: `core.translation` (`classicList`); e2e `qtbridge` (`list-in-the-apps-order`).

## The menu-bar pie (rule 2.36, decision 38 of 2026-12-01): branch `m5-menubar-pie`

- **The call:** `ShowMenuBar(s window, i x, i y)` on `org.ticktock.ContextPies`. It's agreed with tick-tock-input, whose KWin script `tick-tock-menubar-alt` (tick-tock-input#17) makes it on Alt tapped alone, when `workspace.activeWindow.hasApplicationMenu` is true. It passes the window's `internalId` (braced) and `workspace.cursorPos`.
- **The host** finds the window's menu-bar address (appmenu service and object path) through Plasma's LibTaskManager, as Plasma's global menu reads it. The window is found by uuid, which matches KWin's `internalId`; with no match, the active window is used. The host then reads the DBusMenu and opens it at the pointer: one slice per top-level menu, each opening as a node. It never opens as a ring.
  - Slot memory is keyed by the app's desktop id and `menubar`. `ListApps` and `Style=list` apply.
  - Built only when LibTaskManager is found. Without it, `ShowMenuBar` returns false.
- **Tests:** e2e `menubar` (lab, arch-plasma), with a real Qt main window (`QT_QPA_PLATFORMTHEME=kde`) that exports its menu bar over the appmenu protocol.
  - KWin reports `hasApplicationMenu` true; the pie opens at the pointer with File, Edit and View; File, then Open, reaches the app.
  - A window with no menu bar gets no call and no pie, and `ShowMenuBar` with its id returns false.
- **Lab finding (also for the session):** Qt exports menu bars only while `com.canonical.AppMenu.Registrar` is on the bus. KWin reports a window's app menu only while `org.kde.kappmenu` is on the bus. Both belong to Plasma's kded `appmenu` module, which the Tick-Tock session must keep loaded (Interface needs). That module starts its registrar only while a menu view owns `org.kde.kappmenuview` (plasma-workspace `appmenu/appmenu.cpp`), normally the global-menu applet, which the Tick-Tock session doesn't have. So the host owns that name: the menu-bar pie is the menu view (live walk LW-03). The e2e case `menubar` runs real kded6 and its appmenu module, with no stand-in.
- **Open (from tick-tock-input, its open point 18):** the app still sees the Alt press and release, so apps that show mnemonics on Alt do so too. To check on the Dell.

## The shared animation speed (tick-tock-controls#24): branch `m5-animation-speed`

- **Renderer:** `ContextPie` has a plain `motionScale` property (1 is the standard speed, 0 instant) and passes it to its `ControlLayer`. The renderer doesn't import `org.ticktock.controls.desktop`, which is controls' host layer, so the build without Plasma keeps working (layering agreed with the integration session).
- **Host:** `ContextPieSurface.qml` binds the property to `AnimationSpeed.motionScale`, which comes from Plasma's global animation speed (kdeglobals `[KDE] AnimationDurationFactor`; the old `[Animation] AllEffects` only until tick-tock-themes moves it there), or `[Controls] ControlsSpeed` when that is set. Changes written with notify, as the shell's settings page writes them, apply live. Without that module installed, the host logs that and keeps the standard speed.
- **Tests:** e2e `menu` checks standard (1), slower (2) and `ControlsSpeed=faster` over slower (0.5), each written with `kwriteconfig6 --notify` to the running host. Test property: `MotionScale`. `tests/e2e/lab-deps.sh` now builds tick-tock-controls with its host layer.

## One pie at a time (tick-tock-pie-engine#35): branch `m5-one-pie`

- **The engine's rule:** when any pie opens, in any process, every other open pie closes with `closed(Dismissed)` and runs nothing (its `docs/one-pie.md`).
- **The host:**
  - `ContextPieSurface` tells the host which surface closed (`pieClosed(surface)`). A surface the host already put away for a newer pie closes late and changes nothing, so it can no longer hide the new pie.
  - Opening a new pie over one still open closes the old one as a dismissal (`closeSurface()`). Its app hears "closed", so a `QMenu::exec()` waiting on it returns none. Before this, it waited.
  - A pie closed by another one hides its surface, which releases the layer surface's exclusive keyboard. Nothing reopens.
- **Tests:** e2e `qtbridge`, checks `one-pie-*`: with the app's menu open, the file pie opens over it, the app's `exec()` returns none, and the file pie stays open. 18 of 18 pass against the engine's main (ac3e412). Against tick-tock-pie-engine#35's branch, every check passes, the `one-pie-*` ones included, except a flake in e2e `menu` (Known flake below).

### Former flake: e2e `menu`, `motion-scale-faster` (fixed by tick-tock-controls#27)

- **What it was:** in about one run in three, the running host missed `[Controls] ControlsSpeed=faster` written with notify.
- **The fix:** tick-tock-controls#27 hardened `AnimationSpeed`. It reloads on any change and has a file watcher as backup.
- **Since then:** 5 of 5 runs pass (lab, controls 77e81e7, engine f31d5bb).

## A hollow ring around a selection (rule 2.32): branch `m5-selection-ring`

- **What it does:** rule 2.32 puts the hollow ring "over thumbnails, file icons and selections", and the plan's scope names selections too. Now any pie from an app's menu, not only the file pie, opens as a hollow ring around what the menu is for: a selected item or a text selection. This applies when it is at most 200 px each way (decision 35); else it opens as the full pie at the pointer.
- **The bridge:** with no item-view selection, it reads the focus widget's (or the widget under the pointer's) text selection through its accessibility text interface. The rectangle runs from the first selected character to the last, in the window's coordinates, and goes out as `x-ticktock-target`.
- **Tests:** e2e `qtbridge` (`selection-*`). The test app's text field has all its text selected with Ctrl+A; a right-click opens QLineEdit's own menu as a hollow ring inside the field.

## The text-selection pie (atlas p. 67, `docs/decisions.md` 19): branch `m5-text-pie`

- **When:** a text widget's own menu opens as this pie. That means the menu has Copy and Select all: Qt's QLineEdit and QTextEdit menus, KDE's text views, a terminal's. It is read from the app through the Qt bridge or any DBusMenu (`textItemMenu()`, `src/core/textpie.h`). With a text selection it opens as a hollow ring around it (rule 2.32, #41). Zoom key `text`.
- **The layout:** eight categories in fixed places: Look up, Share, Paste, Format, Cut, Select, Copy and More.
  - Each is filled from the app's own actions, by role (Copy, Paste, Cut), then name, label and icon (PLACEHOLDER: English words for actions that carry nothing better).
  - Each default is in line with its category: Copy, Paste, Cut, Select all, the first look-up or format action, Share….
  - Delete goes with Cut, not pulled (undo brings text back). More holds the rest, A to Z.
  - Where KWin has an on-screen keyboard, More also holds the shell's own Show keyboard (Hide keyboard while it is up): `docs/status/2026-12-31-text-pie-keyboard.md`.
  - Share… is one slice opening a child pie of the share targets (decision 33).
- **What is not offered:** left out. A category with nothing, or nothing it can do now (Paste, Cut and Format in read-only text), stays dimmed in its slot.
- **Look up's Search:** with selected text, the shell's own Search leads Look up. The Qt bridge sends the text, at most 200 characters, as the selection's name. Search calls tick-tock-home-search's `org.ticktock.Home Search(s text, i x, i y)` at the pie, which opens the home pie there with the search overlay and the text typed (branch `m5-lookup-search`). Without selected text, Look up holds only the app's own look-up actions. Test: e2e `context` (`lookup-*`): the field's selected text reaches the stand-in Home's `Search`.
- **Also fixed:** Qt's text menus write the shortcut into the action's text after a tab ("Copy\tCtrl+C"). Both readers now split it into the label and the shortcut, so labels and label-keyed ids lose the shortcut text in every pie.
- **Tests:**
  - `core.textpie`: a QLineEdit menu, read-only text, a share action, and menus that aren't text;
  - `host.readers` (`tabShortcut`);
  - e2e `qtbridge`: a selection in a text field opens the text-selection pie as a ring; Copy opens on a click and runs on a second.

## The link pie (atlas p. 68, `docs/decisions.md` 20): branch `m5-link-pie`

- **When:** an app's menu for a link opens as this pie. Such a menu can copy the link, for example Qt's text views' "Copy Link Location" (objectName `link-copy`) or a browser's "Copy link address" (`linkItemMenu()`, `src/core/linkpie.h`). A link is its own kind of target, so the check comes before the text-selection pie's. Zoom key `link`.
- **The layout:** five categories in fixed places (rule 2.30), clockwise from the top: Open, Share, Save, More and Copy.
  - Each is filled from the app's own link actions, with its default in line: Open here, Share… (a child pie, decision 33), Save link as… and Copy link.
  - The others go inside: New tab, New window and Private window in Open; Bookmark and Read later in Save; Copy link text in Copy. The rest go to More, A to Z.
  - Words for categories are PLACEHOLDER (English), as in the other pies.
- **What is not offered:** left out, and a category with nothing stays dimmed in its slot. For example, a text view's link menu has no Open, Share or Save.
- **Tests:**
  - `core.linkpie`: a browser's link menu and a text view's;
  - e2e `qtbridge`: a QTextBrowser link opens the link pie; Copy opens on a click, and Copy Link Location runs on a second.

## Typing into a context pie (rules 2.44 to 2.49): branch `m5-pie-search`

- **What it does:** a letter or number typed into an open context pie swaps it for tick-tock-home-search's search overlay in the same place, as in the home pie. The interface was agreed with home-search on 2026-12-01.
  - The field sits at the hub, the pie's target is the chip (the hub's label), and the target's own actions come first (rule 2.48).
  - For a file pie from `ShowFileActions`, the files' URLs make the "Open with" group, which the host opens through KIO (`openWithRequested`).
  - Esc or Backspace on an empty field brings the pie back with its aim (rule 2.49). Combinations with Ctrl, Alt or Meta still select the pie's slices (rule 2.35).
- **Renderer:** `ContextPie` gets a key test (`isSearchKey`), a `typed(text)` signal and `held`. While `held` is set, the pie is hidden and its input waits. It doesn't import home-search.
- **Host:** `ContextPieSearch.qml` holds `SearchController` and `SearchOverlay` (`import org.ticktock.homesearch`). The surface loads it with a Loader, so without that module the pies open as before and keys go to the pie.
  - A target action chosen in the search runs as if chosen in the pie, and the pie closes.
  - Test properties: `SearchActive`, `SearchChip`.
- **Tests:** e2e `files`, on the file pie:
  - typing opens the overlay with "note.txt" as the chip;
  - Esc brings the pie back, still open;
  - typing "tt h" and Enter runs the service menu's TT Hello (the target's own action), and the pie closes.
  - `tests/e2e/lab-deps.sh` now also builds tick-tock-home-search's renderer (`TICKTOCK_HOMESEARCH_QML_DIR`).
- **Turned off** by the shared key `ticktockrc` `[Home] TypeToSearch` (default on; tick-tock-home-search#34), read at each key; e2e `files`.
- **Not yet:** for Dolphin's file pie (over the bridge), the bridge sends file names, not URLs, so "Open with" shows only for `ShowFileActions`.

## The Context slice and the hub to home (rules 1.4, 1.5): branch `m5-show-context-at`

- **The call:** `ShowContextAt(i x, i y, s input) → b`, agreed with tick-tock-home-search on 2026-12-01. The home pie's Context slice calls it after the home pie closes, at the slice's point, with the input row.
- **How:** a KWin script finds the topmost window at the point, or the active window for the keyboard. The Qt bridge in that app then posts a context menu event in its own process. There is no synthetic input, so no app sees a click it did not get.
  - The bridge's service is `org.ticktock.QtBridge.pid<pid>`, in `src/qtbridge/contextservice.h`.
  - Qt Widgets get the event at the widget under the point, as for a right-click. Their window ignores a pointer's context menu event of its own.
  - The menu then comes back as any other and opens at the point, or at the focused item for the keyboard. It is a file, text, link or dynamic pie, as the menu is.
- **Limits:**
  - Non-Qt apps (GTK, Electron) and apps without the bridge return false.
  - A Qt Quick window gets the event at the window. Qt Quick's own `ContextMenu` (Qt 6.9 and later) takes it; older Qt Quick menus opened from a TapHandler don't.
- **The hub leads home:** a deliberate click on any context pie's hub (the engine's `homeRequested`) calls `org.ticktock.Home SummonAt(i x, i y)` there (rule 1.4). Home opening closes the context pie.
- **Tests:** e2e `context` (new). With the pointer elsewhere, `ShowContextAt` at a point in the Qt test app opens its menu as a pie at that point. A click on the hub calls the stand-in Home's `SummonAt` there. For the keyboard, the pie opens at the focused field. With no window at the point, the call returns false and no pie opens.

## Untitled targets get a name (tick-tock-shell#37, round 8)

- **What failed:** round 8 failed `core.linkpie` on every job (`engine refused: link: no label`). The engine at main requires every level to be named, and a link pie for an untitled menu (Qt's text browser) had an empty hub.
- **The fix:** an untitled target's hub gets a PLACEHOLDER name, as the translator's "Menu" already did: "Link", "Text", and "File" or "Folder".
- **Why the lab missed it:** the lab build had no engine package, so the core tests never validated with the engine's reader. `tests/e2e/lab-deps.sh` now installs the engine's core into `build-lab/deps/<image>/prefix`. Configure with `-DCMAKE_PREFIX_PATH` set there, and CMake says "the core tests validate with the pie engine".

## The app-icon pie (atlas p. 70, `docs/decisions.md` 21): branch `m5-app-icon-pie`

- **The call:** `ShowAppActions(s app, i x, i y) → b` opens the pie for an app by its desktop file id (`.desktop` optional), from its desktop entry (KService). Zoom key `app`. Callers are those that show app icons, for example home-search's app slices and the Table's launchers (Interface needs).
- **The layout:** six categories in fixed places (rule 2.30): Open, Pin, Info, Remove, Edit and More. Each default is in line with its category.
  - **Open:** Open, then the entry's own actions (its jump list, New window among them).
  - **Info:** Info (the desktop file's properties), and Version and source (Discover's page for it).
  - **Remove:** Uninstall… pulled past the rim, which opens Discover's page, as Plasma's own "Uninstall or Manage Add-Ons…" does.
  - **Edit:** Edit application… (KMenuEdit), Copy launcher (the desktop file to the clipboard).
- **Left out until something offers them** (decision 33):
  - Add to Favorites: waits on home-search's IsFavorite and SetFavorite, which are agreed (Interface needs).
- **Pin ▸ Add to Table** (branch `m5-pin-table`): it shows while plasmashell offers tick-tock-table's `AddLauncher` on `/org/ticktock/Table`, checked by introspection, and calls it. e2e `app`: with a stand-in Table, Pin then Add to Table reaches it.
  - Permissions: no safe per-app call yet.
  - Reset settings: no safe way to find an app's settings.
  - The Discover and KMenuEdit items show only where those are installed.
  - A category with nothing stays dimmed in its slot: More, Pin without the Table, and Remove without Discover.
- **Tests:**
  - `core.appiconpie`: what is offered, everything offered, and an unnamed app;
  - e2e `app` (new): a test desktop entry opens the pie; Open launches the app on two clicks; its New Window action runs; an unknown app returns false.

## The game-tile pie (atlas p. 71, `docs/decisions.md` 22): branch `m5-game-tile-pie`

- **The call:** a game library exports a tile's menu over DBusMenu and calls `ShowMenu` with the target kind `"game"`. The menu opens as this pie, a hollow ring around the tile when the library sends its rectangle (`x-ticktock-target`, rule 2.32). Zoom key `game`.
- **The layout:** eight categories in fixed places: Play, Details, Mark, Controls, Remove, Share, Manage and More.
  - Each is filled from the library's own actions, by words (PLACEHOLDER: English), with its default in line: Play, Details, Favorite (a flip slice), Controller layout, Uninstall, Share clip and Files.
  - Remove's actions are pulled past the rim. More holds the rest, A to Z.
- **What is not offered:** left out, and a category with nothing stays dimmed in its slot.
- **No caller yet:** no Tick-Tock component shows game tiles, and Steam's library is not readable. So the pie is ready for whichever library comes first (Interface needs).
- **Tests:**
  - `core.gamepie`: a full library menu and a Play-only one;
  - e2e `menu`: `ShowMenu` with the target kind `game` opens the eight categories.

## The image pie inside apps (atlas p. 69, `docs/decisions.md` 23): branch `m5-image-pie`

- **When:** an app's menu for an image it shows opens as this pie. Such a menu can copy or save the image: a browser's "Copy Image" and "Save Image As…", a gallery's, a chat's (`imageItemMenu()`, `src/core/imagepie.h`). An image file keeps opening as the file pie's image variant. Zoom key `image`, as for image files.
- **The layout:** the file pie's eight categories, so a direction means the same on every image.
  - Each is filled from the app's image actions (PLACEHOLDER: English words): Save image as… leads Organize, Copy image leads Edit (on the left, rule 2.31), and Open image leads Open.
  - Share… is a child pie (decision 33). More holds the rest, A to Z.
  - With nothing to delete (a web image), Remove stays dimmed in its slot. A gallery's Delete is pulled past the rim.
- **Interpretation:** an image that is also a link (a browser's image link has both kinds of action) opens as the link pie, which the host checks first. The image actions then wait in the link pie's More. Recommended default: keep it so; the link is what a click on it follows.
- **Tests:**
  - `core.imagepie`: a web image, a gallery's image, a non-image menu, and an image link;
  - e2e `qtbridge`: the test app's image with a browser's image menu opens the eight categories with Remove dimmed; Organize, then Save Image As…, runs.

## Files in KDE's file dialog (atlas pp. 65, 66; exit check 5.5): branch `m5-file-dialog`

- **What was found:** checked in the lab, since the Dell is offline. QFileDialog under Plasma's theme is KDE's KFileWidget. Its item menu (KDirOperator) has Open With (KIO's `openwith`), Rename, Move to Trash and Properties, but no Copy. So it opened as the dynamic pie, not the file pie.
- **The fix:** a file menu is now one with Copy, or Open With, and one of Rename, Move to Trash and Delete (`fileItemMenu()`). The dialog's file opens as the file pie, with the app's own Trash (pulled), Rename and Properties in place.
- **Also fixed:** the bridge counted a tree's or table's selected cells, one per column, so one file in the dialog's detail view read "7 items" on the hub. It now counts rows, through the accessibility table interface, and names each by its first cell.
- **Not covered:** a folder in the dialog opens as the file pie, not the folder pie. The dialog's menu has none of Dolphin's folder actions that mark a folder.
- **Tests:**
  - `core.filepie`: the dialog's menu, and that Open With alone is not a file menu;
  - e2e `dialog` (new): a QFileDialog in the test app; its first file gets a right-click in-process and opens as the file pie, the hub naming the file.

## Hand checks for the next test sheet (the Dell is offline; the lab covers the rest)

- **Alt mnemonics beside the menu-bar pie** (tick-tock-input's open point 18): apps that show mnemonics or focus their menu bar on Alt do so too. See whether that is acceptable.
- **KDE's file dialog in a real app** (File > Open in Kate): a file's right-click opens the file pie.
- **Real Dolphin:** the file pie's hollow ring over an icon; Shift+right-click opens Dolphin's own menu as the list; typing into the file pie opens the search with the file as the chip.
- **The title bar on real KWin:** Shift+right-click opens the window pie as the list.
- **The selection ring** around text selected in a real app (Kate, KWrite).

## A Table launcher's pie: branch `m5-launcher-pie`

- **The choice** (the maintainer's, relayed by tick-tock-table on 2026-12-03): a launcher's right-click opens the app-icon pie, with its widget pie reachable from More. This settles rule 2.39 against atlas p. 70 for launchers; the artbook should say so (for the integration session).
- **`ShowLauncherActions(s app, i x, i y)`:** the app-icon pie plus More ▸ Widget actions (PLACEHOLDER label), which calls the Table's `ShowWidgetPie(app)`.
- **Remove ▸ Remove from Table** (2026-12-31): takes the icon off the Table, pulled past the rim, with Uninstall… opposite it (`docs/status/2026-12-31-remove-from-table.md`).
- **Tests:** `core.appiconpie`; e2e `app` with a stand-in Table.

## Editable window pie (maintainer, 2026-12-04): branch `m5-pie-layouts`

- Descriptors `window` and `window.move-to` installed; `[Layouts]` applied at each opening (`docs/window-pie.md`).
- Interpretations: no fixed slices; an unknown entry is a gap rather than closing up; rule 2.40's fixed order is now the default only (for the artbook).
- **Category pies** (maintainer, 2026-12-04; branch `m5-category-layouts`): descriptors `file`, `folder`, `image`, `text`, `link`, `app`, `game`, their categories as items; `[Layouts]` applied at each opening. A moved category's default turns to its new direction (decision 3; interpretation). `image` covers image files and in-app images.
- **tick-tock-windows:** the overview's window pie should pass the same `[Layouts]` entries to `windowPieDocument`.

## The artbook's icons: branch `m5-artbook-icons`

The window pie and the fixed category slices name the artbook's icons (`tt-<key>`, tick-tock-themes `docs/icons.md`, themes#60) in the pies and their descriptors; a slice with no artbook icon, and app and file icons, are as before. Needs themes#60 installed.

## The way back from home (release 1): branch `m5-reopen-last`

- The hub calls `SummonFromContext`; `ReopenLast` brings the pie back (`docs/dbus-api.md`). Shared interface approved by the integration session; home-search builds its side.
- **Limits:** "target gone" is checked for local files and app menus; a closed window or a file deleted inside an app's menu is not noticed. A ringed pie comes back as a full pie.
- e2e `context`: reopen runs the app's action; home closing tells the app "closed"; a deleted file returns false.

## The close motion (tick-tock-pie-engine#57): branch `m5-close-motion`

The host settles a close at once (the app's "closed", state) and keeps the surface, with no input, until `PieView.closeFinished`. A new pie opening over an open one takes its place: the old one closes with the engine's `swapOut()` (its slices fold into the hub, 90 ms) on its own surface, and the new one opens with `swapIn`, without a bloom (audit F-04, #96). e2e `menu` (`fold-*`, `swap-*`).

## Remembered zoom keys (tick-tock-pie-engine#10): branch `m5-zoom-keys`

- Every summon passes a zoom key (`zoomkeys` in `src/core/filepie.h`, `zoomKeyFor()`): `file`, `folder`, `image`, `context` (the dynamic pie and tray menus) and `window` (the title bar's window pie). So each pie remembers its own size per device, and `ticktockrc` never fills with `file:<path>`-style entries.
- `ContextPie.openMenu(json, x, y, zoomKey)`; the host's test property `ZoomKey` reads the controller's `activeZoomKey`.
- **Fixed (branch `m5-zoomkey-default`):** `openMenu(json, x, y)` with no key, or with `undefined` or `null`, passes "", so the controller's own `zoomKey` applies. Before, the key arrived as the string "undefined" and the pie lost its stored zoom. Test: `renderer.contextpie` (`tests/qml`, Qt Quick Test, offscreen, its own config folder), which fails without the fix.
- **The host's calls are tested (branch `m5-openmenu-call-test`):** the host calls `openMenu` and `openRing` through one helper, `openContextPie()` in `src/host/pieinvoke.h` (Qt Core only). The test `host.pieinvoke` loads the real `ContextPie` offscreen and calls the same helper. It checks that both calls resolve through `QMetaObject`, that the pie opens, that the zoom key arrives (or the controller's own key when none is given) and that `openRing` makes the first level hollow. It also checks that a `QString` zoom key, the mismatch in #20, does not resolve. A signature that drifts from `ContextPie.qml` now fails in CI, so the host can no longer silently show no pie. The test runs in the Plasma-free build too.
- Tests: `core.filepie` (the keys for file, folder and image targets, Dolphin's image and folder menus); the e2e cases `menu`, `files`, `titlebar`, `titlebarscript` and `bridgesession` check the open pie's key.

## Dolphin's file menu opens as the file pie (maintainer decision 2026-11-30): branch `m5-dolphin-file-pie`

- **What changed:** a right-click on a file or folder in Dolphin opens the **file pie** (or the folder pie) with its eight categories, in place of the dynamic pie. The Qt bridge still exports Dolphin's menu over `ShowMenu`; the host recognizes a file manager's item menu (`fileItemMenu()` in `src/core/filepie.h`: it has `edit_copy` and one of `renamefile`, `movetotrash`, `deletefile`) and builds the file pie from it. Every other menu (Dolphin's view background, other apps) still opens as the dynamic pie.
- **Filled with Dolphin's own actions** (`builtinFor()`): Copy, Cut, Paste into folder, Rename, Duplicate, Move to trash, Delete, Properties, Open in new window, the preferred Open with app, and KIO's Copy To and Move To menus take the built-in slices, so they run in Dolphin (with its undo and inline rename). Built-ins Dolphin does not have (Share…, Favorite, Compress) are left out, since the host cannot run them without the files. A category left empty stays in its slot, dimmed; one without its own default takes its first action as the default, in line.
- **The other actions** (Open With, service menus, Activities, tags, Copy Location, Add to Places, Create New) are sorted into the categories where they fit (`categoryFor()`). **More** holds what fits nowhere, **A to Z** (the engine makes it a reel past eight). This applies to `ShowFileActions` too.
- **Images:** Plasma's "Set as Wallpaper" is Organize's default, with Move to… beside it (decision 5a).
- **Folders:** the folder variant: Open in new window is Open's default (Dolphin has no plain Open on a folder), Open in new tab beside it; Paste into in Edit.
- **Checked on the Dell** (Ubuntu, Plasma 6.7, real Dolphin, `e2e.bridgesession`): the view's background still opens the dynamic pie; a file (selected, then the Menu key) opens the file pie with `open@0 share@45 organize@90 mark@135 remove@180 info@225 edit@270 more@315`. Core tests cover an image menu, a folder menu and the background menu.
- **Open points:**
  - **The hub** names the file (branch `m5-file-hub`): the Qt bridge reads the selected items' names from the focused view's accessibility selection (`QAccessibleSelectionInterface`, which Dolphin's view and Qt's item views have; else the widget under the pointer) and sends them on the DBusMenu root as `x-ticktock-selection` (at most 20 names) and `x-ticktock-selection-count`. The hub is the name, or "N items" for several (PLACEHOLDER wording), with the window's title (Dolphin's folder) as its metadata line. With no selection the window's title stays the hub. Checked on the Dell with real Dolphin: hub `a.txt · files`. The dynamic pie keeps the window's title.
  - **Icons** fall back to Breeze until the artbook's glyphs exist (expected).
  - **Other file managers and file dialogs** are recognized only when they use the same action names (KStandardAction's `edit_copy`, `renamefile`, `movetotrash`, `deletefile`).

## The host's desktop file: branch `m5-host-desktop-file`

`org.ticktock.contextpies.desktop` (share/applications, absolute `Exec`) asks KWin for `org_kde_plasma_window_management`. Without it a real session denied the host the window list, so `ShowMenuBar` (the menu-bar pie, its only user) found no menu bar. The end-to-end tests turn KWin's permission checks off, so they can't see this.

## Layouts per form: branch `m5-form-layouts`

The editable category pies take `[Layouts] <id>@fan` and `@corner` (System Settings' Fan and Half-fan tabs, themes#84) through the engine's `applyPieLayouts` (pie-engine#66). The host needs the engine's core at build time for this; without it these entries are ignored. The window pie isn't covered.

## App slices: branch `m5-app-kind`

KIO's "Open with <app>" entries carry `"kind": "app"` (pie-engine#68), so the hub previews the app's icon (rule 1.3). Open (the preferred app) and "Open With…" are verbs and don't. Search results are tick-tock-home-search's.

## Shift+right-click and the classic list: branch `m5-shift-list`

The maintainer's live test (Dell) got the pie on Shift+right-click. The bridge read Shift when the menu showed and wanted the right button still down, so a menu opened on the release (Qt Quick's `TapHandler`) or later lost it. It now takes it from the press. Input has no part: it binds no global right-click.

**Open:** which app the maintainer tested isn't known, and the lab image has no Dolphin. Dolphin's sources show it opening the menu during the press, so check Dolphin on the Dell.

## Check first (task 1), from the sources (2026-11-30)

### The Qt platform theme bridge: prototype built and measured (branch `m5-qtbridge`, 2026-11-30)

**Result: Qt Widgets context menus open as context pies through a proxy platform theme (`src/qtbridge`, `QT_QPA_PLATFORMTHEME=ticktock`), with ids from the actions' object names. Measured in the nested KWin on Plasma 6.8.3 (Qt 6.12) and 6.6.7 (Qt 6.10): test `e2e.qtbridge`.**

- **Why a proxy theme:** Qt Widgets never asks the platform theme for a popup menu. In Qt 6.8 and later, `QMenu::popup()` and `exec()` draw it as a widget, and `createPlatformMenu()` is used only for menu bars and tray icons.
  - An app loads one theme, and Plasma apps load `kde`. So `ticktock` loads the base theme (`TICKTOCK_QPA_BASE_THEME`, default `kde`) through `QPlatformThemeFactory`, forwards every call to it, and adds the menu bridge.
  - It uses Qt's private Gui API, as plasma-integration does, so it is built per Qt version.
- **How a menu goes:**
  - The bridge follows every QMenu from its polish to `aboutToShow`.
  - A context menu (not a menu bar's, not a submenu of an open menu) is kept off screen with `Qt::WA_DontShowOnScreen`.
  - It is exported over DBusMenu with each QAction's `objectName` as the extra property `x-ticktock-name`, and the host's `ShowMenu` is called with x, y = -1, meaning "at the pointer".
  - A "clicked" event makes the action active and presses Return, so `exec()` returns it as the app expects. A check item's click toggles it and the pie stays open (rule 2.26). The host's "closed" event closes the menu, so `exec()` returns null.
  - With no host on the bus, the menu shows as always.
- **Measured:**
  1. `WA_DontShowOnScreen` on an `exec()`'d QMenu under Wayland: the event loop runs and no popup surface appears.
  2. The pie's layer-shell surface takes pointer input while the app waits in `exec()`.
  3. A submenu filled in `aboutToShow` arrives: the reader's `AboutToShow`, then a fresh layout.
  4. Ids come from object names (`action:file-open`, `action:edit-copy`, ...), as KXMLGUI apps give them. The second opening keeps every place. `file_quit` is a pull at the bottom.
  5. The pie opens at the pointer: a Wayland app does not know where its window is, so the host asks KWin through a short script that reads `workspace.cursorPos` and calls back (no compiled code).
- **Not measured yet:**
  - real KDE apps (Dolphin, Kate);
  - menus that open as submenus of a menu bar while it is open;
  - Qt Quick.
- **Qt Quick Controls and Kirigami** (branch `m5-quick-menus`): a `Menu` with `popupType: Popup.Native` (Qt 6.8 and later) asks the theme for a `QPlatformMenu`. The bridge gives one (`src/qtbridge/platformmenu.h`) when the base theme gives none, which is so under Plasma (the global menu bar and tray menus come from their own factories and are never touched), and only with the host on the bus. Its `showPopup()` exports it over DBusMenu and asks the host for the pie at the point Qt gives (`x-ticktock-anchor`). Choosing triggers the MenuItem; dismissing closes the Menu. Off with `TICKTOCK_QTBRIDGE_QUICK=0`. Test: `e2e.quickbridge`, passing on Arch (Qt 6.12) and the Dell (Qt 6.11). **Limits:** a host that refuses a native menu leaves no menu (Qt chose native before it asked), logged; check items close the pie (Qt Quick closes the Menu on a click); QPlatformMenuItem names no radio groups. Menus with the default popup type are not seen. Upstream route: ask qqc2-desktop-style to make its Menu native where the theme offers it (a KDE merge request, not done).
- **The session** would set `QT_QPA_PLATFORMTHEME=ticktock`. It reaches only Qt apps started in the Tick-Tock session; Flatpak apps carry their own Qt.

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

## The scripting route for the title bar (branch `m5-kwinscript`)

- **`src/kwinscript`** (KWin script `ticktock-windowmenu`, off by default) uses the patch's per-script `overrideWindowMenu(true)` and `workspace.windowMenuRequested` to call the window pie host. It is the lasting replacement for `src/kwinplugin` once KDE merges `patches/kwin/0001`.
- **Checked on the Dell** (Ubuntu 26.10, Plasma 6.7.5) with `patches/kwin/dell-check.sh`:
  - KWin `Plasma/6.7` (c1f6237) plus the patch, built natively in `build-dell/`, not installed;
  - KWin's scripting tests pass 5/5;
  - e2e `titlebarscript`, with the patched `kwin_wayland` as the nested compositor and no plugin: a right-click on a title bar and Alt+F3 open the window pie.
- The host's `ContextTrigger` also takes integer positions, since KWin's `callDBus` sends whole numbers as integers.

## Categories instead of single actions (maintainer decision 2026-11-30): branch `m5-categories`

The maintainer's words: "replace single-action slices with sub-menu categorized slices wherever possible" (`docs/decisions.md` 3). **The layouts below are an INTERPRETATION, proposed for the artbook**; the code is built behind them as PLACEHOLDERS, and the integration session takes them to the artbook for approval.

**Shared principles**
- Slices keep fixed places (rules 2.28, 2.30). A category no target of that kind can use stays in its slot, dimmed.
- The anchored verbs keep their directions at category level (rule 2.31): the default category at the top, destructive at the bottom, and the category holding Copy on the left.
- **A category's default action stays in line:** inside each category, its default action sits in the same direction as the category slice. Under the maintainer's navigation rule (tick-tock-pie-engine#39), movement alone never activates a slice, except controls and pull slices. So a category opens with a click or a release on it, as a new pie where that happened, and its default is one aim straight on and one more click or release away. This replaces decision 3's "one straight stroke".
- The app's own actions go into the category they belong to. This uses the action's name (KIO's `openwith`), then the words of its submenu or label and its icon: Compress or Extract → Organize, Send or Share → Share, Tags or Activities → Mark, Delete or Shred → Remove, Checksum or Properties → Info, Rotate or Convert → Edit. A submenu that fits nowhere as a whole has its items sorted one by one. What fits no category goes into More. PLACEHOLDER: English words, for service menus that carry nothing better.

**The file pie and the folder pie (built, `src/core/filepie.h`):** eight categories, clockwise from the top. **Default** is the action in line with its category, one aim and one click or release after the category opens.

| Slot | Category | Default | Also inside |
|---|---|---|---|
| 12 | Open | Open (the preferred app) | Open with… (the other apps); folders: Open in new window; the app's opening actions |
| 1:30 | Share | Share… (a child pie of the share targets: Purpose, KDE Connect, Bluetooth) | — |
| 3 | Organize | Move to… | Copy to…, Compress (a child pie of Ark's Compress entries); Extract and other service menus |
| 4:30 | Mark | Favorite (a child pie; Add to Places its default) | Tags, Activities |
| 6 | Remove | Move to trash (pulled past the rim) | Delete (pulled); Shred and the like |
| 7:30 | Info | Properties | Checksums, metadata |
| 9 | Edit | Copy | Cut, Rename, Duplicate; folders: Paste into |
| 10:30 | More | — | Whatever fits no category |

- The folder pie is the same eight, so a direction means the same on files and folders.
- **Built placeholders:**
  - Move to…, Copy to…, Paste into, Rename and Duplicate are only recorded by the host (they need the file manager's or the shell's UI).
  - **Share…, Compress and Favorite (decision 33 of 2026-12-01; branch `m5-share-compress-favorite`)** have no actions of ours. Each is one slice that opens a child pie of what the app and the service menus offer, and is left out when nothing offers it:
    - Share… gathers every share action, with Purpose's and KDE Connect's submenus opened out, so their targets sit directly in its child pie;
    - Compress gathers Ark's Compress entries (Extract stays its own slice);
    - Favorite gathers Dolphin's Add to Places, its default until a favorites store exists, and anything labelled favorite.
    - A category left with nothing stays in its slot, dimmed (rule 2.30).
    - In the full file pie (`ShowFileActions`), KFileItemActions offers no Add to Places, so Favorite shows only when a service menu offers it.
  - Open, Copy, Cut, Move to trash, Delete and Properties run through KIO.
  - Names and icons are placeholders.

**Draft for the artbook (atlas p. 65, File pie; p. 66 likewise):**
> **File pie.** Opens on a file, in a file manager, a dialog or on the Table; a hollow ring around the file's icon. Eight categories, clockwise from the top: Open, Share, Organize, Mark, Remove, Info, Edit and More. Each opens its actions with the default in line, so after the category opens, aiming straight on and one click runs it: Open opens the file, Share opens share targets, Organize moves it, Mark makes it a favorite, Remove moves it to the trash (pulled past the rim), Info shows its properties and Edit copies it. The app's own actions, such as service menus, join the category they belong to; More holds the rest.

**The file pie's layout is approved** (maintainer decision 2026-11-30, `docs/decisions.md` 4). It keeps its PLACEHOLDER marks until the artbook prints it.

**Proposed for the other pies.** The text-selection and link layouts below were **approved as proposed** on 2026-12-01 (`docs/decisions.md` 19, 20). Both are built (below). The same principles apply: the default category at the top, the category holding Copy at 9, Paste's at 3, destructive at 6, and each category's default in line with it. Something a target cannot do stays dimmed in its slot.

*Text selection* (atlas p. 67; hollow ring around the selection):

| Slot | Category | Default | Also inside |
|---|---|---|---|
| 12 | Look up | Search | Define, Translate |
| 1:30 | Share | Share… | Send to device |
| 3 | Paste | Paste (dimmed in read-only text) | Paste as plain text |
| 4:30 | Format | the app's first format action (dimmed in plain text) | the app's own: Bold, Italic, Link… |
| 6 | Cut | Cut (dimmed in read-only text) | Delete |
| 7:30 | Select | Select all | Select word, line or paragraph |
| 9 | Copy | Copy | Copy as plain text, Copy link to text |
| 10:30 | More | — | the app's other actions |

*Link* (p. 68). Its own kind of target, so its ring closes to five slots (rule 2.30): 0°, 72°, 144°, 216°, 288°.

| Slot | Category | Default | Also inside |
|---|---|---|---|
| 0° | Open | Open here | New tab, New window, Private window |
| 72° | Share | Share… | Send to device |
| 144° | Save | Save link as… | Bookmark, Read later |
| 216° | More | — | the app's other link actions |
| 288° | Copy | Copy link | Copy link text |

**Decided (maintainer, 2026-11-30, `docs/decisions.md` 5):** the image pie's Organize leads with Set as wallpaper (Move to… inside), and the window pie as categories is approved and **built** (`src/core/windowpie.h`, `docs/window-pie.md`). Shade was dropped from Minimize, which stays a plain slice: KWin 6 has no shading (`docs/decisions.md` 6).

*Image* (p. 69). An image file uses **the file pie's eight categories**, so a direction means the same on every file, with image actions inside:
- Open: Edit, Open with…
- Edit: Rotate, Crop, Convert
- Mark: Rating
- Info: camera, date and place
- More: the app's other image actions

An image on a web page has no Remove: that slot is dimmed, and Organize's default becomes Save image as….
- Decided: Set as wallpaper leads Organize (its default), with Move to… inside; Set as avatar sits in Organize too.

*App icon* (p. 70). Six slots: 0°, 60°, 120°, 180°, 240°, 300°.

| Slot | Category | Default | Also inside |
|---|---|---|---|
| 0° | Open | Open | New window, the app's own actions (jump list) |
| 60° | Pin | Add to Favorites (flip slice) | Add to Table |
| 120° | Info | Info | Permissions, Version and source |
| 180° | Remove | Uninstall (pulled past the rim); on a Table launcher, Remove from Table (pulled) | Reset settings (pulled); on a Table launcher, Uninstall (pulled) |
| 240° | Edit | Edit application… | Copy launcher |
| 300° | More | — | — |

*Game tile* (p. 71):

| Slot | Category | Default | Also inside |
|---|---|---|---|
| 12 | Play | Play | Launch options |
| 1:30 | Details | Details | Achievements |
| 3 | Mark | Favorite (flip slice) | Hide, Collections |
| 4:30 | Controls | Controller layout | Per-game input |
| 6 | Remove | Uninstall (pulled) | Delete saves (pulled) |
| 7:30 | Share | Share clip | Screenshots |
| 9 | Manage | Files | Updates, Storage |
| 10:30 | More | — | — |

*Window pie* (p. 72). Rule 2.40 fixes the eight slices and their order. As categories, each keeps its name and default, and KWin's leftover window-menu items find homes (plan section 10's open point):

| Slot | Category | Default | Also inside |
|---|---|---|---|
| 12 | Maximize | Maximize or Restore | Fullscreen, No border |
| 1:30 | Keep on top | Keep on top (flip) | Keep below (flip) |
| 3 | Tile right | Tile right | Top right quarter, Bottom right quarter |
| 4:30 | Move to… | All desktops (flip) | as today: its eight items |
| 6 | Close | Close (pulled) | Force close (pulled) |
| 7:30 | Minimize | Minimize (a plain slice) | — (Shade dropped: KWin 6 has no shading) |
| 9 | Tile left | Tile left | Top left quarter, Bottom left quarter |
| 10:30 | New window | New window | Shortcut…, Window rules… |

Not built: the window pie's format is what tick-tock-windows starts from (`docs/window-pie.md`). If approved, it changes there with a note to that thread.

*Other threads' pies* (the Table, widget, notification, Tray and history pies) are for their projects to propose.
- **Tray app pies and the dynamic fallback pie** keep the app's own menu structure, which already has the app's own submenus.

## The title bar hook (maintainer decision 2026-11-30): branch `m5-titlebar`, stacked on `m5-readers`

**Decision:** the window pie is the title bar's context pie. It opens on the title bar's context trigger for the input in use, as the matrix says. The rules allow this one compiled KWin exception (CLAUDE.md, "No forks"; case study p. 44).

**Choice (maintainer decision, 2026-11-30): the upstream merge request plus a stopgap plugin.**
- The maintainer files the KWin merge request (`patches/kwin/0001`, the `windowMenuRequested` scripting signal) under their own KDE account.
- Until KWin carries it, a small KWin plugin, `ticktock-titlebar` (`src/kwinplugin`, about 250 lines), does the same job without patching KWin.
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
- **Which input:** an input event spy records the last event's device (mouse, touchpad, pen, touch, keyboard). Touch presses on a server-side title bar go to the host as raw presses, and the host applies the matrix's press and hold, timed by the row's `hold` (matrix format 4). The pen's trigger is its barrel button, which reaches KWin's window menu as a right button.
- **What it never does:** run window actions. Those are tick-tock-windows'.
- **Interface:** `org.ticktock.WindowPie`, see `docs/window-pie.md`.

**Building and loading:**
- KWin's CMake package also asks for the Vulkan headers, which the lab images lack, so the build falls back to KWin's installed headers and library.
- KWin's installed `useractions.h` includes headers KWin does not install, so `src/kwinplugin/useractionsmenu.h` declares just the three members called.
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
- **Ungroup in the title bar's pie (branch `m5-ungroup`):** before the pie opens, the host asks tick-tock-windows' `org.ticktock.Windows.Grouped(s window) → b` (tick-tock-windows#18). That call answers from the program's copy of the overview's custom groups, so it never calls into KWin. The ask does not block, and waits at most 250 ms. Ungroup is enabled when the answer is true. With no such service, no answer or an error, the window counts as not grouped and Ungroup stays dimmed in its slot. The e2e case `ungroup` uses a stand-in service (trayapp `windows`) and checks three things: Ungroup is dimmed with no service, enabled for a grouped window, and dimmed for one that is not grouped.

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

## The search overlay's size: branch `m5-search-level`

Typing into a pie also sets the search's `targetNoun` (the host's `targetNoun()`, from the root id: "Slice of this file's pie"). Every category and the Share… group carry an icon (`tt-share` for Share; tests in the text and link pies). Typing into a pie sets the overlay's `pieLevel` to the open pie's newest level (`ContextPieSearch.qml`), so the overlay is as tall as the pie with the plate's aspect (rule 2.44; tick-tock-home-search#50). An overlay without the property (before #50) keeps its own size. The chip is the hub's label (`targetLabel()`); its look and the group headings are the overlay's (plate p. 62), not drawn here.

## Crash recovery (phase 7.2): branch `m7-crash-restart`

The host uses KCrash's AutoRestart as tick-tock-home does (`KCrash::initialize()` and `setFlags(AutoRestart)`; DrKonqi still reports), optional where KF6Crash is missing. A restarted run waits up to 10 s for the crashed one's bus name to go. The hooks reattach by themselves: the Qt bridge and the KWin plugin look `org.ticktock.ContextPies` up at each use. E2e (`files`): SIGSEGV on the host, the name is back after 1.3 s (limit 5 s), a file pie opens and runs an action.
**Restart-loop guard** (phase 7 convention): a run KCrash started (`KCRASH_AUTO_RESTARTED`) notes its time in `$XDG_RUNTIME_DIR/tick-tock/tick-tock-context-pies.crashes`; with 3 within 60 s it starts without AutoRestart, logs one line ("3 auto-restarts within 60 s"), and its next crash stays down (DrKonqi still reports). E2e `files`: two restarts seeded, the third run's crash is not restarted, and the file holds 3 times. Hand check on the Dell with DrKonqi: `kill -SEGV` the host four times in a row; it should be gone after the fourth. Chained real restarts in the lab session lose WAYLAND_DISPLAY from the second one on ("Failed to create wl_display"); not looked into, since a real logout session has it.

## Next

Items the rules already settle (no decision needed), in order:

1. **Shift on the title bar's window pie** (rule 2.41): the KWin plugin could report Shift held on the right-click, so the window pie opens as the list.
2. **Sections and separators** in the menu format, proposed to tick-tock-pie-engine (a shared interface: through the integration session). Waits (decision 38).

Built from the earlier list: the themed list and its settings, keyboard-opened menus, Qt Quick native menus, the file pie as a hollow ring, the menu-bar pie, and the hollow ring around a selection (below).

## Open points

1. **Sections and separators** (rule 2.25): in the classic list they are written as the format's `separator` and `section` (tick-tock-pie-engine#130; `docs/status/2026-12-17-list-separators-radios.md`). In a pie they are kept on the slice but not written, since its slices leave the app's order.
2. **Radio groups** (rule 2.27): DBusMenu and QMenu do not name a group, so radio options in a row with no separator between them count as one group (interpretation). An unnamed group shows its current choice as its label (PLACEHOLDER). Its options are flip slices with the current one checked, so the look can draw the amber dot.
3. **Hidden items** (DBusMenu `visible` false) are dimmed in their slot instead of left out (interpretation of rules 2.28 and 2.30: the app offers them for this kind of target).
4. **Labels that change**, such as "Pause sync" and "Resume sync" with no object name, are two keys: each keeps its own slot, and one is always dimmed. Avoidable only where the source names its items.
5. **Fans do not anchor Copy and Paste**: a fan has no left and right of a hub (interpretation; rule 2.31 speaks of rings).
6. **Verb roles from English labels** are a fallback only; names and icons come first.
7. **Where the slot memory is stored.** Decision 45/18 puts settings in `ticktockrc`. The slot memory is remembered state, not a setting, so it stays in its own file, `~/.local/state/tick-tock/context-pie-slots`. Recommended default: keep it there.
8. **The Timepiece's tray app pie** (tick-tock-timepiece `src/host/dbusmenu.cpp`) uses ids `m<DBusMenu id>`, which change when the app restarts. It should use this translator; the DBusMenu reader is in `TickTock::ContextPiesHost` (Interface needs).
9. *(Settled: decision 5b puts KWin's leftover window-menu items inside the window pie's categories.)*
10. *(Settled: decisions 3, 4 and 7 put service menu actions into the file pie's categories, the rest in More.)*
11. **The tray app's pie opens as a ring at the given point.** Rule 2.37's fan from the icon belongs to The Timepiece, which places it.
12. **The pie opens as if clicked** (the mouse row's node chain), as in the Table, until the input layer reports how it was summoned (tick-tock-table open point 1).
13. Placeholder names from M0 still stand: package `TickTockContextPies`, target `TickTock::ContextPiesCore`, QML URI `org.ticktock.contextpies`.
14. *(Settled: decision 33 of 2026-12-01. Share…, Compress and Favorite each open a child pie of what the app and the service menus offer; see "Categories".)*
15. *(Settled: decision 45/18 of 2026-12-01. The settings live in `ticktockrc` `[ContextMenus]`, `Style=pie|list` and `ListApps`, through KConfigXT; see "Per app and system-wide".)*
16. *(Settled 2026-12-01, maintainer: "Remove the back option for now. The rules may be adjusted after human testing." The pie engine no longer adds a Back slice, so a category's default is back in its own direction. `BackSlice` stays as a test property and reports none; e2e `files` checks it.)*

## Interface needs

- **tick-tock-pie-engine (menu format):**
  - sections and separators (rule 2.25), for example `"separatorBefore": true` and `"section": "<name>"` on an item;
  - possibly a role hint for the look (default, destructive).
  - To propose as a pull request there once the readers show what real menus need.
- **KWin (upstream, needs the maintainer):** the `windowMenuRequested` scripting signal (above). The draft patch and the merge request text are in `patches/kwin/` (`0001-scripting-windowMenuRequested`). The patch is not built yet. The integration session is taking the filing to the maintainer, since it needs a KDE account.
- **tick-tock-windows:** the window pie model is ready (`docs/window-pie.md`). Tell this project if the overview needs more state in `WindowState`.
- **tick-tock-timepiece:** for the shared slots file, use `updateSlotMemory()` from `TickTock::ContextPiesHost` (`menureaders.h`, `m5-qtbridge`): lock, read, update, save.
- **tick-tock-timepiece:** switch its tray app pie to this project's translator and DBusMenu reader (`TickTock::ContextPiesHost`, or `ShowTrayMenu` over D-Bus) for stable ids, slot memory and Quit pulled at the fan's far end (`Shape::Fan`).
- **tick-tock-windows:** run the window pie's actions (`window.*`). It may take over `org.ticktock.WindowPie` (`docs/window-pie.md`).
- **tick-tock-windows:** `Grouped(s) → b` on `org.ticktock.Windows` (tick-tock-windows#18) for Ungroup; until it is merged, Ungroup stays dimmed.
- **tick-tock-shell (integration):** install tick-tock-home-search's `org.ticktock.homesearch` QML module beside this host, for typing into context pies.
- *(Done: tick-tock-home-search#27's `Search(s text, i x, i y)` opens the search overlay with a query; Look up's Search uses it.)*
- **tick-tock-home-search:** for the app-icon pie, call `ShowAppActions(app, x, y)` on an app slice's context trigger. Also a favorites call for Pin's Add to Favorites, for example `org.ticktock.Home SetFavorite(s app, b on)` and a way to read it.
- **tick-tock-table:** call `ShowFileActionsAround(urls, x, y, w, h)` for the folder card's items, so the file pie is a ring around the icon (built, branch `m5-file-ring-around`). Agreed: its `AddLauncher(s app) → b` on `org.kde.plasmashell /org/ticktock/Table` (`org.ticktock.Table`) for Pin's Add to Table.
- **tick-tock-table:** for the app-icon pie's Add to Table, a call that puts an app's launcher on the Table; and `ShowAppActions` for the Table's own launchers.
- **A game library (none in release 1 yet):** for the game-tile pie, export a tile's menu over DBusMenu and call `ShowMenu(service, path, app, title, "game", x, y)`, with the tile's rectangle as `x-ticktock-target`.
- **tick-tock-shell (session):** keep Plasma's kded `appmenu` module loaded. It owns `com.canonical.AppMenu.Registrar` (once the host owns `org.kde.kappmenuview`), which makes Qt export menu bars, and `org.kde.kappmenu`, without which KWin reports no app menu. Enable tick-tock-input's `tick-tock-menubar-alt` script. The integration build needs plasma-workspace's LibTaskManager for the menu-bar pie (`libtaskmanager` headers on Ubuntu).
- **tick-tock-shell (integration):** install tick-tock-controls' host QML module `org.ticktock.controls.desktop` beside this host, so the pies follow the shared animation speed.
- **tick-tock-shell (lab and integration):**
  - the session enables the plugin (kwinrc `[Plugins] ticktock-titlebarEnabled=true`) and installs it into KWin's plugin folder;
  - the images lack the Vulkan headers that KWin's CMake package asks for (`vulkan-headers` on Arch, `libvulkan-dev` on Ubuntu); worked around here.
  - `in-container.sh` should pass the render node (Lab finding above);
  - the integration build needs KF6 KIO, KF6 StatusNotifierItem and layer-shell-qt for this host and its e2e tests;
  - the session should start `tick-tock-context-pies`, or let it be D-Bus-activated (not set up yet).
- **tick-tock-table:** none. The widget actions' ids already match (`action:<slug(key)>`).
