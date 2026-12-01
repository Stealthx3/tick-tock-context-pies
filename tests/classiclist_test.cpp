// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// When a readable menu opens as the themed classic list (rule 2.41;
// ticktockrc [ContextMenus] Style and ListApps, decision 45/18).

#include "check.h"

#include <classiclist.h>

using namespace ticktock::contextpies;

int main()
{
    const ClassicListSettings none;
    CHECK(!opensAsClassicList(none, "org.kde.dolphin"));
    CHECK(opensAsClassicList(none, "org.kde.dolphin", true)); // Shift held on the right-click
    CHECK(!opensAsClassicList(none, ""));

    const ClassicListSettings everywhere{true, {}};
    CHECK(opensAsClassicList(everywhere, "org.kde.dolphin"));
    CHECK(opensAsClassicList(everywhere, "")); // an app with no desktop file id too

    const ClassicListSettings some{false, {"org.kde.dolphin", "org.kde.kate.desktop"}};
    CHECK(opensAsClassicList(some, "org.kde.dolphin"));
    CHECK(opensAsClassicList(some, "org.kde.dolphin.desktop")); // with or without ".desktop"
    CHECK(opensAsClassicList(some, "org.kde.kate"));
    CHECK(!opensAsClassicList(some, "org.kde.konsole"));
    CHECK(!opensAsClassicList(some, "org.kde")); // whole ids only
    CHECK(!opensAsClassicList(some, ""));
    CHECK(!opensAsClassicList(some, ".desktop"));

    CHECK(desktopIdStem("a.desktop") == "a");
    CHECK(desktopIdStem(".desktop") == ".desktop");
    CHECK(desktopIdStem("a") == "a");
    return failures == 0 ? 0 : 1;
}
