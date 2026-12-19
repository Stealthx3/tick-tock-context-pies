// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The file and folder pies as categories (maintainer decision, 2026-11-30:
// "replace single-action slices with sub-menu categorized slices wherever
// possible"; docs/decisions.md 3). PLACEHOLDER layout, an interpretation
// proposed for the artbook (it changes atlas pp. 65 and 66); see
// docs/status.md, "Categories".
//
// Eight category slices in fixed places, clockwise from the top: Open, Share,
// Organize, Mark, Remove, Info, Edit, More. The default category (Open) is at
// the top, destructive (Remove) at the bottom, Edit (which holds Copy) on the
// left (rule 2.31). Inside a category, its default action sits in the same
// direction as the category slice, so once the category opens (a click or
// a release on it: movement alone activates nothing, tick-tock-pie-engine
// #39) the default is one aim straight on and one more click or release
// away. What a target
// cannot do stays dimmed in its place (rules 2.28, 2.30); a category with
// nothing it can do is dimmed as a whole. The app's own actions
// (KFileItemActions: Open with… and service menus) go into the category they
// belong to (categoryFor()); what fits none goes into More, A to Z (past
// eight the engine makes it a reel, rule 2.21). A category with one thing in
// it is that thing (the maintainer, 2026-12-18): Info runs Properties, Remove
// is the Trash, to be pulled, Share opens its targets. Its place stays, and
// with a second thing in it, it opens again. On images, Plasma's Set as
// Wallpaper is Organize's default.
//
// Share…, Compress and Favorite (decision 33 of 2026-12-01) are each one
// slice that opens a child pie of what the app and the service menus offer:
// the share targets (Purpose, KDE Connect, Bluetooth), Ark's Compress entries,
// and Dolphin's Add to Places (Favorite's default until a favorites store
// exists). Each is left out when nothing offers it.
//
// A file manager's own item menu (Dolphin's, over the Qt bridge) opens as
// this pie too (fileItemMenu(), maintainer decision 2026-11-30): its Copy,
// Rename, Move to trash and the like fill the built-in slices, and run in the
// app.
//
// C++ standard library only; the host fills FileTarget and runs the actions.

#pragma once

#include "contextmenu.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// Action types of the built-in file actions. args.urls: the targets, one
/// URL per line. The app's own actions keep their source's action type.
namespace fileactions
{
inline constexpr const char *Open = "file.open";
inline constexpr const char *OpenInNewWindow = "file.open-new-window"; ///< Folders.
inline constexpr const char *MoveTo = "file.move-to";
inline constexpr const char *CopyTo = "file.copy-to";
inline constexpr const char *Trash = "file.trash"; ///< Pulled past the rim.
inline constexpr const char *Delete = "file.delete"; ///< Pulled past the rim.
inline constexpr const char *Properties = "file.properties";
inline constexpr const char *Copy = "file.copy";
inline constexpr const char *Cut = "file.cut";
inline constexpr const char *Paste = "file.paste"; ///< Folders: paste into it.
inline constexpr const char *Rename = "file.rename";
inline constexpr const char *Duplicate = "file.duplicate";
}

/// The eight categories, in their places clockwise from the top.
enum class FileCategory {
    Open,
    Share,
    Organize,
    Mark,
    Remove,
    Info,
    Edit,
    More,
};

/// What the host knows about the files the pie opens on.
struct FileTarget {
    std::string title; ///< The hub: the name, or "N items".
    std::string description; ///< The hub's metadata: type and size, or item count.
    std::string urls; ///< The targets, one URL per line (args.urls).
    bool folder = false; ///< One folder (the folder pie, atlas p. 66).
    bool image = false; ///< An image (the image pie: Set as wallpaper leads Organize).
    bool canWrite = true; ///< Rename, Cut, Move to…, Remove.
    bool canTrash = true; ///< The trash is there for these files.
    /// Delete, for good, beside Move to trash: only where KDE's own setting
    /// asks for it (kdeglobals [KDE] ShowDeleteCommand, as Dolphin), or where
    /// there is no trash. An app's own menu (appOnly) brings its own.
    bool showDelete = false;
    bool canPaste = false; ///< Folders: the clipboard has something to paste.
    /// The app's own actions, already read (qmenuSource of KFileItemActions'
    /// menu): Open with… and the service menus, sorted into categories by
    /// categoryFor(). The first open-with app is the preferred one.
    std::vector<SourceItem> appActions;
    std::string appActionType; ///< Their action type (e.g. "qmenu.trigger").
    std::map<std::string, std::string> appActionArgs; ///< Given to every app action, with "action" and "ref" added.
    /// The whole menu is the app's own (a file manager's item menu over the
    /// Qt bridge, fileItemMenu()): the built-in slices are the app's own
    /// actions where it has them (builtinFor()), and a built-in it does not
    /// have is left out, since the host cannot run it without the files.
    bool appOnly = false;
};

