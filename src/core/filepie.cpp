// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "filepie.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <functional>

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

/// Puts the slice `first` at the slot nearest `direction` and the others in
/// order clockwise in the rest, so a straight stroke through the category
/// reaches its default action.
std::vector<Slice> defaultToward(Slice first, std::vector<Slice> rest, double direction)
{
    std::vector<Slice> all;
    all.push_back(std::move(first));
    for (auto &r : rest) {
        all.push_back(std::move(r));
    }
    const std::size_t n = all.size();
    if (n > 8 || n < 2) {
        return all; // a reel is A to Z (rule 2.21); one item has no direction
    }
    std::size_t best = 0;
    double bestGap = 361;
    for (std::size_t s = 0; s < n; ++s) {
        const double d = std::fmod(std::fabs(slotAngle(s, n) - direction), 360.0);
        const double gap = std::min(d, 360.0 - d);
        if (gap < bestGap - 1e-9) {
            bestGap = gap;
            best = s;
        }
    }
    std::vector<Slice> out(n);
    out[best] = std::move(all[0]);
    std::size_t next = 0;
    for (std::size_t i = 1; i < n; ++i) {
        if (next == best) {
            ++next;
        }
        out[next++] = std::move(all[i]);
    }
    return out;
}
} // namespace

FileCategory categoryFor(const SourceItem &item)
{
    const std::string name = lower(item.name);
    if (name == "openwith" || name == "openwith_browse" || name == "openwith_submenu") {
        return FileCategory::Open;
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
    if (hasWord(text, {"rotate", "convert", "resize", "edit", "rename", "duplicate", "crop", "scale"})) {
        return FileCategory::Edit;
    }
    if (hasWord(text, {"open", "terminal", "launch"})) {
        return FileCategory::Open;
    }
    return FileCategory::More;
}

Slice filePie(const FileTarget &t)
{
    // The app's own actions, by category, keyed as in docs/translation.md.
    std::array<std::vector<Slice>, categoryCount> app;
    {
        // A submenu that fits no category as a whole (KIO's generic
        // "Actions") has its items sorted one by one.
        std::vector<const SourceItem *> flat;
        const std::function<void(const std::vector<SourceItem> &)> collect = [&](const std::vector<SourceItem> &list) {
            for (const auto &i : list) {
                if (i.kind != SourceItem::Kind::Action) {
                    continue;
                }
                if (!i.children.empty() && categoryFor(i) == FileCategory::More) {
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
            app[std::size_t(categoryFor(*flat[i]))].push_back(appSlice(*flat[i], keys[i], t));
        }
    }
    const auto take = [&](FileCategory c) {
        return std::move(app[std::size_t(c)]);
    };

    const bool w = t.canWrite;
    std::array<std::vector<Slice>, categoryCount> items;
    std::array<Slice, categoryCount> defaults;

    // Open: Open (default), then the open-with apps and the app's other
    // opening actions. The preferred "Open with …" of KFileItemActions is the
    // same as Open, so Open runs it when it is there.
    {
        std::vector<Slice> apps = take(FileCategory::Open);
        defaults[0] = leaf("open", "Open", "document-open", fileactions::Open, t, true);
        if (!apps.empty() && apps.front().id == "action:openwith") {
            Slice preferred = std::move(apps.front());
            apps.erase(apps.begin());
            preferred.id = "open";
            preferred.label = "Open";
            defaults[0] = std::move(preferred);
        }
        if (t.folder) {
            apps.insert(apps.begin(), leaf("open-new-window", "Open in new window", "window-new", fileactions::OpenInNewWindow, t, true));
        }
        items[0] = std::move(apps);
    }
    // Share: Share… (default), then the app's sending actions.
    defaults[1] = leaf("share-targets", "Share\xe2\x80\xa6", "document-share", fileactions::Share, t, true);
    items[1] = take(FileCategory::Share);
    // Organize: Move to… (default), Copy to…, Compress, then archive actions.
    defaults[2] = leaf("move-to", "Move to\xe2\x80\xa6", "folder-move", fileactions::MoveTo, t, w);
    items[2] = {leaf("copy-to", "Copy to\xe2\x80\xa6", "edit-copy", fileactions::CopyTo, t, true),
                leaf("compress", "Compress", "archive-insert", fileactions::Compress, t, true)};
    for (auto &s : take(FileCategory::Organize)) {
        items[2].push_back(std::move(s));
    }
    // Mark: Favorite (default, a flip slice), then tags and activities.
    defaults[3] = leaf("favorite", "Favorite", "starred-symbolic", fileactions::Favorite, t, true);
    defaults[3].control = "flip";
    defaults[3].checked = t.favorite;
    items[3] = take(FileCategory::Mark);
    // Remove: Move to trash (default), Delete; both pulled past the rim.
    defaults[4] = pulled(leaf("trash", "Move to trash", "user-trash", fileactions::Trash, t, w && t.canTrash));
    items[4] = {pulled(leaf("delete", "Delete", "edit-delete", fileactions::Delete, t, w))};
    for (auto &s : take(FileCategory::Remove)) {
        if (!s.actionType.empty() && s.items.empty()) {
            s.control = "pull";
        }
        items[4].push_back(std::move(s));
    }
    // Info: Properties (default), then checksums and the like.
    defaults[5] = leaf("properties", "Properties", "document-properties", fileactions::Properties, t, true);
    items[5] = take(FileCategory::Info);
    // Edit: Copy (default, on the left as rule 2.31 anchors it), Cut, Paste
    // (folders), Rename, Duplicate, then the app's editing actions.
    defaults[6] = leaf("copy", "Copy", "edit-copy", fileactions::Copy, t, true);
    items[6] = {leaf("cut", "Cut", "edit-cut", fileactions::Cut, t, w)};
    if (t.folder) {
        items[6].push_back(leaf("paste", "Paste into", "edit-paste", fileactions::Paste, t, w && t.canPaste));
    }
    items[6].push_back(leaf("rename", "Rename", "edit-rename", fileactions::Rename, t, w));
    items[6].push_back(leaf("duplicate", "Duplicate", "edit-duplicate", fileactions::Duplicate, t, w));
    for (auto &s : take(FileCategory::Edit)) {
        items[6].push_back(std::move(s));
    }
    // More: what fits nowhere else; no default of its own.
    std::vector<Slice> more = take(FileCategory::More);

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
        } else {
            cat.items = defaultToward(std::move(defaults[c]), std::move(items[c]), direction);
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
