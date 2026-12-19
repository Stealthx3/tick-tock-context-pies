// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Parts the category pies share (the file pie, filepie.h; the text-selection
// pie, textpie.h): the app's own actions as slices, and one slice opening a
// child pie of what is offered (decision 33). Internal: not installed.

#pragma once

#include "contextmenu.h"

#include <initializer_list>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ticktock::contextpies::detail
{

std::string lower(std::string s);
/// `text` contains one of `words` (lower case).
bool hasWord(const std::string &text, std::initializer_list<const char *> words);

/// An app action a category pie can show: one with a label, or a submenu.
/// An action with no text (an icon-only or widget action a file-action
/// plugin adds) has no name for its slice, and the engine refuses a whole
/// pie with an unnamed slice (the folder pie on the Dell, round 19).
bool showable(const SourceItem &item);

/// Text as a hub's name: one line, at most 40 characters (UTF-8 aware), with
/// an ellipsis when cut. PLACEHOLDER length.
std::string hubText(const std::string &text);
/// The app's own action as a slice, with an id from its name or label
/// (docs/translation.md) and the source's action type and arguments, with
/// "action" (the key) and "ref" added; a submenu keeps its items.
Slice appSlice(const SourceItem &item, const std::string &key, const std::string &actionType, const std::map<std::string, std::string> &actionArgs);
/// One slice that opens a child pie of `targets`, or none when there are
/// none; a submenu among them gives its own items. The first target is the
/// child pie's default, in the slot nearest `direction` when given.
std::optional<Slice> group(const char *id, const char *label, const char *icon, std::vector<Slice> targets, std::optional<double> direction);

/// One thing in a category: the slice is that thing, in the category's place
/// and with its id, so places and edited layouts stay. One of our own groups
/// (Share…, Compress) or an app's submenu gives the slice its entries. With its
/// own default the category keeps its glyph; another lone thing brings its own.
void becomeOnly(Slice &category, bool ownDefault);

/// More holds every entry of a category pie, A to Z, those on the pie included
/// (the maintainer, 2026-12-18: "a 'more' slice that presents the A-to-z reel
/// for all entries"; for every built-in pie): the entries of `root`'s other
/// categories join those that fit none. An entry with entries of its own
/// (Compress, Share…) is one entry. Call it once the categories are filled.
void fillMore(Slice &root);

} // namespace ticktock::contextpies::detail
