// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "ticktock_contextpies.h"
#include "ticktock_contextpies_version.h"

namespace ticktock::contextpies
{
std::string_view version() noexcept
{
    return TICKTOCK_CONTEXTPIES_VERSION_STRING;
}
}
