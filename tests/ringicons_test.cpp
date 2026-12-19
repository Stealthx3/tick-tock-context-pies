// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The hollow rings' icons (round 33): each action the artbook draws wears
// the artbook's glyph (tick-tock-themes docs/icons.md), not a freedesktop
// name that Ember's icon theme leaves to Breeze. Breeze's edit-move is
// edit-copy with its back page faded, so a drop's Move Here read as Copy Here.
// Actions the artbook has no glyph for keep the app's icon.

#include "appiconpie.h"
#include "check.h"
#include "contextmenu.h"
#include "filepie.h"
#include "gamepie.h"
#include "imagepie.h"
#include "linkpie.h"
#include "textpie.h"

#include <string>

using namespace ticktock::contextpies;

namespace
{
SourceItem app(const std::string &label, const std::string &name = {}, const std::string &icon = {})
{
    SourceItem i;
    i.label = label;
    i.name = name;
    i.icon = icon;
    return i;
}

/// The slice labelled `label` anywhere below `s`, or null.
const Slice *byLabel(const Slice &s, const std::string &label)
{
    for (const auto &i : s.items) {
        if (i.label == label) {
            return &i;
        }
        if (const Slice *found = byLabel(i, label)) {
            return found;
        }
    }
    return nullptr;
}

std::string iconOf(const Slice &s, const std::string &label)
{
    const Slice *found = byLabel(s, label);
    if (!found) {
        std::fprintf(stderr, "no slice \"%s\"\n", label.c_str());
        return "(none)";
    }
    return found->icon;
}

const Slice &category(const Slice &pie, const std::string &id)
{
    for (const auto &c : pie.items) {
        if (c.id == id) {
            return c;
        }
    }
    static const Slice none;
    std::fprintf(stderr, "no category \"%s\"\n", id.c_str());
    return none;
}
} // namespace

