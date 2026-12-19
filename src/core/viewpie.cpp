// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "viewpie.h"
#include "categoryparts.h"
#include "commonfirst.h"
#include "filepie.h"

#include <algorithm>
#include <array>

namespace ticktock::contextpies
{

using namespace detail;

namespace
{
enum Place { New, Open, Paste, Mark, SortBy, Info, View, More, Places };

struct PlaceInfo {
    const char *id;
    const char *label;
    const char *icon;
};

// Names for a place with several things in it, or none; one thing brings its
// own, the app's, in the app's language.
constexpr std::array<PlaceInfo, Places> places{{
    {"new", "New", "tt-new"},
    {"open", "Open", "tt-open"},
    {"paste", "Paste", "tt-paste"},
    {"mark", "Mark", "tt-favorite"},
    {"sort", "Sort by", "view-sort"},
    {"info", "Info", "tt-info"},
    {"view", "View", "view-list-icons"},
    {"more", "More", "tt-more"},
}};

/// Where an entry goes, by its action name first: the same in every language.
/// `own`: it is what the place is for, and comes first in it.
Place placeOf(const SourceItem &item, bool &own)
{
    const std::string n = lower(item.name);
    own = true;
    if (n == "new_menu" || n == "create_dir" || (n.empty() && item.icon == "list-add" && !item.children.empty())) {
        return New;
    }
    if (n == "edit_paste" || (n.empty() && item.icon == "edit-paste")) {
        return Paste;
    }
    if (n == "sort") {
        return SortBy;
    }
    if (n == "view_mode") {
        return View;
    }
    if (n == "properties") {
        return Info;
    }
    own = n == "openwith_submenu" || n == "openwith";
    switch (categoryFor(item)) {
    case FileCategory::Open:
        return Open;
    case FileCategory::Mark:
        return Mark;
    case FileCategory::Info:
        return Info;
    default:
        return More;
    }
}
} // namespace

bool isFolderViewMenu(const SourceMenu &menu)
{
    const auto has = [&](const char *name) {
        return std::any_of(menu.items.begin(), menu.items.end(), [&](const SourceItem &i) {
            return lower(i.name) == name;
        });
    };
    return has("sort") && has("view_mode");
}

Slice folderViewPie(const SourceMenu &menu)
{
    std::array<std::vector<Slice>, Places> in;
    std::array<bool, Places> led{};
    std::vector<Slice> every;
    for (const SourceItem &i : menu.items) {
        if (i.kind != SourceItem::Kind::Action || !i.visible || !showable(i)) {
            continue;
        }
        // As the translator makes it, with its radio groups (the view modes,
        // the sort orders) and what has to be pulled (Empty Trash).
        SourceMenu one;
        one.actionType = menu.actionType;
        one.actionArgs = menu.actionArgs;
        one.items = {i};
        std::vector<Slice> made = translate(one, {}).items;
        if (made.empty()) {
            continue;
        }
        Slice s = std::move(made.front());
        const std::string id = s.id;
        const auto taken = [&] {
            return std::any_of(every.begin(), every.end(), [&](const Slice &e) {
                return e.id == s.id;
            });
        };
        for (int n = 2; taken(); ++n) {
            s.id = id + '-' + std::to_string(n); // two entries of one name
        }
        every.push_back(s);
        bool own = false;
        const Place place = placeOf(i, own);
        if (place == More) {
            continue; // in More with all the others
        }
        if (own && !led[place]) {
            led[place] = true;
            in[place].insert(in[place].begin(), std::move(s));
        } else {
            in[place].push_back(std::move(s));
        }
    }
    std::stable_sort(every.begin(), every.end(), [](const Slice &a, const Slice &b) {
        return lower(a.label) < lower(b.label);
    });

    Slice root;
    root.id = "folder-view";
    const TargetName target = targetName(menu);
    root.label = target.title.empty() ? std::string("Folder") : target.title; // PLACEHOLDER name, as the folder pie's
    root.description = target.description;
    for (std::size_t p = 0; p < Places; ++p) {
        Slice s;
        s.id = places[p].id;
        s.label = places[p].label;
        s.icon = places[p].icon;
        if (p == More) {
            if (every.size() > 8) { // a reel, where nothing can be pulled
                std::transform(every.begin(), every.end(), every.begin(), forReel);
            }
            s.items = std::move(every);
        } else if (!in[p].empty()) {
            Slice first = std::move(in[p].front());
            in[p].erase(in[p].begin());
            s.items = defaultToward(std::move(first), std::move(in[p]), slotAngle(p, Places));
        }
        s.enabled = std::any_of(s.items.begin(), s.items.end(), [](const Slice &i) {
            return i.enabled;
        });
        if (s.items.size() == 1 && p != More) {
            becomeOnly(s, led[p]);
        }
        root.items.push_back(std::move(s));
    }
    return root;
}

} // namespace ticktock::contextpies
