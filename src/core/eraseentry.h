// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Which entries of a tray app's menu erase something (artbook rule 2.29; the
// maintainer, 2026-12-18: Reset, Clear and Delete are pulled past the rim, as
// Quit is; Log out and Shut down are not). What counts and what is left out:
// docs/translation.md, "Entries that erase". C++ standard library only; the
// words of other languages come from the host (SourceMenu::eraseWords).

#pragma once

#include "contextmenu.h"

namespace ticktock::contextpies
{

/// Deletes, clears or resets something the app keeps, by the entry's icon or
/// action name, else its label. When that is not clear: false. Never a
/// submenu, a check or radio item.
bool isEraseEntry(const SourceItem &item, const EraseWords &words);

} // namespace ticktock::contextpies