int main()
{
    SourceItem sep;
    sep.kind = SourceItem::Kind::Separator;

    // KIO's drop menu (KIO::DropJob), read over the Qt bridge: the dynamic
    // pie, a hollow ring around the drop's target.
    {
        SourceMenu drop;
        drop.actionType = "dbusmenu.event";
        drop.items = {app("Move Here", {}, "edit-move"), app("Copy Here", {}, "edit-copy"), app("Link Here", {}, "edit-link"), sep,
                      app("Cancel", {}, "process-stop")};
        const Slice pie = translate(drop, {});
        CHECK(iconOf(pie, "Move Here") == "tt-moveto");
        CHECK(iconOf(pie, "Copy Here") == "tt-copy");
        CHECK(iconOf(pie, "Move Here") != iconOf(pie, "Copy Here"));
        CHECK(iconOf(pie, "Cancel") == "tt-close"); // Close's X (the maintainer, 2026-12-17)
        // No glyph in the artbook: the app's icon stays.
        CHECK(iconOf(pie, "Link Here") == "edit-link");
        // An icon theme without edit-move: KIO falls back to go-jump.
        drop.items[0].icon = "go-jump";
        // Web URLs: Download Here, the artbook's Save link as… glyph.
        drop.items[1] = app("Download Here", {}, "download");
        const Slice web = translate(drop, {});
        CHECK(iconOf(web, "Move Here") == "tt-moveto");
        CHECK(iconOf(web, "Download Here") == "tt-save");
        // process-stop on anything but a Cancel keeps the app's icon.
        CHECK(artbookIcon(app("Stop", {}, "process-stop")) == "process-stop");
        // go-jump on anything but a move is not a move.
        CHECK(artbookIcon(app("Go to Line", {}, "go-jump")) == "go-jump");
        // Copying to the clipboard is not Copy to….
        CHECK(artbookIcon(app("Copy to Clipboard", {}, "edit-copy-symbolic")) == "edit-copy-symbolic");
        // Delete for good only where the app says so.
        CHECK(artbookIcon(app("Delete", "file_delete", "edit-delete")) == "tt-deleteforever");
        CHECK(artbookIcon(app("Shred", {}, "edit-delete-shred")) == "tt-deleteforever");
        CHECK(artbookIcon(app("Delete Permanently", {}, "edit-delete")) == "tt-deleteforever");
        CHECK(artbookIcon(app("Delete", {}, "edit-delete")) == "tt-delete");
        CHECK(artbookIcon(app("Move to Trash", "file_trash", "user-trash")) == "tt-delete");
        // An app keeps its own icon.
        SourceItem kate = app("Kate", {}, "kate");
        kate.app = "org.kde.kate";
        CHECK(artbookIcon(kate) == "kate");
    }

    // Dolphin's item menu on an image, as the file pie fills it.
    {
        SourceMenu dolphin;
        dolphin.title = "Pictures";
        dolphin.actionType = "dbusmenu.event";
        SourceItem wallpaper = app("Set as Wallpaper", {}, "viewimage");
        wallpaper.children = {app("Desktop"), app("Lockscreen")};
        SourceItem copyTo = app("Copy To", "copyTo_submenu");
        copyTo.children = {app("Home Folder", "home", "go-home")};
        SourceItem moveTo = app("Move To", "moveTo_submenu");
        moveTo.children = {app("Home Folder", "home", "go-home")};
        SourceItem openWithMenu = app("Open With", "openWith_submenu");
        openWithMenu.children = {app("Okular", "openwith", "okular"), app("Other Application\xe2\x80\xa6", "openwith_browse")};
        dolphin.items = {app("Open with Gwenview", "openwith", "gwenview"), openWithMenu, app("Cut", "edit_cut", "edit-cut"), app("Copy", "edit_copy", "edit-copy"),
                         app("Rename\xe2\x80\xa6", "renamefile", "edit-rename"), sep, app("Move to Trash", {}, "user-trash"),
                         app("Delete", "deletefile", "edit-delete"), wallpaper, copyTo, moveTo, sep, app("Properties", "properties", "document-properties")};
        const auto target = fileItemMenu(dolphin);
        CHECK(target && target->image);
        const Slice pie = filePie(*target);
        CHECK(iconOf(pie, "Move To") == "tt-moveto");
        CHECK(iconOf(pie, "Copy") == "tt-copy");
        CHECK(iconOf(pie, "Rename\xe2\x80\xa6") == "tt-rename");
        CHECK(iconOf(pie, "Move to Trash") == "tt-delete");
        CHECK(iconOf(pie, "Delete") == "tt-deleteforever"); // not the trash's bin
        CHECK(iconOf(pie, "Set as Wallpaper") == "tt-picture");
        CHECK(iconOf(pie, "Open With") == "tt-openwith");
        CHECK(iconOf(pie, "Other Application\xe2\x80\xa6") == "tt-openwith");
        CHECK(iconOf(pie, "Okular") == "okular"); // an app: its own icon
        CHECK(category(pie, "open").items.size() > 0 && category(pie, "open").items[0].icon == "gwenview"); // the preferred app
        // Rule 2.22: a category wears its default verb's icon. On an image
        // Organize's default is Set as wallpaper (atlas p. 74).
        CHECK(category(pie, "organize").icon == "tt-picture");
        CHECK(category(pie, "edit").icon == "tt-copy");
        CHECK(category(pie, "more").icon == "tt-more");
        // Copy To: picked 2026-12-18. Cut has a glyph since edition 5.17
        // (p. 18). Properties, alone in Info, wears Info's.
        CHECK(iconOf(pie, "Copy To") == "tt-copyto");
        CHECK(iconOf(pie, "Cut") == "tt-cut");
        CHECK(iconOf(pie, "Properties") == "tt-info");
    }

    // Purpose's upload plugins carry the Paste icon: in the share pie nothing
    // pastes, so they draw Upload's glyph; the other targets keep theirs.
    {
        SourceMenu dolphin;
        dolphin.title = "notes.txt";
        dolphin.actionType = "dbusmenu.event";
        SourceItem share = app("Share", {}, "document-share");
        share.children = {app("Send via Email...", {}, "mail-message"), app("Upload Publicly to Pastebin.com", {}, "edit-paste")};
        dolphin.items = {app("Open with Kate", "openwith", "kate"), share, app("Cut", "edit_cut", "edit-cut"), app("Copy", "edit_copy", "edit-copy"),
                         app("Paste", "edit_paste", "edit-paste"), app("Rename\xe2\x80\xa6", "renamefile", "edit-rename"), app("Move to Trash", {}, "user-trash"),
                         app("Delete", "deletefile", "edit-delete"), app("Properties", "properties", "document-properties")};
        const auto target = fileItemMenu(dolphin);
        CHECK(target.has_value());
        const Slice pie = filePie(*target);
        CHECK(iconOf(pie, "Upload Publicly to Pastebin.com") == "tt-upload");
        CHECK(iconOf(pie, "Send via Email...") == "mail-message");
        CHECK(iconOf(pie, "Paste") == "tt-paste"); // a real one is untouched
    }

    // Gwenview: its Copy To… asks for edit-copy, Copy's own name, and draws
    // Copy to…'s glyph; its Move To… is a move.
    {
        SourceMenu gwenview;
        gwenview.actionType = "dbusmenu.event";
        gwenview.items = {app("Copy", "edit_copy", "edit-copy"), app("Copy To\xe2\x80\xa6", "file_copy_to", "edit-copy"),
                          app("Move To\xe2\x80\xa6", "file_move_to", "go-jump"), app("Rename\xe2\x80\xa6", "file_rename", "edit-rename"),
                          app("Move to Trash", "file_trash", "user-trash"), app("Open in New Window", "file_open_in_new_window", "window-new")};
        const auto target = fileItemMenu(gwenview);
        CHECK(target);
        const Slice pie = filePie(*target);
        CHECK(iconOf(pie, "Move To\xe2\x80\xa6") == "tt-moveto");
        CHECK(iconOf(pie, "Copy To\xe2\x80\xa6") == "tt-copyto");
        CHECK(iconOf(pie, "Open in New Window") == "tt-newwindow");
    }

    // The Table card's file and folder (ShowFileActionsAround): the built-ins.
    {
        FileTarget file;
        file.title = "notes.txt";
        file.urls = "file:///tmp/notes.txt";
        const Slice pie = filePie(file);
        CHECK(category(pie, "organize").icon == "tt-moveto");
        CHECK(category(pie, "edit").icon == "tt-copy");
        CHECK(category(pie, "more").icon == "tt-more");
        CHECK(iconOf(pie, "Move to\xe2\x80\xa6") == "tt-moveto");
        FileTarget folder = file;
        folder.folder = true;
        const Slice f = filePie(folder);
        CHECK(iconOf(f, "Open in new window") == "tt-newwindow");
        FileTarget compress = file;
        compress.appActions = {app("Compress", {}, "ark")};
        const Slice withArk = filePie(compress);
        const Slice *group = nullptr;
        for (const auto &i : category(withArk, "organize").items) {
            if (i.id == "compress") {
                group = &i;
            }
        }
        CHECK(group && group->icon == "tt-archive"); // the artbook's Archive
    }

    // The image pie: a web image's Organize leads with Save image as… (atlas
    // p. 74), and More is the artbook's three dots.
    {
        SourceMenu web;
        web.actionType = "dbusmenu.event";
        web.items = {app("Open Image in New Tab"), app("Save Image As\xe2\x80\xa6"), app("Copy Image"), app("Set as Wallpaper")};
        const auto target = imageItemMenu(web);
        CHECK(target);
        const Slice pie = imagePie(*target);
        CHECK(category(pie, "organize").icon == "tt-save");
        CHECK(category(pie, "edit").icon == "tt-copy");
        CHECK(category(pie, "more").icon == "tt-more");
        SourceMenu gallery;
        gallery.actionType = "dbusmenu.event";
        gallery.items = {app("Copy Image"), app("Set as Wallpaper"), app("Delete")};
        const auto g = imageItemMenu(gallery);
        CHECK(g && category(imagePie(*g), "organize").icon == "tt-picture");
    }

    // The text-selection pie (atlas p. 72): Format is the brush.
    {
        SourceMenu kate;
        kate.actionType = "dbusmenu.event";
        kate.items = {app("Cut", "edit-cut", "edit-cut"), app("Copy", "edit-copy", "edit-copy"), app("Paste", "edit-paste", "edit-paste"),
                      app("Select All", "select-all", "edit-select-all"), app("Bold", {}, "format-text-bold")};
        const auto target = textItemMenu(kate);
        CHECK(target);
        const Slice pie = textPie(*target);
        CHECK(category(pie, "format").icon == "tt-brush");
        CHECK(category(pie, "copy").icon == "tt-copy");
        CHECK(category(pie, "more").icon == "tt-more");
        CHECK(category(pie, "copy").items.size() == 1 && category(pie, "copy").items[0].icon == "tt-copy");
        // Cut, Paste and Select all are the icon set's (edition 5.17, p. 18).
        CHECK(category(pie, "cut").icon == "tt-cut");
        CHECK(category(pie, "paste").icon == "tt-paste");
        CHECK(category(pie, "select").icon == "tt-selectall");
    }

    // The link pie (atlas p. 73) and the game-tile pie (p. 76): More.
    {
        SourceMenu view;
        view.actionType = "dbusmenu.event";
        view.items = {app("Copy", "edit-copy", "edit-copy"), app("Copy Link Location", "link-copy", "edit-copy")};
        const auto target = linkItemMenu(view);
        CHECK(target);
        const Slice pie = linkPie(*target);
        CHECK(category(pie, "more").icon == "tt-more");
        CHECK(iconOf(pie, "Copy Link Location") == "tt-copy");
        SourceMenu game;
        game.actionType = "dbusmenu.event";
        game.items = {app("Play"), app("Uninstall")};
        CHECK(category(gamePie(gameTarget(game)), "more").icon == "tt-more");
    }

    // The app-icon pie (atlas p. 75): Edit is the copy icon, as is Copy
    // launcher; More the three dots.
    {
        AppTarget t;
        t.desktopId = "org.kde.kate";
        t.name = "Kate";
        t.icon = "kate";
        const Slice pie = appIconPie(t);
        CHECK(category(pie, "edit").icon == "tt-copy");
        CHECK(category(pie, "more").icon == "tt-more");
        CHECK(iconOf(pie, "Copy launcher") == "tt-copy");
    }

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}
