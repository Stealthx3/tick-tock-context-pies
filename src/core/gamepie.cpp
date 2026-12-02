// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "gamepie.h"
#include "categoryparts.h"

#include <algorithm>
#include <array>
#include <functional>

namespace ticktock::contextpies
{

using namespace detail;

namespace
{
constexpr std::size_t categoryCount = 8;

struct CategoryInfo {
    const char *id;
    const char *label;
    const char *icon;
};

// PLACEHOLDER names and icons, clockwise from the top (docs/status.md).
constexpr std::array<CategoryInfo, categoryCount> categories{{
    {"play", "Play", "media-playback-start"},
    {"details", "Details", "documentinfo"},
    {"mark", "Mark", "starred-symbolic"},
    {"controls", "Controls", "input-gamepad"},
    {"remove", "Remove", "edit-delete"},
    {"share", "Share", "document-share"},
    {"manage", "Manage", "folder"},
    {"more", "More", "view-more-symbolic"},
}};

std::string textOf(const SourceItem &item)
{
    return lower(item.name + " " + item.label + " " + item.description + " " + item.icon);
}

/// The category's own default, by its words.
bool leads(GameCategory c, const SourceItem &item)
{
    const std::string text = textOf(item);
    switch (c) {
    case GameCategory::Play:
        return hasWord(text, {"play", "launch", "start"}) && !hasWord(text, {"option"});
    case GameCategory::Details:
        return hasWord(text, {"details", "page"});
    case GameCategory::Mark:
        return hasWord(text, {"favorite", "favourite"});
    case GameCategory::Controls:
        return hasWord(text, {"controller"});
    case GameCategory::Remove:
        return hasWord(text, {"uninstall"});
    case GameCategory::Share:
        return hasWord(text, {"clip"});
    case GameCategory::Manage:
        return hasWord(text, {"files", "browse"});
    case GameCategory::More:
        break;
    }
    return false;
}
} // namespace

GameCategory gameCategoryFor(const SourceItem &item)
{
    const std::string text = textOf(item);
    // Destructive first, so "Delete saves" never lands in Manage.
    if (hasWord(text, {"uninstall", "delete", "remove"})) {
        return GameCategory::Remove;
    }
    if (hasWord(text, {"controller", "gamepad", "input", "button layout", "control"})) {
        return GameCategory::Controls;
    }
    if (hasWord(text, {"favorite", "favourite", "hide", "collection", "categor", "tag"})) {
        return GameCategory::Mark;
    }
    if (hasWord(text, {"share", "clip", "screenshot", "record", "broadcast"})) {
        return GameCategory::Share;
    }
    if (hasWord(text, {"details", "page", "achievement", "store", "news", "guide", "review"})) {
        return GameCategory::Details;
    }
    if (hasWord(text, {"files", "browse", "update", "storage", "verify", "backup", "move install", "manage", "properties"})) {
        return GameCategory::Manage;
    }
    if (hasWord(text, {"play", "launch", "start", "run", "resume", "stream"})) {
        return GameCategory::Play;
    }
    return GameCategory::More;
}

GameTarget gameTarget(const SourceMenu &menu)
{
    GameTarget t;
    t.title = menu.title;
    t.description = menu.description;
    t.appActions = menu.items;
    t.appActionType = menu.actionType;
    t.appActionArgs = menu.actionArgs;
    return t;
}

Slice gamePie(const GameTarget &t)
{
    // The library's actions; a submenu that fits no category as a whole has
    // its items sorted one by one.
    std::vector<const SourceItem *> flat;
    const std::function<void(const std::vector<SourceItem> &)> collect = [&](const std::vector<SourceItem> &list) {
        for (const auto &i : list) {
            if (i.kind != SourceItem::Kind::Action) {
                continue;
            }
            if (!i.children.empty() && gameCategoryFor(i) == GameCategory::More) {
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

    std::array<std::vector<Slice>, categoryCount> items;
    std::array<bool, categoryCount> led{}; // the category's default is first already
    for (std::size_t i = 0; i < flat.size(); ++i) {
        const GameCategory c = gameCategoryFor(*flat[i]);
        Slice s = appSlice(*flat[i], keys[i], t.appActionType, t.appActionArgs);
        // Remove's leaves are pulled past the rim (rules 2.14, 2.29).
        if (c == GameCategory::Remove && s.items.empty()) {
            s.control = "pull";
        }
        auto &list = items[std::size_t(c)];
        if (!led[std::size_t(c)] && leads(c, *flat[i])) {
            led[std::size_t(c)] = true;
            list.insert(list.begin(), std::move(s));
        } else {
            list.push_back(std::move(s));
        }
    }
    auto &more = items[std::size_t(GameCategory::More)];
    std::stable_sort(more.begin(), more.end(), [](const Slice &a, const Slice &b) {
        return lower(a.label) < lower(b.label);
    });

    Slice root;
    root.id = "game";
    // The engine wants every level named: PLACEHOLDER for an untitled game.
    root.label = t.title.empty() ? std::string("Game") : t.title;
    root.description = t.description;
    for (std::size_t c = 0; c < categoryCount; ++c) {
        Slice cat;
        cat.id = categories[c].id;
        cat.label = categories[c].label;
        cat.icon = categories[c].icon;
        std::vector<Slice> list = std::move(items[c]);
        if (c == std::size_t(GameCategory::More) || list.size() < 2) {
            cat.items = std::move(list);
        } else {
            Slice first = std::move(list.front());
            list.erase(list.begin());
            cat.items = defaultToward(std::move(first), std::move(list), slotAngle(c, categoryCount));
        }
        cat.enabled = std::any_of(cat.items.begin(), cat.items.end(), [](const Slice &s) {
            return s.enabled;
        });
        root.items.push_back(std::move(cat));
    }
    return root;
}

std::string gamePieDocument(const GameTarget &target)
{
    return toMenuDocument(gamePie(target));
}

} // namespace ticktock::contextpies
