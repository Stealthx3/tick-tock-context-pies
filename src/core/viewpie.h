// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The pie on a file manager's empty space (the maintainer, 2026-12-18, the
// file pie proposal, change 3, "fixed places"): Dolphin's menu on the view's
// background as eight categories in fixed places, clockwise from the top: New,
// Open, Paste, Mark, Sort by, Properties, View, More. Paste is on the right
// (rule 2.31), dimmed with nothing to paste; Mark, Properties and More are
// where the file pie has them. Each is filled with the app's own entries,
// under the app's own words; a category with one thing in it is that thing.
// More holds every entry of the menu, A to Z (rule 2.21).
//
// C++ standard library only.

#pragma once

#include "contextmenu.h"

#include <optional>

namespace ticktock::contextpies
{

/// Dolphin's menu on a folder's empty space: it has its Sort By and its
/// Change View Mode (action names "sort" and "view_mode"), which no menu on a
/// file has. Empty for any other menu: the dynamic pie stays.
bool isFolderViewMenu(const SourceMenu &menu);

/// The pie for it. The root is the hub, named after the folder.
Slice folderViewPie(const SourceMenu &menu);

} // namespace ticktock::contextpies
