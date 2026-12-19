// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The pie on a folder's empty space (viewpie.h): eight fixed places, whatever
// the menu brings, and everything in More.

#include "check.h"

#include <filepie.h>
#include <viewpie.h>

#include <string>
#include <vector>

using namespace ticktock::contextpies;

namespace
{
SourceItem item(const std::string &label, const std::string &name = {}, const std::string &icon = {}, const std::vector<std::string> &children = {})
{
    SourceItem i;
    i.label = label;
    i.name = name;
    i.icon = icon;
    i.ref = label;
    for (const auto &c : children) {
        i.children.push_back(item(c));
    }
    return i;
}

/// Dolphin 26.08's menu on empty space, as the Qt bridge exports it.
SourceMenu background(bool copied)
{
    SourceMenu m;
    m.title = "Documents";
    m.actionType = "dbusmenu.event";
    SourceItem sep;
    sep.kind = SourceItem::Kind::Separator;
    SourceItem window = item("Menu", {}, "application-menu");
    window.visible = false;
    SourceItem view = item("Change View Mode", "view_mode", "view-list-icons", {"Icons", "Compact", "Details"});
    for (auto &v : view.children) {
        v.toggle = Toggle::Radio;
        v.checked = v.label == "Icons";
    }
    m.items = {window, item("Create New", "new_menu", "list-add", {"Folder...", "Text File..."}),
               item("Open Folder With", "openwith_submenu", "document-open", {"Kate", "Gwenview"})};
    if (copied) {
        m.items.push_back(item("Paste One File", "edit_paste", "edit-paste"));
    }
    for (const auto &i : {sep, item("Sort By", "sort", "view-sort", {"Name", "Size"}), view, sep,
                          item("Open Terminal Here", "open_terminal_here", "utilities-terminal"), item("Start a Slideshow", {}, "gwenview"),
                          item("Activities", {}, "activities", {"Link to Default"}), item("Compress", {}, "archive-insert", {"Here"}),
                          item("Assign Tags", {}, "tag", {"Edit tags..."}), sep, item("Properties", "properties", "document-properties")}) {
        m.items.push_back(i);
    }
    return m;
}

std::vector<std::string> labels(const Slice &s)
{
    std::vector<std::string> out;
    for (const auto &i : s.items) {
        out.push_back(i.label);
    }
    return out;
}
} // namespace

int main()
{
    CHECK(isFolderViewMenu(background(false)) && !fileItemMenu(background(true)));
    for (const bool copied : {false, true}) {
        const Slice pie = folderViewPie(background(copied));
        CHECK(pie.label == "Documents" && pie.items.size() == 8);
        std::vector<std::string> ids;
        for (const auto &s : pie.items) {
            ids.push_back(s.id);
        }
        // The same places with and without something to paste.
        CHECK((ids == std::vector<std::string>{"new", "open", "paste", "mark", "sort", "info", "view", "more"}));
        // New: the folder straight on; the app's own words, our glyph.
        CHECK(pie.items[0].label == "Create New" && pie.items[0].icon == "tt-new" && pie.items[0].items[0].label == "Folder...");
        CHECK((labels(pie.items[1]) == std::vector<std::string>{"Open Folder With", "Open Terminal Here"}));
        // Paste, on the right (rule 2.31): dimmed in its place with nothing copied.
        CHECK(pie.items[2].enabled == copied && pie.items[2].icon == "tt-paste" && pie.items[2].items.empty());
        CHECK(pie.items[2].label == (copied ? "Paste One File" : "Paste"));
        CHECK(!copied || pie.items[2].actionArgs.at("ref") == "Paste One File");
        CHECK(pie.items[3].label == "Mark" && pie.items[3].items.size() == 2);
        CHECK(pie.items[4].label == "Sort By" && pie.items[4].icon == "tt-sort" && pie.items[4].items.size() == 2);
        CHECK(pie.items[5].label == "Properties" && pie.items[5].actionType == "dbusmenu.event" && pie.items[5].icon == "tt-info");
        CHECK(pie.items[6].label == "Change View Mode" && pie.items[6].icon == "tt-view" && pie.items[6].items.size() == 3 && pie.items[6].items[0].checked);
        // More: everything the app shows, A to Z, those on the pie included.
        const std::vector<std::string> more = labels(pie.items[7]);
        CHECK(more.size() == (copied ? 11u : 10u) && more.front() == "Activities" && more.back() == "Start a Slideshow");
        CHECK(engineAccepts(toMenuDocument(pie)));
    }
    // The trash: Empty Trash is in More, and has to be pulled (rule 2.29).
    {
        SourceMenu trash = background(false);
        trash.items.push_back(item("Delete permanently", {}, "edit-delete"));
        const Slice pie = folderViewPie(trash);
        bool pulled = false;
        for (const auto &s : pie.items[7].items) {
            // In a reel it opens a pie of its own, to be pulled there.
            pulled = pulled || (s.label == "Delete permanently" && s.control.empty() && s.items.size() == 1 && s.items[0].control == "pull");
        }
        CHECK(pulled && engineAccepts(toMenuDocument(pie)));
    }
    // A file's menu, or any other app's, is not it.
    SourceMenu other;
    other.items = {item("Paste", "edit_paste"), item("Sort By", "sort", {}, {"Name"})};
    CHECK(!isFolderViewMenu(other));
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::puts("ok: folder view pie");
    return 0;
}
