// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "filepie.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>
#include <map>
#include <optional>

namespace ticktock::contextpies
{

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
    {FileCategory::Open, "open", "Open", "document-open"},
    {FileCategory::Share, "share", "Share", "document-share"},
    {FileCategory::Organize, "organize", "Organize", "folder-move"},
    {FileCategory::Mark, "mark", "Mark", "tag"},
    {FileCategory::Remove, "remove", "Remove", "edit-delete"},
    {FileCategory::Info, "info", "Info", "documentinfo"},
    {FileCategory::Edit, "edit", "Edit", "edit-copy"},
    {FileCategory::More, "more", "More", "view-more-symbolic"},
}};

std::string lower(std::string s)
{
    for (auto &c : s) {
        c = char(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

bool hasWord(const std::string &text, std::initializer_list<const char *> words)
{
    for (const char *w : words) {
        if (text.find(w) != std::string::npos) {
            return true;
        }
    }
    return false;
}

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
    return s;
}

Slice pulled(Slice s)
{
    s.control = "pull"; // rules 2.14, 2.29
    return s;
}

/// The app's own action as a slice, with an id from its name or label
/// (docs/translation.md) and the source's action.
Slice appSlice(const SourceItem &item, const std::string &key, const FileTarget &t)
{
    Slice s;
    s.id = "action:" + slug(key);
    s.label = item.label.empty() ? key : item.label;
    s.icon = item.icon;
    s.enabled = item.enabled && item.visible;
    if (!item.children.empty()) {
        std::vector<std::pair<std::string, std::string>> names;
        for (const auto &c : item.children) {
            names.emplace_back(c.name, c.label);
        }
        const auto keys = actionKeys(names);
        for (std::size_t i = 0; i < item.children.size(); ++i) {
            if (item.children[i].kind == SourceItem::Kind::Action) {
                s.items.push_back(appSlice(item.children[i], keys[i], t));
            }
        }
        if (s.items.empty()) {
            s.enabled = false;
        }
        return s;
    }
    s.actionType = t.appActionType;
    s.actionArgs = t.appActionArgs;
    s.actionArgs["action"] = key;
    if (!item.ref.empty()) {
        s.actionArgs["ref"] = item.ref;
    }
    if (item.toggle != Toggle::None) {
        s.control = "flip";
        s.checked = item.checked;
    }
    return s;
}

// Decision 33 (2026-12-01): Compress gathers the archiving actions that
// make an archive (Ark's Compress submenu), not Extract.
bool isCompressAction(const SourceItem &item)
{
    return hasWord(lower(item.label + " " + item.description), {"compress"});
}

// Decision 33: Favorite gathers Dolphin's Add to Places (until a favorites
// store exists) and anything that says favorite.
bool isFavoriteAction(const SourceItem &item)
{
    return lower(item.name) == "add_to_places" || hasWord(lower(item.label + " " + item.description), {"favorite", "favourite"});
}

// One slice that opens a child pie of `targets` (decision 33: Share…,
// Compress, Favorite), or none when nothing offers one. A submenu among them
// gives its own items, so Purpose's or Ark's submenu does not nest again.
// The first target is the child pie's default, in the slot nearest
// `direction` when the group itself is its category's default.
std::optional<Slice> group(const char *id, const char *label, const char *icon, std::vector<Slice> targets, std::optional<double> direction)
{
    std::vector<Slice> flat;
    for (auto &t : targets) {
        if (t.actionType.empty() && !t.items.empty()) {
            for (auto &c : t.items) {
                flat.push_back(std::move(c));
            }
        } else {
            flat.push_back(std::move(t));
        }
    }
    if (flat.empty()) {
        return std::nullopt;
    }
    Slice g;
    g.id = id;
    g.label = label;
    g.icon = icon;
    g.enabled = std::any_of(flat.begin(), flat.end(), [](const Slice &s) {
        return s.enabled;
    });
    if (direction) {
        Slice first = std::move(flat.front());
        flat.erase(flat.begin());
        g.items = defaultToward(std::move(first), std::move(flat), *direction);
    } else {
        g.items = std::move(flat);
    }
    return g;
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
    if (item.icon == "user-trash") {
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

const char *zoomKeyFor(const FileTarget &target)
{
    return target.folder ? zoomkeys::Folder : target.image ? zoomkeys::Image : zoomkeys::File;
}

std::optional<FileTarget> fileItemMenu(const SourceMenu &menu)
{
    bool copy = false, change = false, folder = false;
    for (const auto &i : menu.items) {
        const std::string name = lower(i.name);
        copy = copy || name == "edit_copy";
        change = change || name == "renamefile" || name == "movetotrash" || name == "deletefile";
        folder = folder || name == "open_in_new_tab" || name == "open_in_new_window" || name == "open_in_split_view"
            || (i.icon == "list-add" && !i.children.empty() && i.name.empty());
    }
    if (!copy || !change) {
        return std::nullopt;
    }
    FileTarget t;
    // The hub names the files when the app says which they are (rule 2.19),
    // with the window (Dolphin's: the folder) as its metadata line.
    // PLACEHOLDER wording for several: "N items".
    const std::size_t count = std::max(menu.selectionCount, menu.selection.size());
    if (count == 1 && !menu.selection.empty()) {
        t.title = menu.selection.front();
        t.description = menu.title;
    } else if (count > 1) {
        t.title = std::to_string(count) + " items";
        t.description = menu.title;
    } else {
        t.title = menu.title;
        t.description = menu.description;
    }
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
    {
        // A submenu that fits no category as a whole (KIO's generic
        // "Actions") has its items sorted one by one.
        std::vector<const SourceItem *> flat;
        const std::function<void(const std::vector<SourceItem> &)> collect = [&](const std::vector<SourceItem> &list) {
            for (const auto &i : list) {
                if (i.kind != SourceItem::Kind::Action) {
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
        std::vector<std::pair<std::string, std::string>> names;
        for (const SourceItem *i : flat) {
            names.emplace_back(i->name, i->label);
        }
        const auto keys = actionKeys(names);
        for (std::size_t i = 0; i < flat.size(); ++i) {
            Slice s = appSlice(*flat[i], keys[i], t);
            const std::string builtin = builtinFor(*flat[i]);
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
        defaults[0] = builtin("open", "Open", "document-open", fileactions::Open, true);
        if (defaults[0]) { // the app's preferred app ("Open with …") is Open
            defaults[0]->label = "Open";
        }
        if (t.folder) {
            std::optional<Slice> newWindow = builtin("open-new-window", "Open in new window", "window-new", fileactions::OpenInNewWindow, true);
            if (newWindow) {
                apps.insert(apps.begin(), std::move(*newWindow));
            }
        }
        items[0] = std::move(apps);
    }
    // Share: Share… (default), a child pie of the share targets the app and
    // the service menus offer (Purpose, KDE Connect, Bluetooth), or nothing.
    defaults[1] = group("share-targets", "Share\xe2\x80\xa6", "document-share", std::move(shareTargets), slotAngle(1, categoryCount));
    // Organize: Move to… (default; on images Set as wallpaper, with Move
    // to… next), Copy to…, Compress, then archive actions.
    defaults[2] = builtin("move-to", "Move to\xe2\x80\xa6", "folder-move", fileactions::MoveTo, w);
    if (wallpaper) {
        add(items[2], std::move(defaults[2]));
        defaults[2] = std::move(wallpaper);
    }
    add(items[2], builtin("copy-to", "Copy to\xe2\x80\xa6", "edit-copy", fileactions::CopyTo, true));
    add(items[2], group("compress", "Compress", "archive-insert", std::move(compressTargets), std::nullopt));
    for (auto &s : take(FileCategory::Organize)) {
        items[2].push_back(std::move(s));
    }
    // Mark: Favorite (default), a child pie with Add to Places as its own
    // default until a favorites store exists, then tags and activities.
    defaults[3] = group("favorite", "Favorite", "starred-symbolic", std::move(favoriteTargets), slotAngle(3, categoryCount));
    items[3] = take(FileCategory::Mark);
    // Remove: Move to trash (default), Delete; all pulled past the rim.
    defaults[4] = builtin("trash", "Move to trash", "user-trash", fileactions::Trash, w && t.canTrash);
    add(items[4], builtin("delete", "Delete", "edit-delete", fileactions::Delete, w));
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
    defaults[6] = builtin("copy", "Copy", "edit-copy", fileactions::Copy, true);
    add(items[6], builtin("cut", "Cut", "edit-cut", fileactions::Cut, w));
    if (t.folder || own.count("paste")) {
        add(items[6], builtin("paste", "Paste into", "edit-paste", fileactions::Paste, w && t.canPaste));
    }
    add(items[6], builtin("rename", "Rename", "edit-rename", fileactions::Rename, w));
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
    root.label = t.title;
    root.description = t.description;
    for (std::size_t c = 0; c < categoryCount; ++c) {
        Slice cat;
        cat.id = categories[c].id;
        cat.label = categories[c].label;
        cat.icon = categories[c].icon;
        const double direction = slotAngle(c, categoryCount);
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
