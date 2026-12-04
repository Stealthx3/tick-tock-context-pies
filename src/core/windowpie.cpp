// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "windowpie.h"

#include <algorithm>

namespace ticktock::contextpies
{

namespace
{
using Args = std::map<std::string, std::string>;

Slice leaf(const std::string &id, const std::string &label, const std::string &icon, const char *type, Args args, bool enabled)
{
    Slice s;
    s.id = id;
    s.label = label;
    s.icon = icon;
    s.actionType = type;
    s.actionArgs = std::move(args);
    s.enabled = enabled;
    return s;
}

Slice flip(Slice s, bool checked)
{
    s.control = "flip";
    s.checked = checked;
    return s;
}

Args with(const WindowState &state, Args more = {})
{
    more["window"] = state.window;
    return more;
}
} // namespace

Slice windowPie(const WindowState &w)
{
    Slice root;
    root.id = "window";
    root.label = w.title.empty() ? w.app : w.title;
    root.description = w.title.empty() ? std::string() : w.app;

    // Move to… (rule 2.40), clockwise from the top.
    const auto current = std::find_if(w.desktops.begin(), w.desktops.end(), [&](const WindowDesktop &d) {
        return d.id == w.currentDesktop;
    });
    const WindowDesktop *next = nullptr;
    const WindowDesktop *previous = nullptr;
    if (current != w.desktops.end()) {
        if (current + 1 != w.desktops.end()) {
            next = &*(current + 1);
        }
        if (current != w.desktops.begin()) {
            previous = &*(current - 1);
        }
    }
    const bool canMove = w.canChangeDesktop && !w.onAllDesktops;

    Slice otherScreen;
    if (w.otherScreens.size() > 1) {
        otherScreen.id = "other-screen";
        otherScreen.label = "Other screen";
        otherScreen.icon = "video-display";
        for (const auto &name : w.otherScreens) {
            otherScreen.items.push_back(leaf("screen:" + name, name, "video-display", windowactions::ToScreen, with(w, {{"screen", name}}), true));
        }
    } else {
        Args args = with(w);
        if (!w.otherScreens.empty()) {
            args["screen"] = w.otherScreens.front();
        }
        otherScreen = leaf("other-screen", "Other screen", "video-display", windowactions::ToScreen, args, !w.otherScreens.empty());
    }

    // Choose desktop… opens every desktop; past eight the engine makes it a
    // reel (rule 2.21). The current desktop stays in its place, dimmed.
    Slice choose;
    choose.id = "choose-desktop";
    choose.label = "Choose desktop\xe2\x80\xa6";
    choose.icon = "virtual-desktops";
    for (const auto &d : w.desktops) {
        choose.items.push_back(leaf("desktop:" + d.id, d.name, {}, windowactions::ToDesktop, with(w, {{"desktop", d.id}}), canMove && d.id != w.currentDesktop));
    }
    if (choose.items.empty()) {
        choose.enabled = false;
        choose.actionType = windowactions::ToDesktop; // a dimmed leaf needs no items
        choose.actionArgs = with(w);
    }

    Slice moveTo;
    moveTo.id = "move-to";
    moveTo.label = "Move to\xe2\x80\xa6";
    moveTo.icon = "transform-move";
    moveTo.items = {
        flip(leaf("all-desktops", "All desktops", "window-pin", windowactions::AllDesktops, with(w), w.canChangeDesktop), w.onAllDesktops),
        otherScreen,
        leaf("next-desktop", "Next desktop", "go-next", windowactions::ToDesktop, with(w, {{"desktop", next ? next->id : std::string()}}), canMove && next),
        leaf("new-desktop", "New desktop", "list-add", windowactions::ToNewDesktop, with(w), canMove && w.canCreateDesktop),
        leaf("ungroup", "Ungroup", "object-ungroup", windowactions::Ungroup, with(w), w.grouped),
        leaf("group-with", "Group with\xe2\x80\xa6", "object-group", windowactions::GroupWith, with(w), w.canGroup),
        leaf("previous-desktop", "Previous desktop", "go-previous", windowactions::ToDesktop, with(w, {{"desktop", previous ? previous->id : std::string()}}), canMove && previous),
        choose,
    };

    // The eight categories, each with its own action as the default, in line.
    const auto category = [](const char *id, const char *label, const char *icon, std::size_t slot, Slice first, std::vector<Slice> rest) {
        Slice c;
        c.id = id;
        c.label = label;
        c.icon = icon;
        c.items = defaultToward(std::move(first), std::move(rest), slotAngle(slot, 8));
        c.enabled = std::any_of(c.items.begin(), c.items.end(), [](const Slice &s) {
            return s.enabled;
        });
        return c;
    };
    const auto pulled = [](Slice s) {
        s.control = "pull"; // rules 2.14, 2.29: pulled past the rim
        return s;
    };

    Args newWindowArgs = with(w);
    if (!w.appId.empty()) {
        newWindowArgs["app"] = w.appId;
    }

    root.items = {
        category("maximize", w.maximized ? "Restore" : "Maximize", w.maximized ? "window-restore" : "window-maximize", 0,
                 leaf("maximize", w.maximized ? "Restore" : "Maximize", w.maximized ? "window-restore" : "window-maximize", windowactions::Maximize, with(w), w.canMaximize),
                 {flip(leaf("fullscreen", "Fullscreen", "view-fullscreen", windowactions::Fullscreen, with(w), w.canFullscreen), w.fullscreen),
                  flip(leaf("no-border", "No border", "edit-none-border", windowactions::NoBorder, with(w), w.canNoBorder), w.noBorder)}),
        category("keep-on-top", "Keep on top", "window-keep-above", 1,
                 flip(leaf("keep-on-top", "Keep on top", "window-keep-above", windowactions::KeepOnTop, with(w), w.canKeepOnTop), w.keepOnTop),
                 {flip(leaf("keep-below", "Keep below", "window-keep-below", windowactions::KeepBelow, with(w), w.canKeepOnTop), w.keepBelow)}),
        category("tile-right", "Tile right", "align-horizontal-right", 2,
                 leaf("tile-right", "Tile right", "align-horizontal-right", windowactions::Tile, with(w, {{"side", "right"}}), w.canTile),
                 {leaf("tile-top-right", "Top right quarter", "align-vertical-top", windowactions::Tile, with(w, {{"side", "top-right"}}), w.canTile),
                  leaf("tile-bottom-right", "Bottom right quarter", "align-vertical-bottom", windowactions::Tile, with(w, {{"side", "bottom-right"}}), w.canTile)}),
        moveTo,
        category("close", "Close", "window-close", 4, pulled(leaf("close", "Close", "window-close", windowactions::Close, with(w), w.canClose)),
                 {pulled(leaf("force-close", "Force close", "process-stop", windowactions::ForceClose, with(w), w.canClose))}),
        // Minimize has nothing else inside: KWin 6 has no shading, so Shade was
        // dropped (docs/decisions.md 6), and a one-item category is a plain slice.
        leaf("minimize", "Minimize", "window-minimize", windowactions::Minimize, with(w), w.canMinimize),
        category("tile-left", "Tile left", "align-horizontal-left", 6,
                 leaf("tile-left", "Tile left", "align-horizontal-left", windowactions::Tile, with(w, {{"side", "left"}}), w.canTile),
                 {leaf("tile-top-left", "Top left quarter", "align-vertical-top", windowactions::Tile, with(w, {{"side", "top-left"}}), w.canTile),
                  leaf("tile-bottom-left", "Bottom left quarter", "align-vertical-bottom", windowactions::Tile, with(w, {{"side", "bottom-left"}}), w.canTile)}),
        category("new-window", "New window", "window-new", 7, leaf("new-window", "New window", "window-new", windowactions::NewWindow, newWindowArgs, w.canOpenNewWindow),
                 {leaf("shortcut", "Shortcut\xe2\x80\xa6", "configure-shortcuts", windowactions::Shortcut, with(w), true),
                  leaf("rules", "Window rules\xe2\x80\xa6", "preferences-system-windows-actions", windowactions::Rules, with(w), true)}),
    };
    return root;
}

namespace
{
const Slice *findSlice(const std::vector<Slice> &slices, const std::string &id)
{
    for (const Slice &s : slices) {
        if (s.id == id) {
            return &s;
        }
    }
    for (const Slice &s : slices) {
        if (const Slice *inside = findSlice(s.items, id)) {
            return inside;
        }
    }
    return nullptr;
}

/// `level`'s slices in the layout's order, taken from `catalog`.
void arrange(std::vector<Slice> &level, const std::vector<Slice> &catalog, const std::vector<std::string> &entries)
{
    if (entries.empty() || entries.size() > 8) {
        return;
    }
    std::vector<Slice> out;
    std::vector<std::string> used;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const Slice *s = entries[i].rfind("item:", 0) == 0 ? findSlice(catalog, entries[i].substr(5)) : nullptr;
        if (s && std::find(used.begin(), used.end(), s->id) == used.end()) {
            used.push_back(s->id);
            out.push_back(*s);
        } else {
            // PLACEHOLDER for a gap until the engine can express one.
            Slice gap;
            gap.id = "gap-" + std::to_string(i);
            gap.label = "Empty";
            gap.enabled = false;
            out.push_back(std::move(gap));
        }
    }
    if (!used.empty()) {
        level = std::move(out);
    }
}
} // namespace

Slice windowPie(const WindowState &state, const WindowLayout &layout)
{
    Slice root = windowPie(state);
    // Move to… first, so the top level places the arranged one.
    for (Slice &s : root.items) {
        if (s.id == "move-to") {
            const std::vector<Slice> own = s.items;
            arrange(s.items, own, layout.moveTo);
        }
    }
    const std::vector<Slice> catalog = root.items;
    arrange(root.items, catalog, layout.window);
    return root;
}

std::string windowPieDocument(const WindowState &state, const WindowLayout &layout)
{
    return toMenuDocument(windowPie(state, layout));
}

Slice menuBarPie(const SourceMenu &menuBar, TranslateOptions options)
{
    options.anchorFirstLevel = false;
    if (options.targetKind.empty()) {
        options.targetKind = "menubar";
    }
    Slice root = translate(menuBar, options);
    root.id = "menubar";
    return root;
}

} // namespace ticktock::contextpies
