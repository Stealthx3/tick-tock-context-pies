// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A category pie arranged in System Settings (maintainer, 2026-12-04).

#include "check.h"

#include <appiconpie.h>
#include <layout.h>

#include <string>
#include <vector>

using namespace ticktock::contextpies;

int main()
{
    AppTarget t;
    t.desktopId = "kate";
    t.name = "Kate";
    t.actions = {{"new-window", "New Window", ""}};
    Slice pie = appIconPie(t);
    const std::vector<Slice> catalog = pie.items;
    // Open moves from the top to 3 o'clock of four: its default follows.
    arrangeSlices(pie.items, catalog, {"item:info", "item:open", "empty", "item:edit"});
    CHECK(pie.items.size() == 4 && pie.items[0].id == "info" && pie.items[1].id == "open" && !pie.items[2].enabled);
    CHECK(pie.items[1].items.size() == 2 && pie.items[1].items[1].id != "open"); // 90 of two slots: 0 and 180, a tie keeps the first
    CHECK(engineAccepts(toMenuDocument(pie)));
    // At the bottom the default is at the bottom.
    Slice down = appIconPie(t);
    arrangeSlices(down.items, catalog, {"item:info", "item:open"});
    CHECK(down.items[1].items[1].id == "open");
    // Nothing known: the default.
    Slice same = appIconPie(t);
    arrangeSlices(same.items, catalog, {"item:nothing"});
    CHECK(same.items.size() == 6);
    return failures == 0 ? 0 : 1;
}
