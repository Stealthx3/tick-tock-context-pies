// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A level of more than eight entries (artbook rules 2.21 and 2.24, the
// maintainer's wording of 2026-12-18): a menu of actions is a pie of its
// seven most common entries and More, the A to Z reel of all of them; a pure
// list stays a reel. And the places hold (rule 2.30).

#include "check.h"
#include "contextmenu.h"
#include "slotmemory.h"

#include <algorithm>
#include <map>

using namespace ticktock::contextpies;

namespace
{
SourceItem item(const std::string &label, const std::string &name = {}, const std::string &icon = {})
{
    SourceItem i;
    i.label = label;
    i.name = name;
    i.icon = icon;
    i.ref = label;
    return i;
}

SourceItem submenu(const std::string &label, std::vector<std::string> children)
{
    SourceItem i = item(label);
    for (const std::string &c : children) {
        i.children.push_back(item(c));
    }
    return i;
}

SourceItem section(const std::string &name)
{
    SourceItem i;
    i.kind = SourceItem::Kind::Section;
    i.label = name;
    return i;
}

SourceItem separator()
{
    SourceItem i;
    i.kind = SourceItem::Kind::Separator;
    return i;
}

SourceMenu menuOf(std::vector<SourceItem> items)
{
    SourceMenu m;
    m.title = "Test";
    m.actionType = "test";
    m.items = std::move(items);
    return m;
}

SourceMenu plain(std::initializer_list<const char *> labels)
{
    SourceMenu m = menuOf({});
    for (const char *l : labels) {
        m.items.push_back(item(l));
    }
    return m;
}

std::vector<std::string> ids(const std::vector<Slice> &items)
{
    std::vector<std::string> out;
    for (const Slice &s : items) {
        out.push_back(s.gap ? "-" : s.id.rfind("action:", 0) == 0 ? s.id.substr(7) : s.id);
    }
    return out;
}
using Ids = std::vector<std::string>;

const Slice *find(const std::vector<Slice> &items, const std::string &id)
{
    const auto it = std::find_if(items.begin(), items.end(), [&](const Slice &s) {
        return s.id == id;
    });
    return it == items.end() ? nullptr : &*it;
}

/// Every place an entry has had: a second one fails.
struct Places {
    std::map<std::string, std::size_t> seen;
    bool hold(const std::vector<Slice> &items)
    {
        bool same = true;
        for (std::size_t s = 0; s < items.size(); ++s) {
            if (!items[s].gap && items[s].id != moreId) {
                same = seen.emplace(items[s].id, s).first->second == s && same;
            }
        }
        return same;
    }
};

bool accepted(const Slice &root)
{
    return engineAccepts(toMenuDocument(root));
}

/// An editor's long context menu.
SourceMenu editor()
{
    return menuOf({item("Undo"), item("Redo"), separator(), item("Cut"), item("Copy"), item("Paste"), item("Delete"), separator(), item("Select all"),
                   item("Insert date"), submenu("Spelling", {"Check now", "Language"}), item("Word count"), item("Add note"), item("Properties")});
}

void theMostCommonAndMore()
{
    const Slice pie = translate(editor(), {});
    // Copy at 9, Paste at 3, Delete at 6, More at 10:30; Cut, Undo, Redo and
    // Properties in the app's order clockwise from the top.
    CHECK((ids(pie.items) == Ids{"undo", "redo", "paste", "cut", "delete", "properties", "copy", moreId}));
    CHECK(pie.items[4].control == "pull");
    const Slice &more = pie.items[7];
    CHECK(more.label == "More" && more.icon == "tt-more" && more.actionType.empty());
    // More holds every entry, the ones on the pie too, in the app's order.
    CHECK((ids(more.items) == Ids{"undo", "redo", "cut", "copy", "paste", "delete", "select-all", "insert-date", "spelling", "word-count", "add-note", "properties"}));
    CHECK(more.items[8].items.size() == 2);
    CHECK(accepted(pie));

    // Eight or fewer: the ring as it was, and no More.
    SourceMenu eight = plain({"Copy", "B", "C", "D", "E", "F", "G", "Paste"});
    CHECK((ids(translate(eight, {}).items) == Ids{"b", "c", "paste", "d", "e", "f", "copy", "g"}));
    eight.items.push_back(item("H"));
    const Slice nine = translate(eight, {});
    CHECK((ids(nine.items) == Ids{"b", "c", "paste", "d", "e", "f", "copy", moreId}));
    CHECK(nine.items[7].items.size() == 9);
}

void chosenByWhatTheyAre()
{
    // In another language: by action name, then by icon.
    SourceMenu m = plain({"Eins", "Zwei", "Drei", "Vier", "Fünf", "Sechs"});
    m.items.push_back(item("Kopieren", "edit_copy"));
    m.items.push_back(item("Einfügen", {}, "edit-paste"));
    m.items.push_back(item("Umbenennen", "renamefile"));
    m.items.push_back(item("Suchen", {}, "edit-find"));
    // (Rename tells of a selection, so 6 o'clock waits for a Delete.)
    Slice pie = translate(m, {});
    CHECK((ids(pie.items) == Ids{"eins", "zwei", "einfügen", "renamefile", "-", "suchen", "edit-copy", moreId}));

    // The default action, then verbs, then what the app marks, then submenus,
    // then the app's order; what it marks as minor last.
    m = plain({"A", "B", "C", "D", "E"});
    SourceItem main = item("Play");
    main.role = Role::Default;
    SourceItem important = item("Important");
    important.priority = Priority::High;
    SourceItem minor = item("Minor");
    minor.priority = Priority::Low;
    m.items.insert(m.items.begin(), minor);
    m.items.insert(m.items.end(), {submenu("Sub", {"X", "Y"}), important, item("Find\xe2\x80\xa6"), main});
    pie = translate(m, {});
    CHECK((ids(pie.items) == Ids{"play", "important", "a", "b", "c", "sub", "find…", moreId}));

    // One entry per verb: "Copy link" and "Copy image" share Copy's icon.
    m = menuOf({item("Copy link", {}, "edit-copy"), item("Copy image", {}, "edit-copy"), item("Copy", {}, "edit-copy"), item("Open"), item("Rename"), item("Undo"),
                item("Redo"), item("Save"), item("Find"), item("A")});
    pie = translate(m, {});
    CHECK(find(pie.items, "action:copy") && !find(pie.items, "action:copy-link") && !find(pie.items, "action:copy-image"));
    CHECK(pie.items[6].id == "action:copy");

    // Not by state: a verb that cannot run now keeps its slice, dimmed.
    m = editor();
    m.items[5].enabled = false; // Paste
    CHECK((ids(translate(m, {}).items) == ids(translate(editor(), {}).items)));
    // An app named as a verb is an app.
    m = plain({"B", "C", "D", "E", "F", "G", "H", "I"});
    SourceItem app = item("Find");
    app.app = "org.example.find";
    m.items.push_back(app);
    CHECK(translate(m, {}).items.size() == 9);
}

void sectionsAsGroups()
{
    SourceMenu m = menuOf({item("Open"), item("Copy"), item("Rename"), item("A"), section("Device"), item("Ring"), item("Send file"), item("Ping"), section("View"),
                           item("Zoom"), item("Fit"), separator(), item("B"), item("C"), item("D")});
    const Slice pie = translate(m, {});
    const Slice *device = find(pie.items, "section:device");
    CHECK(device && device->label == "Device" && (ids(device->items) == Ids{"ring", "send-file", "ping"}));
    CHECK(find(pie.items, "section:view") && !find(pie.items, "action:zoom"));
    CHECK(pie.items.size() == 8 && pie.items[7].id == moreId && pie.items[7].items.size() == 12);
    CHECK(accepted(pie));

    // Where a group would leave the pie with room, its entries stay slices.
    m = menuOf({item("Open"), section("All"), item("A"), item("B"), item("C"), item("D"), item("E"), item("F"), item("G"), item("H")});
    const Slice full = translate(m, {});
    CHECK((ids(full.items) == Ids{"open", "a", "b", "c", "d", "e", "f", moreId}));
}

void theFan()
{
    TranslateOptions o;
    o.shape = Shape::Fan;
    SourceMenu m = plain({"Sync now", "Pause", "Recent", "Folder", "Account", "Help", "About", "Updates"});
    SourceItem open = item("Open");
    open.role = Role::Default;
    m.items.push_back(open);
    m.items.push_back(item("Quit"));
    // The default first, Quit at the far end (rule 2.29), More beside it.
    const Slice fan = translate(m, o);
    CHECK((ids(fan.items) == Ids{"open", "sync-now", "pause", "recent", "folder", "account", moreId, "quit"}));
    CHECK(fan.items[7].control == "pull");
    // With nothing destructive, More is the end.
    m.items.pop_back();
    m.items.push_back(item("Last"));
    CHECK((ids(translate(m, o).items) == Ids{"open", "sync-now", "pause", "recent", "folder", "account", "help", moreId}));
    // Two: both at the far end.
    m.items.push_back(item("Delete"));
    m.items.push_back(item("Quit"));
    CHECK((ids(translate(m, o).items) == Ids{"open", "sync-now", "pause", "recent", "folder", moreId, "delete", "quit"}));
}

void destructiveInTheReel()
{
    const Slice pie = translate(editor(), {});
    // On the reel, Delete opens a pie with the one slice that is pulled
    // (rule 2.14): nothing destructive is a plain leaf there.
    const Slice *remove = find(pie.items[7].items, "action:delete");
    CHECK(remove && remove->control.empty() && remove->actionType.empty() && remove->items.size() == 1);
    CHECK(remove && remove->items[0].control == "pull" && remove->items[0].actionType == "test" && remove->items[0].actionArgs.at("ref") == "Delete");
    // The same in a list that stays a reel.
    SourceMenu m = menuOf({submenu("Saved", {"A", "B", "C", "D", "E", "F", "G", "H", "Delete"}), item("Other")});
    const Slice list = translate(m, {});
    const Slice *in = find(list.items[0].items, "action:delete");
    CHECK(list.items[0].items.size() == 9 && in && in->items.size() == 1 && in->items[0].control == "pull");
    CHECK(accepted(pie) && accepted(list));
}

void listsStayReels()
{
    const auto isReel = [](const std::vector<Slice> &items) {
        return items.size() > 8 && !find(items, moreId);
    };
    // Recent documents, with Open and Clear at the end: a list.
    SourceMenu m = menuOf({submenu("Open Recent", {"a.txt", "b.txt", "c.txt", "d.txt", "e.txt", "f.txt", "g.txt", "h.txt"}), item("Other")});
    m.items[0].children.push_back(separator());
    m.items[0].children.push_back(item("Open\xe2\x80\xa6"));
    m.items[0].children.push_back(item("Clear List"));
    CHECK(isReel(translate(m, {}).items[0].items));

    // Open with: apps, and Other Application….
    m.items[0] = item("Open With");
    for (const char *a : {"Photos", "Paint", "Viewer", "Notes", "Browser", "Editor", "Player", "Scanner"}) {
        SourceItem app = item(a, "openwith");
        app.app = std::string("org.example.") + a;
        m.items[0].children.push_back(app);
    }
    m.items[0].children.push_back(item("Other Application\xe2\x80\xa6", "openwith_browse"));
    CHECK(isReel(translate(m, {}).items[0].items));

    // Fonts, also named by a loop; a long radio group; a table's columns.
    m.items[0] = item("Font");
    for (const char *f : {"Sans", "Serif", "Mono", "Round", "Slab", "Script", "Wide", "Thin", "Black"}) {
        m.items[0].children.push_back(item(f, "font"));
    }
    CHECK(isReel(translate(m, {}).items[0].items));
    for (auto &f : m.items[0].children) {
        f.toggle = Toggle::Radio;
    }
    CHECK(isReel(translate(m, {}).items[0].items));
    SourceMenu columns = plain({"Name", "Size", "Date", "Type", "Rating", "Tags", "Comment", "Owner", "Group"});
    for (auto &c : columns.items) {
        c.toggle = Toggle::Check;
        c.name = "show_" + c.label;
    }
    CHECK(isReel(translate(columns, {}).items));
    // A first level of nothing but names, such as a Back button's history.
    CHECK(isReel(translate(plain({"a", "b", "c", "d", "e", "f", "g", "h", "i"}), {}).items));

    // A long submenu of actions is a menu: the rule holds at every level.
    m.items[0] = item("Tools");
    m.items[0].children = editor().items;
    const Slice pie = translate(m, {});
    CHECK(pie.items[0].items.size() == 8 && find(pie.items[0].items, moreId));
    // Below the last level drawn as a pie, a list of everything (rule 2.23).
    SourceItem deep = m.items[0];
    for (int i = 0; i < 4; ++i) {
        SourceItem up = item("Level");
        up.children = {deep};
        deep = up;
    }
    const Slice root = translate(menuOf({deep}), {});
    const Slice *at = &root.items[0];
    while (at->items.size() == 1) {
        at = &at->items[0];
    }
    CHECK(at->items.size() == 12 && !find(at->items, moreId));
}

void theMenuBar()
{
    // A menu bar of nine menus: the first seven in the app's order, and More.
    SourceMenu bar = menuOf({});
    for (const char *l : {"File", "Edit", "Selection", "View", "Go", "Tools", "Sessions", "Settings", "Help"}) {
        bar.items.push_back(submenu(l, {"One", "Two"}));
    }
    TranslateOptions o;
    o.anchorFirstLevel = false;
    const Slice pie = translate(bar, o);
    CHECK((ids(pie.items) == Ids{"file", "edit", "selection", "view", "go", "tools", "sessions", moreId}));
    CHECK(pie.items[7].items.size() == 9);
}

struct Remembered {
    SlotMemory memory;
    TranslateOptions o;
    Remembered()
    {
        o.app = "org.example.app";
        o.targetKind = "qmenu";
        o.memory = &memory;
    }
    std::vector<Slice> open(const SourceMenu &m)
    {
        // Through the file every time, as the hosts do.
        SlotMemory file;
        CHECK(file.load(memory.save()) && file == memory);
        memory = file;
        return translate(m, o).items;
    }
};

void growingPastEight()
{
    for (const Shape shape : {Shape::Ring, Shape::Fan}) {
        Remembered r;
        r.o.shape = shape;
        SourceMenu m = plain({"A", "Copy", "B", "C", "Paste", "D", "E", "Quit"});
        Places places;
        const auto eight = r.open(m);
        CHECK(places.hold(eight) && eight.size() == 8);
        m.items.push_back(item("New"));
        const auto nine = r.open(m);
        CHECK(places.hold(nine)); // nobody moved ...
        CHECK(find(nine, moreId) && !find(nine, "action:new"));
        CHECK(ids(nine) != ids(eight)); // ... and one gave its place to More
        // Back to eight: the same pie as before it grew, and no More.
        m.items.pop_back();
        CHECK(ids(r.open(m)) == ids(eight));
        // More and more entries: nothing moves.
        for (const char *l : {"New", "Newer", "Newest"}) {
            m.items.push_back(item(l));
            CHECK(places.hold(r.open(m)));
        }
    }
    // From six to ten at once: the directions stay as near as they can.
    Remembered r;
    SourceMenu m = plain({"A", "Copy", "B", "Paste", "C", "Delete"});
    r.open(m);
    for (const char *l : {"D", "E", "F", "G"}) {
        m.items.push_back(item(l));
    }
    const auto ten = r.open(m);
    CHECK(ten[2].id == "action:paste" && ten[4].id == "action:delete" && ten[6].id == "action:copy" && ten[7].id == moreId);
    CHECK(ids(r.open(m)) == ids(ten));
}

void comingAndGoing()
{
    Remembered r;
    const auto first = r.open(editor());
    // Another order (a new run of the app): the same pie.
    SourceMenu m = editor();
    std::reverse(m.items.begin(), m.items.end());
    CHECK(ids(r.open(m)) == ids(first));
    // Copy and Redo gone this time: dimmed in their slots, and what is in
    // More stays there.
    m = editor();
    std::erase_if(m.items, [](const SourceItem &i) {
        return i.label == "Copy" || i.label == "Redo";
    });
    auto now = r.open(m);
    CHECK(ids(now) == ids(first));
    CHECK(!now[6].enabled && now[6].label == "Copy" && now[6].actionType.empty() && !now[1].enabled && now[0].enabled);
    CHECK(now[7].items.size() == 10 && !find(now[7].items, "action:copy"));
    // Down to eight and below: the places hold, with More while more than
    // one entry has no place.
    std::erase_if(m.items, [](const SourceItem &i) {
        return i.label == "Select all" || i.label == "Insert date" || i.label == "Word count";
    });
    now = r.open(m); // seven, two of them with no place
    CHECK(ids(now) == ids(first) && now[7].items.size() == 7);
    std::erase_if(m.items, [](const SourceItem &i) {
        return i.label == "Add note";
    });
    now = r.open(m);
    CHECK(now[7].id == "action:spelling" && std::equal(now.begin(), now.begin() + 7, first.begin(), [](const Slice &a, const Slice &b) {
              return a.id == b.id;
          }));
    std::erase_if(m.items, [](const SourceItem &i) {
        return i.label == "Spelling";
    });
    CHECK(r.open(m)[7].gap); // an empty slot keeps the directions
    CHECK(toMenuDocument(translate(m, r.o)).find("{\"gap\":true}") != std::string::npos && accepted(translate(m, r.o)));
    CHECK(ids(r.open(editor())) == ids(first));
}

/// Dolphin's menu on a folder's empty space, as the Qt bridge exports it.
SourceMenu emptySpace(bool paste)
{
    SourceMenu m = menuOf({submenu("Create New", {"Folder", "Text File"}), submenu("Open With", {"A", "B"}), item("Paste", "edit_paste", "edit-paste"),
                           item("Add to Places", "add_to_places", "bookmark-new"), submenu("Sort By", {"Name", "Size"}), submenu("View Mode", {"Icons", "Details"}),
                           item("Open Terminal Here", "open_terminal_here"), submenu("Activities", {"All"}), submenu("Compress", {"Here"}),
                           submenu("Assign Tags", {"New"}), item("Properties", "properties", "document-properties")});
    m.items[0].name = "new_menu";
    if (!paste) {
        m.items.erase(m.items.begin() + 2);
    }
    return m;
}

void verbsThatComeAndGo()
{
    // Before anything was copied, Paste is not in the menu: 3 o'clock stays
    // empty for it, since Create New says this is a place to paste into.
    Remembered r;
    const auto first = r.open(emptySpace(false));
    CHECK((ids(first) == Ids{"new-menu", "open-with", "-", "sort-by", "view-mode", "activities", "properties", moreId}));
    const auto copied = r.open(emptySpace(true));
    CHECK((ids(copied) == Ids{"new-menu", "open-with", "edit-paste", "sort-by", "view-mode", "activities", "properties", moreId}));
    // The clipboard is empty again: Paste dimmed, nothing else touched.
    const auto cleared = r.open(emptySpace(false));
    CHECK(ids(cleared) == ids(copied) && !cleared[2].enabled && cleared[2].label == "Paste");
    // The other way round, it is the same pie.
    Remembered other;
    CHECK(ids(other.open(emptySpace(true))) == ids(copied) && ids(other.open(emptySpace(false))) == ids(copied));
    // One that never has Paste keeps the empty place, and the same pie.
    Remembered never;
    for (int i = 0; i < 5; ++i) {
        CHECK(ids(never.open(emptySpace(false))) == ids(first));
    }
    CHECK(accepted(translate(emptySpace(false), {})));

    // Cut tells of a selection: Copy, Paste and Delete may come.
    SourceMenu m = plain({"Cut", "A", "B", "C", "D", "E", "F", "G", "H"});
    Remembered s;
    CHECK((ids(s.open(m)) == Ids{"cut", "a", "-", "b", "-", "c", "-", moreId}));
    for (const char *l : {"Delete", "Copy", "Paste"}) {
        m.items.push_back(item(l));
    }
    CHECK((ids(s.open(m)) == Ids{"cut", "a", "paste", "b", "delete", "c", "copy", moreId}));

    // No entry tells of them (a player's menu): a full pie. Copy, should it
    // come after all, is in More only; nothing gives way to it.
    m = plain({"Open", "A", "B", "C", "D", "E", "F", "G", "H"});
    Remembered p;
    const auto full = p.open(m);
    CHECK((ids(full) == Ids{"open", "a", "b", "c", "d", "e", "f", moreId}));
    m.items.push_back(item("Copy"));
    const auto late = p.open(m);
    CHECK(ids(late) == ids(full) && find(late[7].items, "action:copy"));
    // "Copy link" alone tells of no Paste.
    m = plain({"Open", "A", "B", "C", "D", "E", "F", "G"});
    m.items.push_back(item("Copy link", {}, "edit-copy"));
    const Slice links = translate(m, {});
    CHECK(std::none_of(links.items.begin(), links.items.end(), [](const Slice &x) {
        return x.gap;
    }));

    // Only a right-click menu's first level: a menu bar's menus and a tray
    // menu list their verbs whether they can run or not.
    SourceMenu bar = menuOf({item("File")});
    bar.items[0].children = plain({"New", "A", "B", "C", "D", "E", "F", "G", "H"}).items;
    TranslateOptions o;
    o.targetKind = "menubar";
    CHECK(translate(bar, o).items[0].items[2].id == "action:b");
    o.targetKind = "tray";
    CHECK(translate(plain({"New", "A", "B", "C", "D", "E", "F", "G", "H"}), o).items[2].id == "action:b");

    // A ring of eight that Paste makes nine: Paste takes its direction, what
    // was there goes into More, and nothing goes to another direction.
    Remembered g;
    SourceMenu ring = plain({"New", "A", "B", "C", "D", "E", "F", "G"});
    Places places;
    CHECK(places.hold(g.open(ring)));
    ring.items.push_back(item("Paste"));
    const auto nine = g.open(ring);
    CHECK(places.hold(nine));
    CHECK((ids(nine) == Ids{"new", "a", "paste", "c", "d", "e", "f", moreId}));
}

/// No order of openings moves a slice: menus that come with any of their
/// entries, in any order, over and over.
void nothingEverMoves()
{
    const std::vector<const char *> labels{"Undo", "Cut", "Copy", "Paste", "Delete", "Rename", "Select all", "New", "A", "B", "C", "D", "E", "F", "G", "H"};
    unsigned seed = 7;
    const auto next = [&seed] {
        seed = seed * 1103515245u + 12345u;
        return (seed >> 16) & 0x7fff;
    };
    for (const Shape shape : {Shape::Ring, Shape::Fan}) {
        for (int run = 0; run < 300; ++run) {
            Remembered r;
            r.o.shape = shape;
            SourceMenu start = plain({});
            for (const char *l : labels) {
                if (next() % 4) { // most of them, so it is the same menu each time
                    start.items.push_back(item(l));
                }
            }
            if (start.items.size() <= 8) {
                continue;
            }
            Places places;
            std::vector<Slice> last = translate(start, r.o).items;
            CHECK(places.hold(last));
            for (int opening = 0; opening < 12; ++opening) {
                SourceMenu m = plain({});
                for (const char *l : labels) {
                    if (next() % 8) {
                        m.items.push_back(item(l));
                    }
                }
                const std::size_t layouts = r.memory.layouts(shape == Shape::Fan ? "org.example.app|qmenu||fan" : "org.example.app|qmenu||ring").size();
                const std::vector<Slice> now = translate(m, r.o).items;
                if (r.memory.layouts(shape == Shape::Fan ? "org.example.app|qmenu||fan" : "org.example.app|qmenu||ring").size() != layouts) {
                    break; // taken for another menu: a pie of its own
                }
                if (!find(now, moreId)) {
                    continue; // the one entry left over sits where More is
                }
                CHECK(places.hold(now));
                for (const Slice &s : last) {
                    CHECK(s.gap || find(now, s.id)); // and none leaves
                }
                last = now;
            }
        }
    }
}

void quitOnAPieWithMore()
{
    // Quit in an app's own wording (quitentry.h): a fan's far end, after
    // another destructive entry, and the bottom of a tray's ring.
    SourceMenu m = plain({"Quit Harbor Sync", "Show", "Pause", "Recent", "Folder", "Account", "Help", "About", "Delete"});
    m.title = "Harbor Sync";
    Remembered r;
    r.o.targetKind = "tray";
    r.o.app = "harbor-sync";
    const auto ring = r.open(m);
    CHECK(ring[4].id == "action:quit-harbor-sync" && ring[4].control == "pull" && ring[4].icon == "tt-quit" && find(ring, "action:delete"));
    r.o.shape = Shape::Fan;
    const auto fan = r.open(m);
    CHECK(fan[7].id == "action:quit-harbor-sync" && fan[6].id == "action:delete" && fan[5].id == moreId);
    // Its wording changes: the new one is in its place, with no dimmed twin.
    m.items[0].label = "Quit Harbor Sync 2.1";
    const auto renamed = r.open(m);
    CHECK(renamed[7].id == "action:quit-harbor-sync-2-1" && renamed[7].enabled && !find(renamed, "action:quit-harbor-sync"));
    CHECK(std::equal(fan.begin(), fan.begin() + 7, renamed.begin(), [](const Slice &a, const Slice &b) {
        return a.id == b.id;
    }));
    CHECK(!find(renamed[5].items, "action:quit-harbor-sync") && find(renamed[5].items, "action:quit-harbor-sync-2-1")->items.size() == 1);

    // A memory from before that wording counted, of a ring of eight with Quit
    // at the top: it is at the bottom in the pie that grows from it.
    Remembered old;
    old.o.targetKind = "tray";
    old.o.app = "harbor-sync";
    CHECK(old.memory.load("ticktock-context-pie-slots 1\n[harbor-sync|tray|]\naction:quit-harbor-sync\tQuit Harbor Sync\t\t0\t1\t0\t0\n"
                          "action:show\tShow\t\t0\t1\t0\t0\naction:pause\tPause\t\t0\t1\t0\t0\naction:recent\tRecent\t\t0\t1\t0\t0\n"
                          "action:folder\tFolder\t\t0\t1\t0\t0\naction:account\tAccount\t\t0\t1\t0\t0\naction:help\tHelp\t\t0\t1\t0\t0\n"
                          "action:about\tAbout\t\t0\t1\t0\t0\n"));
    m = plain({"Quit Harbor Sync", "Show", "Pause", "Recent", "Folder", "Account", "Help", "About", "Updates"});
    m.title = "Harbor Sync";
    CHECK(old.open(m)[4].id == "action:quit-harbor-sync");
}

void theHiddenMenuEntry()
{
    // KDE's hidden hamburger menu is no entry: nine with it are eight.
    SourceItem hamburger = item("Menu", {}, "application-menu");
    hamburger.visible = false;
    SourceMenu m = plain({"Open", "A", "B", "C", "D", "E", "F", "G"});
    m.items.push_back(hamburger);
    CHECK(!find(translate(m, {}).items, moreId));
    // On a pie with More remembered with it, its slot is free for the next.
    Remembered r;
    m.items.push_back(item("H"));
    m.items.back().name = "h";
    const auto pie = r.open(m);
    CHECK(pie[7].id == moreId && pie[7].items.size() == 9 && !find(pie[7].items, "action:menu"));
    std::string file = r.memory.save();
    const std::string at = "action:e\tE\t\t0\t1\t";
    for (std::size_t i = file.find(at); i != std::string::npos; i = file.find(at)) {
        file.replace(i, at.size(), "action:menu\tMenu\tapplication-menu\t0\t1\t");
    }
    Remembered old;
    CHECK(old.memory.load(file));
    const auto freed = old.open(m);
    CHECK(!find(freed, "action:menu") && freed[5].enabled && !freed[5].gap);
}

void otherMenusOfTheApp()
{
    // An app's context menus share one memory: a long one of another kind has
    // a pie of its own, and neither disturbs the other, nor a short one.
    Remembered r;
    const auto text = r.open(editor());
    SourceMenu tab = plain({"New tab", "Pin", "Mute", "Duplicate", "Move", "Reload", "Close", "Close others", "Bookmark all"});
    tab.items[0].shortcut = "Ctrl+T";
    const auto tabs = r.open(tab);
    CHECK(std::all_of(tabs.begin(), tabs.end(), [](const Slice &s) {
        return s.enabled;
    }));
    CHECK(ids(r.open(editor())) == ids(text) && ids(r.open(tab)) == ids(tabs));
    CHECK((ids(r.open(plain({"One", "Two", "Three"}))) == Ids{"one", "two", "three"}));
    CHECK(ids(r.open(editor())) == ids(text));
}

void rememberedAsAReel()
{
    // A memory from before this rule: more than eight, and no places. The
    // order first seen decides, not this opening's.
    SourceMenu m = editor();
    std::string file = "ticktock-context-pie-slots 1\n[org.example.app|qmenu|]\n";
    for (const SourceItem &i : m.items) {
        if (i.kind == SourceItem::Kind::Action) {
            file += "action:" + slug(i.label) + '\t' + i.label + "\t\t0\t1\t0\t0\n";
        }
    }
    Remembered r;
    CHECK(r.memory.load(file));
    std::reverse(m.items.begin(), m.items.end());
    const auto pie = r.open(m);
    CHECK(ids(pie) == ids(translate(editor(), {}).items));
    CHECK(ids(r.open(editor())) == ids(pie));
}

void theFile()
{
    Remembered r;
    r.open(editor());
    const std::string text = r.memory.save();
    CHECK(text.find("[org.example.app|qmenu||ring|1]\n") != std::string::npos);
    CHECK(r.memory.levels().size() == 2); // the level and Spelling's
    CHECK(r.memory.layouts("org.example.app|qmenu||ring").size() == 1);
    // Every line still has the seven fields an older version reads.
    std::size_t start = 0;
    while (start < text.size()) {
        const std::string line = text.substr(start, text.find('\n', start) - start);
        start += line.size() + 1;
        CHECK(start == line.size() + 1 || line[0] == '[' || std::count(line.begin(), line.end(), '\t') == 6);
    }
    // Places are kept for a limited number of long menus.
    for (char c = 'a'; c < 'a' + 12; ++c) {
        SourceMenu m = menuOf({});
        for (int i = 0; i < 10; ++i) {
            m.items.push_back(item(std::string(1, c) + std::to_string(i), std::string(1, c) + std::to_string(i)));
        }
        r.open(m);
    }
    CHECK(r.memory.layouts("org.example.app|qmenu||ring").size() == 8);
    // Each shape has its own places: the same tray menu as a ring and a fan.
    Remembered t;
    SourceMenu tray = plain({"Open", "A", "B", "C", "D", "E", "F", "G", "Quit"});
    const auto ring = t.open(tray);
    t.o.shape = Shape::Fan;
    const auto fan = t.open(tray);
    CHECK(ring[4].id == "action:quit" && fan[7].id == "action:quit" && fan[6].id == moreId);
    t.o.shape = Shape::Ring;
    CHECK(ids(t.open(tray)) == ids(ring));
}

void forgotten()
{
    Remembered r;
    r.o.forgetting.mode = TranslateOptions::Forgetting::AfterOpenings;
    r.o.forgetting.openings = 2;
    const auto first = r.open(editor());
    SourceMenu m = editor();
    std::erase_if(m.items, [](const SourceItem &i) {
        return i.label == "Redo";
    });
    CHECK(ids(r.open(m)) == ids(first));
    // Forgotten: the next most common entry gets the free slot.
    const auto now = r.open(m);
    CHECK(now[1].id == "action:spelling" && now[0].id == first[0].id && now[2].id == first[2].id);
    // Forgotten down to eight: an ordinary ring.
    SourceMenu few = plain({"Undo", "Cut", "Copy", "Paste"});
    r.open(few);
    CHECK((ids(r.open(few)) == Ids{"undo", "paste", "cut", "copy"}));
    CHECK(r.memory.layouts("org.example.app|qmenu||ring").empty());
}

void theClassicList()
{
    TranslateOptions o;
    o.appOrder = true;
    const Slice list = translate(editor(), o);
    CHECK(list.items.size() == 12 && !find(list.items, moreId) && list.items[0].id == "action:undo" && list.items[11].id == "action:properties");
}
} // namespace

int main()
{
    theMostCommonAndMore();
    chosenByWhatTheyAre();
    sectionsAsGroups();
    theFan();
    destructiveInTheReel();
    listsStayReels();
    theMenuBar();
    growingPastEight();
    comingAndGoing();
    verbsThatComeAndGo();
    nothingEverMoves();
    quitOnAPieWithMore();
    theHiddenMenuEntry();
    otherMenusOfTheApp();
    rememberedAsAReel();
    theFile();
    forgotten();
    theClassicList();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("common first: all checks passed\n");
    return 0;
}
