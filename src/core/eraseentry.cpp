// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "eraseentry.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>

namespace ticktock::contextpies
{

namespace
{
using Words = std::vector<std::string>;

/// What Clear and Reset erase: things an app keeps. Anything else they are
/// said of (a filter, the zoom, a selection, a badge) is only a view.
constexpr std::initializer_list<const char *> kept{"account", "accounts", "all", "cache", "caches", "chat", "chats", "clipboard", "configuration", "cookies", "data",
                                                   "database", "defaults", "downloads", "entries", "everything", "history", "keys", "list", "log", "logs", "messages",
                                                   "passwords", "playlist", "preferences", "profile", "queue", "records", "settings", "statistics", "stats"};
/// Views, and what only looks like erasing, whatever else the label says.
constexpr std::initializer_list<const char *> views{"badge", "badges", "columns", "filter", "filters", "highlight", "layout", "marker", "position", "scale", "search",
                                                    "selection", "size", "speed", "status", "timer", "view", "volume", "window", "windows", "zoom"};

bool isOneOf(const std::string &s, std::initializer_list<const char *> list)
{
    return std::any_of(list.begin(), list.end(), [&](const char *o) {
        return s == o;
    });
}

std::string lower(std::string s)
{
    for (auto &c : s) {
        c = char(std::tolower(static_cast<unsigned char>(c))); // ASCII only
    }
    return s;
}

/// Lower-case words; with `humps`, a capital starts one ("clearHistory").
Words wordsOf(const std::string &text, bool humps = false)
{
    Words out(1);
    for (const char ch : text) {
        const auto c = static_cast<unsigned char>(ch);
        if (!std::isalnum(c) && c < 0x80) {
            out.emplace_back();
            continue;
        }
        if (humps && std::isupper(c) && !out.back().empty()) {
            out.emplace_back();
        }
        out.back() += char(std::tolower(c));
    }
    out.erase(std::remove(out.begin(), out.end(), std::string()), out.end());
    return out;
}

bool hasAny(const Words &words, std::initializer_list<const char *> list)
{
    return std::any_of(words.begin(), words.end(), [&](const std::string &w) {
        return isOneOf(w, list);
    });
}

/// Delete (with anything), or Clear or Reset, bare or with what is kept.
bool erases(const Words &w)
{
    if (w.empty() || hasAny(w, views)) {
        return false;
    }
    if (w.front() == "delete") {
        return true;
    }
    return (w.front() == "clear" || w.front() == "reset") && (w.size() == 1 || hasAny(w, kept));
}

/// The label without its ellipsis and an East Asian mnemonic ("削除(D)").
std::string plainLabel(std::string s)
{
    const auto trim = [&s] {
        while (!s.empty() && s.back() == ' ') {
            s.pop_back();
        }
    };
    trim();
    for (const std::string tail : {"\xe2\x80\xa6", "..."}) { // "…"
        if (s.size() > tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0) {
            s.erase(s.size() - tail.size());
            trim();
        }
    }
    if (s.size() > 3 && s.back() == ')' && s[s.size() - 3] == '(' && std::isalnum(static_cast<unsigned char>(s[s.size() - 2]))) {
        s.erase(s.size() - 3);
        trim();
    }
    return s;
}
} // namespace

bool isEraseEntry(const SourceItem &item, const EraseWords &words)
{
    if (item.kind != SourceItem::Kind::Action || !item.children.empty() || item.submenu || item.toggle != Toggle::None || !item.app.empty()) {
        return false;
    }
    const std::string label = plainLabel(item.label);
    if (hasAny(wordsOf(label), views)) {
        return false; // "Clear filter", also where its icon is Clear's
    }
    std::string icon = item.icon;
    if (icon.size() > 9 && icon.compare(icon.size() - 9, 9, "-symbolic") == 0) {
        icon.erase(icon.size() - 9);
    }
    // edit-clear and edit-reset are on search fields, filters and views too:
    // not enough. A label must tell there.
    if (isOneOf(icon, {"edit-delete", "edit-delete-shred", "edit-clear-history", "trash-empty", "user-trash", "gtk-delete", "tt-delete"})) {
        return true;
    }
    Words name = wordsOf(item.name, true);
    if (!name.empty() && isOneOf(name.front(), {"action", "app", "edit", "menu", "tray"})) {
        name.erase(name.begin()); // "actionClearHistory", "edit_delete"
    }
    if (name.size() > 1 && isOneOf(name.back(), {"action", "item"})) {
        name.pop_back();
    }
    // A bare "clear" or "reset" names many things: those go by their label.
    if (name.size() > 1 || (name.size() == 1 && name.front() == "delete")) {
        if (erases(name)) {
            return true;
        }
    }
    if (erases(wordsOf(label))) {
        return true;
    }
    // In the person's language the word alone. What else a label says cannot
    // be told: "Auswahl löschen" clears a selection, "Profil löschen" erases.
    const std::string l = lower(label);
    const auto has = [&l](const std::vector<std::string> &list) {
        return std::any_of(list.begin(), list.end(), [&l](const std::string &w) {
            return l == lower(plainLabel(w));
        });
    };
    return has(words.remove) || has(words.erase) || has(words.reset);
}

} // namespace ticktock::contextpies
