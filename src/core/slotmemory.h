// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Slices keep their places (artbook rule 2.30): every item a menu has shown
// for an app and a kind of target, by stable id, in the order first seen.
// The pie's ring is laid out from all of them, so an item missing this time
// stays in its slot, dimmed, and a direction keeps its meaning. C++ standard
// library only; the host decides where the text is stored.

#pragma once

#include <map>
#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// What is remembered of one slice, enough to draw it dimmed when it is missing.
struct RememberedSlice {
    std::string id;
    std::string label;
    std::string icon;
    int role = 0; ///< Role, as its number.
    int priority = 1; ///< Priority, as its number.
    /// Openings in a row it was not in the menu (0: it was there last time).
    int missed = 0;
    /// The day (days since 1970-01-01, UTC) it was last in the menu; 0 when
    /// not known (a file written before this field).
    long long lastSeenDay = 0;

    bool operator==(const RememberedSlice &) const = default;
};

/// One slice of a pie of a level of more than eight, in its place.
struct PlacedSlice {
    std::string id;
    std::string label;
    std::string icon;
    int role = 0; ///< Role, as its number.
    int priority = 1; ///< Priority, as its number.
    int slot = 0; ///< 0 to 7, clockwise from the top, or along the fan.
    int rank = 0; ///< How common it is (docs/translation.md, "More than eight").

    bool operator==(const PlacedSlice &) const = default;
};
using PlacedLayout = std::vector<PlacedSlice>;

class SlotMemory
{
public:
    /// The slices known for a level, in the order first seen. `key` names the
    /// app, the kind of target and the submenu path.
    const std::vector<RememberedSlice> &level(const std::string &key) const;

    /// Replaces what is known for a level.
    void setLevel(const std::string &key, std::vector<RememberedSlice> slices);

    /// The pies of a level of more than eight, the one used last at the end.
    /// `key` is the level's, with "|ring" or "|fan" added: each shape has its
    /// own places.
    const std::vector<PlacedLayout> &layouts(const std::string &key) const;
    void setLayouts(const std::string &key, std::vector<PlacedLayout> layouts);

    /// Every level, for tests and tools.
    const std::map<std::string, std::vector<RememberedSlice>> &levels() const
    {
        return m_levels;
    }

    /// A small text format, version 1 (docs/translation.md, "Slot memory").
    std::string save() const;
    /// Reads save()'s text; returns false (and keeps nothing) when it is not that format.
    bool load(const std::string &text);

    bool operator==(const SlotMemory &) const = default;

private:
    std::map<std::string, std::vector<RememberedSlice>> m_levels;
    std::map<std::string, std::vector<PlacedLayout>> m_layouts;
};

} // namespace ticktock::contextpies
