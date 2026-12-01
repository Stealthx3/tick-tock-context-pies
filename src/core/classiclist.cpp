// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "classiclist.h"

#include <algorithm>

namespace ticktock::contextpies
{

std::string_view desktopIdStem(std::string_view id)
{
    constexpr std::string_view suffix = ".desktop";
    if (id.size() > suffix.size() && id.substr(id.size() - suffix.size()) == suffix) {
        id.remove_suffix(suffix.size());
    }
    return id;
}

bool opensAsClassicList(const ClassicListSettings &settings, std::string_view app, bool asked)
{
    if (asked || settings.systemWide) {
        return true;
    }
    const std::string_view stem = desktopIdStem(app);
    if (stem.empty()) {
        return false;
    }
    return std::any_of(settings.apps.begin(), settings.apps.end(), [stem](const std::string &listed) {
        return desktopIdStem(listed) == stem;
    });
}

} // namespace ticktock::contextpies
