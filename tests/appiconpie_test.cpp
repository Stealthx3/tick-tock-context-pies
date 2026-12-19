// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The app-icon pie (atlas p. 70; approved 2026-12-02, docs/decisions.md 21):
// six categories in fixed places, each default in line, what the shell
// cannot do for the app left out, and empty categories dimmed in place.

#include "check.h"
#include "morecheck.h"

#include <appiconpie.h>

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

AppTarget kate()
{
    AppTarget t;
    t.desktopId = "org.kde.kate";
    t.name = "Kate";
    t.description = "Advanced Text Editor";
    t.icon = "kate";
    t.actions = {{"new-window", "New Window", "window-new"}, {"new-document", "New Document", "document-new"}};
    return t;
}
} // namespace

int main()
{
    // What the shell can do today: Open and the jump list, Info, Copy
    // launcher. No favorites store, Table, software center or menu editor.
    const Slice pie = appIconPie(kate());
    CHECK(pie.id == "app" && pie.label == "Kate" && pie.description == "Advanced Text Editor");
    // Six categories, clockwise from the top (rule 2.30: its own kind).
    CHECK((ids(pie) == std::vector<std::string>{"open", "pin", "info", "remove", "edit", "more"}));
    // Open at 0: Open in the slot nearest the top, the jump list after it.
    const Slice &open = pie.items[0];
    CHECK((ids(open) == std::vector<std::string>{"open", "action:new-window", "action:new-document"}));
    // The hub and Open are the app: they name it, so the look draws the
    // theme's icon for it (round 32, item 36). Its own actions keep theirs.
    CHECK(pie.appId == "org.kde.kate" && open.items[0].appId == "org.kde.kate" && open.items[1].appId.empty());
    CHECK(appIconPieDocument(kate()).find("\"appId\":\"org.kde.kate\"") != std::string::npos);
    CHECK(open.items[1].actionType == appactions::Action && open.items[1].actionArgs.at("action") == "new-window"
          && open.items[1].actionArgs.at("app") == "org.kde.kate");
    // Nothing to pin to, nothing to uninstall with: dimmed in
    // place. More has all the others.
    CHECK(!pie.items[1].enabled && pie.items[1].items.empty());
    CHECK(!pie.items[3].enabled && moreHoldsEverything(pie, {}));
    CHECK((ids(pie.items[2]) == std::vector<std::string>{"info"}));
    CHECK((ids(pie.items[4]) == std::vector<std::string>{"copy-launcher"}));
    CHECK(engineAccepts(appIconPieDocument(kate())));

    // Everything offered: each default in line with its category.
    AppTarget all = kate();
    all.canFavorite = true;
    all.favorite = true;
    all.canAddToTable = true;
    all.canVersionSource = true;
    all.canUninstall = true;
    all.canEdit = true;
    const Slice full = appIconPie(all);
    // Pin at 60: Add to Favorites (a flip slice, checked) nearest 60 of two
    // slots (0, 180).
    CHECK((ids(full.items[1]) == std::vector<std::string>{"favorite", "add-to-table"}));
    CHECK(full.items[1].items[0].control == "flip" && full.items[1].items[0].checked);
    // Info at 120: Info nearest 120 of two slots (0, 180 -> 180).
    CHECK((ids(full.items[2]) == std::vector<std::string>{"version-source", "info"}));
    // Remove at 180: Uninstall…, pulled past the rim.
    CHECK(full.items[3].items.size() == 1 && full.items[3].items[0].id == "uninstall" && full.items[3].items[0].control == "pull");
    // Edit at 240: Edit application… nearest 240 of two slots (0, 180 -> 180).
    CHECK((ids(full.items[4]) == std::vector<std::string>{"copy-launcher", "edit"}));
    CHECK(engineAccepts(appIconPieDocument(all)));

    // A Table launcher: More holds Widget actions, with the Table's own
    // app string.
    AppTarget launcher = kate();
    launcher.launcher = "org.kde.kate.desktop";
    const Slice l = appIconPie(launcher);
    CHECK(l.items[5].enabled && moreHoldsEverything(l, {"widget-actions"}));
    for (const auto &s : l.items[5].items) {
        CHECK(s.id != "widget-actions" || (s.actionType == appactions::WidgetActions && s.actionArgs.at("app") == "org.kde.kate.desktop"));
    }
    CHECK(engineAccepts(appIconPieDocument(launcher)));

    // An app with no name still names the hub (the engine wants it).
    AppTarget unnamed;
    unnamed.desktopId = "tt-tool";
    CHECK(appIconPie(unnamed).label == "tt-tool");
    CHECK(engineAccepts(appIconPieDocument(unnamed)));

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("app-icon pie: all checks passed\n");
    return 0;
}
