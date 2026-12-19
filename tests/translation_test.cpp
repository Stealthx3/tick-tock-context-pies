// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Translating source menus into the menu model (rules 2.20 to 2.31): stable
// ids compatible with the Table's widget actions, anchored verbs, check items
// and radio groups, dimmed items in their slots, destructive items pulled
// past the rim, and slices keeping their places across uses of the same app.

#include "check.h"

#include <contextmenu.h>
#include <quitentry.h>
#include <slotmemory.h>

#include <string>
#include <vector>

using namespace ticktock::contextpies;

namespace
{
SourceItem item(const std::string &label, const std::string &ref = {}, const std::string &name = {})
{
    SourceItem i;
    i.label = label;
    i.ref = ref;
    i.name = name;
    return i;
}

SourceItem separator()
{
    SourceItem i;
    i.kind = SourceItem::Kind::Separator;
    return i;
}

std::vector<std::string> ids(const Slice &s)
{
    std::vector<std::string> out;
    for (const auto &i : s.items) {
        out.push_back(i.id);
    }
    return out;
}

const Slice *find(const Slice &s, const std::string &id)
{
    for (const auto &i : s.items) {
        if (i.id == id) {
            return &i;
        }
    }
    return nullptr;
}

SourceMenu trayMenu(int run)
{
    // The same tray app on two runs: DBusMenu item ids change, labels do not.
    SourceMenu m;
    m.title = "Sync";
    m.description = "Up to date";
    m.actionType = "dbusmenu.event";
    m.actionArgs = {{"service", ":1.42"}, {"path", "/MenuBar"}};
    auto ref = [run](int n) {
        return std::to_string(run * 100 + n);
    };
    SourceItem pause = item("Pause sync", ref(1));
    pause.toggle = Toggle::Check;
    m.items = {item("Open folder", ref(2)), pause, separator(), item("Settings", ref(3)), item("Quit", ref(4))};
    return m;
}

void mnemonicsAndKeys()
{
    CHECK(stripMnemonic("_Quit", '_') == "Quit");
    CHECK(stripMnemonic("Save __as", '_') == "Save _as");
    CHECK(stripMnemonic("&Open && close", '&') == "Open & close");

    // The Table's scheme (tick-tock-table#15): name, else label; repeats numbered.
    const auto keys = actionKeys({{"", "Save"}, {"", "Save"}, {"refresh", "Refresh"}, {"", "Save"}});
    CHECK((keys == std::vector<std::string>{"Save", "Save#2", "refresh", "Save#3"}));
    CHECK(slug("Save#2") == "save-2");
    CHECK(slug("Open with…") == "open-with…");
    CHECK(slug("?!") == "action");

    // A widget action "Ping" gets the id the Table gives it.
    SourceMenu m;
    m.actionType = "widget.action";
    m.items = {item("Ping")};
    const Slice root = translate(m, {});
    CHECK(root.items.size() == 1 && root.items[0].id == "action:ping");
    CHECK(root.items[0].actionArgs.at("action") == "Ping");
}

void trayPie()
{
    TranslateOptions o;
    o.app = "org.example.sync";
    o.targetKind = "tray";
    const Slice root = translate(trayMenu(1), o);
    CHECK(root.label == "Sync" && root.description == "Up to date");
    // Four slices at 12, 3, 6 and 9: Quit takes the bottom (rule 2.29).
    CHECK((ids(root) == std::vector<std::string>{"action:open-folder", "action:pause-sync", "action:quit", "action:settings"}));
    const Slice *quit = find(root, "action:quit");
    CHECK(quit && quit->control == "pull" && quit->icon == "tt-quit");
    CHECK(quit && quit->actionType == "dbusmenu.event" && quit->actionArgs.at("ref") == "104" && quit->actionArgs.at("service") == ":1.42");
    const Slice *pause = find(root, "action:pause-sync");
    CHECK(pause && pause->control == "flip" && !pause->checked);
    CHECK(find(root, "action:settings")->separatorBefore);
    CHECK(engineAccepts(toMenuDocument(root)));
}

void anchoredVerbs()
{
    SourceMenu m;
    m.actionType = "test";
    SourceItem open = item("Open");
    open.role = Role::Default;
    SourceItem copy = item("Copy");
    SourceItem paste = item("Paste", {}, "edit_paste");
    SourceItem trash = item("Move to Trash");
    trash.icon = "user-trash";
    m.items = {copy, item("Rename"), paste, trash, open, item("Info")};
    const Slice root = translate(m, {});
    // Six slots at 0, 60, 120, 180, 240 and 300 degrees: the default at the
    // top, destructive at the bottom, Copy and Paste on the slot nearest 9
    // and 3 o'clock (rule 2.31); Rename and Info fill the rest in order.
    CHECK((ids(root) == std::vector<std::string>{"action:open", "action:edit-paste", "action:rename", "action:move-to-trash", "action:copy", "action:info"}));
    CHECK(root.items[1].icon == "tt-paste" && root.items[4].icon == "tt-copy");
    CHECK(root.items[3].control == "pull");

    // Eight slices: exactly 3 and 9 o'clock.
    m.items = {item("A"), copy, item("B"), item("C"), paste, item("D"), item("E"), item("F")};
    const Slice eight = translate(m, {});
    CHECK(eight.items[2].id == "action:edit-paste");
    CHECK(eight.items[6].id == "action:copy");

    // A fan (rule 2.37): default first, destructive at the far end, important next.
    SourceItem important = item("Important");
    important.priority = Priority::High;
    m.items = {item("Quit"), item("Plain"), important, open};
    TranslateOptions fan;
    fan.shape = Shape::Fan;
    CHECK((ids(translate(m, fan)) == std::vector<std::string>{"action:open", "action:important", "action:plain", "action:quit"}));
}

void statesAndGroups()
{
    SourceMenu m;
    m.actionType = "test";
    SourceItem hidden = item("Resume");
    hidden.visible = false;
    SourceItem off = item("Disabled");
    off.enabled = false;
    SourceItem low = item("Low"), mid = item("Medium"), high = item("High");
    for (auto *r : {&low, &mid, &high}) {
        r->toggle = Toggle::Radio;
    }
    mid.checked = true;
    SourceItem section;
    section.kind = SourceItem::Kind::Section;
    section.label = "Quality";
    m.items = {hidden, off, section, low, mid, high};
    const Slice root = translate(m, {});
    CHECK(root.items.size() == 3);
    CHECK(!root.items[0].enabled && !root.items[1].enabled); // dimmed in their slots (rule 2.28)
    const Slice &group = root.items[2];
    CHECK(group.id == "choice:quality" && group.label == "Quality" && group.description == "Medium" && group.section == "Quality");
    CHECK(group.items.size() == 3 && group.items[1].checked && group.items[1].control == "flip" && !group.items[0].checked);
    CHECK(engineAccepts(toMenuDocument(root)));

    // A submenu, and labels that need JSON escaping.
    SourceItem sub = item("More \"things\"\\");
    sub.children = {item("Inner\nline"), item("Tab\there")};
    m.items = {sub};
    const Slice withSub = translate(m, {});
    CHECK(withSub.items.size() == 1 && withSub.items[0].items.size() == 2 && withSub.items[0].actionType.empty());
    CHECK(engineAccepts(toMenuDocument(withSub)));

    // More than eight of a list: the app's order, no anchors (the engine
    // makes a reel). More than eight of a menu: tests/commonfirst_test.cpp.
    m.items.clear();
    for (const char *l : {"P", "B", "C", "D", "E", "F", "G", "H", "Z"}) {
        m.items.push_back(item(l));
    }
    const Slice reel = translate(m, {});
    CHECK(reel.items.size() == 9 && reel.items[0].id == "action:p" && reel.items[8].id == "action:z");
}

/// How a tray menu's one entry comes out, in an app titled "Sample Player"
/// whose item Id says nothing and whose program is "sample-player".
Slice trayEntry(SourceItem entry, const std::string &title = "Sample Player", std::vector<std::string> words = {})
{
    SourceMenu m;
    m.title = title;
    m.actionType = "test";
    m.quitWords = std::move(words);
    m.appNames = {"sample-player"};
    m.items = {std::move(entry), item("Open")};
    TranslateOptions o;
    o.app = "status_icon_1";
    o.targetKind = "tray";
    o.shape = Shape::Fan;
    const Slice root = translate(m, o);
    const bool last = root.items[1].label != "Open";
    const Slice &slice = root.items[last ? 1 : 0];
    CHECK(last == (slice.control == "pull")); // a pull sits at the far end, the rest stay first
    return slice;
}

bool pulled(const std::string &label, const std::string &title = "Sample Player", std::vector<std::string> words = {})
{
    const Slice slice = trayEntry(item(label), title, std::move(words));
    CHECK((slice.control == "pull") == (slice.icon == "tt-quit"));
    return slice.control == "pull";
}

void quitWordings()
{
    // The word alone, as each toolkit writes it.
    for (const char *l : {"Quit", "Exit", "quit", "EXIT", "Quit…", "Exit...", "Quit "}) {
        CHECK(pulled(l));
    }
    CHECK(pulled(stripMnemonic("_Quit", '_')));
    // With the app's name: case, spaces, punctuation and a version aside.
    for (const char *l : {"Quit Sample Player", "Exit Sample Player", "Exit sample-player", "Exit SamplePlayer", "Exit Sample Player 2.1", "Exit Sample Player v3",
                          "Exit Sample", "Exit Sample Player Desktop", "Exit the application", "Exit program"}) {
        CHECK(pulled(l));
    }
    CHECK(pulled("Exit Sample Player", "Status icon")); // known by its program only
    CHECK(pulled("Exit Sample Player", "Sample Player 2.1"));
    // A tray's "Quit <Some Name>", whatever the app calls itself.
    CHECK(pulled("Quit Other Name"));
    // Not Quit: leaving something inside the app, a sentence, another word.
    for (const char *l : {"Exit Nodes", "Exit Other Name", "Exit full screen", "Exit Full Screen", "Exit Fullscreen", "Quit Full Screen", "Quit Kiosk Mode",
                          "Exit Sample Player mode", "Quit and install the update", "Quit when the download is done", "Quitter", "Exited", "Exits", "Exit 2",
                          "About Quit", "Sample Player", "Log Out", "Restart Sample Player", "Close"}) {
        CHECK(!pulled(l));
    }
    SourceItem nodes = item("Exit Nodes");
    nodes.icon = "globe";
    CHECK(trayEntry(nodes).icon == "globe" && trayEntry(nodes).control.empty());

    // By icon or name, whatever the label says.
    for (const char *icon : {"application-exit", "application-exit-symbolic", "gtk-quit", "gtk-quit-symbolic"}) {
        SourceItem i = item("Ende");
        i.icon = icon;
        CHECK(trayEntry(i).control == "pull");
        i.label = "Exit Full Screen";
        CHECK(isPlainQuit(i) == false);
    }
    for (const char *name : {"file_quit", "quit", "actionQuit", "action_Exit", "app.quit"}) {
        CHECK(trayEntry(item("Ende", {}, name)).control == "pull");
    }
    CHECK(trayEntry(item("Ende")).control.empty());

    // In the person's language, from the words the host hands over: KDE's and
    // GTK's word, Qt's phrase with the app's name.
    const std::vector<std::string> german{"Beenden", "%1 beenden"};
    CHECK(pulled("Beenden", "Sample Player", german) && !pulled("Beenden"));
    CHECK(pulled("Sample Player beenden", "Sample Player", german));
    CHECK(pulled("Quit Sample Player", "Sample Player", german)); // an app with no translation
    CHECK(!pulled("Vollbild beenden", "Sample Player", german));
    CHECK(!pulled("Beendende", "Sample Player", german));
    CHECK(pulled("Salir de Sample Player", "Sample Player", {"Salir", "Salir de %1"}));
    CHECK(!pulled("Salir de la pantalla completa", "Sample Player", {"Salir", "Salir de %1"}));
    const std::vector<std::string> japanese{"終了(Q)", "%1 を終了"};
    CHECK(pulled("終了(Q)", "Sample Player", japanese) && pulled("終了", "Sample Player", japanese));
    CHECK(pulled("Sample Playerを終了", "Sample Player", japanese));

    // Never a submenu (also one whose items never came), a check or a radio item.
    SourceItem sub = item("Quit Sample Player");
    sub.children = {item("Now"), item("Later")};
    CHECK(trayEntry(sub).control.empty() && trayEntry(sub).items.size() == 2);
    SourceItem late = item("Quit");
    late.submenu = true;
    CHECK(trayEntry(late).control.empty());
    for (const Toggle t : {Toggle::Check, Toggle::Radio}) {
        SourceItem check = item("Quit Sample Player");
        check.toggle = t;
        CHECK(trayEntry(check).control == "flip");
    }

    // Only a tray menu's first level takes "Quit <Some Name>"; with the app's
    // own name it counts anywhere.
    SourceMenu m;
    m.title = "Sample Player";
    m.actionType = "test";
    m.items = {item("Quit Other Name"), item("Quit Sample Player")};
    TranslateOptions o;
    o.targetKind = "menubar";
    const Slice bar = translate(m, o);
    CHECK(find(bar, "action:quit-other-name")->control.empty() && find(bar, "action:quit-sample-player")->control == "pull");
    o.targetKind = "tray";
    SourceItem more = item("More");
    more.children = {item("Quit Other Name"), item("Open")};
    m.items = {more};
    CHECK(translate(m, o).items[0].items[0].control.empty());

    // The host looks the program's name up only when a wording needs it.
    CHECK(quitNeedsAppName({item("Open"), item("Exit Nodes")}, {}));
    CHECK(quitNeedsAppName({more}, {}));
    CHECK(quitNeedsAppName({item("Sample Player beenden")}, german));
    CHECK(!quitNeedsAppName({item("Open"), item("Quit"), item("Beenden")}, german));
}

bool erased(const std::string &label)
{
    const Slice slice = trayEntry(item(label));
    CHECK(slice.icon != "tt-quit");
    return slice.control == "pull";
}

/// What erases something in a tray menu (the maintainer, 2026-12-18).
void eraseWordings()
{
    for (const char *l : {"Delete", "Delete…", "Delete Work Profile", "Clear", "Clear history", "Clear History...", "Clear all", "Clear recent messages", "CLEAR CACHE",
                          "Clear clipboard", "Clear log", "Reset", "Reset…", "Reset settings", "Reset to defaults", "Reset all statistics"}) {
        CHECK(erased(l));
    }
    // Not erasing, or not clear: an ordinary slice. Log out and Shut down
    // were not chosen.
    for (const char *l : {"Reset zoom", "Clear selection", "Clear filter", "Clear search history filter", "Reset view", "Reset window position", "Clear badge",
                          "Clear status", "Reset timer", "Reset password", "Clear Sky", "Remove from favorites", "Remove account", "Forget network", "Log out",
                          "Sign out", "Shut down", "Restart app", "Deleted items", "Undelete", "Show deleted", "Cleared", "Settings", "Empty", "Turn off"}) {
        CHECK(!erased(l));
    }
    // By icon or name, in any language.
    const auto with = [](const char *label, const char *name, const char *icon) {
        SourceItem i = item(label, {}, name);
        i.icon = icon;
        return trayEntry(i).control == "pull";
    };
    for (const char *icon : {"edit-clear-history", "edit-clear-history-symbolic", "edit-delete", "trash-empty", "user-trash"}) {
        CHECK(with("Verlauf", "", icon));
    }
    for (const char *name : {"clear_history", "actionClearHistory", "clear-all", "edit_delete", "delete_profile", "resetSettings", "app.clear-cache"}) {
        CHECK(with("Verlauf", name, ""));
    }
    for (const char *icon : {"edit-clear", "edit-reset", "view-refresh"}) {
        CHECK(!with("Verlauf", "", icon)); // also on filters and views
    }
    CHECK(!with("Verlauf", "reset_zoom", "") && !with("Verlauf", "clear", "") && !with("Clear filter", "", "edit-clear-history"));
    // In the person's language: the word alone.
    SourceMenu m;
    m.actionType = "test";
    m.eraseWords = {{"Löschen"}, {"Alles löschen"}, {"Zurücksetzen"}};
    for (const char *l : {"Löschen", "Profil löschen", "Alles löschen", "Zurücksetzen…", "Zoom zurücksetzen", "Filter löschen", "Abmelden"}) {
        m.items.push_back(item(l));
    }
    TranslateOptions o;
    o.targetKind = "tray";
    const Slice tray = translate(m, o);
    for (const auto &[id, pull] : std::vector<std::pair<std::string, bool>>{{"action:löschen", true}, {"action:profil-löschen", false}, {"action:alles-löschen", true},
                                                                             {"action:zurücksetzen…", true}, {"action:zoom-zurücksetzen", false},
                                                                             {"action:filter-löschen", false}, {"action:abmelden", false}}) {
        CHECK(find(tray, id) && (find(tray, id)->control == "pull") == pull);
    }
    // Only in a tray menu, and never a submenu or a switch.
    o.targetKind = "qmenu";
    m.items = {item("Clear history"), item("Open")};
    CHECK(find(translate(m, o), "action:clear-history")->control.empty());
    o.targetKind = "tray";
    SourceItem sub = item("Clear"), check = item("Clear history");
    sub.children = {item("Clear cache"), item("Back")};
    check.toggle = Toggle::Check;
    m.items = {sub, check};
    const Slice nested = translate(m, o);
    CHECK(find(nested, "action:clear")->control.empty() && find(nested, "action:clear-history")->control == "flip");
    CHECK(find(*find(nested, "action:clear"), "action:clear-cache")->control == "pull");
    // Beside Quit, which keeps its place: the bottom, a fan's far end. No
    // icon of its own is its label, not the trash.
    m.title = "Sample Player";
    m.items = {item("Clear history"), item("Open"), item("Quit"), item("Settings"), item("About"), item("Help")};
    const Slice ring = translate(m, o);
    CHECK(ring.items[3].id == "action:quit" && ring.items[2].id == "action:clear-history" && ring.items[2].icon.empty());
    o.shape = Shape::Fan;
    CHECK((ids(translate(m, o)) == std::vector<std::string>{"action:open", "action:settings", "action:about", "action:help", "action:clear-history", "action:quit"}));
    CHECK(engineAccepts(toMenuDocument(ring)));
}

/// The places of a tray's Quit, and the classic list's order.
void quitPlaces()
{
    SourceMenu m;
    m.title = "Sample Player";
    m.actionType = "test";
    m.items = {item("Quit Sample Player"), item("Open"), item("Delete"), item("Exit Nodes")};
    TranslateOptions o;
    o.app = "status_icon_1";
    o.targetKind = "tray";
    // A ring of four: Quit at 6 o'clock, before Delete.
    CHECK(translate(m, o).items[2].id == "action:quit-sample-player");
    std::swap(m.items[0], m.items[2]);
    CHECK(translate(m, o).items[2].id == "action:quit-sample-player");
    // A fan: the far end, after Delete.
    std::swap(m.items[0], m.items[2]);
    o.shape = Shape::Fan;
    CHECK((ids(translate(m, o)) == std::vector<std::string>{"action:open", "action:exit-nodes", "action:delete", "action:quit-sample-player"}));
    // The classic list keeps the app's order, with the pull.
    o.appOrder = true;
    const Slice list = translate(m, o);
    CHECK((ids(list) == std::vector<std::string>{"action:quit-sample-player", "action:open", "action:delete", "action:exit-nodes"}));
    CHECK(list.items[0].control == "pull" && list.items[0].icon == "tt-quit");
}

/// Slot memory from versions that took "Quit <the app>" for an ordinary slice.
void quitInOldMemory()
{
    const std::string old =
        "ticktock-context-pie-slots 1\n[status_icon_1|tray|]\n"
        "action:quit-sample-player-2-1\tQuit Sample Player 2.1\t\t0\t1\t0\t0\n"
        "action:open\tOpen\t\t0\t1\t0\t0\naction:settings\tSettings\t\t0\t1\t0\t0\n";
    const std::string key = "status_icon_1|tray|";
    for (const Shape shape : {Shape::Fan, Shape::Ring}) {
        const std::size_t quitAt = shape == Shape::Fan ? 2 : 1; // three slots: 120 degrees, the first of the two nearest 6 o'clock
        SourceMenu m;
        m.title = "Sample Player";
        m.actionType = "test";
        m.items = {item("Quit Sample Player 2.1"), item("Open"), item("Settings")};
        TranslateOptions o;
        o.app = "status_icon_1";
        o.targetKind = "tray";
        o.shape = shape;
        SlotMemory memory;
        o.memory = &memory;
        // Still in the menu: it leaves its old place at once.
        CHECK(memory.load(old));
        Slice pie = translate(m, o);
        CHECK(pie.items.size() == 3 && pie.items[quitAt].control == "pull" && pie.items[quitAt].id == "action:quit-sample-player-2-1");
        CHECK(ids(translate(m, o)) == ids(pie));
        CHECK(memory.level(key)[0].role == int(Role::Destructive) && memory.level(key)[0].icon == "tt-quit");
        // Renamed since (a new version in it): one Quit, not a dimmed twin beside it.
        CHECK(memory.load(old));
        m.items[0] = item("Quit Sample Player 2.2");
        pie = translate(m, o);
        CHECK(pie.items.size() == 3 && pie.items[quitAt].id == "action:quit-sample-player-2-2" && pie.items[quitAt].enabled);
        CHECK(memory.level(key).size() == 3);
        CHECK(engineAccepts(toMenuDocument(pie)));
        // Gone for now: dimmed, where a Quit sits.
        CHECK(memory.load(old));
        m.items.erase(m.items.begin());
        pie = translate(m, o);
        CHECK(pie.items.size() == 3 && pie.items[quitAt].id == "action:quit-sample-player-2-1" && !pie.items[quitAt].enabled && pie.items[quitAt].icon == "tt-quit");
    }
}

void slicesKeepTheirPlaces()
{
    SlotMemory memory;
    TranslateOptions o;
    o.app = "org.example.sync";
    o.targetKind = "tray";
    o.memory = &memory;

    const Slice first = translate(trayMenu(1), o);
    // A second run of the app: new DBusMenu ids, same slices in the same places.
    const Slice second = translate(trayMenu(2), o);
    CHECK(ids(first) == ids(second));
    CHECK(second.items[2].actionArgs.at("ref") == "204");

    // This time the app leaves Pause sync out: it stays in its slot, dimmed.
    SourceMenu without = trayMenu(3);
    without.items.erase(without.items.begin() + 1);
    const Slice third = translate(without, o);
    CHECK(ids(third) == ids(first));
    const Slice *pause = find(third, "action:pause-sync");
    CHECK(pause && !pause->enabled && pause->label == "Pause sync" && pause->actionType.empty());
    CHECK(engineAccepts(toMenuDocument(third)));

    // A new item joins the ring; from then on the layout holds.
    SourceMenu grown = trayMenu(4);
    grown.items.insert(grown.items.begin(), item("Share"));
    const Slice fourth = translate(grown, o);
    CHECK(fourth.items.size() == 5);
    CHECK(fourth.items[0].id == "action:open-folder"); // first seen, first placed
    const Slice fifth = translate(grown, o);
    CHECK(ids(fourth) == ids(fifth));

    // Saved and read back, the memory gives the same pie.
    SlotMemory reloaded;
    CHECK(reloaded.load(memory.save()));
    CHECK(reloaded == memory);
    TranslateOptions again = o;
    again.memory = &reloaded;
    CHECK(ids(translate(grown, again)) == ids(fifth));

    // Kept per app: another app starts fresh.
    TranslateOptions other = o;
    other.app = "org.example.other";
    CHECK(translate(trayMenu(1), other).items.size() == 4);

    CHECK(!reloaded.load("not the format"));
    CHECK(!reloaded.levels().empty()); // a refused load keeps what it had
}

/// KDE's hamburger menu, hidden while the window shows its button, is no item
/// of a context menu, and a slot an older version gave it is free again.
void noHiddenWindowMenu()
{
    SourceMenu m;
    m.actionType = "test";
    SourceItem window = item("Menu");
    window.icon = "application-menu";
    window.visible = false;
    m.items = {window, item("Create New"), item("Properties")};
    SlotMemory memory;
    TranslateOptions o;
    o.app = "files";
    o.targetKind = "qmenu";
    o.memory = &memory;
    SourceMenu before = m;
    before.items[0].icon.clear(); // as it was remembered: a hidden item keeps its slot
    CHECK(translate(before, o).items.size() == 3);
    const Slice pie = translate(m, o);
    CHECK(pie.items.size() == 2 && pie.items[0].id == "action:create-new" && pie.items[1].id == "action:properties");
    CHECK(translate(m, o).items.size() == 2);
    // Shown, with what is in it, it stays.
    m.items[0].visible = true;
    m.items[0].children = {item("File")};
    CHECK(translate(m, {}).items.size() == 3);
}

void unlabelledItems()
{
    // Real menus carry items a pie cannot show: Dolphin's context menu has an
    // action with no text and no name (an embedded widget). It is left out,
    // and the menu stays readable for the engine.
    SourceMenu m;
    m.actionType = "test";
    SourceItem widget; // no label, no name
    SourceItem unnamedSub;
    unnamedSub.children = {item("Inner")};
    SourceItem save = item("Save"), saveLower = item("save");
    save.toggle = saveLower.toggle = Toggle::Radio;
    m.items = {item("Open"), widget, unnamedSub, save, saveLower};
    const Slice root = translate(m, {});
    CHECK(root.items.size() == 3);
    for (const auto &s : root.items) {
        CHECK(!s.label.empty());
    }
    CHECK(engineAccepts(toMenuDocument(root)));
}

/// The hub and the list's header name what the menu is for (rules 2.19,
/// 2.42), not the window: a file's list (Shift and right-click), a drop's ring.
void namesTheTarget()
{
    SourceMenu m;
    m.title = "Documents";
    m.actionType = "test";
    m.items = {item("Move Here"), item("Copy Here")};
    TranslateOptions list;
    list.appOrder = true;
    for (const TranslateOptions &o : {TranslateOptions{}, list}) {
        SourceMenu one = m;
        one.selection = {"Letter.txt"};
        one.selectionCount = 1;
        Slice root = translate(one, o);
        CHECK(root.label == "Letter.txt" && root.description == "Documents");
        one.selectionCount = 3; // the app may give only the first names
        root = translate(one, o);
        CHECK(root.label == "3 items" && root.description == "Documents");
        CHECK(engineAccepts(toMenuDocument(root)));
        root = translate(m, o);
        CHECK(root.label == "Documents" && root.description.empty());
        // A selected text is one line, and cut.
        one.selection = {"one line\nand another, longer than the forty characters a hub has"};
        one.selectionCount = 1;
        root = translate(one, o);
        CHECK(root.label == "one line and another, longer than the fo\xe2\x80\xa6");
    }
}

void menuBar()
{
    SourceMenu bar;
    bar.title = "Writer";
    bar.actionType = "dbusmenu.event";
    SourceItem file = item("File"), edit = item("Edit"), help = item("Help");
    file.children = {item("Open"), item("Quit")};
    edit.children = {item("Copy"), item("Undo"), item("Paste"), item("Find")};
    help.children = {item("About")};
    bar.items = {file, edit, help};
    TranslateOptions o;
    // translate() with anchorFirstLevel off is what menuBarPie() uses.
    o.anchorFirstLevel = false;
    const Slice root = translate(bar, o);
    CHECK((ids(root) == std::vector<std::string>{"action:file", "action:edit", "action:help"}));
    // Inside a menu the verbs are anchored as anywhere: Paste at 3, Copy at 9.
    CHECK((ids(root.items[1]) == std::vector<std::string>{"action:undo", "action:paste", "action:find", "action:copy"}));
    CHECK(root.items[0].items[1].control == "pull"); // Quit in File, at the bottom of a two-slice ring
    CHECK(engineAccepts(toMenuDocument(root)));
}
} // namespace

