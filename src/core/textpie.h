// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The text-selection pie (atlas p. 67), approved by the maintainer as
// proposed on 2026-12-01 (docs/decisions.md 19). It opens on a text widget's
// context menu, as a hollow ring around the selection when there is one
// (rule 2.32). Eight category slices in fixed places, clockwise from the
// top:
//
//   12 Look up, 1:30 Share, 3 Paste, 4:30 Format, 6 Cut, 7:30 Select,
//   9 Copy, 10:30 More
//
// Copy is on the left and Paste on the right (rule 2.31); Cut, which removes
// the text, is at the bottom. Every category is filled from the app's own
// actions: its default sits in line with the category (Search, Share…,
// Paste, the first format action, Cut, Select all, Copy), so once the
// category opens (a click or a release on it, tick-tock-pie-engine#39), the
// default is one aim straight on and one more click away. Share… is one
// slice opening a child pie of the share targets (decision 33). What the app
// does not offer is left out, except Look up's Search, the shell's own: with
// selected text it is Look up's default and searches for it (the search
// overlay, tick-tock-home-search's Search). A category with nothing, or nothing it can do
// now (Paste and Cut in read-only text), stays dimmed in its slot (rules
// 2.28, 2.30). More holds the app's other actions, A to Z.
//
// C++ standard library only.

#pragma once

#include "contextmenu.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// The eight categories, in their places clockwise from the top.
enum class TextCategory {
    LookUp,
    Share,
    Paste,
    Format,
    Cut,
    Select,
    Copy,
    More,
};

/// What the text-selection pie opens on: a text widget's own menu.
struct TextTarget {
    std::string title; ///< The hub (the window's title, as the menu says).
    std::string description;
    std::vector<SourceItem> appActions; ///< The menu's items: they all run in the app.
    std::string appActionType; ///< Their action type (e.g. "dbusmenu.event").
    std::map<std::string, std::string> appActionArgs; ///< Given to every app action, with "action" and "ref" added.
    /// The selected text (the Qt bridge sends it as the selection's name),
    /// or empty: Look up's own Search searches for it.
    std::string selectedText;
};

/// The action type of Look up's own Search (args.text: the selected text):
/// the host opens tick-tock-home-search's overlay with it.
inline constexpr const char *TextSearchAction = "text.search";

/// A text widget's context menu, read from an app (the Qt bridge, any
/// DBusMenu): it has Copy and Select all (Qt's QLineEdit and QTextEdit menus,
/// KDE's text views, a terminal's). Empty when the menu is anything else.
std::optional<TextTarget> textItemMenu(const SourceMenu &menu);

/// Which category one of the app's actions belongs to: by its role (Copy,
/// Paste, Cut), then its name, label and icon. PLACEHOLDER: English words for
/// actions that carry nothing better.
TextCategory textCategoryFor(const SourceItem &item);

/// The text-selection pie as eight categories. The root is the hub.
Slice textPie(const TextTarget &target);

/// Shorthand: toMenuDocument(textPie(target)).
std::string textPieDocument(const TextTarget &target);

} // namespace ticktock::contextpies
