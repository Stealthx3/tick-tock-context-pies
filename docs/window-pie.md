# The window pie model

**For tick-tock-windows** (and anything else that opens the window pie). The model lives here, in tick-tock-context-pies' core: `src/core/windowpie.h`, namespace `ticktock::contextpies`, target `TickTock::ContextPiesCore` (C++ standard library only). Use it with `find_package(TickTockContextPies 0.1 REQUIRED)`, or as `TickTock::ContextPiesCore` in the integration build. The output is a menu document in tick-tock-pie-engine's format (`docs/menu-model.md` there, version 2).

Sources: artbook rules 2.40 and 5.18, atlas p. 72, case study p. 54.

## Use

```cpp
#include <windowpie.h>   // installed in include/TickTock/ContextPies
using namespace ticktock::contextpies;

WindowState w;
w.window = internalId;            // returned in args.window of every action
w.title = "notes.md";
w.app = "Editor";
w.appId = "org.example.editor";   // for New window
w.keepOnTop = window->keepAbove();
// ... what the window can do, its desktops and the other screens
const std::string json = windowPieDocument(w);   // hand it to PieController
```

The host fills `WindowState` from what it knows: KWin scripting, or libtaskmanager in the overview. The core asks nothing itself.

## The pie

The hub: `label` is the window's title and `description` is the app (atlas: "The app and the window's title"). A window with no title shows the app as its label.

Clockwise from the top, **each slice is a category** (maintainer decision 2026-11-30, `docs/decisions.md` 5). The category's own action is its default and sits in the sub-ring's slot nearest the category's direction, so once the category opens (a click or a release on it; movement alone activates nothing, tick-tock-pie-engine#39), aiming straight on and one more click or release run it. KWin's other window-menu items sit inside. All window actions carry `args.window`.

| Slot | Category id | Default (id, action) | Also inside (id, action) | Dimmed when |
|---|---|---|---|---|
| 12 | `maximize` (label Maximize, or Restore when maximized) | `maximize`, `window.maximize` | `fullscreen` (flip slice, `window.fullscreen`), `no-border` (flip slice, `window.no-border`), and only where the app can do it, `menu-bar` (flip slice, `window.menu-bar`; below) | `!canMaximize`, `!canFullscreen`, `!canNoBorder` |
| 1:30 | `keep-on-top` | `keep-on-top`, flip slice (`checked` = `keepOnTop`), `window.keep-on-top` | `keep-below` (flip slice, `window.keep-below`) | `!canKeepOnTop` |
| 3 | `tile-right` | `tile-right`, `window.tile` with `side: right` | `tile-top-right`, `tile-bottom-right` (`window.tile`, `side: top-right` and `bottom-right`) | `!canTile` |
| 4:30 | `move-to` | (no default: rule 2.40 fixes its eight items, below) | | |
| 6 | `close` | `close`, pulled past the rim, `window.close` | `force-close` (pulled, `window.force-close`) | `!canClose` |
| 7:30 | `minimize` (a plain slice, not a category) | `minimize`, `window.minimize` | — | `!canMinimize` |
| 9 | `tile-left` | `tile-left`, `window.tile` with `side: left` | `tile-top-left`, `tile-bottom-left` | `!canTile` |
| 10:30 | `new-window` | `new-window`, `window.new-window` with `app` (when `appId` is set) | `shortcut` (`window.shortcut`), `rules` (`window.rules`) | `!canOpenNewWindow` |

Sub-ring order, clockwise from the top: each category's default goes in its slot nearest the category's own direction, and the rest fill in order:
- `maximize`: [`maximize`, `fullscreen`, `no-border`], or [`maximize`, `fullscreen`, `no-border`, `menu-bar`] with the Menu bar item
- `keep-on-top`: [`keep-on-top`, `keep-below`]
- `tile-right`: [`tile-top-right`, `tile-right`, `tile-bottom-right`]
- `close`: [`force-close`, `close`]
- `tile-left`: [`tile-top-left`, `tile-bottom-left`, `tile-left`]
- `new-window`: [`new-window`, `shortcut`, `rules`]