// The themed classic list (rule 2.41; decision 2026-12-01, docs/decisions.md
// 16): the app's own menu, every level in its order, nothing anchored,
// nothing remembered, hidden items left out.
void classicList()
{
    SourceMenu m;
    m.actionType = "test";
    SourceItem open = item("Open");
    open.role = Role::Default;
    SourceItem trash = item("Move to Trash");
    trash.icon = "user-trash";
    SourceItem hidden = item("Hidden");
    hidden.visible = false;
    SourceItem sub = item("More");
    sub.children = {item("Paste", {}, "edit_paste"), item("Zed"), item("Copy")};
    m.items = {item("Copy"), item("Rename"), hidden, trash, open, sub};
    SlotMemory memory;
    TranslateOptions o;
    o.app = "org.example.files";
    o.memory = &memory;
    o.appOrder = true;
    const Slice list = translate(m, o);
    CHECK((ids(list) == std::vector<std::string>{"action:copy", "action:rename", "action:move-to-trash", "action:open", "action:more"}));
    CHECK((ids(list.items[4]) == std::vector<std::string>{"action:edit-paste", "action:zed", "action:copy"}));
    CHECK(memory.level("org.example.files||").empty()); // nothing remembered
    CHECK(engineAccepts(toMenuDocument(list)));
    // The same menu as a pie anchors and remembers.
    o.appOrder = false;
    CHECK(ids(translate(m, o)) != ids(list));
}

