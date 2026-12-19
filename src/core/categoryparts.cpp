// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "categoryparts.h"
#include "commonfirst.h"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace ticktock::contextpies::detail
{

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

std::string hubText(const std::string &text)
{
    std::string line;
    for (const char ch : text) {
        line += (ch == '\n' || ch == '\r' || ch == '\t') ? ' ' : ch;
    }
    constexpr std::size_t maxChars = 40;
    std::size_t chars = 0, cut = line.size();
    for (std::size_t i = 0; i < line.size(); ++i) {
        if ((static_cast<unsigned char>(line[i]) & 0xC0) != 0x80) {
            if (chars == maxChars) {
                cut = i;
                break;
            }
            ++chars;
        }
    }
    return cut < line.size() ? line.substr(0, cut) + "\xe2\x80\xa6" : line;
}


bool showable(const SourceItem &item)
{
    return !hiddenWindowMenu(item) && (!item.children.empty() || item.label.find_first_not_of(" \t\n") != std::string::npos);
}

/// The app's own action as a slice, with an id from its name or label
/// (docs/translation.md) and the source's action.
Slice appSlice(const SourceItem &item, const std::string &key, const std::string &actionType, const std::map<std::string, std::string> &actionArgs)
{
    Slice s;
    s.id = "action:" + slug(key);
    s.label = item.label.empty() ? key : item.label;
    s.icon = artbookIcon(item); // the artbook's glyph for a verb it draws
    s.appId = item.app;
    s.shortcut = item.shortcut;
    s.enabled = item.enabled && item.visible;
    if (!item.children.empty()) {
        std::vector<std::pair<std::string, std::string>> names;
        for (const auto &c : item.children) {
            names.emplace_back(c.name, c.label);
        }
        const auto keys = actionKeys(names);
        for (std::size_t i = 0; i < item.children.size(); ++i) {
            if (item.children[i].kind == SourceItem::Kind::Action) {
                s.items.push_back(appSlice(item.children[i], keys[i], actionType, actionArgs));
            }
        }
        if (s.items.empty()) {
            s.enabled = false;
        }
        return s;
    }
    s.actionType = actionType;
    s.actionArgs = actionArgs;
    s.actionArgs["action"] = key;
    // KIO's "Open with" entries are apps; "Open With…" itself is not.
    const std::string ellipsis = "\xe2\x80\xa6";
    if (item.name == "openwith" && (s.label.size() < ellipsis.size() || s.label.compare(s.label.size() - ellipsis.size(), ellipsis.size(), ellipsis) != 0)) {
        s.kind = "app";
    }
    if (!item.ref.empty()) {
        s.actionArgs["ref"] = item.ref;
    }
    if (item.toggle != Toggle::None) {
        s.control = "flip";
        s.checked = item.checked;
    }
    return s;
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
    if (std::string_view(id) == "share-targets") {
        // Purpose gives an upload (Pastebin, Imgur) the Paste icon. Nothing
        // here pastes: it is an upload.
        for (auto &t : flat) {
            if (t.icon == "tt-paste") {
                t.icon = "tt-upload";
            }
        }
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

void fillMore(Slice &root)
{
    const auto more = std::find_if(root.items.begin(), root.items.end(), [](const Slice &s) {
        return s.id == "more";
    });
    if (more == root.items.end()) {
        return;
    }
    std::vector<Slice> every = std::move(more->items);
    for (const Slice &category : root.items) {
        if (category.id != "more") {
            every.insert(every.end(), category.items.begin(), category.items.end());
        }
    }
    std::stable_sort(every.begin(), every.end(), [](const Slice &a, const Slice &b) {
        return lower(a.label) < lower(b.label);
    });
    // Ids are unique within a level (the menu format); two categories may
    // each have had one of the same name.
    for (std::size_t i = 0; i < every.size(); ++i) {
        const std::string id = every[i].id;
        const auto before = [&] {
            return std::any_of(every.begin(), every.begin() + std::ptrdiff_t(i), [&](const Slice &s) {
                return s.id == every[i].id;
            });
        };
        for (int n = 2; before(); ++n) {
            every[i].id = id + '-' + std::to_string(n);
        }
    }
    if (every.size() > 8) {
        // A reel: what has to be pulled opens a pie of its own there.
        std::transform(every.begin(), every.end(), every.begin(), forReel);
    }
    more->items = std::move(every);
    more->enabled = std::any_of(more->items.begin(), more->items.end(), [](const Slice &s) {
        return s.enabled;
    });
}

} // namespace ticktock::contextpies::detail
