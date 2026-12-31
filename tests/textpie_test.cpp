// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The text-selection pie (atlas p. 67; approved 2026-12-01, docs/decisions.md
// 19): eight categories in fixed places, filled from the app's own menu,
// each default in line, and what cannot be done dimmed in place.

#include "check.h"
#include "morecheck.h"

#include <textpie.h>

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

SourceItem app(const std::string &label, const std::string &name = {}, const std::string &icon = {}, bool enabled = true)
{
    SourceItem i;
    i.label = label;
    i.name = name;
    i.icon = icon;
    i.ref = label;
    i.enabled = enabled;
    return i;
}

// A QLineEdit's own menu, as the Qt bridge reads it, plus two app actions.
SourceMenu lineEdit(bool readOnly)
{
    SourceMenu m;
    m.title = "TT Qt app";
    m.actionType = "dbusmenu.event";
    SourceItem sep;
    sep.kind = SourceItem::Kind::Separator;
    m.items = {app("Undo", "edit-undo", "edit-undo", !readOnly),
               app("Redo", "edit-redo", "edit-redo", !readOnly),
               sep,
               app("Cut", "edit-cut", "edit-cut", !readOnly),
               app("Copy", "edit-copy", "edit-copy"),
               app("Paste", "edit-paste", "edit-paste", !readOnly),
               app("Delete", "edit-delete", "edit-delete", !readOnly),
               sep,
               app("Select All", "select-all", "edit-select-all"),
               app("Search the Web"),
               app("Bold", {}, "format-text-bold", !readOnly)};
    return m;
}
} // namespace

