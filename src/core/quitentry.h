// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Which entry of a menu quits its app (artbook rule 2.29: Quit in a tray menu
// is pulled past the rim). Apps write it as "Quit", "Exit", "Quit <the app>"
// or the same in the person's language, often with no icon and no name. What
// counts and what is left out: docs/translation.md, "Quit". C++ standard
// library only; the words of other languages come from the host
// (SourceMenu::quitWords).

#pragma once

#include "contextmenu.h"

#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// Quit by what the entry alone says: its name, its icon, or the bare label
/// "Quit" or "Exit". Never a submenu, a check or radio item, or leaving full
/// screen or a mode.
bool isPlainQuit(const SourceItem &item);

/// What the menu around an entry tells about its app.
struct QuitContext {
    std::vector<std::string> words; ///< SourceMenu::quitWords.
    std::vector<std::string> apps; ///< The app's title, ids and other names.
    /// The first level of a tray menu: "Quit <Some Name>" counts there even
    /// when the name is not one the app is known by.
    bool trayTop = false;
};

/// Quit by the entry alone (isPlainQuit()) or by its wording: "Quit" or
/// "Exit" with the app's name, or a handed word, alone or with the app's name.
bool isQuitEntry(const SourceItem &item, const QuitContext &context);

/// Whether an entry of these reads as a quit word and something more, so that
/// it takes the app's names to tell: a host looks up the names that cost a
/// call only then.
bool quitNeedsAppName(const std::vector<SourceItem> &items, const std::vector<std::string> &words);

} // namespace ticktock::contextpies
