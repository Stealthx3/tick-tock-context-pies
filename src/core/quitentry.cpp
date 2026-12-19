// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "quitentry.h"

#include <algorithm>
#include <cctype>
#include <optional>

namespace ticktock::contextpies
{

namespace
{
using Words = std::vector<std::string>;

bool isOneOf(const std::string &s, std::initializer_list<const char *> list)
{
    return std::any_of(list.begin(), list.end(), [&](const char *o) {
        return s == o;
    });
}

bool wordByte(unsigned char c)
{
    return std::isalnum(c) || c >= 0x80; // UTF-8 passes through
}

std::string lower(std::string s)
{
    for (auto &c : s) {
        c = char(std::tolower(static_cast<unsigned char>(c))); // ASCII only
    }
    return s;
}

std::string trimmed(const std::string &s)
{
    const auto first = s.find_first_not_of(" \t");
    return first == std::string::npos ? std::string() : s.substr(first, s.find_last_not_of(" \t") - first + 1);
}

bool startsWith(const std::string &s, const std::string &head)
{
    return s.size() >= head.size() && s.compare(0, head.size(), head) == 0;
}

bool endsWith(const std::string &s, const std::string &tail)
{
    return s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0;
}

/// A label without its trailing ellipsis, and without the mnemonic East Asian
/// translations add at the end ("終了(Q)").
std::string plainLabel(const std::string &label)
{
    std::string s = trimmed(label);
    for (const std::string tail : {"\xe2\x80\xa6", "..."}) { // "…"
        if (endsWith(s, tail)) {
            s = trimmed(s.substr(0, s.size() - tail.size()));
        }
    }
    if (s.size() > 3 && s.back() == ')' && s[s.size() - 3] == '(' && std::isalnum(static_cast<unsigned char>(s[s.size() - 2]))) {
        s = trimmed(s.substr(0, s.size() - 3));
    }
    return s;
}

/// Lower-case words: spaces and ASCII punctuation separate them.
Words wordsOf(const std::string &text)
{
    Words out;
    std::string word;
    for (const char ch : lower(text) + ' ') {
        if (wordByte(static_cast<unsigned char>(ch))) {
            word += ch;
        } else if (!word.empty()) {
            out.push_back(std::move(word));
            word.clear();
        }
    }
    return out;
}

bool isNumber(const std::string &word)
{
    const std::size_t from = word.size() > 1 && word[0] == 'v' ? 1 : 0;
    return std::all_of(word.begin() + from, word.end(), [](unsigned char c) {
        return std::isdigit(c);
    });
}

/// Without a trailing version ("Foo 2.1", "Foo v3"); never down to nothing.
Words withoutVersion(Words words)
{
    while (words.size() > 1 && isNumber(words.back())) {
        words.pop_back();
    }
    return words;
}

std::string joined(const Words &words)
{
    std::string out;
    for (const auto &w : words) {
        out += w;
    }
    return out;
}

/// Whether `text` names the app: as one of its names, whatever the case,
/// spaces, punctuation and a trailing version, as the first whole words of
/// one ("Foo" for "foo_status_icon_1"), or as "the application".
bool namesApp(const std::string &text, const Words &apps)
{
    Words rest = withoutVersion(wordsOf(text));
    if (!rest.empty() && isOneOf(rest.front(), {"the", "this"})) {
        rest.erase(rest.begin());
    }
    if (rest.empty()) {
        return false;
    }
    if (rest.size() == 1 && isOneOf(rest.front(), {"app", "application", "program"})) {
        return true;
    }
    const auto matches = [&apps](const Words &name) {
        const auto is = [&name](const std::string &app) {
            const Words known = withoutVersion(wordsOf(app));
            if (std::all_of(known.begin(), known.end(), isNumber)) {
                return false; // nothing, or a bus name such as ":1.42"
            }
            return joined(known) == joined(name) || (name.size() < known.size() && std::equal(name.begin(), name.end(), known.begin()));
        };
        return std::any_of(apps.begin(), apps.end(), [&is](std::string app) {
            if (app.find('/') != std::string::npos) {
                return false; // a D-Bus path
            }
            if (endsWith(app, ".desktop")) {
                app.erase(app.size() - 8);
            }
            // "org.example.Foo" is also Foo.
            const auto dot = app.find(' ') == std::string::npos ? app.rfind('.') : std::string::npos;
            return is(app) || (dot != std::string::npos && is(app.substr(dot + 1)));
        });
    };
    if (matches(rest)) {
        return true;
    }
    // "Foo Desktop", "the Foo client", for an app known as Foo.
    while (rest.size() > 1 && isOneOf(rest.back(), {"app", "application", "client", "desktop", "program"})) {
        rest.pop_back();
        if (matches(rest)) {
            return true;
        }
    }
    return false;
}

/// Leaving full screen or a mode: the app stays.
bool leavesAMode(const std::string &label)
{
    const Words w = wordsOf(label);
    return std::any_of(w.begin(), w.end(), [&w](const std::string &word) {
        return word == "fullscreen" || (word == "screen" && std::find(w.begin(), w.end(), "full") != w.end());
    }) || (!w.empty() && w.back() == "mode");
}

/// A name as a menu writes one: it starts like a name and is short, so not
/// "Quit and install the update" or "Quit when the download is done".
bool readsAsAName(const std::string &text)
{
    const auto c = text.empty() ? '\0' : static_cast<unsigned char>(text.front());
    return (std::isupper(c) || std::isdigit(c) || c >= 0x80) && withoutVersion(wordsOf(text)).size() <= 4;
}

/// What a quit word leaves of a label: nothing when the label is the word,
/// the rest before or after it, or no value when the word is not there.
/// `word` may hold "%1" where the app's name goes.
std::vector<std::string> restsOf(const std::string &label, const std::string &word)
{
    std::vector<std::string> out;
    const std::string l = lower(label);
    const std::string w = lower(plainLabel(word));
    const auto hole = w.find("%1");
    if (hole != std::string::npos) {
        const std::string head = trimmed(w.substr(0, hole));
        const std::string tail = trimmed(w.substr(hole + 2));
        if ((!head.empty() || !tail.empty()) && l.size() > head.size() + tail.size() && startsWith(l, head) && endsWith(l, tail)) {
            out.push_back(trimmed(label.substr(head.size(), l.size() - head.size() - tail.size())));
        }
        return out;
    }
    if (w.empty()) {
        return out;
    }
    if (l == w) {
        out.emplace_back();
        return out;
    }
    // Between two ASCII letters there is no word's end ("exit" in "exited").
    const auto apart = [&l](std::size_t at) {
        return !(std::isalnum(static_cast<unsigned char>(l[at - 1])) && std::isalnum(static_cast<unsigned char>(l[at])));
    };
    if (startsWith(l, w) && apart(w.size())) {
        out.push_back(trimmed(label.substr(w.size())));
    }
    if (endsWith(l, w) && apart(l.size() - w.size())) {
        out.push_back(trimmed(label.substr(0, l.size() - w.size())));
    }
    return out;
}

/// "Quit" and "Exit" come first in English, so only what follows them counts.
std::optional<std::string> afterEnglish(const std::string &label, const std::string &word)
{
    const std::string l = lower(label);
    if (l == word) {
        return std::string();
    }
    if (startsWith(l, word + ' ')) {
        return trimmed(label.substr(word.size()));
    }
    return std::nullopt;
}

bool canQuit(const SourceItem &item)
{
    return item.kind == SourceItem::Kind::Action && item.children.empty() && !item.submenu && item.toggle == Toggle::None && !leavesAMode(item.label);
}
} // namespace

bool isPlainQuit(const SourceItem &item)
{
    if (!canQuit(item)) {
        return false;
    }
    // KStandardAction's file_quit, and what Qt and GTK apps call theirs.
    if (isOneOf(joined(wordsOf(item.name)), {"filequit", "fileexit", "quit", "exit", "appquit", "actionquit", "actionexit", "quitaction", "exitaction"})) {
        return true;
    }
    std::string icon = item.icon;
    if (endsWith(icon, "-symbolic")) {
        icon.erase(icon.size() - 9);
    }
    if (isOneOf(icon, {"application-exit", "gtk-quit", "tt-quit"})) {
        return true;
    }
    return isOneOf(lower(plainLabel(item.label)), {"quit", "exit"});
}

bool isQuitEntry(const SourceItem &item, const QuitContext &context)
{
    if (isPlainQuit(item)) {
        return true;
    }
    if (!canQuit(item)) {
        return false;
    }
    const std::string label = plainLabel(item.label);
    for (const std::string word : {"quit", "exit"}) {
        const auto rest = afterEnglish(label, word);
        // "Exit" also leaves things inside an app ("Exit Nodes" are even a
        // VPN's servers), so it needs the app's name; "Quit" does not.
        if (rest && (namesApp(*rest, context.apps) || (word == "quit" && context.trayTop && readsAsAName(*rest)))) {
            return true;
        }
    }
    return std::any_of(context.words.begin(), context.words.end(), [&](const std::string &word) {
        const auto rests = restsOf(label, word);
        return std::any_of(rests.begin(), rests.end(), [&](const std::string &rest) {
            return rest.empty() || namesApp(rest, context.apps);
        });
    });
}

bool quitNeedsAppName(const std::vector<SourceItem> &items, const std::vector<std::string> &words)
{
    return std::any_of(items.begin(), items.end(), [&words](const SourceItem &item) {
        if (!item.children.empty()) {
            return quitNeedsAppName(item.children, words);
        }
        if (!canQuit(item) || isPlainQuit(item)) {
            return false;
        }
        const std::string label = plainLabel(item.label);
        return afterEnglish(label, "quit") || afterEnglish(label, "exit") || std::any_of(words.begin(), words.end(), [&label](const std::string &word) {
            const auto rests = restsOf(label, word);
            return std::any_of(rests.begin(), rests.end(), [](const std::string &rest) {
                return !rest.empty();
            });
        });
    });
}

} // namespace ticktock::contextpies
