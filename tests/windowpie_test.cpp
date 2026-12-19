// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The window pie against rules 2.40 and 5.18 and the atlas page (p. 72): eight
// slices in their clockwise order, Keep on top a flip slice, Close pulled past
// the rim, Move to… with its eight items, and dimming that keeps every slot.

#include <algorithm>
#include <functional>
#include "check.h"

#include <windowpie.h>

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

WindowState editor()
{
    WindowState w;
    w.window = "{9f3c}";
    w.title = "notes.md";
    w.app = "Editor";
    w.appId = "org.example.editor";
    w.canOpenNewWindow = true;
    w.desktops = {{"d1", "Desktop 1"}, {"d2", "Desktop 2"}, {"d3", "Desktop 3"}};
    w.currentDesktop = "d2";
    w.otherScreens = {"HDMI-1"};
    return w;
}
} // namespace

int main()
{
    {
        // The arrangement from System Settings (pie-layouts.md): moved
        // slices, an action from inside a category, a gap, an unknown entry.
        const WindowLayout layout{{"item:close", "empty", "item:fullscreen", "item:nonsense", "item:move-to"}, {"item:ungroup", "item:all-desktops"}};
        const Slice p = windowPie(editor(), layout);
        CHECK((ids(p) == std::vector<std::string>{"close", "gap-1", "fullscreen", "gap-3", "move-to"}));
        CHECK(!p.items[1].enabled && p.items[2].control == "flip" && p.items[0].items.size() == 2);
        CHECK((ids(p.items[4]) == std::vector<std::string>{"ungroup", "all-desktops"}));
        CHECK(engineAccepts(windowPieDocument(editor(), layout)));
        // Nothing of the pie's own: the default.
        CHECK(windowPie(editor(), WindowLayout{{"empty", "item:nonsense"}, {}}).items.size() == 8);
    }
    const Slice pie = windowPie(editor());
    CHECK(pie.label == "notes.md" && pie.description == "Editor");
    CHECK((ids(pie) == std::vector<std::string>{"maximize", "keep-on-top", "tile-right", "move-to", "close", "minimize", "tile-left", "new-window"}));

    // Categories (maintainer decision, docs/decisions.md 5): each slice's own
    // action is its default, in the slot in line with the slice.
    CHECK((ids(pie.items[0]) == std::vector<std::string>{"maximize", "fullscreen", "no-border"}));
    CHECK((ids(pie.items[1]) == std::vector<std::string>{"keep-on-top", "keep-below"}));
    CHECK((ids(pie.items[2]) == std::vector<std::string>{"tile-top-right", "tile-right", "tile-bottom-right"})); // 120 is nearest 90
    CHECK((ids(pie.items[4]) == std::vector<std::string>{"force-close", "close"})); // the bottom
    CHECK(pie.items[5].items.empty() && pie.items[5].actionType == windowactions::Minimize); // a plain slice
    CHECK((ids(pie.items[6]) == std::vector<std::string>{"tile-top-left", "tile-bottom-left", "tile-left"})); // 240 is nearest 270
    CHECK((ids(pie.items[7]) == std::vector<std::string>{"new-window", "shortcut", "rules"}));

    CHECK(pie.items[1].items[0].control == "flip" && !pie.items[1].items[0].checked);
    CHECK(pie.items[4].items[1].control == "pull" && pie.items[4].items[1].actionType == windowactions::Close);
    CHECK(pie.items[4].items[0].control == "pull" && pie.items[4].items[0].actionType == windowactions::ForceClose);
    CHECK(pie.items[2].items[1].actionArgs.at("side") == "right" && pie.items[6].items[2].actionArgs.at("side") == "left");
    CHECK(pie.items[2].items[0].actionArgs.at("side") == "top-right");
    CHECK(pie.items[7].items[0].actionArgs.at("app") == "org.example.editor");
    for (const auto &cat : pie.items) {
        for (const auto &s : cat.items) {
            if (s.items.empty()) {
                CHECK(s.actionArgs.at("window") == "{9f3c}");
            }
        }
    }

    // Every slice wears a glyph of Ember's, and no two side by side the same:
    // the quarters left and right did, and No border had none (icon audit,
    // 2026-12-18). A maximized window's Restore too.
    WindowState full = editor();
    full.maximized = true;
    full.hasMenuBar = true;
    for (const Slice &p : {pie, windowPie(full)}) {
        for (const Slice &cat : p.items) {
            CHECK(cat.icon.rfind("tt-", 0) == 0);
            std::vector<std::string> seen;
            for (const Slice &s : cat.items) {
                CHECK(s.icon.rfind("tt-", 0) == 0);
                CHECK(std::find(seen.begin(), seen.end(), s.icon) == seen.end());
                seen.push_back(s.icon);
            }
        }
    }
    CHECK(windowPie(full).items[0].icon == "tt-restore");

    const Slice &moveTo = pie.items[3];
    CHECK((ids(moveTo) == std::vector<std::string>{"all-desktops", "other-screen", "next-desktop", "new-desktop", "ungroup", "group-with", "previous-desktop", "choose-desktop"}));
    // Every slice of Move to… draws the icon set's glyph (edition 5.17, p. 18,
    // "Windows and desktops").
    for (const Slice &s : moveTo.items) {
        CHECK(s.icon.rfind("tt-", 0) == 0);
    }
    CHECK(moveTo.items[1].actionArgs.at("screen") == "HDMI-1" && moveTo.items[1].enabled);
    CHECK(moveTo.items[2].actionArgs.at("desktop") == "d3" && moveTo.items[6].actionArgs.at("desktop") == "d1");
    CHECK(!moveTo.items[4].enabled); // not grouped: Ungroup dimmed
    const Slice &choose = moveTo.items[7];
    CHECK(choose.items.size() == 3 && !choose.items[1].enabled && choose.items[0].enabled);
    CHECK(engineAccepts(windowPieDocument(editor())));

    // The menu bar (the maintainer's decision of 2026-12-17): only for a
    // window whose app can show and hide it, a flip slice in Maximize;
    // elsewhere no item at all.
    for (const auto &s : pie.items[0].items) {
        CHECK(s.id != "menu-bar");
    }
    {
        WindowState withBar = editor();
        withBar.hasMenuBar = true;
        withBar.menuBarShown = false;
        const Slice p = windowPie(withBar);
        CHECK((ids(p.items[0]) == std::vector<std::string>{"maximize", "fullscreen", "no-border", "menu-bar"}));
        const Slice &bar = p.items[0].items[3];
        CHECK(bar.control == "flip" && !bar.checked && bar.enabled && bar.icon == "tt-menubar" && bar.label == "Menu bar");
        CHECK(bar.actionType == windowactions::MenuBar && bar.actionArgs.at("window") == "{9f3c}");
        withBar.menuBarShown = true;
        CHECK(windowPie(withBar).items[0].items[3].checked);
        CHECK(engineAccepts(windowPieDocument(withBar)));
    }

    // A window that can do little keeps every slot, dimmed (rules 2.28, 2.30).
    WindowState fixed;
    fixed.window = "w";
    fixed.app = "Dialog";
    fixed.maximized = true;
    fixed.keepOnTop = true;
    fixed.canTile = false;
    fixed.canMinimize = false;
    fixed.desktops = {{"only", "Desktop 1"}};
    fixed.currentDesktop = "only";
    fixed.canCreateDesktop = false;
    const Slice small = windowPie(fixed);
    CHECK(small.label == "Dialog" && small.description.empty());
    CHECK(ids(small) == ids(pie) && ids(small.items[3]) == ids(moveTo));
    for (std::size_t c = 0; c < 8; ++c) {
        CHECK(ids(small.items[c]) == ids(pie.items[c]));
    }
    CHECK(small.items[0].label == "Restore" && small.items[1].items[0].checked);
    CHECK(!small.items[2].enabled); // no tiling at all: the category dims, in place
    CHECK(!small.items[5].enabled); // Minimize, dimmed in its slot
    CHECK(!small.items[7].items[0].enabled && small.items[7].enabled); // New window dimmed; Shortcut… still there
    const Slice &m = small.items[3];
    CHECK(!m.items[1].enabled && !m.items[2].enabled && !m.items[3].enabled && !m.items[6].enabled);
    CHECK(engineAccepts(windowPieDocument(fixed)));

    // Several other screens: Other screen opens them by name.
    WindowState two = editor();
    two.otherScreens = {"HDMI-1", "DP-2"};
    const Slice twoScreens = windowPie(two);
    const Slice &screens = twoScreens.items[3].items[1];
    CHECK((ids(screens) == std::vector<std::string>{"screen:HDMI-1", "screen:DP-2"}));
    CHECK(engineAccepts(windowPieDocument(two)));

    // The menu-bar pie: menus in the app's order, each a node.
    SourceMenu bar;
    bar.actionType = "dbusmenu.event";
    SourceItem file, edit;
    file.label = "File";
    edit.label = "Edit";
    SourceItem copy, quit;
    copy.label = "Copy";
    quit.label = "Quit";
    file.children = {quit};
    edit.children = {copy};
    bar.items = {edit, file};
    const Slice menuBar = menuBarPie(bar, {});
    CHECK(menuBar.id == "menubar" && (ids(menuBar) == std::vector<std::string>{"action:edit", "action:file"}));
    CHECK(engineAccepts(toMenuDocument(menuBar)));

    // No slice wears a bare back or forward chevron: "<" and ">" read as
    // Back and as a submenu's chevron (live walk LW-59).
    {
        int chevrons = 0;
        const std::function<void(const Slice &)> lint = [&](const Slice &s) {
            if (s.icon == "go-previous" || s.icon == "go-next") {
                ++chevrons;
                std::fprintf(stderr, "chevron icon on %s\n", s.id.c_str());
            }
            for (const auto &c : s.items) {
                lint(c);
            }
        };
        lint(windowPie(editor()));
        CHECK(chevrons == 0);
        std::string previousIcon;
        for (const auto &c : windowPie(editor()).items) {
            for (const auto &i : c.items) {
                if (i.id == "previous-desktop") {
                    previousIcon = i.icon;
                }
            }
        }
        CHECK(previousIcon == "tt-prevdesk"); // themes draws it; until then its label shows
    }

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("window pie: all checks passed\n");
    return 0;
}
