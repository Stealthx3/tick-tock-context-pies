// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The app-icon pie (atlas p. 70), approved by the maintainer as proposed on
// 2026-12-02 (docs/decisions.md 21). An app's icon is its own kind of
// target: six slots (rule 2.30), clockwise from the top:
//
//   0° Open, 60° Pin, 120° Info, 180° Remove, 240° Edit, 300° More
//
// Each category's default sits in line with it: Open, Add to Favorites (a
// flip slice), Info, Uninstall… (pulled past the rim), Edit application….
// For a launcher on the Table, Remove's default is Remove from Table (the
// maintainer, 2026-12-31), pulled past the rim like Uninstall…, which then
// sits opposite it.
// Inside: New window and the app's own actions (its desktop entry's jump
// list) in Open; Add to Table in Pin; Version and source in Info; Copy
// launcher in Edit. What the shell cannot do for this app is left out
// (decision 33); a category with nothing stays dimmed in its slot (rules
// 2.28, 2.30). Categories open on a click or a held release
// (tick-tock-pie-engine#39).
//
// C++ standard library only; the host fills AppTarget (from KService) and
// runs the actions.

#pragma once

#include "contextmenu.h"

#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// Action types of the app-icon pie's slices. args.app: the desktop file id
/// (without ".desktop"); app.action also has args.action, the jump list
/// action's name.
namespace appactions
{
inline constexpr const char *Open = "app.open";
inline constexpr const char *Action = "app.action"; ///< One of the app's own (jump list) actions.
inline constexpr const char *Favorite = "app.favorite"; ///< A flip slice.
inline constexpr const char *AddToTable = "app.add-to-table";
inline constexpr const char *Info = "app.info";
inline constexpr const char *VersionSource = "app.version-source";
inline constexpr const char *RemoveFromTable = "app.remove-from-table"; ///< A Table launcher's icon, not the app; pulled past the rim. args.app as the caller wrote it.
inline constexpr const char *Uninstall = "app.uninstall"; ///< Pulled past the rim.
inline constexpr const char *Edit = "app.edit";
inline constexpr const char *CopyLauncher = "app.copy-launcher";
inline constexpr const char *WidgetActions = "app.widget-actions"; ///< A Table launcher's widget pie; args.app as the caller wrote it.
}

/// One of the app's own actions, from its desktop entry's Actions.
struct AppAction {
    std::string name; ///< The action's key in the desktop entry ("new-window").
    std::string label;
    std::string icon;
};

/// What the host knows about the app the pie opens on.
struct AppTarget {
    std::string desktopId; ///< Without ".desktop".
    std::string name; ///< The hub.
    std::string description; ///< The hub's metadata (its generic name).
    std::string icon;
    std::vector<AppAction> actions; ///< Its jump list, in the entry's order.
    // What the shell can do for this app; what it cannot is left out.
    bool canFavorite = false; ///< A favorites store to pin to (Interface needs).
    bool favorite = false;
    bool canAddToTable = false; ///< The Table takes launchers (Interface needs).
    bool canInfo = true;
    bool canVersionSource = false; ///< A software center to show it (Discover).
    bool canUninstall = false; ///< ... and to remove it.
    bool canEdit = false; ///< A menu editor (KMenuEdit).
    bool canCopyLauncher = true;
    /// For a launcher on the Table: the app string the Table gave, or empty.
    /// More then holds "Widget actions", which opens the launcher's widget pie.
    std::string launcher;
    /// The Table can take that launcher off (its RemoveLauncher). Remove then
    /// leads with "Remove from Table". Means nothing without `launcher`.
    bool canRemoveFromTable = false;
    bool removeFromTableNow = true; ///< false: dimmed (widgets are locked).
};

/// The app-icon pie as six categories. The root is the hub.
Slice appIconPie(const AppTarget &target);

/// Shorthand: toMenuDocument(appIconPie(target)).
std::string appIconPieDocument(const AppTarget &target);

} // namespace ticktock::contextpies