/// The pie engine's remembered-zoom keys of this project's pies
/// (tick-tock-pie-engine docs/zoom.md): each pie keeps its own size, an
/// accessibility setting. Root ids are not stable keys, so every summon
/// passes one of these.
namespace zoomkeys
{
inline constexpr const char *File = "file";
inline constexpr const char *Folder = "folder";
inline constexpr const char *Image = "image";
inline constexpr const char *Context = "context"; ///< The dynamic pie, and any menu read from an app.
inline constexpr const char *Window = "window"; ///< The window pie from a title bar.
inline constexpr const char *Text = "text"; ///< The text-selection pie (textpie.h).
inline constexpr const char *Link = "link"; ///< The link pie (linkpie.h).
inline constexpr const char *App = "app"; ///< The app-icon pie (appiconpie.h).
inline constexpr const char *Game = "game"; ///< The game-tile pie (gamepie.h).
}

/// The zoom key of the file pie for `target`: folder, image or file.
const char *zoomKeyFor(const FileTarget &target);

/// The built-in slice one of the app's own actions stands for, by its name
/// (KStandardAction's and Dolphin's action names, KIO's Copy To and Move To
/// menus), else its icon; "" when none. The ids are filePie()'s: "open",
/// "open-new-window", "move-to", "copy-to", "trash", "delete", "properties",
/// "copy", "cut", "paste", "rename", "duplicate".
std::string builtinFor(const SourceItem &item);

/// Plasma's "Set as Wallpaper" (offered for images): on images it is the
/// Organize category's default (maintainer decision 2026-11-30).
bool isWallpaperAction(const SourceItem &item);

/// An app that opens images above all: more than half of the MIME types its
/// desktop entry lists are image/* (Gwenview, an image viewer). A file menu
/// from such an app is about an image: the image variant of the file pie.
bool imageViewerApp(const std::vector<std::string> &mimeTypes);

/// A file manager's context menu on files or a folder, read from the app (the
/// Qt bridge exports Dolphin's), or a file dialog's (KDE's KDirOperator): it
/// has Copy, or KIO's Open With (a file dialog's has no Copy), and one of
/// Rename, Move to trash and Delete (or Gwenview's Rename, Trash, Move To or
/// Copy To). Then the file pie opens in its place
/// (maintainer decision 2026-11-30), with appOnly set and the menu's items as the app's actions;
/// `folder` when it has Dolphin's folder actions (Open in new tab or window,
/// Create New). Empty when the menu is anything else: the dynamic pie stays.
std::optional<FileTarget> fileItemMenu(const SourceMenu &menu);

/// Which category one of the app's own actions belongs to: by its name (KIO's
/// "openwith", "openwith_browse", "openwith_submenu"), then its submenu or
/// label words and icon (Compress and Extract to Organize, Send and Share to
/// Share, Tags and Activities to Mark, Delete and Shred to Remove, Checksum
/// and Properties to Info, Rotate and Convert to Edit). PLACEHOLDER: English
/// words for service menus that carry nothing better.
FileCategory categoryFor(const SourceItem &item);

/// The file pie (or folder pie) as eight categories. The root is the hub.
Slice filePie(const FileTarget &target);

/// Shorthand: toMenuDocument(filePie(target)).
std::string filePieDocument(const FileTarget &target);

} // namespace ticktock::contextpies