// The classic list's look (rule 2.42, plate p. 60): separators and named
// sections before their rows, a radio group's options each a row of their
// own with the current one checked; a pie leaves the separators out.
void classicListSeparatorsAndRadios()
{
    SourceMenu m;
    m.actionType = "test";
    SourceItem view;
    view.kind = SourceItem::Kind::Section;
    view.label = "View";
    SourceItem icons = item("Icons", {}, "view_icons");
    SourceItem details = item("Details", {}, "view_details");
    icons.toggle = details.toggle = Toggle::Radio;
    icons.checked = true;
    SourceItem hidden = item("Hidden files", {}, "show_hidden");
    hidden.toggle = Toggle::Check;
    SourceItem lone = item("Only one", {}, "lone");
    lone.toggle = Toggle::Radio;
    m.items = {item("Create new"), separator(), item("Paste"), view, icons, details, hidden, separator(), lone};
    TranslateOptions o;
    o.app = "org.example.files";
    o.appOrder = true;
    const Slice list = translate(m, o);
    CHECK((ids(list) == std::vector<std::string>{"action:create-new", "action:paste", "action:view-icons", "action:view-details", "action:show-hidden", "action:lone"}));
    CHECK(!list.items[0].separatorBefore && list.items[1].separatorBefore);
    CHECK(list.items[2].section == "View" && list.items[2].radio && list.items[2].checked);
    CHECK(list.items[3].radio && !list.items[3].checked && list.items[3].section.empty());
    CHECK(list.items[4].control == "flip" && !list.items[4].radio); // a check box
    CHECK(list.items[5].separatorBefore && list.items[5].radio && list.items[5].control.empty()); // a lone option: a radio row
    const std::string doc = toMenuDocument(list);
    CHECK(doc.find("\"separator\":true") != std::string::npos);
    CHECK(doc.find("\"section\":\"View\"") != std::string::npos);
    CHECK(doc.find("\"radio\":true,\"checked\":true") != std::string::npos);
    CHECK(engineAccepts(doc));
    // As a pie: the group is one slice, and no separators.
    o.appOrder = false;
    const Slice pie = translate(m, o);
    CHECK(toMenuDocument(pie).find("\"separator\"") == std::string::npos);
    CHECK(toMenuDocument(pie).find("\"radio\"") == std::string::npos);
    CHECK(find(pie, "choice:view") != nullptr);
}

