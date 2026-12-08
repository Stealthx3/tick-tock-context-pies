// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The link pie (atlas p. 68), approved by the maintainer as proposed on
// 2026-12-01 (docs/decisions.md 20). A link is its own kind of target, so
// its ring closes to five slots (rule 2.30), clockwise from the top:
//
//   0° Open, 72° Share, 144° Save, 216° More, 288° Copy
//
// Every category is filled from the app's own link actions, its default in
// line with it: Open here (New tab, New window, Private window inside),
// Share… (a child pie of the share targets, decision 33), Save link as…
// (Bookmark, Read later), Copy link (Copy link text). Once a category opens
// (a click or a release on it, tick-tock-pie-engine#39), its default is one
// aim straight on and one more click away. What the app does not offer is
// left out; a category with nothing stays dimmed in its slot (rules 2.28,
// 2.30). More holds the app's other actions, A to Z.
//
// C++ standard library only.

#pragma once

#include "contextmenu.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// The five categories, in their places clockwise from the top.
enum class LinkCategory {
    Open,
    Share,
    Save,
    More,
    Copy,
};

/// What the link pie opens on: an app's menu for a link.
struct LinkTarget {
    std::string title; ///< The hub (the window's title, as the menu says).
    std::string description;
    std::string link; ///< The link itself, when the app says: then it is the hub, the window its metadata line.
    std::vector<SourceItem> appActions; ///< The menu's items: they all run in the app.
    std::string appActionType;
    std::map<std::string, std::string> appActionArgs;
};

/// An app's menu for a link: it can copy the link (Qt's text views' "Copy
/// Link Location", a browser's "Copy link address"). Empty otherwise. It wins
/// over the text-selection pie: a link is its own kind of target.
std::optional<LinkTarget> linkItemMenu(const SourceMenu &menu);

/// Which category one of the app's actions belongs to: by its name, then its
/// label and icon. PLACEHOLDER: English words.
LinkCategory linkCategoryFor(const SourceItem &item);

/// The link pie as five categories. The root is the hub.
Slice linkPie(const LinkTarget &target);

/// Shorthand: toMenuDocument(linkPie(target)).
std::string linkPieDocument(const LinkTarget &target);

} // namespace ticktock::contextpies
