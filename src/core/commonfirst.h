// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A level of more than eight entries (artbook rule 2.21, the maintainer's
// wording of 2026-12-18): a menu of actions opens as a pie of its seven most
// common entries plus More, the A to Z reel of all of them; a pure list
// stays a reel (rules 2.15, 2.24). docs/translation.md, "More than eight".
// Internal: not installed.

#pragma once

#include "contextmenu.h"
#include "slotmemory.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ticktock::contextpies::detail
{

/// Entries that tell that a right-click menu's verbs come and go.
enum class Hint {
    None,
    Selection, ///< Cut, Rename, Select all: with a selection there is Copy, and something to delete.
    Copy, ///< Copy itself: what is copied is pasted.
    Paste, ///< Paste itself: something is copied here, unless the menu also makes new things.
    New, ///< Makes something new here: a place to paste into.
};

/// One entry of a level on its way to a slot.
struct Entry {
    Slice slice;
    Role role = Role::Standard;
    Priority priority = Priority::Normal;
    bool quit = false; ///< The app's Quit (quitentry.h).
    /// How common the entry is, from what it is, never from use (rule 2.30):
    /// lower is more common. See the Rank values.
    int rank = 0;
    /// The entry reads as an action rather than an item of a list.
    bool action = false;
    /// What it says about verbs the menu has only at times (see reserve).
    Hint hint = Hint::None;
    /// The named section the entry is in (rule 2.25), or empty.
    std::string section;
};

namespace Rank
{
constexpr int Default = 0;
constexpr int Verb = 1; ///< Verb + the verb's place in the list (commonVerb()).
constexpr int Important = 20; ///< The app marks it (Priority::High). Up to here an entry is a "common action".
constexpr int Group = 30; ///< A submenu, a radio group, or a named section as a group.
constexpr int Plain = 40; ///< The rest, in the app's order.
constexpr int Low = 50;
constexpr int Hidden = 60; ///< The app hides it now.
}

/// Which standard verb an item is: open, copy, paste, cut, rename, delete,
/// undo, redo, save, find, properties, settings, quit (0 to 12), or -1; and
/// how sure that is: 3 by its action name, 2 by its English label, 1 by its
/// icon. Names and icons are the same in every language.
struct VerbMatch {
    int verb = -1;
    int strength = 0;
};
VerbMatch commonVerb(const SourceItem &item, Role role, bool quit);

/// Fills rank and action. `sources` has the item of each entry, or null for
/// a radio group. Of several entries with one verb's icon ("Copy link",
/// "Copy image"), one is the verb: the surest, then the first.
void rankEntries(std::vector<Entry> &entries, const std::vector<const SourceItem *> &sources);

/// A menu of actions, not a pure list: at the first level, one entry that
/// reads as an action is enough; in a submenu, a third of them.
bool isMenuOfActions(const std::vector<Entry> &entries, bool firstLevel);

/// For a reel: a destructive entry is pulled past the rim (rule 2.14), which
/// a reel cannot do, so choosing it there opens a pie with that one slice.
Slice forReel(Slice slice);

/// What the level looked like before it grew past eight: its slices by slot.
struct Before {
    std::vector<Entry> slots;
};

struct CommonFirstOptions {
    Shape shape = Shape::Ring;
    bool anchor = true;
    /// A right-click menu's first level, where apps add Copy, Paste and
    /// Delete only when they can run: the direction of one the menu's entries
    /// tell of stays empty until it comes, so that nothing has to move for it.
    bool reserve = false;
    bool tray = false; ///< A tray menu's Quit has the bottom before other destructive entries.
    /// Lays out a named section's entries, as the level behind its slice.
    std::function<std::vector<Slice>(const std::string &id, std::vector<Entry>)> layOut;
};

/// The pie of a level of more than eight: at most seven entries and More.
/// `entries` are the level's, in the order first seen. `layouts` are the
/// places remembered for the level's menus (SlotMemory::layouts()), updated;
/// null without a memory. A slice with a place never moves and never leaves.
/// Empty when the level has eight entries or fewer
/// and no remembered places fit it: then it is an ordinary ring.
std::vector<Slice> commonFirst(std::vector<Entry> entries, const CommonFirstOptions &options, const Before &before, std::vector<PlacedLayout> *layouts);

} // namespace ticktock::contextpies::detail