// Forgetting (audit F-09): by default a slice gone from the menu stays
// dimmed in its slot for good (rule 2.30); with forgetting on, after N
// openings in a row, or N days, missing, it is forgotten and its slot freed.
void forgetting()
{
    SourceMenu full;
    full.actionType = "test";
    full.items = {item("Open"), item("Device A"), item("Settings")};
    SourceMenu without = full;
    without.items.erase(without.items.begin() + 1); // Device A gone

    const auto run = [&](TranslateOptions::Forgetting f, int openings, long long dayStep) {
        SlotMemory memory;
        TranslateOptions o;
        o.app = "org.example.connect";
        o.targetKind = "tray";
        o.memory = &memory;
        o.forgetting = f;
        o.forgetting.today = 20000;
        translate(full, o);
        Slice last;
        for (int i = 0; i < openings; ++i) {
            o.forgetting.today += dayStep;
            last = translate(without, o);
        }
        return std::make_pair(last, memory);
    };
    using F = TranslateOptions::Forgetting;
    // Never (the default): still there, dimmed, after 100 openings over 100 days.
    {
        const auto [pie, memory] = run(F{}, 100, 1);
        const Slice *a = find(pie, "action:device-a");
        CHECK(a && !a->enabled && pie.items.size() == 3);
    }
    // After 3 openings: there, dimmed, after 2; gone after 3.
    {
        F f;
        f.mode = F::AfterOpenings;
        f.openings = 3;
        CHECK(find(run(f, 2, 0).first, "action:device-a"));
        const auto [pie, memory] = run(f, 3, 0);
        CHECK(!find(pie, "action:device-a") && pie.items.size() == 2);
        CHECK(memory.level("org.example.connect|tray|").size() == 2);
    }
    // After 7 days: there after 6 days of openings, gone after 7.
    {
        F f;
        f.mode = F::AfterDays;
        f.days = 7;
        CHECK(find(run(f, 6, 1).first, "action:device-a"));
        CHECK(!find(run(f, 7, 1).first, "action:device-a"));
    }
    // A slice that comes back starts counting again.
    {
        SlotMemory memory;
        TranslateOptions o;
        o.app = "org.example.connect";
        o.targetKind = "tray";
        o.memory = &memory;
        o.forgetting.mode = F::AfterOpenings;
        o.forgetting.openings = 2;
        translate(full, o);
        translate(without, o);
        translate(full, o); // back
        translate(without, o);
        CHECK(find(translate(full, o), "action:device-a")); // never two in a row
    }
    // The counts survive saving; a file from before them (five fields) still reads.
    {
        F f;
        f.mode = F::AfterOpenings;
        f.openings = 5;
        const auto [pie, memory] = run(f, 2, 1);
        SlotMemory reloaded;
        CHECK(reloaded.load(memory.save()) && reloaded == memory);
        SlotMemory old;
        CHECK(old.load("ticktock-context-pie-slots 1\n[app|tray|]\naction:open\tOpen\t\t0\t1\n"));
        CHECK(old.level("app|tray|").size() == 1 && old.level("app|tray|")[0].missed == 0);
    }
}

int main()
{
    {
        // A submenu that is only a radio group: its options directly, the
        // current choice its hint (rule 2.27).
        SourceMenu m;
        SourceItem status = item("Status");
        for (const char *l : {"Online", "Away"}) {
            SourceItem r = item(l);
            r.toggle = Toggle::Radio;
            r.checked = std::string(l) == "Online";
            status.children.push_back(r);
        }
        m.items = {status};
        const Slice pie = translate(m, {});
        CHECK(pie.items[0].items.size() == 2 && pie.items[0].description == "Online");
        CHECK(engineAccepts(toMenuDocument(pie)));
    }
    mnemonicsAndKeys();
    trayPie();
    anchoredVerbs();
    statesAndGroups();
    quitWordings();
    eraseWordings();
    quitPlaces();
    quitInOldMemory();
    slicesKeepTheirPlaces();
    noHiddenWindowMenu();
    unlabelledItems();
    namesTheTarget();
    menuBar();
    classicList();
    classicListSeparatorsAndRadios();
    forgetting();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("translation: all checks passed\n");
    return 0;
}
