// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The image pie for an image inside an app (atlas p. 69; approved
// 2026-12-02, docs/decisions.md 23): the file pie's eight categories,
// filled from the app's image menu, Save image as… leading Organize and
// Copy image leading Edit, Remove dimmed when nothing deletes.

#include "check.h"
#include "morecheck.h"

#include <imagepie.h>
#include <linkpie.h>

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

SourceItem app(const std::string &label)
{
    SourceItem i;
    i.label = label;
    i.ref = label;
    return i;
}

// A browser's menu on an image on a web page.
SourceMenu webImage()
{
    SourceMenu m;
    m.title = "harbor-dawn.jpg";
    m.actionType = "dbusmenu.event";
    m.items = {app("Open Image in New Tab"), app("Save Image As\xe2\x80\xa6"), app("Copy Image"), app("Copy Image Address"),
               app("Set as Wallpaper"), app("Inspect")};
    return m;
}
} // namespace

int main()
{
    const auto t = imageItemMenu(webImage());
    CHECK(t);
    const Slice pie = imagePie(*t);
    CHECK(pie.id == "image" && pie.label == "harbor-dawn.jpg");
    // The file pie's eight categories, so a direction means the same.
    CHECK((ids(pie) == std::vector<std::string>{"open", "share", "organize", "mark", "remove", "info", "edit", "more"}));
    CHECK((ids(pie.items[0]) == std::vector<std::string>{"action:open-image-in-new-tab"}));
    // Organize at 90: Save image as… leads, nearest 90 of two slots (0, 180: tie, the first).
    CHECK(pie.items[2].items.size() == 2 && pie.items[2].items[0].label == "Save Image As\xe2\x80\xa6");
    // Remove: nothing deletes a web image: dimmed in its slot.
    CHECK(!pie.items[4].enabled && pie.items[4].items.empty());
    // Edit at 270: Copy image leads, nearest 270 of two (0, 180: tie, the first).
    CHECK(pie.items[6].items.size() == 2 && pie.items[6].items[0].id == "action:copy-image");
    CHECK(moreHoldsEverything(pie, {"action:inspect"}));
    CHECK(!pie.items[1].enabled && !pie.items[3].enabled && !pie.items[5].enabled);
    CHECK(engineAccepts(imagePieDocument(*t)));

    // A gallery's image: Delete is offered, pulled past the rim; a share
    // action opens Share…'s child pie.
    SourceMenu gallery = webImage();
    gallery.items = {app("Copy Image"), app("Delete"), app("Send to Phone"), app("Image Properties")};
    const Slice g = imagePie(*imageItemMenu(gallery));
    CHECK(g.items[4].enabled && g.items[4].items[0].control == "pull");
    CHECK(g.items[1].items.size() == 1 && g.items[1].items[0].id == "share-targets");
    CHECK((ids(g.items[5]) == std::vector<std::string>{"action:image-properties"}));
    CHECK(engineAccepts(imagePieDocument(*imageItemMenu(gallery))));

    // Not an image menu; and an image that is a link is a link menu too (the
    // host asks for the link pie first).
    SourceMenu plain;
    plain.items = {app("Copy"), app("Paste")};
    CHECK(!imageItemMenu(plain));
    SourceMenu linked = webImage();
    linked.items.push_back(app("Copy Link Address"));
    CHECK(imageItemMenu(linked) && linkItemMenu(linked));

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("image pie: all checks passed\n");
    return 0;
}
