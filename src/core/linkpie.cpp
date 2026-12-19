// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "linkpie.h"
#include "categoryparts.h"

#include <algorithm>
#include <array>
#include <functional>

namespace ticktock::contextpies
{

using namespace detail;

namespace
{
constexpr std::size_t categoryCount = 5;

struct CategoryInfo {
    const char *id;
    const char *label;
    const char *icon;
};

// PLACEHOLDER names and icons, clockwise from the top (docs/status.md).
constexpr std::array<CategoryInfo, categoryCount> categories{{
    {"open", "Open", "tt-open"},
    {"share", "Share", "tt-share"},
    {"save", "Save", "tt-save"},
    {"more", "More", "tt-more"},
    {"copy", "Copy", "tt-copy"},
}};

std::string textOf(const SourceItem &item)
{
    return lower(item.label + " " + item.description);
}

/// Copies the link itself (the Copy category's default).
bool copiesLink(const SourceItem &item)
{
    const std::string name = lower(item.name);
    if (name == "link-copy" || name == "copy_link" || name == "copylinklocation" || name == "copy-link-location" || name == "copylinktoclipboard") {
        return true;
    }
    const std::string text = textOf(item);
    return (hasWord(text, {"copy link", "copy url"}) || hasWord(text, {"link location", "link address"})) && !hasWord(text, {"link text"});
}

/// Opens the link where it is (the Open category's default).
bool opensHere(const SourceItem &item)
{
    const std::string text = textOf(item);
    return hasWord(text, {"open"}) && !hasWord(text, {"tab", "window", "private", "incognito", " with"});
}

/// Saves the link (the Save category's default).
bool savesLink(const SourceItem &item)
{
    const std::string text = textOf(item);
    return hasWord(text, {"save link", "download link", "save target"});
}

} // namespace

LinkCategory linkCategoryFor(const SourceItem &item)
{
    if (copiesLink(item)) {
        return LinkCategory::Copy;
    }
    const std::string text = textOf(item);
    if (hasWord(text, {"open", "new tab", "new window", "private", "incognito"})) {
        return LinkCategory::Open;
    }
    if (hasWord(text, {"share", "send", "mail"})) {
        return LinkCategory::Share;
    }
    if (hasWord(text, {"save", "download", "bookmark", "read later"})) {
        return LinkCategory::Save;
    }
    if (guessRole(item) == Role::Copy || hasWord(text, {"copy"})) {
        return LinkCategory::Copy;
    }
    return LinkCategory::More;
}

std::optional<LinkTarget> linkItemMenu(const SourceMenu &menu)
{
    // A link is there when the app says which (x-ticktock-link), or when
    // it can copy one now: QTextBrowser's menu on plain text carries Copy
    // Link Location too, but disabled (live walk LW-73).
    const bool link = !menu.link.empty() || std::any_of(menu.items.begin(), menu.items.end(), [](const SourceItem &i) {
        return copiesLink(i) && i.enabled && i.visible;
    });
    if (!link) {
        return std::nullopt;
    }
    LinkTarget t;
    t.title = menu.title;
    t.description = menu.description;
    t.link = menu.link;
    t.appActions = menu.items;
    t.appActionType = menu.actionType;
    t.appActionArgs = menu.actionArgs;
    return t;
}

Slice linkPie(const LinkTarget &t)
{
    std::vector<const SourceItem *> flat;
    const std::function<void(const std::vector<SourceItem> &)> collect = [&](const std::vector<SourceItem> &list) {
        for (const auto &i : list) {
            if (i.kind != SourceItem::Kind::Action || !showable(i)) {
                continue;
            }
            if (!i.children.empty() && linkCategoryFor(i) == LinkCategory::More) {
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

    // Each category's items, its default first.
    std::array<std::vector<Slice>, categoryCount> items;
    for (std::size_t i = 0; i < flat.size(); ++i) {
        const LinkCategory c = linkCategoryFor(*flat[i]);
        Slice s = appSlice(*flat[i], keys[i], t.appActionType, t.appActionArgs);
        const bool leads = (c == LinkCategory::Copy && copiesLink(*flat[i])) || (c == LinkCategory::Open && opensHere(*flat[i]))
            || (c == LinkCategory::Save && savesLink(*flat[i]));
        auto &list = items[std::size_t(c)];
        if (leads) {
            list.insert(list.begin(), std::move(s));
        } else {
            list.push_back(std::move(s));
        }
    }
    auto &more = items[std::size_t(LinkCategory::More)];
    std::stable_sort(more.begin(), more.end(), [](const Slice &a, const Slice &b) {
        return lower(a.label) < lower(b.label);
    });

    Slice root;
    root.id = "link";
    // The engine wants every level named: an untitled target gets a
    // PLACEHOLDER name, as the translator's "Menu".
    root.label = t.title.empty() ? std::string("Link") : t.title;
    root.description = t.description;
    // The hub says which link (rule 1.3; live walk LW-63): its address
    // without the scheme or a closing slash, on one line, cut short; the
    // window below it.
    if (!t.link.empty()) {
        std::string shown = t.link;
        for (const char *scheme : {"https://", "http://", "mailto:", "file://"}) {
            if (lower(shown).rfind(scheme, 0) == 0) {
                shown = shown.substr(std::char_traits<char>::length(scheme));
                break;
            }
        }
        if (shown.size() > 1 && shown.back() == '/') {
            shown.pop_back();
        }
        root.label = hubText(shown.empty() ? t.link : shown);
        root.description = t.title;
    }
    for (std::size_t c = 0; c < categoryCount; ++c) {
        Slice cat;
        cat.id = categories[c].id;
        cat.label = categories[c].label;
        cat.icon = categories[c].icon;
        const double direction = slotAngle(c, categoryCount);
        std::vector<Slice> list = std::move(items[c]);
        if (c == std::size_t(LinkCategory::Share)) {
            // Share… (decision 33): one slice opening a child pie of the
            // share targets, its first in line with the category.
            std::optional<Slice> share = group("share-targets", "Share\xe2\x80\xa6", "tt-share", std::move(list), direction);
            list.clear();
            if (share) {
                list.push_back(std::move(*share));
            }
        }
        if (c == std::size_t(LinkCategory::More) || list.size() < 2) {
            cat.items = std::move(list);
        } else {
            Slice first = std::move(list.front());
            list.erase(list.begin());
            cat.items = defaultToward(std::move(first), std::move(list), direction);
        }
        cat.enabled = std::any_of(cat.items.begin(), cat.items.end(), [](const Slice &s) {
            return s.enabled;
        });
        root.items.push_back(std::move(cat));
    }
    fillMore(root);
    return root;
}

std::string linkPieDocument(const LinkTarget &target)
{
    return toMenuDocument(linkPie(target));
}

} // namespace ticktock::contextpies
