// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// Core layer of tick-tock-context-pies: C++ standard library only (KDE foundations p. 10).
// The translation of readable menus is in contextmenu.h, the slot memory in
// slotmemory.h and the window pie in windowpie.h.

#pragma once

#include <string_view>

namespace ticktock::contextpies
{
/// Version of this component's core library, for example "0.1.0".
std::string_view version() noexcept;
}
