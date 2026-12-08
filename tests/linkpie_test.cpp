// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The link pie (atlas p. 68; approved 2026-12-01, docs/decisions.md 20):
// five categories in fixed places, filled from the app's own link menu,
// each default in line, and what is not offered dimmed in place.

#include "check.h"

#include <linkpie.h>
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

SourceItem app(const std::string &label, const std::string &name = {}, const std::string &icon = {})
{
    SourceItem i;
    i.label = label;
    i.name = name;
    i.icon = icon;
    i.ref = label;
    return i;
}

// A browser's menu on a link.
SourceMenu browser()
{
    SourceMenu m;
    m.title = "TT Browser";
    m.actionType = "dbusmenu.event";
    m.items = {app("Open Link in New Tab"), app("Open Link"), app("Open Link in New Window"), app("Open Link in Private Window"),
               app("Bookmark Link"), app("Save Link As\xe2\x80\xa6"), app("Copy Link Address", "copy-link-location"), app("Copy Link Text"),
               app("Send Link to Device"), app("Inspect")};
    return m;
}
} // namespace

int main()
{
    const auto t = linkItemMenu(browser());
    CHECK(t);
    const Slice pie = linkPie(*t);
    // Every category, and the Share… group, carries an icon (the search shows them).
    for (const auto &c : pie.items) {
        CHECK(!c.icon.empty());
        for (const auto &i : c.items) {
            CHECK(i.id != "share-targets" || !i.icon.empty());
        }
    }
    CHECK(pie.id == "link" && pie.label == "TT Browser");
    // Five categories, clockwise from the top (rule 2.30: its own kind).
    CHECK((ids(pie) == std::vector<std::string>{"open", "share", "save", "more", "copy"}));
    // Open at 0: Open here in the slot nearest the top, the others after it.
    const Slice &open = pie.items[0];
    CHECK(open.items.size() == 4 && open.items[0].id == "action:open-link");
    // Share at 72: Share… opens the share targets (decision 33).
    CHECK(pie.items[1].items.size() == 1 && pie.items[1].items[0].id == "share-targets");
    CHECK((ids(pie.items[1].items[0]) == std::vector<std::string>{"action:send-link-to-device"}));
    // Save at 144: Save link as… nearest 144 of two slots (0, 180), Bookmark with it.
    CHECK((ids(pie.items[2]) == std::vector<std::string>{"action:bookmark-link", "action:save-link-as\xe2\x80\xa6"}));
    // More at 216: the rest.
    CHECK((ids(pie.items[3]) == std::vector<std::string>{"action:inspect"}));
    // Copy at 288 (on the left, rule 2.31): Copy link nearest 288 of two slots
    // (0, 180 -> 0 is nearer), Copy link text with it.
    CHECK((ids(pie.items[4]) == std::vector<std::string>{"action:copy-link-location", "action:copy-link-text"}));
    CHECK(engineAccepts(linkPieDocument(*t)));

    // Qt's text view on a link (QTextBrowser): Copy, Copy Link Location,
    // Select All. The link pie wins; the text actions find their places.
    SourceMenu textView;
    textView.items = {app("Copy", "edit-copy", "edit-copy"), app("Copy Link Location", "link-copy"), app("Select All", "select-all")};
    CHECK(textItemMenu(textView)); // it is a text menu too: the host asks for the link first
    const auto tv = linkItemMenu(textView);
    CHECK(tv);
    const Slice l = linkPie(*tv);
    CHECK(!l.items[0].enabled && l.items[0].items.empty()); // no Open offered: dimmed in its slot
    CHECK(!l.items[1].enabled && !l.items[2].enabled);
    CHECK(l.items[4].items.size() == 2 && l.items[4].items[0].id == "action:link-copy");
    CHECK((ids(l.items[3]) == std::vector<std::string>{"action:select-all"}));
    CHECK(l.label == "Link"); // untitled: PLACEHOLDER name, as the engine wants every level named
    CHECK(engineAccepts(linkPieDocument(*tv)));

    // The same text view on plain text: Copy Link Location is there but
    // disabled. Not a link menu: the text pie takes it (live walk LW-73).
    SourceMenu plainText = textView;
    plainText.items[1].enabled = false;
    CHECK(!linkItemMenu(plainText));
    CHECK(textItemMenu(plainText));
    // ...unless the app says which link the menu is for.
    plainText.link = "https://ticktock.invalid/";
    CHECK(linkItemMenu(plainText));

    // No way to copy a link: not a link menu.
    SourceMenu plain;
    plain.items = {app("Open"), app("Copy", "edit-copy")};
    CHECK(!linkItemMenu(plain));

    // The hub names the link when the app says which (live walk LW-63): no
    // scheme, no closing slash, one line cut at 40 characters; the window
    // below it. Without one, the window's title as before.
    {
        SourceMenu named = browser();
        named.link = "https://ticktock.invalid/";
        const Slice p = linkPie(*linkItemMenu(named));
        CHECK(p.label == "ticktock.invalid" && p.description == named.title);
        named.link = "https://example.invalid/a/very/long/path/that/goes/on/and/on/page.html";
        const Slice l = linkPie(*linkItemMenu(named));
        CHECK(l.label == "example.invalid/a/very/long/path/that/go\xe2\x80\xa6");
        named.link = "file:///tmp/page.html";
        CHECK(linkPie(*linkItemMenu(named)).label == "/tmp/page.html");
        const Slice untitled = linkPie(*linkItemMenu(browser()));
        CHECK(untitled.label == (browser().title.empty() ? std::string("Link") : browser().title));
    }

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("link pie: all checks passed\n");
    return 0;
}