A category with nothing it can do dims as a whole, in its place. A chosen item's path is `[category, item]`, for example `["close", "close"]`; Minimize, a plain slice, is `["minimize"]`. `window.shade` stays in the format, unused, for a KWin that brings shading back.

**Move to…**, clockwise from the top:

| Slot | id | Label | Kind | Action type | Args (plus `window`) | Dimmed when |
|---|---|---|---|---|---|---|
| 12 | `all-desktops` | All desktops | flip slice (`checked` = `onAllDesktops`) | `window.all-desktops` | | `!canChangeDesktop` |
| 1:30 | `other-screen` | Other screen | leaf with one other screen; a submenu `screen:<name>` with several | `window.to-screen` | `screen` | no other screen |
| 3 | `next-desktop` | Next desktop | leaf | `window.to-desktop` | `desktop`: the next desktop's id | last desktop, on all desktops, or `!canChangeDesktop` |
| 4:30 | `new-desktop` | New desktop | leaf | `window.to-new-desktop` | | `!canCreateDesktop`, or as above |
| 6 | `ungroup` | Ungroup | leaf | `window.ungroup` | | `!grouped` (the title bar's pie asks tick-tock-windows' `Grouped(s) → b`) |
| 7:30 | `group-with` | Group with… | leaf | `window.group-with` | | `!canGroup` |
| 9 | `previous-desktop` | Previous desktop | leaf | `window.to-desktop` | `desktop`: the previous desktop's id | first desktop, or as Next |
| 10:30 | `choose-desktop` | Choose desktop… | submenu: `desktop:<id>` per desktop, in the window manager's order (a reel past eight); the current one dimmed | `window.to-desktop` | `desktop` | no desktops |

**Menu bar** (the maintainer's decision of 2026-12-17): a flip slice in Maximize, checked while the window shows its menu bar, that hides or shows it in the window. It is there only when `WindowState::hasMenuBar` is true (`menuBarShown` is its check): an item that could do nothing is not offered, so this is the one slice that is not always in its place. Who offers it runs it: `window.menu-bar` does not go to tick-tock-windows. In the title bar's pie this host asks the window's Qt bridge (`MenuBarState`, then `SetMenuBarShown`, `docs/dbus-api.md`). It draws `tt-menubar` (the maintainer's pick, 2026-12-18). PLACEHOLDERS: the label "Menu bar", its place in Maximize.

What each toolkit allows, checked 2026-12-17:

| Toolkit | Menu bar item | Hidden, the Alt menu-bar pie |
|---|---|---|
| Qt Widgets with the bridge | yes: the app's own Show Menubar action where it has one (KXmlGui apps; it remembers), else the `QMenuBar` | opens it (the bridge exports the bar either way) |
| Qt without the bridge (Qt 5, another platform theme, a Qt the bridge was not built for) | no: nothing to ask | exports to the global-menu registrar as before (and Qt then takes the bar out of the window) |
| GTK 3 | no: nothing in GTK shows or hides a widget of another process. appmenu-gtk-module moves the bars of every GTK 3 app out of their windows while a global-menu registrar runs, all at once, which is what the session now keeps from happening (tick-tock-shell) | no menu-bar pie: GTK 3 exports its bar only through appmenu-gtk-module, which on Wayland hands it to gtk-shell, which KWin does not read. Alt stays the app's own. Reading the bar over AT-SPI would work (see the status entry of 2026-12-17) |
| GTK 4 | no: no modules, nothing from outside | no: nothing is exported on KWin |
| Electron | no: only the app itself (`autoHideMenuBar`, `setMenuBarVisibility`) | not checked |

Rules the model keeps:

- **Slices never move or disappear.** Whatever the window cannot do stays in its slot, dimmed (rules 2.28 and 2.30), so a direction always means the same thing.
- **Close is a pull** (rule 2.29). It runs only through `confirmPull`, with tick-tock-controls' `ControlHost` in front of the pie.
- **Keep on top and All desktops are flip slices.** The engine reports the flip (`toggled`), and the host reads the new state from it.
- **Tile right and Tile left point the same way as the screen edges** (case study p. 56).

