// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The game-tile pie (atlas p. 71), approved by the maintainer as proposed on
// 2026-12-02 (docs/decisions.md 22). It opens on a game tile in a library,
// as a hollow ring around the tile (rule 2.32). The library exports the
// tile's menu over DBusMenu and calls ShowMenu with the target kind "game"
// (docs/dbus-api.md). Eight category slices in fixed places, clockwise from
// the top:
//
//   12 Play, 1:30 Details, 3 Mark, 4:30 Controls, 6 Remove, 7:30 Share,
//   9 Manage, 10:30 More
//
// Every category is filled from the library's own actions, its default in
// line with it: Play (Launch options inside), Details (Achievements),
// Favorite (a flip slice; Hide, Collections), Controller layout (Per-game
// input), Uninstall (pulled past the rim; Delete saves, pulled), Share clip
// (Screenshots), Files (Updates, Storage). Once a category opens (a click or
// a release on it, tick-tock-pie-engine#39), its default is one aim straight
// on and one more click away. What the library does not offer is left out;
// a category with nothing stays dimmed in its slot (rules 2.28, 2.30). More
// holds the rest, A to Z.
//
// C++ standard library only.

#pragma once

#include "contextmenu.h"

#include <map>
#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// The eight categories, in their places clockwise from the top.
enum class GameCategory {
    Play,
    Details,
    Mark,
    Controls,
    Remove,
    Share,
    Manage,
    More,
};

/// What the game-tile pie opens on: a game library's menu for one tile.
struct GameTarget {
    std::string title; ///< The hub: the game's name.
    std::string description;
    std::vector<SourceItem> appActions; ///< The library's items: they all run in the library.
    std::string appActionType;
    std::map<std::string, std::string> appActionArgs;
};

/// The library's menu as the game-tile pie's target.
GameTarget gameTarget(const SourceMenu &menu);

/// Which category one of the library's actions belongs to: by its name,
/// label and icon. PLACEHOLDER: English words.
GameCategory gameCategoryFor(const SourceItem &item);

/// The game-tile pie as eight categories. The root is the hub.
Slice gamePie(const GameTarget &target);

/// Shorthand: toMenuDocument(gamePie(target)).
std::string gamePieDocument(const GameTarget &target);

} // namespace ticktock::contextpies
