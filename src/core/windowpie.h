// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The window pie (artbook rules 2.40 and 5.18; atlas p. 72): the same pie on a
// title bar, for an app that draws its own decorations, and in the overview.
// Eight slices clockwise from the top: Maximize, Keep on top, Tile right,
// Move to…, Close, Minimize, Tile left and New window. Move to… opens All
// desktops, Other screen, Next desktop, New desktop, Ungroup, Group with…,
// Previous desktop and Choose desktop…. The hub names the window and its app.
//
// Each slice is a category (maintainer decision 2026-11-30, docs/decisions.md
// 5): its own action is the default, in line with it, so once the category
// opens, aiming straight on and a click or release run it, and KWin's other window-menu items sit inside: Maximize holds
// Fullscreen and No border, Keep on top holds Keep below, Close holds Force
// close, Tile left and right hold the quarter tiles, New window holds Shortcut…
// and Window rules…. Minimize stays a plain slice (KWin 6 has no shading).
// Move to… keeps its eight items in rule 2.40's order.
//
// The model only: the host (tick-tock-windows) says what the window can do in
// WindowState and runs the chosen action. Slices never move or disappear;
// what this window cannot do stays in its slot, dimmed (rules 2.28, 2.30).
// The format is documented in docs/window-pie.md. C++ standard library only.

#pragma once

#include "contextmenu.h"

#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// Action types the window pie hands to its host. Every action carries
/// args.window, the window's id as the host gave it in WindowState::window.
namespace windowactions
{
inline constexpr const char *Maximize = "window.maximize"; ///< Maximizes, or restores when maximized.
inline constexpr const char *KeepOnTop = "window.keep-on-top"; ///< A flip slice: the host reads the new state from the toggle.
inline constexpr const char *Tile = "window.tile"; ///< args.side: "left" or "right".
inline constexpr const char *Close = "window.close"; ///< Pulled past the rim (rule 2.29).
inline constexpr const char *Minimize = "window.minimize";
inline constexpr const char *NewWindow = "window.new-window"; ///< Another window of the app (args.app).
inline constexpr const char *AllDesktops = "window.all-desktops"; ///< A flip slice.
inline constexpr const char *ToScreen = "window.to-screen"; ///< args.screen: the screen's name.
inline constexpr const char *ToDesktop = "window.to-desktop"; ///< args.desktop: the virtual desktop's id.
inline constexpr const char *ToNewDesktop = "window.to-new-desktop";
inline constexpr const char *Ungroup = "window.ungroup";
inline constexpr const char *GroupWith = "window.group-with"; ///< Opens the overview to pick the group (tick-tock-windows).
// Inside the categories (maintainer decision 2026-11-30, docs/decisions.md 5).
inline constexpr const char *Fullscreen = "window.fullscreen"; ///< A flip slice.
inline constexpr const char *NoBorder = "window.no-border"; ///< A flip slice.
inline constexpr const char *KeepBelow = "window.keep-below"; ///< A flip slice.
inline constexpr const char *ForceClose = "window.force-close"; ///< Pulled past the rim.
inline constexpr const char *Shade = "window.shade"; ///< Unused: kept for when KWin brings shading back (docs/decisions.md 6).
inline constexpr const char *Shortcut = "window.shortcut"; ///< Sets the window's activation shortcut.
inline constexpr const char *Rules = "window.rules"; ///< Opens the window rules for it.
/// A flip slice in Maximize: shows or hides the menu bar in the window (the
/// maintainer's decision of 2026-12-17). Only for a window whose app can do
/// it (WindowState::hasMenuBar); the host that offers it runs it, not the
/// window manager.
inline constexpr const char *MenuBar = "window.menu-bar";
}

struct WindowDesktop {
    std::string id; ///< Stable id from the window manager.
    std::string name;
};

/// What the host knows about the window and what it can do with it.
struct WindowState {
    std::string window; ///< The host's id for the window; passed back in args.window.
    std::string title; ///< The hub's label (atlas p. 72: the app and the window's title).
    std::string app; ///< The app's name: the hub's metadata line.
    std::string appId; ///< Desktop file id, passed to New window as args.app.

    bool maximized = false;
    bool canMaximize = true;
    bool keepOnTop = false;
    bool canKeepOnTop = true;
    bool canTile = true; ///< Resizable and tiling is available.
    bool canClose = true;
    bool canMinimize = true;
    bool canOpenNewWindow = false; ///< The app has a new-window action, or can be started again.
    bool fullscreen = false;
    bool canFullscreen = true;
    bool noBorder = false;
    bool canNoBorder = true; ///< It has a server-side border to take away.
    bool keepBelow = false;
    bool shaded = false;
    bool canShade = false; ///< Unused: Shade is not in the pie (KWin 6 has no shading).

    bool onAllDesktops = false;
    bool canChangeDesktop = true;
    std::vector<WindowDesktop> desktops; ///< In the window manager's order.
    std::string currentDesktop; ///< The id of the desktop the window is on.
    bool canCreateDesktop = true;
    /// The other screens it can move to, by name, in screen order. One: Other
    /// screen moves it there. More: Other screen opens them.
    std::vector<std::string> otherScreens;
    bool grouped = false; ///< In a group of the overview (tick-tock-windows).
    bool canGroup = true;
    /// The window has a menu bar of its own that its host can show and hide
    /// (today: a Qt app through the Qt bridge). Without it there is no Menu
    /// bar item at all: an item that could do nothing is not offered (the
    /// maintainer's decision of 2026-12-17).
    bool hasMenuBar = false;
    bool menuBarShown = true; ///< The Menu bar item's check.
};

/// The window pie for this window. The root is the hub.
Slice windowPie(const WindowState &state);

/// The arrangement from System Settings (tick-tock-themes
/// docs/pie-layouts.md; ticktockrc [Layouts] "window" and "window.move-to"):
/// "item:<id>" or "empty" per slot, clockwise from the top. An empty list
/// keeps the default.
struct WindowLayout {
    std::vector<std::string> window;
    std::vector<std::string> moveTo;
};

/// The window pie for this window, arranged as `layout` says. A slice keeps
/// what it does and whether it can be done now; a category placed in the pie
/// keeps its inside, and a single action from inside one may be placed on its
/// own. "empty", an unknown entry or a repeat leaves a disabled slot, so the
/// other slices keep their directions. A layout with none of the pie's own
/// slices, or more than eight entries, is ignored.
Slice windowPie(const WindowState &state, const WindowLayout &layout);

/// Shorthand: toMenuDocument(windowPie(state, layout)).
std::string windowPieDocument(const WindowState &state, const WindowLayout &layout = {});

/// The menu-bar pie (rule 2.36): one slice per top-level menu in the app's
/// order, each opening as a node; the menus inside are translated like any
/// other menu. `options.anchorFirstLevel` is ignored (always off).
Slice menuBarPie(const SourceMenu &menuBar, TranslateOptions options);

} // namespace ticktock::contextpies
