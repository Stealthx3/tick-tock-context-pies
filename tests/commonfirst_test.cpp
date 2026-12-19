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
    Slice pie = translate(m, {});
    CHECK((ids(pie.items) == Ids{"eins", "zwei", "einfügen", "drei", "renamefile", "suchen", "edit-copy", moreId}));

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

void aCommonActionArrives()
{
    // Copy comes only with a selection: it takes its direction, the least
    // common slice goes into More, and from then on the places hold.
    Remembered r;
    SourceMenu m = plain({"Open", "A", "B", "C", "D", "E", "F", "G", "H"});
    const auto first = r.open(m);
    CHECK((ids(first) == Ids{"open", "a", "b", "c", "d", "e", "f", moreId}));
    SourceMenu with = m;
    with.items.push_back(item("Copy"));
    const auto second = r.open(with);
    CHECK(second[6].id == "action:copy" && !find(second, "action:f"));
    CHECK(std::equal(first.begin(), first.begin() + 6, second.begin(), [](const Slice &a, const Slice &b) {
        return a.id == b.id;
    }));
    CHECK(ids(r.open(m)) == ids(second)); // Copy gone: dimmed
    CHECK(ids(r.open(with)) == ids(second));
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
    aCommonActionArrives();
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
