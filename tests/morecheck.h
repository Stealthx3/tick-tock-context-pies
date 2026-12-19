// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// More in a built-in pie: every entry of the pie and `rest`, A to Z.

#pragma once

#include <contextmenu.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

inline bool moreHoldsEverything(const ticktock::contextpies::Slice &pie, const std::vector<std::string> &rest)
{
    std::vector<std::string> want = rest, have, labels;
    for (const auto &c : pie.items) {
        for (const auto &i : c.items) {
            if (c.id == "more") {
                have.push_back(i.id);
                std::string label = i.label;
                for (char &ch : label) {
                    ch = char(std::tolower(static_cast<unsigned char>(ch)));
                }
                labels.push_back(label);
            } else {
                want.push_back(i.id);
            }
        }
    }
    std::sort(want.begin(), want.end());
    std::sort(have.begin(), have.end());
    return have == want && std::is_sorted(labels.begin(), labels.end());
}
