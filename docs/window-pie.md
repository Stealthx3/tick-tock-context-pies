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

Clockwise from the top:

| Slot | id | Label | Kind | Action type | Args (plus `window`) | Dimmed when |
|---|---|---|---|---|---|---|
| 12 | `maximize` | Maximize, or Restore when maximized | leaf | `window.maximize` | | `!canMaximize` |
| 1:30 | `keep-on-top` | Keep on top | flip slice (`checked` = `keepOnTop`) | `window.keep-on-top` | | `!canKeepOnTop` |
| 3 | `tile-right` | Tile right | leaf | `window.tile` | `side: right` | `!canTile` |
| 4:30 | `move-to` | Move to… | submenu (below) | | | |
| 6 | `close` | Close | pull past the rim (`control: pull`) | `window.close` | | `!canClose` |
| 7:30 | `minimize` | Minimize | leaf | `window.minimize` | | `!canMinimize` |
| 9 | `tile-left` | Tile left | leaf | `window.tile` | `side: left` | `!canTile` |
| 10:30 | `new-window` | New window | leaf | `window.new-window` | `app` (when `appId` is set) | `!canOpenNewWindow` |

**Move to…**, clockwise from the top:

| Slot | id | Label | Kind | Action type | Args (plus `window`) | Dimmed when |
|---|---|---|---|---|---|---|
| 12 | `all-desktops` | All desktops | flip slice (`checked` = `onAllDesktops`) | `window.all-desktops` | | `!canChangeDesktop` |
| 1:30 | `other-screen` | Other screen | leaf with one other screen; a submenu `screen:<name>` with several | `window.to-screen` | `screen` | no other screen |
| 3 | `next-desktop` | Next desktop | leaf | `window.to-desktop` | `desktop`: the next desktop's id | last desktop, on all desktops, or `!canChangeDesktop` |
| 4:30 | `new-desktop` | New desktop | leaf | `window.to-new-desktop` | | `!canCreateDesktop`, or as above |
| 6 | `ungroup` | Ungroup | leaf | `window.ungroup` | | `!grouped` |
| 7:30 | `group-with` | Group with… | leaf | `window.group-with` | | `!canGroup` |
| 9 | `previous-desktop` | Previous desktop | leaf | `window.to-desktop` | `desktop`: the previous desktop's id | first desktop, or as Next |
| 10:30 | `choose-desktop` | Choose desktop… | submenu: `desktop:<id>` per desktop, in the window manager's order (a reel past eight); the current one dimmed | `window.to-desktop` | `desktop` | no desktops |

Rules the model keeps:

- **Slices never move or disappear.** Whatever the window cannot do stays in its slot, dimmed (rules 2.28 and 2.30), so a direction always means the same thing.
- **Close is a pull** (rule 2.29). It runs only through `confirmPull`, with tick-tock-controls' `ControlHost` in front of the pie.
- **Keep on top and All desktops are flip slices.** The engine reports the flip (`toggled`), and the host reads the new state from it.
- **Tile right and Tile left point the same way as the screen edges** (case study p. 56).

## Opening it from a title bar: `org.ticktock.WindowPie`

The window pie is the title bar's context pie (maintainer decision, 2026-11-30): it opens on the title bar's context trigger, whatever that is for the input in use. The KWin plugin `ticktock-titlebar` (`src/kwin`) reports the trigger to whoever owns `org.ticktock.WindowPie` on the session bus, at object `/WindowPie`, interface `org.ticktock.WindowPie`. For now the owner is `tick-tock-context-pies`; tick-tock-windows can take the name over.

| Call (plugin → host) | When | Arguments |
|---|---|---|
| `ContextTrigger(s window, s input, d x, d y, a{sv} state)` | KWin's window menu was asked for: a title bar's right button, the pen's barrel button, the window operations shortcut (Alt+F3), or a client-side title bar (`xdg_toplevel.show_window_menu`). KWin's own menu is kept off screen and closed. | `window`: KWin's internal id. `input`: `mouse`, `touchpad`, `pen`, `touch` or `keyboard` (the last input event's device). `x`, `y`: the pointer, or for the keyboard the middle of the window's top edge (PLACEHOLDER). `state`: as below. |
| `TitleBarPress(s window, s input, d x, d y, u id, a{sv} state)`, `TitleBarMove(u id, d x, d y)`, `TitleBarRelease(u id)` | A touch or a pen tip pressed on a server-side title bar. KWin opens no menu for these, so the host applies the input matrix's press and hold (rule 2.18). | `id`: the touch point, or `0xffff0000` for the pen. |

`state` has the keys `title`, `app`, `appId`, `maximized`, `canMaximize`, `keepOnTop`, `canTile`, `canClose`, `canMinimize`, `onAllDesktops`, `desktops` (strings `"<id>\t<name>"`, in order), `currentDesktop` and `otherScreens`. These are the `WindowState` fields.

The matrix decides:
- The host opens the pie on `ContextTrigger` only when the input's row in tick-tock-input's matrix has a `summon-context` binding.
- After a press, it opens the pie only when the row binds `hold` to `summon-context`. Today that is the touch screen; the pen uses its barrel button, which arrives as `ContextTrigger`.
- The hold time (500 ms) and the movement that cancels it (8 px) are PLACEHOLDERS: the matrix does not carry them yet.

With no owner of `org.ticktock.WindowPie`, KWin's own window menu opens as always.

## Interpretations and placeholders

- **Maximize reads Restore when the window is maximized**, with the icon `window-restore` (atlas: "Fills the screen; again to restore"). The id stays `maximize`.
- **Other screen:** with one other screen the slice moves the window there; with several it opens them by name. This is the Table's widget pie scheme.
- **Choose desktop…** lists the desktops as a submenu (a reel past eight), instead of opening a separate chooser.
- **Group with…** is a plain action; tick-tock-windows decides how the group is picked (for example, in the overview).
- **Icons are PLACEHOLDERS:** freedesktop names chosen here, not by a design document.
- **The XR room's distance pie** (rule 2.40) is not built; it is release 5.
- **KWin's other window-menu items** are open (plan section 10): Fullscreen, No border, Shortcut, Window rules.

## Changes

| Date | Change |
|---|---|
| 2026-11-30 | First version (milestone M5). |
