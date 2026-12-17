# Menu bars in their windows: the window pie's Menu bar item (2026-12-17, branch `menubar-in-window`)

Round 33. The maintainer's decisions of 2026-12-17: in a Tick-Tock session menu bars are in their windows by default, GTK apps included (tick-tock-shell, branch `gtk-menubar-in-window`); the window pie offers a way to show or hide an app's menu bar where that really works; the Alt menu-bar pie keeps working for Qt apps, also with the bar hidden.

## What was done

- **The window pie's Menu bar item:** a flip slice "Menu bar" in Maximize, after Fullscreen and No border, checked while the bar shows (`windowpie.h`: `WindowState::hasMenuBar`, `menuBarShown`; action `window.menu-bar`). It is there only when the app can do it; otherwise there is no item at all. Label only: the artbook (ed. 5.17, rule 2.36, atlas p. 77) has no glyph for it.
- **The title bar's pie** asks, while it asks tick-tock-windows' `Grouped` and within the same 250 ms, the window's Qt bridge (found through LibTaskManager by the window's id and its process) for `MenuBarState(caption)`. Choosing the item calls the bridge's `SetMenuBarShown(caption, shown)`; the host runs it itself, not tick-tock-windows.
- **The Qt bridge:** `MenuBarState` and `SetMenuBarShown` (`contextservice.h`). It triggers the app's own Show Menubar action (`options_show_menubar`, KStandardAction::ShowMenubar) when the window has one, so a KXmlGui app keeps its choice; otherwise it shows or hides the `QMenuBar` itself, for that run. The change runs just after the D-Bus reply, since an app may ask something first. `ExportMenuBar` shares the same window and bar lookup and still exports a hidden bar, so Alt opens it.
- **Per toolkit** (docs/window-pie.md has the table):
  - Qt Widgets with the bridge: the item, and Alt with the bar hidden.
  - Qt without the bridge: no item (nothing to ask). With the global-menu registrar running, Qt exports such a bar and takes it out of the window, as before.
  - GTK 3: no item. Nothing in GTK shows or hides another process's widget. appmenu-gtk-module moves every GTK 3 app's bar out of its window while a registrar runs, which is what the session now prevents.
  - GTK 4: no item, nothing from outside.
  - Electron: no item; only the app itself can (`autoHideMenuBar`, `setMenuBarVisibility`). Not tested here.
- **The Alt menu-bar pie for GTK (decision 3) is not added:** GTK 3 exports its bar only through appmenu-gtk-module. On Wayland that goes over gtk-shell, which KWin does not read, so LibTaskManager never sees it, and with the module loaded the bar leaves the window. The menu-bar pie returns false for GTK windows, and Alt stays the app's own. What it would take is under Open points.

## Tests

- `core.windowpie`: no Menu bar item by default; with `hasMenuBar`, a flip slice in Maximize with no icon, its check from `menuBarShown`, accepted by the engine.
- e2e `menubartoggle` (new; needs LibTaskManager and the bridge), with the title bar's `ContextTrigger` as the KWin hook sends it:
  - a Qt app with its own Show Menubar action: the item is offered and checked; flipping it runs the app's action and hides the bar;
  - with the bar hidden, Alt's `ShowMenuBar` opens File, Edit and View, and File, Open reaches the app;
  - the item then reads unchecked and shows the bar again;
  - a Qt app without such an action: the bar itself hides and shows;
  - no item for a Qt app without the bridge, and none for a bridged window with no menu bar.
- e2e `menubar`: the test app now logs the bar's visibility first, so the ready line is looked up, not taken as the first line.
- Passed in the lab on Arch (Plasma 6.8, Qt 6.12) and Ubuntu 26.04 (Plasma 6.6 LTS, Qt 6.11). Arch's full run: everything else passes except `e2e.files` `edit-wears-its-own-icon`, which fails the same way on main (Edit keeps the copy icon since `drop-cancel-close`); not touched here.
- By hand in the Arch container with real KWrite: the item shows; hiding goes through KWrite's own action; Alt opens KWrite's eight menus with the bar hidden; after KWrite is closed and started again, its bar is still hidden.

## Open points

- **The Alt menu-bar pie for GTK 3:** GTK 3 menu bars can be read over AT-SPI. In a nested session, a GtkMenuBar showed its whole tree with the menus closed, each item with a "click" action. A reader in the host (find the app by process id on the accessibility bus, take the window's "menu bar", run an item's click) would open GTK 3 bars as pies without moving them out of the window. GTK 4 shows only the top-level items until a menu opens, so it would need more. Not built: it is a new reader, and the decision asked for this only if it were straightforward.
- **The item's place** (PLACEHOLDER): in Maximize, with Fullscreen and No border (how the window takes its space). With it, Maximize's ring has four slots instead of three, so Fullscreen and No border sit at other angles in those windows. Rules 2.28 and 2.30 keep slices in place by dimming them, but the decision says not to show an item that does nothing.
- **Not in System Settings' window pie descriptor** (`window.json`): an item that exists for some windows only would leave an "Empty" slot elsewhere.
- **tick-tock-windows' overview** builds its window pie without `hasMenuBar`, so it has no Menu bar item. To offer it there, it would ask this host, which knows the bridges.
- **KWrite** may ask once before it hides its bar, as Ctrl+M does. In the container it did not.

## Interface needs

- New, between this host and the Qt bridge only: `org.ticktock.QtBridge` `MenuBarState(s) → i` and `SetMenuBarShown(s, b) → b` (docs/dbus-api.md).
- `windowpie.h`: `WindowState::hasMenuBar` and `menuBarShown`, and the action type `window.menu-bar`. They are additive, the defaults change nothing, and a host that does not set them offers no item. This touches the window pie model that tick-tock-windows uses, for tick-tock-shell's review.
