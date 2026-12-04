// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A fixed pie as arranged in System Settings (tick-tock-themes
// docs/pie-layouts.md; ticktockrc [Layouts] <pie id>). C++ standard library only.

#pragma once

#include "contextmenu.h"

#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// Puts `level`'s slices in the order of `entries` ("item:<id>" or "empty" per
/// slot, clockwise from the top), taking them from `catalog` (nested items
/// too). "empty", an unknown entry or a repeat leaves a disabled slot, so the
/// others keep their directions. A category that moves turns its default to
/// its new direction. No entries, more than eight, or none of the pie's own
/// slices: `level` is left as it is.
void arrangeSlices(std::vector<Slice> &level, const std::vector<Slice> &catalog, const std::vector<std::string> &entries);

} // namespace ticktock::contextpies