int main()
{
    const auto t = textItemMenu(lineEdit(false));
    CHECK(t);
    const Slice pie = textPie(*t);
    CHECK(pie.id == "text" && pie.label == "TT Qt app");
    // Eight categories, clockwise from the top.
    CHECK((ids(pie) == std::vector<std::string>{"look-up", "share", "paste", "format", "cut", "select", "copy", "more"}));
    // Each default in line: two items in Paste (3 o'clock, 90 degrees) put
    // Paste at the slot nearest 90; alone, a category's item is its default.
    CHECK(pie.items[0].items.size() == 1 && pie.items[0].items[0].id == "action:search-the-web");
    CHECK(!pie.items[1].enabled && pie.items[1].items.empty()); // nothing to share: dimmed in its slot
    CHECK((ids(pie.items[2]) == std::vector<std::string>{"action:edit-paste"}));
    CHECK((ids(pie.items[3]) == std::vector<std::string>{"action:bold"}));
    // Cut at the bottom (180): Cut in the slot nearest 180, Delete with it,
    // not pulled (undo brings text back).
    const Slice &cut = pie.items[4];
    CHECK(cut.items.size() == 2 && cut.items[1].id == "action:edit-cut" && find(cut, "action:edit-delete"));
    CHECK(find(cut, "action:edit-delete")->control.empty());
    CHECK((ids(pie.items[5]) == std::vector<std::string>{"action:select-all"}));
    CHECK((ids(pie.items[6]) == std::vector<std::string>{"action:edit-copy"}));
    // More: every entry, A to Z, with those that fit nowhere else.
    CHECK(moreHoldsEverything(pie, {"action:edit-redo", "action:edit-undo"}));
    CHECK(pie.items[6].items[0].actionType == "dbusmenu.event" && pie.items[6].items[0].actionArgs.at("ref") == "Copy");
    CHECK(engineAccepts(textPieDocument(*t)));
    // Every category, and the Share… group, carries an icon (the search shows them).
    for (const auto &c : pie.items) {
        CHECK(!c.icon.empty());
        for (const auto &i : c.items) {
            CHECK(i.id != "share-targets" || !i.icon.empty());
        }
    }

    // Read-only text: the same places; Paste, Cut and Format are dimmed.
    const Slice ro = textPie(*textItemMenu(lineEdit(true)));
    CHECK(ids(ro) == ids(pie));
    CHECK(!ro.items[2].enabled && !ro.items[3].enabled && !ro.items[4].enabled);
    CHECK(ro.items[6].enabled && ro.items[5].enabled);

    // A share action: Share… opens a child pie of it (decision 33).
    SourceMenu shared = lineEdit(false);
    shared.items.push_back(app("Send to Phone", {}, "kdeconnect"));
    const Slice sp = textPie(*textItemMenu(shared));
    CHECK(sp.items[1].enabled && sp.items[1].items.size() == 1 && sp.items[1].items[0].id == "share-targets");
    CHECK((ids(sp.items[1].items[0]) == std::vector<std::string>{"action:send-to-phone"}));

    // Selected text: Look up's own Search leads it, searching for the text.
    SourceMenu selected = lineEdit(false);
    selected.selection = {"hello ring"};
    const auto st = textItemMenu(selected);
    CHECK(st && st->selectedText == "hello ring");
    const Slice ls = textPie(*st);
    CHECK(ls.items[0].items.size() == 2);
    CHECK(ls.items[0].items[0].id == "search" && ls.items[0].items[0].actionType == TextSearchAction
          && ls.items[0].items[0].actionArgs.at("text") == "hello ring"); // two slots: 0 and 180, Search at 0
    CHECK(engineAccepts(textPieDocument(*st)));
    // The hub names the selection (rule 1.3), the window as its metadata
    // line (live walk LW-28); long or multi-line text is one line, cut at
    // 40 characters with an ellipsis.
    CHECK(ls.label == "hello ring" && ls.description == "TT Qt app");
    SourceMenu longSel = lineEdit(false);
    longSel.selection = {"first line\nand a second line that goes on well past forty characters"};
    const Slice ll = textPie(*textItemMenu(longSel));
    CHECK(ll.label == "first line and a second line that goes o\xe2\x80\xa6");
    CHECK(ll.label.find('\n') == std::string::npos);
    SourceMenu accented = lineEdit(false);
    accented.selection = {"\xc3\xa9t\xc3\xa9 \xc3\xa0 Paris, quarante caract\xc3\xa8res et quelques autres"};
    const Slice al = textPie(*textItemMenu(accented));
    CHECK(al.label.size() > 40 && al.label.compare(al.label.size() - 3, 3, "\xe2\x80\xa6") == 0); // cut on a character, not a byte

    // An untitled text menu still names its hub (the engine wants every level
    // named): PLACEHOLDER "Text".
    SourceMenu untitled = lineEdit(false);
    untitled.title.clear();
    const Slice ut = textPie(*textItemMenu(untitled));
    CHECK(ut.label == "Text");
    CHECK(engineAccepts(textPieDocument(*textItemMenu(untitled))));

    // The on-screen keyboard item: only where KWin has an on-screen keyboard
    // (`available`), Hide while it is up (`visible`).
    CHECK(textKeyboardFor(false, false) == TextKeyboard::None);
    CHECK(textKeyboardFor(false, true) == TextKeyboard::None);
    CHECK(textKeyboardFor(true, false) == TextKeyboard::Show);
    CHECK(textKeyboardFor(true, true) == TextKeyboard::Hide);
    // None: no item anywhere (the pie above has none).
    for (const auto &c : pie.items) {
        CHECK(!find(c, "keyboard"));
    }
    // Show: in More only, A to Z among every entry; the eight categories and
    // their contents keep their places.
    auto withKeyboard = *t;
    withKeyboard.keyboard = textKeyboardFor(true, false);
    const Slice kp = textPie(withKeyboard);
    CHECK(ids(kp) == ids(pie));
    for (std::size_t c = 0; c + 1 < kp.items.size(); ++c) {
        CHECK(ids(kp.items[c]) == ids(pie.items[c]));
        CHECK(!find(kp.items[c], "keyboard"));
    }
    const Slice *show = find(kp.items[7], "keyboard");
    CHECK(show && show->label == "Show keyboard" && show->icon == "tt-virtualkeyboard" && show->enabled);
    CHECK(show && show->actionType == TextKeyboardAction && show->actionArgs.at("show") == "true");
    CHECK(show && show->control.empty()); // a click shows it, nothing to pull
    CHECK(kp.items[7].items.size() == pie.items[7].items.size() + 1);
    CHECK(moreHoldsEverything(kp, {"action:edit-redo", "action:edit-undo", "keyboard"}));
    CHECK(engineAccepts(textPieDocument(withKeyboard)));
    // Hide: the same place, the other label and glyph.
    withKeyboard.keyboard = textKeyboardFor(true, true);
    const Slice hp = textPie(withKeyboard);
    const Slice *hide = find(hp.items[7], "keyboard");
    CHECK(hide && hide->label == "Hide keyboard" && hide->icon == "tt-virtualkeyboardoff");
    CHECK(hide && hide->actionArgs.at("show") == "false");
    CHECK(moreHoldsEverything(hp, {"action:edit-redo", "action:edit-undo", "keyboard"}));
    // Also in read-only text and with selected text (Look up's Search leads
    // Look up as before).
    auto roKeyboard = *textItemMenu(lineEdit(true));
    roKeyboard.keyboard = TextKeyboard::Show;
    CHECK(find(textPie(roKeyboard).items[7], "keyboard"));
    auto selKeyboard = *st;
    selKeyboard.keyboard = TextKeyboard::Show;
    const Slice skp = textPie(selKeyboard);
    CHECK(skp.items[0].items[0].id == "search" && find(skp.items[7], "keyboard"));

    // Not a text menu: no Select all (a tray menu), or no Copy.
    SourceMenu tray;
    tray.items = {app("Open"), app("Copy", "edit-copy"), app("Quit")};
    CHECK(!textItemMenu(tray));
    SourceMenu noCopy;
    noCopy.items = {app("Select All", "select-all"), app("Paste", "edit-paste")};
    CHECK(!textItemMenu(noCopy));

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("text pie: all checks passed\n");
    return 0;
}
