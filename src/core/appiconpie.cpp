// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "appiconpie.h"
#include "categoryparts.h"

#include <algorithm>
#include <array>
#include <optional>

namespace ticktock::contextpies
{

namespace
{
constexpr std::size_t categoryCount = 6;

struct CategoryInfo {
    const char *id;
    const char *label;
    const char *icon;
};

// PLACEHOLDER names and icons, clockwise from the top (docs/status.md).
constexpr std::array<CategoryInfo, categoryCount> categories{{
    {"open", "Open", "tt-open"},
    {"pin", "Pin", "tt-pin"},
    {"info", "Info", "tt-info"},
    {"remove", "Remove", "tt-delete"},
    {"edit", "Edit", "tt-copy"},
    {"more", "More", "tt-more"},
}};

Slice leaf(const std::string &id, const std::string &label, const std::string &icon, const char *type, const AppTarget &t)
{
    Slice s;
    s.id = id;
    s.label = label;
    s.icon = icon;
    s.actionType = type;
    s.actionArgs = {{"app", t.desktopId}};
    return s;
}
} // namespace

Slice appIconPie(const AppTarget &t)
{
    std::array<std::vector<Slice>, categoryCount> items;
    // Open: Open, then the app's own actions (New window among them, where
    // its entry has one), in the entry's order.
    // Open starts the app itself: it shows the app's icon, the theme's where
    // it has one (appId). The jump list's actions keep their own.
    Slice open = leaf("open", "Open", t.icon.empty() ? "system-run" : t.icon, appactions::Open, t);
    open.appId = t.desktopId;
    items[0].push_back(std::move(open));
    for (const AppAction &a : t.actions) {
        Slice s = leaf("action:" + slug(a.name), a.label.empty() ? a.name : a.label, a.icon, appactions::Action, t);
        s.actionArgs["action"] = a.name;
        items[0].push_back(std::move(s));
    }
    // Pin: Add to Favorites (a flip slice), Add to Table; their glyphs and
    // Widget actions' are the icon set's (artbook edition 5.17, p. 18).
    if (t.canFavorite) {
        Slice fav = leaf("favorite", "Add to Favorites", "tt-addfavorite", appactions::Favorite, t);
        fav.control = "flip";
        fav.checked = t.favorite;
        items[1].push_back(std::move(fav));
    }
    if (t.canAddToTable) {
        items[1].push_back(leaf("add-to-table", "Add to Table", "tt-addtable", appactions::AddToTable, t));
    }
    // Info: Info, Version and source.
    if (t.canInfo) {
        items[2].push_back(leaf("info", "Info", "tt-info", appactions::Info, t));
    }
    if (t.canVersionSource) {
        items[2].push_back(leaf("version-source", "Version and source", "plasmadiscover", appactions::VersionSource, t));
    }
    // Remove: a Table launcher's Remove from Table, which leaves the app
    // installed, then Uninstall…. Both are pulled past the rim (rules 2.14,
    // 2.29; the maintainer, 2026-12-31). Two slices face each other, so a pull
    // straight on through Remove is Remove from Table's, never Uninstall's.
    if (!t.launcher.empty() && t.canRemoveFromTable) {
        Slice r = leaf("remove-from-table", "Remove from Table", "tt-delete", appactions::RemoveFromTable, t); // PLACEHOLDER label
        r.actionArgs["app"] = t.launcher;
        r.control = "pull";
        r.enabled = t.removeFromTableNow;
        items[3].push_back(std::move(r));
    }
    if (t.canUninstall) {
        Slice u = leaf("uninstall", "Uninstall\xe2\x80\xa6", "tt-uninstall", appactions::Uninstall, t);
        u.control = "pull";
        items[3].push_back(std::move(u));
    }
    // Edit: Edit application…, Copy launcher.
    if (t.canEdit) {
        items[4].push_back(leaf("edit", "Edit application\xe2\x80\xa6", "document-edit", appactions::Edit, t));
    }
    if (t.canCopyLauncher) {
        items[4].push_back(leaf("copy-launcher", "Copy launcher", "tt-copy", appactions::CopyLauncher, t));
    }
    // More: a Table launcher's widget pie (the maintainer's choice, relayed
    // by tick-tock-table: its right-click opens this pie, not the widget's).
    if (!t.launcher.empty()) {
        Slice w = leaf("widget-actions", "Widget actions", "tt-widgetactions", appactions::WidgetActions, t); // PLACEHOLDER label
        w.actionArgs["app"] = t.launcher;
        items[5].push_back(std::move(w));
    }

    Slice root;
    root.id = "app";
    // The engine wants every level named: PLACEHOLDER for an untitled app.
    root.label = t.name.empty() ? (t.desktopId.empty() ? std::string("App") : t.desktopId) : t.name;
    root.description = t.description;
    root.icon = t.icon;
    root.appId = t.desktopId; // the hub is the app
    for (std::size_t c = 0; c < categoryCount; ++c) {
        Slice cat;
        cat.id = categories[c].id;
        cat.label = categories[c].label;
        cat.icon = categories[c].icon;
        std::vector<Slice> list = std::move(items[c]);
        if (list.size() < 2) {
            cat.items = std::move(list);
        } else {
            // The default (the first) in the slot nearest the category's own
            // direction.
            Slice first = std::move(list.front());
            list.erase(list.begin());
            cat.items = defaultToward(std::move(first), std::move(list), slotAngle(c, categoryCount));
        }
        cat.enabled = std::any_of(cat.items.begin(), cat.items.end(), [](const Slice &s) {
            return s.enabled;
        });
        root.items.push_back(std::move(cat));
    }
    detail::fillMore(root);
    return root;
}

std::string appIconPieDocument(const AppTarget &target)
{
    return toMenuDocument(appIconPie(target));
}

} // namespace ticktock::contextpies
