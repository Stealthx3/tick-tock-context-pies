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
    openWith.app = "org.example.Kate"; // the reader found the app (KIO's KService)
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
    CHECK(open.items[0].kind.empty() && open.items[1].kind.empty()); // verbs, not apps
    // Open starts the preferred app: it names it, so the look draws that
    // app's icon (round 32, item 36); Open With… starts none.
    CHECK(open.items[0].appId == "org.example.Kate" && open.items[1].appId.empty());
    CHECK(filePieDocument(note()).find("\"appId\":\"org.example.Kate\"") != std::string::npos);

    // The built-ins have KDE's shortcuts, an app's entries their own (2.34).
    CHECK(find(pie.items[6], "copy")->shortcut == "Ctrl+C" && find(pie.items[6], "rename")->shortcut == "F2");
    CHECK(pie.items[1].shortcut.empty());

    // Share at 45 degrees (decision 33): what the service menus offer. Here
    // that is Bluetooth alone, so Share is that (the maintainer, 2026-12-18),
    // in its place, with its id and glyph.
    const Slice &share = pie.items[1];
    CHECK(share.items.empty() && share.id == "share" && share.label == "Send via Bluetooth" && share.icon == "tt-share");
    CHECK(share.enabled && share.actionType == "qmenu.trigger" && share.actionArgs.at("ref") == "Send via Bluetooth");

    // Organize at 90 degrees: Move to… (default) in the slot nearest 3
    // o'clock; Compress is one slice opening the app's Compress entries.
    const Slice &organize = pie.items[2];
    CHECK(organize.items.size() == 3); // Move to…, Copy to…, Compress
    CHECK(organize.items[1].id == "move-to"); // three slots: 0, 120, 240
    CHECK(find(organize, "compress") && find(organize, "compress")->items.size() == 2 && !find(organize, "action:compress"));

    // Mark: nothing offers Favorite here, so there is none; Activities leads.
    // Alone in Mark, they are Mark's slice: an app's submenu keeps its name.
    const Slice &mark = pie.items[3];
    CHECK(mark.id == "mark" && mark.label == "Activities" && mark.actionType.empty());
    CHECK((ids(mark) == std::vector<std::string>{"action:link-to-default"}));

    // Remove at 180: Move to trash nearest the bottom; every leaf is pulled.
    const Slice &remove = pie.items[4];
    CHECK(remove.items.size() == 2 && remove.items[1].id == "trash"); // and Shred; no Delete (below)
    for (const auto &s : remove.items) {
        CHECK(s.control == "pull");
    }
    CHECK(find(remove, "action:shred"));

    // Info: Properties, then the checksum.
    CHECK(find(pie.items[5], "properties") && find(pie.items[5], "action:calculate-checksum"));

    // Edit at 270: Copy in the slot nearest 9 o'clock (rule 2.31).
    const Slice &edit = pie.items[6];
    CHECK((ids(edit) == std::vector<std::string>{"cut", "rename", "duplicate", "copy"}));

    // More: every entry, those on the pie included, A to Z (the maintainer,
    // 2026-12-18); the one that fits nowhere else is there only.
    CHECK((ids(pie.items[7])
           == std::vector<std::string>{"action:activities", "action:calculate-checksum", "compress", "copy", "copy-to", "cut", "duplicate", "trash", "move-to",
                                       "open", "action:openwith-browse", "properties", "rename", "share-targets", "action:shred", "action:tt-hello"}));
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
    CHECK(f.items[4].items.empty() && f.items[4].label == "Move to trash" && f.items[4].control == "pull");
    const Slice *paste = find(f.items[6], "paste");
    CHECK(paste && !paste->enabled);
    CHECK(f.items[7].enabled && f.items[7].items.size() == 11); // More has them all, the dimmed ones dimmed
    CHECK(find(f.items[7], "paste") && !find(f.items[7], "paste")->enabled && find(f.items[7], "trash")->items.size() == 1
          && find(f.items[7], "trash")->items[0].control == "pull"); // in a reel: a pie to pull it from
    CHECK(engineAccepts(filePieDocument(folder)));

    // A category with one thing in it is that thing (the maintainer,
    // 2026-12-18): Properties on Info's slice, the Trash on Remove's, pulled
    // past the rim from the first ring. Two things, and it opens again.
    CHECK(f.items[5].id == "info" && f.items[5].label == "Properties" && f.items[5].icon == "tt-info" && f.items[5].actionType == "file.properties");
    {
        FileTarget plain;
        plain.title = "a.txt";
        plain.urls = "file:///home/user/a.txt";
        plain.appActionType = "qmenu.trigger";
        SourceItem share = app("Share");
        share.children = {app("Send via Email"), app("Copy to Clipboard")};
        SourceItem places = app("Add to Places", "add_to_places", "bookmark-new"), tags = app("Assign Tags");
        tags.children = {app("Edit tags...")};
        plain.appActions = {share, places, tags};
        Slice p = filePie(plain);
        CHECK(p.items[1].label == "Share" && p.items[1].items.size() == 2 && p.items[1].actionType.empty()); // its targets at once
        CHECK(p.items[3].label == "Mark" && find(p.items[3], "favorite") && find(p.items[3], "favorite")->label == "Add to Places"
              && find(p.items[3], "favorite")->items.empty());
        CHECK(p.items[4].id == "remove" && p.items[4].label == "Move to trash" && p.items[4].control == "pull" && p.items[4].icon == "tt-delete");
        CHECK(p.items[7].id == "more" && find(p.items[7], "trash") && find(p.items[7], "properties") && find(p.items[7], "share-targets")->items.size() == 2);
        CHECK(engineAccepts(toMenuDocument(p)));
        // Delete, for good, beside the Trash only where KDE's setting asks for
        // it, or where there is no trash.
        plain.showDelete = true;
        p = filePie(plain);
        CHECK(p.items[4].label == "Remove" && p.items[4].items.size() == 2 && p.items[4].items[1].id == "trash" && p.items[4].items[0].id == "delete");
        // Told apart at a glance (the maintainer's icon picks, 2026-12-18).
        CHECK(p.items[4].items[0].icon == "tt-deleteforever" && p.items[4].items[1].icon == "tt-delete");
        CHECK(find(p.items[6], "duplicate")->icon == "tt-duplicate" && find(p.items[7], "properties")->icon == "tt-properties");
        plain.showDelete = false;
        plain.canTrash = false;
        p = filePie(plain);
        CHECK(find(p.items[4], "delete") && find(p.items[4], "delete")->enabled && !find(p.items[4], "trash")->enabled);
        // Compress alone in Dolphin's Organize brings its own name and glyph.
        plain.appOnly = true;
        SourceItem compress = app("Compress", {}, "archive-insert");
        compress.children = {app("Compress to zip", {}, "archive-insert"), app("Compress to\xe2\x80\xa6", {}, "archive-insert")};
        plain.appActions = {app("Copy", "edit_copy", "edit-copy"), compress};
        p = filePie(plain);
        CHECK(p.items[2].id == "organize" && p.items[2].label == "Compress" && p.items[2].icon == "tt-archive" && p.items[2].items.size() == 2);
        CHECK(p.items[6].label == "Copy" && p.items[6].items.empty() && p.items[6].enabled);
    }

    // Dolphin's own item menu on an image, as the Qt bridge exports it: the
    // file pie opens in its place, filled with Dolphin's actions.
    SourceMenu dolphin;
    dolphin.title = "Pictures \xe2\x80\x94 Dolphin";
    dolphin.actionType = "dbusmenu.event";
    dolphin.actionArgs = {{"service", ":1.42"}, {"path", "/org/ticktock/qtbridge/menu1"}};
    {
        SourceItem openWith = app("Open with Gwenview", "openwith", "gwenview");
        SourceItem openWithMenu = app("Open With", "openWith_submenu");
        openWithMenu.children = {app("Okular", "openwith", "okular"), app("Other Application\xe2\x80\xa6", "openwith_browse")};
        SourceItem wallpaper = app("Set as Wallpaper", {}, "viewimage");
        wallpaper.children = {app("Desktop"), app("Lockscreen"), app("Both")};
        SourceItem copyTo = app("Copy To", "copyTo_submenu");
        copyTo.children = {app("Home Folder", "home")};
        SourceItem moveTo = app("Move To", "moveTo_submenu");
        moveTo.children = {app("Home Folder", "home")};
        SourceItem sep;
        sep.kind = SourceItem::Kind::Separator;
        dolphin.items = {openWith, openWithMenu, app("Cut", "edit_cut", "edit-cut"), app("Copy", "edit_copy", "edit-copy"),
                         app("Copy Location", "copy_location", "edit-copy-path"), app("Duplicate Here", "duplicate", "edit-duplicate"),
                         app("Rename\xe2\x80\xa6", "renamefile", "edit-rename"), sep, app("Move to Trash", {}, "user-trash"),
                         wallpaper, app("Zeta Tool"), app("Alpha Tool"), copyTo, moveTo, sep, app("Properties", "properties", "document-properties")};
    }
    {
        // KDE's file dialog (KDirOperator), as the e2e case dialog reads it:
        // Open With and Rename, no Copy. It opens as the file pie too.
        SourceMenu dialog;
        dialog.title = "TT Open";
        dialog.actionType = "dbusmenu.event";
        dialog.selection = {"a.txt"};
        dialog.selectionCount = 1;
        dialog.items = {app("Open With\xe2\x80\xa6", "openwith", "system-run"), app("Rename\xe2\x80\xa6", "renamefile", "edit-rename"),
                        app("Move to Trash", {}, "user-trash"), app("Sorting"), app("Properties", "properties", "document-properties")};
        const auto dt = fileItemMenu(dialog);
        CHECK(dt && dt->appOnly && dt->title == "a.txt");
        const Slice dp = filePie(*dt);
        CHECK(dp.items[4].enabled && dp.items[4].id == "remove" && dp.items[4].label == "Move to Trash" && dp.items[4].control == "pull");
        CHECK(engineAccepts(filePieDocument(*dt)));
        // All it offers is to ask for an app, and it says so.
        CHECK(dp.items[0].id == "open" && dp.items[0].label == "Open With\xe2\x80\xa6" && dp.items[0].items.empty());
        // Open With alone (no Rename, Trash or Delete) is not a file menu.
        SourceMenu openOnly;
        openOnly.items = {app("Open With\xe2\x80\xa6", "openwith")};
        CHECK(!fileItemMenu(openOnly));
    }
    // Several files of different kinds, as Dolphin shows them: "Open with
    // <app>" or a plain "Open" without a name, then "Open With…" under the
    // name one file's app has. Open opens them; it does not ask for an app.
    for (const bool oneApp : {true, false}) {
        SourceMenu several;
        several.actionType = "dbusmenu.event";
        several.selectionCount = 3;
        SourceItem open = oneApp ? app("Open with Kate", {}, "kate") : app("Open");
        open.app = oneApp ? "org.example.Kate" : "";
        several.items = {open, app("Open With\xe2\x80\xa6", "openwith", "system-run"), app("Copy", "edit_copy", "edit-copy"),
                         app("Rename\xe2\x80\xa6", "renamefile", "edit-rename")};
        auto st = fileItemMenu(several);
        CHECK(st && st->title == "3 items");
        for (const bool appOnly : {true, false}) {
            st->appOnly = appOnly; // Dolphin's menu, and the desktop's (ShowFileActions)
            const Slice sp = filePie(*st);
            const Slice &o = sp.items[0];
            CHECK(o.items.size() == 2 && o.items[0].id == "open" && o.items[0].label == "Open");
            CHECK(o.items[0].actionArgs.at("ref") == open.label);
            CHECK(o.items[1].label == "Open With\xe2\x80\xa6" && o.items[1].id != "open");
            CHECK(engineAccepts(filePieDocument(*st)));
        }
    }
    {
        // Dolphin 26.08: its Move to Trash has the icon trash-empty, and its
        // hamburger menu comes along hidden while the toolbar has the button.
        SourceMenu now;
        now.actionType = "dbusmenu.event";
        now.selection = {"a.txt"};
        SourceItem window = app("Menu", {}, "application-menu");
        window.visible = false;
        now.items = {window, app("Copy", "edit_copy", "edit-copy"), app("Rename\xe2\x80\xa6", "renamefile", "edit-rename"),
                     app("Move to Trash", {}, "trash-empty")};
        const Slice np = filePie(*fileItemMenu(now));
        CHECK(np.items[4].label == "Move to Trash" && np.items[4].items.empty() && np.items[4].icon == "tt-delete" && np.items[4].control == "pull");
        CHECK((ids(np.items[7]) == std::vector<std::string>{"copy", "trash", "rename"})); // no Menu
    }
    {
        SourceMenu notFiles; // Dolphin's menu on the view's background
        notFiles.items = {app("Paste", "edit_paste"), app("Properties", "properties")};
        CHECK(!fileItemMenu(notFiles));
    }
    const auto target = fileItemMenu(dolphin);
    CHECK(target && target->appOnly && !target->folder && target->image);
    // Each pie remembers its own zoom (tick-tock-pie-engine docs/zoom.md).
    CHECK(std::string(zoomKeyFor(*target)) == "image");
    CHECK(std::string(zoomKeyFor(note())) == "file" && std::string(zoomKeyFor(folder)) == "folder");
    const Slice d = filePie(*target);
    CHECK(d.id == "file" && d.label == "Pictures \xe2\x80\x94 Dolphin" && ids(d) == ids(pie));
    // Open: Dolphin's preferred app, then its Open With menu.
    CHECK(d.items[0].items[0].id == "open" && d.items[0].items[0].label == "Open" && d.items[0].items[0].actionType == "dbusmenu.event");
    CHECK(d.items[0].items[0].actionArgs.at("ref") == "Open with Gwenview" && d.items[0].items[0].actionArgs.at("service") == ":1.42");
    CHECK(find(d.items[0], "action:openwith-submenu"));
    // Its apps are apps, so the hub previews their icons (rule 1.3).
    const Slice *with = find(d.items[0], "action:openwith-submenu");
    CHECK(with && with->kind.empty() && with->items.size() == 2 && with->items[0].kind == "app" && with->items[1].kind.empty());
    CHECK(d.items[0].items[0].kind.empty());
    CHECK(filePieDocument(*target).find("\"kind\":\"app\"") != std::string::npos);
    // No built-ins the app does not have: no Share…, no Favorite.
    CHECK(d.items[1].items.empty() && !d.items[1].enabled && d.items[3].items.empty());
    // Organize on an image: Set as wallpaper is the default, toward 3 o'clock.
    const Slice &org = d.items[2];
    CHECK(org.items.size() == 3 && org.items[1].id == "action:set-as-wallpaper" && org.items[1].items.size() == 3);
    CHECK(find(org, "move-to") && find(org, "copy-to") && find(org, "move-to")->actionType.empty()); // KIO's submenus
    // Remove: Dolphin's Move to Trash, pulled; no Delete of ours.
    CHECK(d.items[4].items.empty() && d.items[4].label == "Move to Trash" && d.items[4].control == "pull");
    CHECK(d.items[5].items.empty() && d.items[5].label == "Properties");
    // Edit: Copy in the slot nearest 9 o'clock (288 of five); Copy Location joins.
    const Slice &ed = d.items[6];
    CHECK(ed.items.size() == 5 && ed.items[4].id == "copy" && find(ed, "action:copy-location") && find(ed, "rename") && find(ed, "duplicate"));
    // More: the rest, A to Z.
    CHECK(find(d.items[7], "action:alpha-tool") && find(d.items[7], "action:zeta-tool") && find(d.items[7], "rename"));
    CHECK(engineAccepts(filePieDocument(*target)));

    // The hub names the file when the bridge says what is selected, with
    // the window as its metadata line; several: "N items" (PLACEHOLDER).
    {
        SourceMenu named = dolphin;
        named.selection = {"cat.jpg"};
        const auto one = fileItemMenu(named);
        CHECK(one && one->title == "cat.jpg" && one->description == dolphin.title);
        named.selection = {"cat.jpg", "dog.jpg"};
        named.selectionCount = 30; // only the first names are sent
        const auto many = fileItemMenu(named);
        CHECK(many && many->title == "30 items" && many->description == dolphin.title);
        CHECK(target->title == dolphin.title); // nothing said: the window's title
    }

    // Decision 33 in Dolphin: Share…, Compress and Favorite each open a child
    // pie of what Dolphin and the service menus offer.
    {
        SourceMenu offered = dolphin;
        SourceItem purpose = app("Share", {}, "document-share");
        purpose.children = {app("Email"), app("Imgur")};
        SourceItem compress = app("Compress", {}, "ark");
        compress.children = {app("Here (as ZIP)"), app("Compress to\xe2\x80\xa6")};
        SourceItem extract = app("Extract", {}, "ark");
        extract.children = {app("Extract here")};
        offered.items.push_back(purpose);
        offered.items.push_back(app("Send to Phone", {}, "kdeconnect"));
        offered.items.push_back(compress);
        offered.items.push_back(extract);
        offered.items.push_back(app("Add to Places", "add_to_places", "bookmark-new"));
        const auto ot = fileItemMenu(offered);
        CHECK(ot);
        const Slice o = filePie(*ot);
        // Share opens the targets of Purpose's submenu (not nested again) and
        // KDE Connect's.
        CHECK(o.items[1].enabled && o.items[1].id == "share" && o.items[1].label == "Share");
        const Slice &targets = o.items[1];
        CHECK(targets.items.size() == 3 && find(targets, "action:send-to-phone") && find(targets, "action:email") && find(targets, "action:imgur"));
        // Compress gathers Ark's Compress entries; Extract stays its own.
        const Slice *c = find(o.items[2], "compress");
        CHECK(c && c->items.size() == 2 && c->items[0].actionArgs.at("ref") == "Here (as ZIP)");
        CHECK(find(o.items[2], "action:extract"));
        // Mark's one thing here: Add to Places.
        CHECK(o.items[3].id == "mark" && o.items[3].items.empty() && o.items[3].actionArgs.at("ref") == "Add to Places");
        CHECK(engineAccepts(filePieDocument(*ot)));
    }

    // Dolphin's folder menu: the folder variant, Open in new window first.
    SourceMenu dolphinFolder = dolphin;
    dolphinFolder.items = {app("Open in New Tab", "open_in_new_tab", "tab-new"), app("Open in New Window", "open_in_new_window", "window-new"),
                           app("Cut", "edit_cut"), app("Copy", "edit_copy"), app("Paste Into Folder", {}, "edit-paste"),
                           app("Rename\xe2\x80\xa6", "renamefile"), app("Move to Trash", "movetotrash"), app("Properties", "properties")};
    const auto ft = fileItemMenu(dolphinFolder);
    CHECK(ft && ft->folder && !ft->image && std::string(zoomKeyFor(*ft)) == "folder");
    const Slice df = filePie(*ft);
    CHECK(df.id == "folder" && df.items[0].items.size() == 2 && find(df.items[0], "open-new-window") && find(df.items[0], "action:open-in-new-tab"));
    CHECK(df.items[0].items[0].id == "open-new-window"); // the default, toward the top
    CHECK(find(df.items[6], "paste") && find(df.items[6], "paste")->actionArgs.at("ref") == "Paste Into Folder");
    CHECK(engineAccepts(filePieDocument(*ft)));

    {
        // Gwenview's image view (ViewMainPage::showContextMenu): Copy, Copy
        // To, Move To, Link To and Open With, but no Rename or Trash. It opens
        // as the file pie, its own actions in the built-in slices (live walk
        // LW-65), not as the dynamic pie's reel.
        SourceMenu gwenview;
        gwenview.title = "p.png \xe2\x80\x94 Gwenview";
        gwenview.actionType = "dbusmenu.event";
        SourceItem sep;
        sep.kind = SourceItem::Kind::Separator;
        gwenview.items = {app("Full Screen Mode", "fullscreen", "view-fullscreen"), sep, app("Previous", "go_previous"), app("Next", "go_next"), sep,
                          app("Zoom to Fit", "view_zoom_to_fit"), app("Zoom In", "view_zoom_in"), app("Zoom Out", "view_zoom_out"), sep,
                          app("Copy", "edit_copy", "edit-copy"), app("Copy To\xe2\x80\xa6", "file_copy_to", "edit-copy"),
                          app("Move To\xe2\x80\xa6", "file_move_to", "go-jump"), app("Link To\xe2\x80\xa6", "file_link_to", "edit-link"), sep,
                          app("Open in New Window", "file_open_in_new_window", "window-new"), app("Open With", "file_open_with"),
                          app("Open Containing Folder", "file_open_containing_folder", "document-open-folder")};
        auto gt = fileItemMenu(gwenview);
        CHECK(gt && gt->appOnly && !gt->folder);
        const Slice gp = filePie(*gt);
        CHECK(find(gp.items[2], "copy-to") && find(gp.items[2], "move-to")); // Organize
        CHECK(find(gp.items[6], "copy")); // Edit
        CHECK(gp.items[2].items.size() >= 2 && engineAccepts(filePieDocument(*gt)));
        // Its browse view's names fill Rename, Trash and Properties too.
        SourceMenu browse;
        browse.items = {app("Copy", "edit_copy"), app("Rename\xe2\x80\xa6", "file_rename"), app("Move to Trash", "file_trash"),
                        app("Properties", "file_show_properties")};
        const auto bt = fileItemMenu(browse);
        CHECK(bt);
        const Slice bp = filePie(*bt);
        CHECK(find(bp.items[6], "rename") && bp.items[4].control == "pull" && bp.items[4].items.empty() && bp.items[5].label == "Properties");
        // An image viewer (most of its MIME types are images) makes it the image variant.
        CHECK(imageViewerApp({"image/png", "image/jpeg", "image/gif", "video/mp4"}));
        CHECK(!imageViewerApp({"text/plain", "image/png", "application/pdf"}));
        CHECK(!imageViewerApp({}));
        gt->image = true;
        CHECK(std::string(zoomKeyFor(*gt)) == "image");
    }

    {
        // The host's own file pie: Copy to… has an icon of its own, not
        // Copy's (audit F-13). The Edit category wears its default verb's,
        // the copy icon (rule 2.22, artbook edition 5.17; atlas p. 70).
        FileTarget own;
        own.title = "a.txt";
        own.urls = "file:///tmp/a.txt";
        const Slice p = filePie(own);
        const Slice *copy = find(p.items[6], "copy");
        const Slice *copyTo = find(p.items[2], "copy-to");
        CHECK(copy && copyTo && copy->icon != copyTo->icon);
        CHECK(p.items[6].icon == "tt-copy" && copy->icon == "tt-copy");
    }

    {
        // A file-action plugin's action with no text (an icon-only or widget
        // action): left out, so the engine still takes the folder pie (it
        // refused the whole pie over that unnamed slice; Dell, round 19).
        FileTarget folder;
        folder.title = "sub";
        folder.folder = true;
        folder.urls = "file:///tmp/sub";
        SourceItem blank = app("", "", "");
        SourceItem named = app("Zeta Tool");
        folder.appActions = {blank, named};
        const Slice p = filePie(folder);
        CHECK(engineAccepts(filePieDocument(folder)));
        CHECK(find(p.items[7], "action:zeta-tool"));
    }

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("file pie: all checks passed\n");
    return 0;
}
