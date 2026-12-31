// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "textpie.h"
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
    {"look-up", "Look up", "tt-search"},
    {"share", "Share", "tt-share"},
    {"paste", "Paste", "tt-paste"},
    {"format", "Format", "tt-brush"},
    {"cut", "Cut", "tt-cut"},
    {"select", "Select", "tt-selectall"},
    {"copy", "Copy", "tt-copy"},
    {"more", "More", "tt-more"},
}};

bool isSelectAll(const SourceItem &item)
{
    const std::string name = lower(item.name);
    return name == "select-all" || name == "edit_select_all" || name == "selectall" || item.icon == "edit-select-all"
        || lower(item.label) == "select all";
}

} // namespace

TextKeyboard textKeyboardFor(bool available, bool visible)
{
    if (!available) {
        return TextKeyboard::None;
    }
    return visible ? TextKeyboard::Hide : TextKeyboard::Show;
}

TextCategory textCategoryFor(const SourceItem &item)
{
    switch (guessRole(item)) {
    case Role::Copy:
        return TextCategory::Copy;
    case Role::Paste:
        return TextCategory::Paste;
    case Role::Cut:
    case Role::Destructive: // Delete: removes the text, as Cut does
        return TextCategory::Cut;
    default:
        break;
    }
    const std::string name = lower(item.name);
    // Deleting the text: Cut's company at the bottom, not a pull (it removes
    // text, as Cut does; undo brings it back).
    if (name == "edit-delete" || name == "edit_delete" || item.icon == "edit-delete") {
        return TextCategory::Cut;
    }
    if (isSelectAll(item)) {
        return TextCategory::Select;
    }
    const std::string text = lower(item.label + " " + item.description);
    if (hasWord(text, {"copy"})) {
        return TextCategory::Copy;
    }
    if (hasWord(text, {"paste"})) {
        return TextCategory::Paste;
    }
    if (hasWord(text, {"select"})) {
        return TextCategory::Select;
    }
    if (hasWord(text, {"search", "look up", "lookup", "define", "translate", "dictionary"})) {
        return TextCategory::LookUp;
    }
    if (hasWord(text, {"share", "send", "mail"})) {
        return TextCategory::Share;
    }
    if (hasWord(text, {"bold", "italic", "underline", "strike", "font", "format", "colo", "align", "insert link", "link\xe2\x80\xa6"})) {
        return TextCategory::Format;
    }
    return TextCategory::More;
}

std::optional<TextTarget> textItemMenu(const SourceMenu &menu)
{
    bool copy = false, selectAll = false;
    for (const auto &i : menu.items) {
        copy = copy || guessRole(i) == Role::Copy;
        selectAll = selectAll || isSelectAll(i);
    }
    if (!copy || !selectAll) {
        return std::nullopt;
    }
    TextTarget t;
    t.title = menu.title;
    t.description = menu.description;
    t.appActions = menu.items;
    t.appActionType = menu.actionType;
    t.appActionArgs = menu.actionArgs;
    if (!menu.selection.empty()) {
        t.selectedText = menu.selection.front();
    }
    return t;
}

