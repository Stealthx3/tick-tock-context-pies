// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The file and folder pies as categories (maintainer decision 2026-11-30,
// docs/decisions.md 3; PLACEHOLDER layout in docs/status.md): eight category
// slices in fixed places, each category's default action in its own
// direction, the app's actions sorted into categories, More for the rest,
// and dimmed items kept in place.

#include "check.h"

#include <filepie.h>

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

const Slice *find(const Slice &s, const std::string &id)
{
    for (const auto &i : s.items) {
        if (i.id == id) {
            return &i;
        }
    }
    return nullptr;
}

SourceItem app(const std::string &label, const std::string &name = {}, const std::string &icon = {})
{
    SourceItem i;
    i.label = label;
    i.name = name;
    i.icon = icon;
    i.ref = label;
    return i;
}

FileTarget note()
{
    FileTarget t;
    t.title = "note.txt";
    t.description = "Plain text · 6 B";
    t.urls = "file:///home/user/note.txt";
    t.appActionType = "qmenu.trigger";
    SourceItem openWith = app("Open with Kate", "openwith", "kate");
    SourceItem other = app("Open With\xe2\x80\xa6", "openwith_browse");
    SourceItem compress = app("Compress");
    compress.children = {app("Here (as TAR.GZ)"), app("Here (as ZIP)")};
    SourceItem activities = app("Activities");
    activities.children = {app("Link to Default")};
    // KIO's generic "Actions" submenu: its items are sorted one by one.
    SourceItem actions = app("Actions");
    actions.children = {app("Calculate Checksum"), app("Shred")};
    t.appActions = {openWith, other, compress, app("Send via Bluetooth", {}, "preferences-system-bluetooth"), actions, activities, app("TT Hello", {}, "help-about")};
    return t;
}
} // namespace

int main()
{
    const Slice pie = filePie(note());
    CHECK(pie.id == "file" && pie.label == "note.txt" && pie.description == "Plain text · 6 B");
    // Eight categories, clockwise from the top.
    CHECK((ids(pie) == std::vector<std::string>{"open", "share", "organize", "mark", "remove", "info", "edit", "more"}));

    // Open: the preferred app is Open, at the top of the category (its own
    // direction, 0 degrees), then the other apps.
    const Slice &open = pie.items[0];
    CHECK(open.items.size() == 2 && open.items[0].id == "open" && open.items[0].label == "Open");
    CHECK(open.items[0].actionType == "qmenu.trigger" && open.items[0].actionArgs.at("ref") == "Open with Kate");
    CHECK(open.items[1].id == "action:openwith-browse");

    // Share at 45 degrees: Share… plus Bluetooth; Share… in the slot nearest 45.
    const Slice &share = pie.items[1];
    CHECK(share.items.size() == 2 && share.items[0].id == "share-targets" && share.items[1].id == "action:send-via-bluetooth");

    // Organize at 90 degrees: Move to… (default) in the slot nearest 3 o'clock.
    const Slice &organize = pie.items[2];
    CHECK(organize.items.size() == 4); // Move to…, Copy to…, Compress, the app's Compress submenu
    CHECK(organize.items[1].id == "move-to"); // four slots: 0, 90, 180, 270
    CHECK(find(organize, "action:compress") && find(organize, "action:compress")->items.size() == 2);

    // Mark: Favorite is a flip slice, Activities joins it.
    const Slice &mark = pie.items[3];
    CHECK(find(mark, "favorite") && find(mark, "favorite")->control == "flip" && find(mark, "action:activities"));

    // Remove at 180: Move to trash nearest the bottom; every leaf is pulled.
    const Slice &remove = pie.items[4];
    CHECK(remove.items.size() == 3);
    CHECK(remove.items[1].id == "trash"); // three slots: 0, 120, 240 -> 120 is nearest 180
    for (const auto &s : remove.items) {
        CHECK(s.control == "pull");
    }
    CHECK(find(remove, "action:shred"));

    // Info: Properties, then the checksum.
    CHECK(find(pie.items[5], "properties") && find(pie.items[5], "action:calculate-checksum"));

    // Edit at 270: Copy in the slot nearest 9 o'clock (rule 2.31).
    const Slice &edit = pie.items[6];
    CHECK((ids(edit) == std::vector<std::string>{"cut", "rename", "duplicate", "copy"}));

    // More: what fits nowhere else.
    CHECK((ids(pie.items[7]) == std::vector<std::string>{"action:tt-hello"}));
    CHECK(engineAccepts(filePieDocument(note())));

    // A read-only folder with nothing to paste: same places, dimmed items.
    FileTarget folder;
    folder.title = "Surveys";
    folder.description = "14 items";
    folder.urls = "file:///home/user/Surveys";
    folder.folder = true;
    folder.canWrite = false;
    const Slice f = filePie(folder);
    CHECK(f.id == "folder" && ids(f) == ids(pie));
    CHECK(f.items[0].items[0].id == "open" && f.items[0].items[0].actionType == "file.open");
    CHECK(find(f.items[0], "open-new-window"));
    CHECK(!f.items[4].enabled); // nothing removable: the category dims, in place
    CHECK(f.items[4].items.size() == 2);
    const Slice *paste = find(f.items[6], "paste");
    CHECK(paste && !paste->enabled);
    CHECK(!f.items[7].enabled && f.items[7].items.empty()); // More, empty: dimmed in its slot
    CHECK(engineAccepts(filePieDocument(folder)));

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("file pie: all checks passed\n");
    return 0;
}
