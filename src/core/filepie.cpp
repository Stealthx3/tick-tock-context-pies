// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "filepie.h"
#include "categoryparts.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <optional>

namespace ticktock::contextpies
{

using namespace detail;

namespace
{
constexpr std::size_t categoryCount = 8;

struct CategoryInfo {
    FileCategory category;
    const char *id;
    const char *label;
    const char *icon;
};

// PLACEHOLDER names and icons, clockwise from the top (docs/status.md).
constexpr std::array<CategoryInfo, categoryCount> categories{{
    {FileCategory::Open, "open", "Open", "tt-open"},
    {FileCategory::Share, "share", "Share", "tt-share"},
    {FileCategory::Organize, "organize", "Organize", "tt-moveto"},
    {FileCategory::Mark, "mark", "Mark", "tt-favorite"},
    {FileCategory::Remove, "remove", "Remove", "tt-delete"},
    {FileCategory::Info, "info", "Info", "tt-info"},
    {FileCategory::Edit, "edit", "Edit", "tt-copy"}, // rule 2.22: Edit takes its default verb's, the copy icon
    {FileCategory::More, "more", "More", "tt-more"},
}};

std::string joinUrls(const FileTarget &t)
{
    return t.urls;
}

Slice leaf(const std::string &id, const std::string &label, const std::string &icon, const char *type, const FileTarget &t, bool enabled)
{
    Slice s;
    s.id = id;
    s.label = label;
    s.icon = icon;
    s.actionType = type;
    s.actionArgs = {{"urls", joinUrls(t)}};
    s.enabled = enabled;
    // KDE's standard shortcuts for them, as a file manager's own menu brings.
    static const std::map<std::string, std::string> shortcuts{{"copy", "Ctrl+C"},  {"cut", "Ctrl+X"},           {"paste", "Ctrl+V"},
                                                              {"rename", "F2"},     {"trash", "Del"},            {"delete", "Shift+Del"},
                                                              {"duplicate", "Ctrl+D"}, {"properties", "Alt+Return"}};
    if (const auto it = shortcuts.find(id); it != shortcuts.end()) {
        s.shortcut = it->second;
    }
    return s;
}

Slice pulled(Slice s)
{
    s.control = "pull"; // rules 2.14, 2.29
    return s;
}

// Decision 33 (2026-12-01): Compress gathers the archiving actions that
// make an archive (Ark's Compress submenu), not Extract.
bool isCompressAction(const SourceItem &item)
{
    return hasWord(lower(item.label + " " + item.description), {"compress"});
}

// KIO's "Open With…", which asks for the app, wherever its name is the same
// as that of "Open with <app>" ("openwith"): a file dialog's, and the one for
// several files of different kinds. A trailing ellipsis is how every KDE app
// marks an entry that asks first.
bool isAppChooser(const SourceItem &item)
{
    const std::string name = lower(item.name);
    const std::string ellipsis = "\xe2\x80\xa6";
    const auto endsWith = [&](const std::string &tail) {
        return item.label.size() >= tail.size() && item.label.compare(item.label.size() - tail.size(), tail.size(), tail) == 0;
    };
    return name == "openwith_browse" || (name == "openwith" && item.app.empty() && (endsWith(ellipsis) || endsWith("...")));
}

// Decision 33: Favorite gathers Dolphin's Add to Places (until a favorites
// store exists) and anything that says favorite.
bool isFavoriteAction(const SourceItem &item)
{
    return lower(item.name) == "add_to_places" || hasWord(lower(item.label + " " + item.description), {"favorite", "favourite"});
}

// One of the groups of decision 33 (Share…, Compress, Favorite); with a single
// entry the slice is that entry.
std::optional<Slice> grouped(const char *id, const char *label, const char *icon, std::vector<Slice> targets, std::optional<double> direction)
{
    std::optional<Slice> g = group(id, label, icon, std::move(targets), direction);
    if (g && g->items.size() == 1) {
        Slice only = std::move(g->items.front());
        only.id = id;
        if (only.id != "favorite") {
            only.icon = g->icon; // what it is, not which app does it
        }
        return only;
    }
    return g;
}

// One thing in a category: the slice is that thing, in the category's place
// and with its id, so places and edited layouts stay. One of our own groups
// (Share…, Compress) or an app's submenu gives the slice its entries. With its
// own default the category keeps its glyph; another lone thing brings its own.
void becomeOnly(Slice &category, bool ownDefault)
{
    Slice only = std::move(category.items.front());
    const std::string ellipsis = "\xe2\x80\xa6";
    if (only.label != category.label + ellipsis) { // "Share…" in Share is Share
        category.label = only.label;
    }
    if (!ownDefault && !only.icon.empty()) {
        category.icon = only.icon;
        category.appId = only.appId;
    }
    category.description = only.description;
    category.enabled = only.enabled;
    category.actionType = only.actionType;
    category.actionArgs = std::move(only.actionArgs);
    category.control = only.control;
    category.checked = only.checked;
    category.shortcut = only.shortcut;
    category.items = std::move(only.items);
}

} // namespace

FileCategory categoryFor(const SourceItem &item)
{
    const std::string name = lower(item.name);
    if (name == "openwith" || name == "openwith_browse" || name == "openwith_submenu" || name == "show_target") {
        return FileCategory::Open;
    }
    if (name == "copy_location") {
        return FileCategory::Edit;
    }
    if (name == "add_to_places") {
        return FileCategory::Mark;
    }
    if (isWallpaperAction(item)) {
        return FileCategory::Organize;
    }
    const std::string text = lower(item.label + " " + item.description + " " + item.icon);
    // Destructive first, so "Delete permanently" never lands in Edit.
    if (hasWord(text, {"delete", "shred", "wipe", "trash", "remove"})) {
        return FileCategory::Remove;
    }
    if (item.icon == "ark" || hasWord(text, {"compress", "extract", "archive", "move to", "copy to"})) {
        return FileCategory::Organize;
    }
    if (hasWord(text, {"send", "share", "mail", "upload", "bluetooth", "kdeconnect", "device"})) {
        return FileCategory::Share;
    }
    if (hasWord(text, {"tag", "activit", "rating", "favorite", "favourite", "emblem"})) {
        return FileCategory::Mark;
    }
    if (hasWord(text, {"checksum", "hash", "propert", "info", "detail", "metadata"})) {
        return FileCategory::Info;
    }
    if (hasWord(text, {"rotate", "convert", "resize", "edit", "rename", "duplicate", "crop", "scale", "create new"})) {
        return FileCategory::Edit;
    }
    if (hasWord(text, {"open", "terminal", "launch"})) {
        return FileCategory::Open;
    }
    return FileCategory::More;
}

std::string builtinFor(const SourceItem &item)
{
    static const std::map<std::string, std::string> byName{
        {"openwith", "open"},
        {"open_in_new_window", "open-new-window"},
        {"moveto_submenu", "move-to"}, // KIO's moveTo_submenu, compared in lower case
        {"copyto_submenu", "copy-to"},
        {"movetotrash", "trash"},
        {"deletefile", "delete"},
        {"properties", "properties"},
        {"edit_copy", "copy"},
        {"edit_cut", "cut"},
        {"edit_paste", "paste"},
        {"renamefile", "rename"},
        {"duplicate", "duplicate"},
        // Gwenview's own (its view and browse menus; live walk LW-65).
        {"file_copy_to", "copy-to"},
        {"file_move_to", "move-to"},
        {"file_rename", "rename"},
        {"file_trash", "trash"},
        {"file_show_properties", "properties"},
    };
    const auto it = byName.find(lower(item.name));
    if (it != byName.end()) {
        return it->second;
    }
    if (!item.name.empty() || !item.children.empty()) {
        return {};
    }
    // Unnamed: Dolphin's remove action (Move to trash or Delete, as the
    // Shift key decides) and its Paste into folder.
    if (item.icon == "user-trash" || item.icon == "trash-empty") { // Dolphin 26
        return "trash";
    }
    if (item.icon == "edit-delete") {
        return "delete";
    }
    if (item.icon == "edit-paste") {
        return "paste";
    }
    return {};
}

bool isWallpaperAction(const SourceItem &item)
{
    return lower(item.label).find("wallpaper") != std::string::npos;
}

bool imageViewerApp(const std::vector<std::string> &mimeTypes)
{
    const auto images = std::count_if(mimeTypes.begin(), mimeTypes.end(), [](const std::string &m) {
        return m.rfind("image/", 0) == 0;
    });
    return images > 0 && std::size_t(images) * 2 > mimeTypes.size();
}

const char *zoomKeyFor(const FileTarget &target)
{
    return target.folder ? zoomkeys::Folder : target.image ? zoomkeys::Image : zoomkeys::File;
}

std::optional<FileTarget> fileItemMenu(const SourceMenu &menu)
{
    // A file manager's (Dolphin's: Copy) or a file dialog's (KDE's
    // KDirOperator: KIO's Open With, no Copy) item menu, with something that
    // changes the file.
    bool copy = false, change = false, folder = false;
    for (const auto &i : menu.items) {
        const std::string name = lower(i.name);
        copy = copy || name == "edit_copy" || name == "openwith";
        change = change || name == "renamefile" || name == "movetotrash" || name == "deletefile"
            // Gwenview: its image view's menu has Copy To and Move To, but no
            // Rename or Trash (live walk LW-65).
            || name == "file_rename" || name == "file_trash" || name == "file_move_to" || name == "file_copy_to";
        folder = folder || name == "open_in_new_tab" || name == "open_in_new_window" || name == "open_in_split_view"
            || (i.icon == "list-add" && !i.children.empty() && i.name.empty());
    }
    if (!copy || !change) {
        return std::nullopt;
    }
    FileTarget t;
    // The hub names the files when the app says which they are (rule 2.19),
    // with the window (Dolphin's: the folder) as its metadata line.
    const TargetName target = targetName(menu);
    t.title = target.title;
    t.description = target.description;
    t.folder = folder;
    // Plasma offers Set as Wallpaper only for images.
    t.image = !folder && std::any_of(menu.items.begin(), menu.items.end(), [](const SourceItem &i) {
        return isWallpaperAction(i);
    });
    t.appOnly = true;
    t.appActions = menu.items;
    t.appActionType = menu.actionType;
    t.appActionArgs = menu.actionArgs;
    return t;
}

Slice filePie(const FileTarget &t)
{
    // The app's own actions, by category, keyed as in docs/translation.md;
    // those that stand for a built-in slice fill it (builtinFor()).
    std::array<std::vector<Slice>, categoryCount> app;
    // Decision 33: what Share…, Compress and Favorite open.
    std::vector<Slice> shareTargets, compressTargets, favoriteTargets;
    std::map<std::string, Slice> own;
    std::optional<Slice> wallpaper;
    bool opensChooser = false; // the only way to open is "Open With…"
    {
        // A submenu that fits no category as a whole (KIO's generic
        // "Actions") has its items sorted one by one.
        std::vector<const SourceItem *> flat;
        const std::function<void(const std::vector<SourceItem> &)> collect = [&](const std::vector<SourceItem> &list) {
            for (const auto &i : list) {
                if (i.kind != SourceItem::Kind::Action || !showable(i)) {
                    continue;
                }
                if (!i.children.empty() && categoryFor(i) == FileCategory::More && builtinFor(i).empty()) {
                    collect(i.children);
                } else {
                    flat.push_back(&i);
                }
            }
        };
        collect(t.appActions);
        // Several files of different kinds: KIO offers "Open" (each with its
        // own app) or "Open with <app>" without a name, right before its
        // "Open With…". That one is Open; "Open With…" only asks for an app.
        const SourceItem *openEach = nullptr;
        for (std::size_t i = 1; i < flat.size(); ++i) {
            const SourceItem &before = *flat[i - 1];
            if (isAppChooser(*flat[i]) && before.name.empty() && before.children.empty() && builtinFor(before).empty()
                && (i == 1 || !before.app.empty() || categoryFor(before) == FileCategory::Open)) {
                openEach = &before;
                break;
            }
        }
        std::vector<std::pair<std::string, std::string>> names;
        for (const SourceItem *i : flat) {
            names.emplace_back(i->name, i->label);
        }
        const auto keys = actionKeys(names);
        for (std::size_t i = 0; i < flat.size(); ++i) {
            Slice s = appSlice(*flat[i], keys[i], t.appActionType, t.appActionArgs);
            std::string builtin = builtinFor(*flat[i]);
            if (builtin == "open" && (openEach || (!t.appOnly && isAppChooser(*flat[i])))) {
                builtin.clear(); // there is a real Open, KIO's or our own
            }
            if (flat[i] == openEach) {
                builtin = "open";
            }
            opensChooser = opensChooser || (builtin == "open" && isAppChooser(*flat[i]));
            if (!builtin.empty() && !own.count(builtin)) {
                s.id = builtin;
                own.emplace(builtin, std::move(s));
            } else if (!wallpaper && isWallpaperAction(*flat[i])) {
                wallpaper = std::move(s);
            } else {
                const FileCategory c = categoryFor(*flat[i]);
                if (c == FileCategory::Share) {
                    shareTargets.push_back(std::move(s));
                } else if (c == FileCategory::Organize && isCompressAction(*flat[i])) {
                    compressTargets.push_back(std::move(s));
                } else if (c == FileCategory::Mark && isFavoriteAction(*flat[i])) {
                    // Add to Places first: Favorite's default.
                    if (lower(flat[i]->name) == "add_to_places") {
                        favoriteTargets.insert(favoriteTargets.begin(), std::move(s));
                    } else {
                        favoriteTargets.push_back(std::move(s));
                    }
                } else {
                    app[std::size_t(c)].push_back(std::move(s));
                }
            }
        }
    }
    const auto take = [&](FileCategory c) {
        return std::move(app[std::size_t(c)]);
    };
    // A built-in slice: the app's own action where it has one, else ours,
    // or none when only the app's actions can run (appOnly).
    const auto builtin = [&](const std::string &id, const char *label, const char *icon, const char *type, bool enabled) -> std::optional<Slice> {
        const auto it = own.find(id);
        if (it != own.end()) {
            Slice s = std::move(it->second);
            own.erase(it);
            return s;
        }
        if (t.appOnly) {
            return std::nullopt;
        }
        return leaf(id, label, icon, type, t, enabled);
    };
    const auto add = [](std::vector<Slice> &to, std::optional<Slice> s) {
        if (s) {
            to.push_back(std::move(*s));
        }
    };

    const bool w = t.canWrite;
    std::array<std::vector<Slice>, categoryCount> items;
    std::array<std::optional<Slice>, categoryCount> defaults;

    // Open: Open (default), then the open-with apps and the app's other
    // opening actions. The preferred "Open with …" of KFileItemActions is the
    // same as Open, so Open runs it when it is there. Folders: Open in new
    // window, which is the default when the app has no plain Open.
    {
        std::vector<Slice> apps = take(FileCategory::Open);
        defaults[0] = builtin("open", "Open", "tt-open", fileactions::Open, true);
        if (defaults[0] && !opensChooser) { // the app's preferred app ("Open with …") is Open
            defaults[0]->label = "Open";
            defaults[0]->kind.clear(); // a verb now, not the app
        }
        if (t.folder) {
            std::optional<Slice> newWindow = builtin("open-new-window", "Open in new window", "tt-newwindow", fileactions::OpenInNewWindow, true);
            if (newWindow) {
                apps.insert(apps.begin(), std::move(*newWindow));
            }
        }
        items[0] = std::move(apps);
    }
    // Share: Share… (default), a child pie of the share targets the app and
    // the service menus offer (Purpose, KDE Connect, Bluetooth), or nothing.
    defaults[1] = grouped("share-targets", "Share\xe2\x80\xa6", "tt-share", std::move(shareTargets), slotAngle(1, categoryCount));
    // Organize: Move to… (default; on images Set as wallpaper, with Move
    // to… next), Copy to…, Compress, then archive actions.
    defaults[2] = builtin("move-to", "Move to\xe2\x80\xa6", "tt-moveto", fileactions::MoveTo, w);
    const bool wallpaperLeads = wallpaper.has_value();
    if (wallpaper) {
        add(items[2], std::move(defaults[2]));
        defaults[2] = std::move(wallpaper);
    }
    // Its own icon, not Copy's (audit F-13); PLACEHOLDER until the theme has
    // one, the slice shows its label.
    add(items[2], builtin("copy-to", "Copy to\xe2\x80\xa6", "tt-copyto", fileactions::CopyTo, true));
    add(items[2], grouped("compress", "Compress", "tt-archive", std::move(compressTargets), std::nullopt));
    for (auto &s : take(FileCategory::Organize)) {
        items[2].push_back(std::move(s));
    }
    // Mark: Favorite (default), a child pie with Add to Places as its own
    // default until a favorites store exists, then tags and activities.
    defaults[3] = grouped("favorite", "Favorite", "tt-favorite", std::move(favoriteTargets), slotAngle(3, categoryCount));
    items[3] = take(FileCategory::Mark);
    // Remove: Move to trash (default), Delete; all pulled past the rim.
    defaults[4] = builtin("trash", "Move to trash", "tt-delete", fileactions::Trash, w && t.canTrash);
    if (t.appOnly || t.showDelete || !t.canTrash) {
        add(items[4], builtin("delete", "Delete", "tt-delete", fileactions::Delete, w));
    } else {
        own.erase("delete"); // as Dolphin leaves it out
    }
    for (auto &s : take(FileCategory::Remove)) {
        items[4].push_back(std::move(s));
    }
    if (defaults[4]) {
        *defaults[4] = pulled(std::move(*defaults[4]));
    }
    for (auto &s : items[4]) {
        if (!s.actionType.empty() && s.items.empty()) {
            s.control = "pull";
        }
    }
    // Info: Properties (default), then checksums and the like.
    defaults[5] = builtin("properties", "Properties", "document-properties", fileactions::Properties, true);
    items[5] = take(FileCategory::Info);
    // Edit: Copy (default, on the left as rule 2.31 anchors it), Cut, Paste
    // (folders), Rename, Duplicate, then the app's editing actions.
    defaults[6] = builtin("copy", "Copy", "tt-copy", fileactions::Copy, true);
    add(items[6], builtin("cut", "Cut", "tt-cut", fileactions::Cut, w));
    if (t.folder || own.count("paste")) {
        add(items[6], builtin("paste", "Paste into", "tt-paste", fileactions::Paste, w && t.canPaste));
    }
    add(items[6], builtin("rename", "Rename", "tt-rename", fileactions::Rename, w));
    add(items[6], builtin("duplicate", "Duplicate", "edit-duplicate", fileactions::Duplicate, w));
    for (auto &s : take(FileCategory::Edit)) {
        items[6].push_back(std::move(s));
    }
    // More: what fits nowhere else, A to Z; no default of its own. A second
    // copy of a built-in (it should not happen) goes here too.
    std::vector<Slice> more = take(FileCategory::More);
    for (auto &[id, s] : own) {
        more.push_back(std::move(s));
    }
    std::stable_sort(more.begin(), more.end(), [](const Slice &a, const Slice &b) {
        return lower(a.label) < lower(b.label);
    });

    Slice root;
    root.id = t.folder ? "folder" : "file";
    // The engine wants every level named: an untitled target gets a
    // PLACEHOLDER name, as the translator's "Menu".
    root.label = t.title.empty() ? std::string(t.folder ? "Folder" : "File") : t.title;
    root.description = t.description;
    for (std::size_t c = 0; c < categoryCount; ++c) {
        Slice cat;
        cat.id = categories[c].id;
        cat.label = categories[c].label;
        cat.icon = categories[c].icon;
        // Rule 2.22: Organize wears its default's icon; on an image that is
        // Set as wallpaper, the Wallpaper glyph (atlas p. 74).
        if (categories[c].category == FileCategory::Organize && wallpaperLeads) {
            cat.icon = "tt-picture";
        }
        const double direction = slotAngle(c, categoryCount);
        const bool ownDefault = defaults[c].has_value();
        if (categories[c].category == FileCategory::More) {
            cat.items = std::move(more);
        } else if (defaults[c]) {
            cat.items = defaultToward(std::move(*defaults[c]), std::move(items[c]), direction);
        } else if (!items[c].empty()) {
            // No default of its own (the app lacks it): its first action is.
            Slice first = std::move(items[c].front());
            items[c].erase(items[c].begin());
            cat.items = defaultToward(std::move(first), std::move(items[c]), direction);
        }
        const bool any = std::any_of(cat.items.begin(), cat.items.end(), [](const Slice &s) {
            return s.enabled;
        });
        if (cat.items.empty()) {
            // An empty category stays in its slot, dimmed (rule 2.30); a
            // leaf with no action, as the menu model allows.
            cat.enabled = false;
        } else {
            cat.enabled = any;
            if (cat.items.size() == 1 && categories[c].category != FileCategory::More) {
                becomeOnly(cat, ownDefault);
            }
        }
        root.items.push_back(std::move(cat));
    }
    return root;
}

std::string filePieDocument(const FileTarget &target)
{
    return toMenuDocument(filePie(target));
}

} // namespace ticktock::contextpies