## Opening it from a title bar: `org.ticktock.WindowPie`

The window pie is the title bar's context pie (maintainer decision, 2026-11-30): it opens on the title bar's context trigger, whatever that is for the input in use. The KWin plugin `ticktock-titlebar` (`src/kwinplugin`) reports the trigger to whoever owns `org.ticktock.WindowPie` on the session bus, at object `/WindowPie`, interface `org.ticktock.WindowPie`. For now the owner is `tick-tock-context-pies`; tick-tock-windows can take the name over.

| Call (plugin → host) | When | Arguments |
|---|---|---|
| `ContextTrigger(s window, s input, d x, d y, a{sv} state)` | KWin's window menu was asked for: a title bar's right button, the pen's barrel button, the window operations shortcut (Alt+F3), or a client-side title bar (`xdg_toplevel.show_window_menu`). KWin's own menu is kept off screen and closed. | `window`: KWin's internal id. `input`: `mouse`, `touchpad`, `pen`, `touch` or `keyboard` (the last input event's device). `x`, `y`: the pointer, or for the keyboard the middle of the window's top edge (PLACEHOLDER). `state`: as below.  With Shift held on a mouse's right-click, `state` also carries `form` = `"list"`: the window pie opens as the themed classic list (rule 2.41). |
| `TitleBarPress(s window, s input, d x, d y, u id, a{sv} state) → (i ms, d tolerance)` | A touch pressed on a server-side title bar. KWin opens no menu for it, so the host answers with the input matrix's press and hold (rule 2.18): its time in ms and how far it may move, in px; `ms` is -1 for an input whose row has no hold. The pen's context trigger is its barrel button, which arrives as `ContextTrigger`. | `id`: the touch point. |
| `TitleBarHold(s window, s input, d x, d y, u id, a{sv} state)` | It was held: the pie opens at (x, y), where it was pressed, with the finger still down. | As above. |
| `TitleBarMove(u id, d x, d y)`, `TitleBarRelease(u id, d x, d y)` | What the finger does after the hold: one stroke through the pie (below). | |
| `TitleBarCancel(u id, b undo)` | A second finger went down or the touch was lost: nothing is chosen and the pie stays open. `undo`: it was no hold after all, and the pie closes. | |

`state` has the keys `title`, `app`, `appId`, `maximized`, `canMaximize`, `keepOnTop`, `canTile`, `canClose`, `canMinimize`, `onAllDesktops`, `fullscreen`, `canFullscreen`, `noBorder`, `canNoBorder`, `keepBelow`, `desktops` (strings `"<id>\t<name>"`, in order), `currentDesktop` and `otherScreens`. These are the `WindowState` fields.

The matrix decides:
- It is the file `TICKTOCK_INPUT_MATRIX` names, or else the one tick-tock-input installs, `tick-tock/input/desktop-release1.json` in the data folders, as tick-tock-input's own `PieInputArea` finds it. Without one, every `ContextTrigger` opens the pie and nothing holds.
- The host opens the pie on `ContextTrigger` unless the input has a row with no `summon-context` binding. An input without a row (a controller, `unknown`) opens it.
- A press holds only where the row binds `hold` to `summon-context`. Today that is the touch screen.
- The time and movement come from the row's `hold` (matrix format 4): 500 ms and 12 px for the touch screen, marked there as a guess.

**A finger on a title bar** (`src/kwinplugin/touchhold.h`; rule 2.17 and the gesture vocabulary in tick-tock-shell):
- **Moved past the hold distance before the hold time:** the touch is KWin's to its end, and drags or tiles the window. Until then the plugin keeps the finger's shake from KWin, which would drag from 10 px.
- **Held:** the pie opens, and the touch is the pie's to its end. KWin starts to move a held window after about the same time; the plugin ends that move, where the window was. This also lets KWin give the pie the keyboard, which it gives to nobody while it moves a window.
- **Lifted in place** (within the hold distance): the pie stays open for taps. **Slid and lifted on a slice:** that chooses it, as a right-press's stroke does in an app's window. Close opens its ring, where it still needs its pull.
- **A second finger or a lost touch** chooses nothing. During the hold no pie opens; after it the pie stays open, as an open pie's own touches do.
- **A hold is judged by the events' own times,** so a busy computer turns no tap into a hold.
- **A title bar button stays one,** however long it is held: only a press that KWin takes as the start of a drag can hold. The second press of a double tap cannot either.

