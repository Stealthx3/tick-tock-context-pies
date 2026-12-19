// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The game-tile pie (atlas p. 71; approved 2026-12-02, docs/decisions.md
// 22): eight categories in fixed places, filled from a game library's own
// menu, each default in line, Remove pulled, what is not offered dimmed.

#include "check.h"
#include "morecheck.h"

#include <gamepie.h>

#include <string>
#include <vector>

using namespace ticktock::contextpies;

namespace
{
std::vector<std::string> ids(const Slice &s)
{
    std::vector<std::string> out;
    for (const auto &i : s.items) {
        out.push_back(i.id);
    }
    return out;
}

SourceItem app(const std::string &label)
{
    SourceItem i;
    i.label = label;
    i.ref = label;
    return i;
}

SourceMenu library()
{
    SourceMenu m;
    m.title = "Orbit Cafe";
    m.actionType = "dbusmenu.event";
    SourceItem favorite = app("Favorite");
    favorite.toggle = Toggle::Check;
    m.items = {app("Launch Options"), app("Play"), app("Achievements"), app("Details"), favorite, app("Hide"), app("Controller Layout"),
               app("Uninstall"), app("Delete Saves"), app("Share Clip"), app("Screenshots"), app("Browse Files"), app("Check for Updates"),
               app("Desktop Shortcut")};
    return m;
}
} // namespace

int main()
{
    const Slice pie = gamePie(gameTarget(library()));
    CHECK(pie.id == "game" && pie.label == "Orbit Cafe");
    CHECK((ids(pie) == std::vector<std::string>{"play", "details", "mark", "controls", "remove", "share", "manage", "more"}));
    // Play at 0: Play in the slot nearest the top, Launch options after it.
    CHECK((ids(pie.items[0]) == std::vector<std::string>{"action:play", "action:launch-options"}));
    // Details at 45: Details nearest 45 of two slots (0, 180 -> 0).
    CHECK((ids(pie.items[1]) == std::vector<std::string>{"action:details", "action:achievements"}));
    // Mark at 90: Favorite (a flip slice) nearest 90 (0, 180: tie, the first).
    CHECK(pie.items[2].items.size() == 2 && pie.items[2].items[0].id == "action:favorite" && pie.items[2].items[0].control == "flip");
    CHECK((ids(pie.items[3]) == std::vector<std::string>{"action:controller-layout"}));
    // Remove at 180: Uninstall nearest 180, both pulled past the rim.
    const Slice &remove = pie.items[4];
    CHECK((ids(remove) == std::vector<std::string>{"action:delete-saves", "action:uninstall"}));
    CHECK(remove.items[0].control == "pull" && remove.items[1].control == "pull");
    // Share at 225: Share clip nearest 225 (0, 180 -> 180).
    CHECK((ids(pie.items[5]) == std::vector<std::string>{"action:screenshots", "action:share-clip"}));
    // Manage at 270: Files nearest 270 (0, 180: tie, the first).
    CHECK(pie.items[6].items.size() == 2 && pie.items[6].items[0].id == "action:browse-files");
    // More: every entry.
    CHECK(moreHoldsEverything(pie, {"action:desktop-shortcut"}));
    CHECK(engineAccepts(gamePieDocument(gameTarget(library()))));

    // A library that offers only Play: the rest dimmed in their slots; an
    // untitled game still names its hub.
    SourceMenu few;
    few.items = {app("Play")};
    const Slice f = gamePie(gameTarget(few));
    CHECK(f.label == "Game" && f.items[0].enabled);
    for (std::size_t c = 1; c < 7; ++c) {
        CHECK(!f.items[c].enabled);
    }
    CHECK(f.items[7].enabled && moreHoldsEverything(f, {})); // Play, here too
    CHECK(engineAccepts(gamePieDocument(gameTarget(few))));

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("game-tile pie: all checks passed\n");
    return 0;
}