Slice textPie(const TextTarget &t)
{
    // The app's actions; a submenu that fits no category as a whole has its
    // items sorted one by one, as in the file pie.
    std::vector<const SourceItem *> flat;
    const std::function<void(const std::vector<SourceItem> &)> collect = [&](const std::vector<SourceItem> &list) {
        for (const auto &i : list) {
            if (i.kind != SourceItem::Kind::Action || !showable(i)) {
                continue;
            }
            if (!i.children.empty() && textCategoryFor(i) == TextCategory::More) {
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

    // Each category's items, its default first: the item with the
    // category's own role (Copy, Paste, Cut, Select all), else the first.
    std::array<std::vector<Slice>, categoryCount> items;
    for (std::size_t i = 0; i < flat.size(); ++i) {
        const TextCategory c = textCategoryFor(*flat[i]);
        Slice s = appSlice(*flat[i], keys[i], t.appActionType, t.appActionArgs);
        const Role role = guessRole(*flat[i]);
        const bool leads = (c == TextCategory::Copy && role == Role::Copy) || (c == TextCategory::Paste && role == Role::Paste)
            || (c == TextCategory::Cut && role == Role::Cut) || (c == TextCategory::Select && isSelectAll(*flat[i]));
        auto &list = items[std::size_t(c)];
        if (leads) {
            list.insert(list.begin(), std::move(s));
        } else {
            list.push_back(std::move(s));
        }
    }
    // Look up's own Search, the default, when there is selected text.
    if (!t.selectedText.empty()) {
        Slice search;
        search.id = "search";
        search.label = "Search";
        search.icon = "tt-search";
        search.actionType = TextSearchAction;
        search.actionArgs = {{"text", t.selectedText}};
        auto &lookUp = items[std::size_t(TextCategory::LookUp)];
        lookUp.insert(lookUp.begin(), std::move(search));
    }
    // The on-screen keyboard: the shell's own, in no category, so in More.
    // PLACEHOLDER labels until the artbook names it.
    if (t.keyboard != TextKeyboard::None) {
        const bool show = t.keyboard == TextKeyboard::Show;
        Slice keyboard;
        keyboard.id = "keyboard";
        keyboard.label = show ? "Show keyboard" : "Hide keyboard";
        keyboard.icon = show ? "tt-virtualkeyboard" : "tt-virtualkeyboardoff";
        keyboard.actionType = TextKeyboardAction;
        keyboard.actionArgs = {{"show", show ? "true" : "false"}};
        items[std::size_t(TextCategory::More)].push_back(std::move(keyboard));
    }
    // More: A to Z, no default of its own.
    std::stable_sort(items[std::size_t(TextCategory::More)].begin(), items[std::size_t(TextCategory::More)].end(), [](const Slice &a, const Slice &b) {
        return lower(a.label) < lower(b.label);
    });

    Slice root;
    root.id = "text";
    // The engine wants every level named: an untitled target gets a
    // PLACEHOLDER name, as the translator's "Menu".
    root.label = t.title.empty() ? std::string("Text") : t.title;
    root.description = t.description;
    // The hub names what the pie is for (rule 1.3): the selected text, on
    // one line and cut short, with the window as its metadata line, as the
    // file pie names the file (live walk LW-28).
    if (!t.selectedText.empty()) {
        root.label = hubText(t.selectedText);
        root.description = t.title;
    }
    for (std::size_t c = 0; c < categoryCount; ++c) {
        Slice cat;
        cat.id = categories[c].id;
        cat.label = categories[c].label;
        cat.icon = categories[c].icon;
        const double direction = slotAngle(c, categoryCount);
        std::vector<Slice> list = std::move(items[c]);
        if (c == std::size_t(TextCategory::Share)) {
            // Share… (decision 33): one slice opening a child pie of the
            // share targets, its first in line with the category.
            std::optional<Slice> share = group("share-targets", "Share\xe2\x80\xa6", "tt-share", std::move(list), direction);
            list.clear();
            if (share) {
                list.push_back(std::move(*share));
            }
        }
        if (c == std::size_t(TextCategory::More) || list.size() < 2) {
            cat.items = std::move(list);
        } else {
            Slice first = std::move(list.front());
            list.erase(list.begin());
            cat.items = defaultToward(std::move(first), std::move(list), direction);
        }
        // A category with nothing, or nothing it can do now, stays in its
        // slot, dimmed (rules 2.28, 2.30).
        cat.enabled = std::any_of(cat.items.begin(), cat.items.end(), [](const Slice &s) {
            return s.enabled;
        });
        root.items.push_back(std::move(cat));
    }
    fillMore(root);
    return root;
}

std::string textPieDocument(const TextTarget &target)
{
    return toMenuDocument(textPie(target));
}

} // namespace ticktock::contextpies