With no owner of `org.ticktock.WindowPie`, KWin's own window menu opens as always.

**Running the choice:** this host runs no window action itself. A chosen `window.*` slice goes to tick-tock-windows' `org.ticktock.Windows` (`/Windows`), `RunAction(s json)`: one JSON object with `type` (the action type), the slice's arguments (`window`, and `side`, `screen`, `desktop` or `app` where the slice has them) and, for a flip slice, `checked` (its new state). tick-tock-windows' KWin script runs it. Without `org.ticktock.Windows` on the bus the choice is dropped with a warning. Tested end to end in tick-tock-windows (e2e case `titlebar`).

**Once KWin carries `windowMenuRequested`** (`patches/kwin/0001`): the KWin script `src/kwinscript` (package `ticktock-windowmenu`) calls `overrideWindowMenu(true)` and passes each request to the same `ContextTrigger`, with input `unknown`, since the signal does not say which input asked. The compiled plugin stands down where KWin has the signal. Checked on the Dell lab with KWin `Plasma/6.7` plus the patch, run as the nested compositor (`patches/kwin/dell-check.sh`, e2e case `titlebarscript`): a right-click on a title bar and Alt+F3 open the window pie, with no plugin loaded.

## Interpretations and placeholders

- **Maximize reads Restore when the window is maximized**, with the icon `window-restore` (atlas: "Fills the screen; again to restore"). The id stays `maximize`.
- **Other screen:** with one other screen the slice moves the window there; with several it opens them by name. This is the Table's widget pie scheme.
- **Choose desktop…** lists the desktops as a submenu (a reel past eight), instead of opening a separate chooser.
- **Group with…** is a plain action; tick-tock-windows decides how the group is picked (for example, in the overview).
- **Icons are PLACEHOLDERS:** freedesktop names chosen here, not by a design document.
- **The XR room's distance pie** (rule 2.40) is not built; it is release 5.
- **KWin's other window-menu items** now sit in the categories (above). **Shade** was dropped: KWin 6 has no shading (`docs/decisions.md` 6).

## Changes

| Date | Change |
|---|---|
| 2026-11-30 | First version (milestone M5). |
| 2026-11-30 | Each slice is a category (maintainer decision): new state `fullscreen`, `canFullscreen`, `noBorder`, `canNoBorder`, `keepBelow`, `shaded`, `canShade`; new actions `window.fullscreen`, `window.no-border`, `window.keep-below`, `window.force-close`, `window.shortcut`, `window.rules` (and `window.shade`, unused); `window.tile` gains `top-right`, `bottom-right`, `top-left`, `bottom-left`. Paths of chosen items gain the category: `["close", "close"]`. |
| 2026-12-17 | The Menu bar item in Maximize (`window.menu-bar`, `WindowState::hasMenuBar` and `menuBarShown`), only where the app can show and hide its bar. |
| 2026-12-31 | A finger's hold on a title bar: `TitleBarPress` answers with the hold's time and distance, new calls `TitleBarHold` and `TitleBarCancel`, `TitleBarRelease` gains the point; one stroke; the installed matrix. |

## Arranging it in System Settings

The window pie and its Move to… ring are editable (maintainer, 2026-12-04; tick-tock-themes `docs/pie-layouts.md`). Descriptors: `share/tick-tock/pies/window.json` and `window.move-to.json`. The host reads `ticktockrc` `[Layouts]` `window` and `window.move-to` at each opening. `windowPieDocument(state, layout)` does the arranging, so the overview can use it too. No slice is fixed. A gap, unknown entry or repeat is a disabled "Empty" slot (PLACEHOLDER).
