// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Translating source menus into the menu model (rules 2.20 to 2.31): stable
// ids compatible with the Table's widget actions, anchored verbs, check items
// and radio groups, dimmed items in their slots, destructive items pulled
// past the rim, and slices keeping their places across uses of the same app.

#include "check.h"

#include <contextmenu.h>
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

    // More than eight: the app's order, no anchors (the engine makes a reel).
    m.items.clear();
    for (const char *l : {"Paste", "B", "C", "D", "E", "F", "G", "H", "Copy"}) {
        m.items.push_back(item(l));
    }
    const Slice reel = translate(m, {});
    CHECK(reel.items.size() == 9 && reel.items[0].id == "action:paste" && reel.items[8].id == "action:copy");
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
    slicesKeepTheirPlaces();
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
