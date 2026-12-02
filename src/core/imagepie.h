// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The image pie for an image inside an app (atlas p. 69: a gallery, a chat,
// a web page), approved by the maintainer as proposed on 2026-12-02
// (docs/decisions.md 23). An image file opens as the file pie's image
// variant (filepie.h); an image an app shows uses the same eight categories,
// so a direction means the same on every image, clockwise from the top:
//
//   12 Open, 1:30 Share, 3 Organize, 4:30 Mark, 6 Remove, 7:30 Info,
//   9 Edit, 10:30 More
//
// Every category is filled from the app's own image actions, its default in
// line with it: Open image, Share…, Save image as… (Organize's default, as
// the proposal says for a web image), Copy image (Edit's, on the left as
// rule 2.31 anchors Copy). An app with nothing to delete leaves Remove
// dimmed in its slot (rules 2.28, 2.30). Once a category opens (a click or a
// release on it, tick-tock-pie-engine#39), its default is one aim straight
// on and one more click away. More holds the rest, A to Z.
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

/// The eight categories, the file pie's, in their places clockwise from the top.
enum class ImageCategory {
    Open,
    Share,
    Organize,
    Mark,
    Remove,
    Info,
    Edit,
    More,
};

/// What the image pie opens on: an app's menu for an image it shows.
struct ImageTarget {
    std::string title; ///< The hub (the window's title, as the menu says).
    std::string description;
    std::vector<SourceItem> appActions;
    std::string appActionType;
    std::map<std::string, std::string> appActionArgs;
};

/// An app's menu for an image: it can copy or save the image (a browser's
/// "Copy Image" and "Save Image As…", a gallery's or a chat's). Empty
/// otherwise. The host asks for the link pie first: an image that is a link
/// opens as the link pie (interpretation, docs/status.md).
std::optional<ImageTarget> imageItemMenu(const SourceMenu &menu);

/// Which category one of the app's actions belongs to: by its name, label
/// and icon. PLACEHOLDER: English words.
ImageCategory imageCategoryFor(const SourceItem &item);

/// The image pie as eight categories. The root is the hub.
Slice imagePie(const ImageTarget &target);

/// Shorthand: toMenuDocument(imagePie(target)).
std::string imagePieDocument(const ImageTarget &target);

} // namespace ticktock::contextpies
