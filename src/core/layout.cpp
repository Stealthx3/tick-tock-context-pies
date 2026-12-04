// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "layout.h"

#include <algorithm>
#include <cmath>

namespace ticktock::contextpies
{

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

/// The category's default (the item nearest `from`) moves nearest `to`.
void turnDefault(Slice &category, double from, double to)
{
    // "More" is A to Z with no default; "move-to" keeps rule 2.40's order.
    if (category.id == "more" || category.id == "move-to" || category.items.size() < 2 || category.items.size() > 8) {
        return;
    }
    std::size_t first = 0;
    double best = 360.0;
    for (std::size_t i = 0; i < category.items.size(); ++i) {
        const double d = std::fabs(std::remainder(slotAngle(i, category.items.size()) - from, 360.0));
        if (d < best - 1e-9) {
            best = d;
            first = i;
        }
    }
    Slice lead = std::move(category.items[first]);
    category.items.erase(category.items.begin() + std::ptrdiff_t(first));
    std::vector<Slice> rest = std::move(category.items);
    category.items = defaultToward(std::move(lead), std::move(rest), to);
}
} // namespace

void arrangeSlices(std::vector<Slice> &level, const std::vector<Slice> &catalog, const std::vector<std::string> &entries)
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
            Slice placed = *s;
            for (std::size_t old = 0; old < catalog.size(); ++old) {
                const double from = slotAngle(old, catalog.size());
                const double to = slotAngle(i, entries.size());
                if (catalog[old].id == placed.id && std::fabs(from - to) > 1e-9) {
                    turnDefault(placed, from, to);
                }
            }
            out.push_back(std::move(placed));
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

} // namespace ticktock::contextpies
