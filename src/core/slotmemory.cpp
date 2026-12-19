// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "slotmemory.h"

#include <charconv>
#include <sstream>

namespace ticktock::contextpies
{

namespace
{
const char *const header = "ticktock-context-pie-slots 1";

std::string escape(const std::string &s)
{
    std::string out;
    for (const char c : s) {
        switch (c) {
        case '\\':
            out += "\\\\";
            break;
        case '\t':
            out += "\\t";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        default:
            out += c;
        }
    }
    return out;
}

std::string unescape(const std::string &s)
{
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            const char n = s[++i];
            out += n == 't' ? '\t' : n == 'n' ? '\n' : n == 'r' ? '\r' : n;
        } else {
            out += s[i];
        }
    }
    return out;
}

bool number(const std::string &s, int &out)
{
    const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), out);
    return error == std::errc() && end == s.data() + s.size();
}

/// "<level>|ring" of "<level>|ring|<n>" (or fan), else empty. A level's own
/// key ends with its path, which has no '|' (slug()).
std::string layoutKeyOf(const std::string &key)
{
    const std::size_t end = key.rfind('|');
    if (end == std::string::npos || end + 1 == key.size() || key.find_first_not_of("0123456789", end + 1) != std::string::npos) {
        return {};
    }
    const std::string head = key.substr(0, end);
    const auto endsWith = [&](const std::string &tail) {
        return head.size() > tail.size() && head.compare(head.size() - tail.size(), tail.size(), tail) == 0;
    };
    return endsWith("|ring") || endsWith("|fan") ? head : std::string();
}

std::vector<std::string> splitTabs(const std::string &line)
{
    std::vector<std::string> fields(1);
    for (const char c : line) {
        if (c == '\t') {
            fields.emplace_back();
        } else {
            fields.back() += c;
        }
    }
    return fields;
}
} // namespace

const std::vector<RememberedSlice> &SlotMemory::level(const std::string &key) const
{
    static const std::vector<RememberedSlice> none;
    const auto it = m_levels.find(key);
    return it == m_levels.end() ? none : it->second;
}

void SlotMemory::setLevel(const std::string &key, std::vector<RememberedSlice> slices)
{
    m_levels[key] = std::move(slices);
}

const std::vector<PlacedLayout> &SlotMemory::layouts(const std::string &key) const
{
    static const std::vector<PlacedLayout> none;
    const auto it = m_layouts.find(key);
    return it == m_layouts.end() ? none : it->second;
}

void SlotMemory::setLayouts(const std::string &key, std::vector<PlacedLayout> layouts)
{
    if (layouts.empty()) {
        m_layouts.erase(key);
    } else {
        m_layouts[key] = std::move(layouts);
    }
}

std::string SlotMemory::save() const
{
    std::string out = header;
    out += '\n';
    for (const auto &[key, slices] : m_levels) {
        out += '[' + escape(key) + "]\n";
        for (const auto &s : slices) {
            out += escape(s.id) + '\t' + escape(s.label) + '\t' + escape(s.icon) + '\t' + std::to_string(s.role) + '\t' + std::to_string(s.priority) + '\t'
                + std::to_string(s.missed) + '\t' + std::to_string(s.lastSeenDay) + '\n';
        }
    }
    // The same seven fields, with the slot and the rank last: a version from
    // before layouts reads these as levels it never asks for, and keeps them.
    for (const auto &[key, layouts] : m_layouts) {
        for (std::size_t l = 0; l < layouts.size(); ++l) {
            out += '[' + escape(key) + '|' + std::to_string(l + 1) + "]\n";
            for (const auto &s : layouts[l]) {
                out += escape(s.id) + '\t' + escape(s.label) + '\t' + escape(s.icon) + '\t' + std::to_string(s.role) + '\t' + std::to_string(s.priority) + '\t'
                    + std::to_string(s.slot) + '\t' + std::to_string(s.rank) + '\n';
            }
        }
    }
    return out;
}

bool SlotMemory::load(const std::string &text)
{
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line) || line != header) {
        return false;
    }
    std::map<std::string, std::vector<RememberedSlice>> levels;
    std::string key;
    bool inLevel = false;
    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        if (line.front() == '[' && line.back() == ']') {
            key = unescape(line.substr(1, line.size() - 2));
            levels[key];
            inLevel = true;
            continue;
        }
        const auto f = splitTabs(line);
        // Five fields, or seven with how long it has been missing (version 1
        // files from before forgetting have five).
        if (!inLevel || (f.size() != 5 && f.size() != 7)) {
            return false;
        }
        RememberedSlice s;
        s.id = unescape(f[0]);
        s.label = unescape(f[1]);
        s.icon = unescape(f[2]);
        if (!number(f[3], s.role) || !number(f[4], s.priority)) {
            return false;
        }
        if (f.size() == 7) {
            const auto [end, error] = std::from_chars(f[6].data(), f[6].data() + f[6].size(), s.lastSeenDay);
            if (!number(f[5], s.missed) || error != std::errc() || end != f[6].data() + f[6].size()) {
                return false;
            }
        }
        levels[key].push_back(std::move(s));
    }
    m_layouts.clear();
    for (auto it = levels.begin(); it != levels.end();) {
        const std::string layoutKey = layoutKeyOf(it->first);
        if (layoutKey.empty()) {
            ++it;
            continue;
        }
        // In the order saved: numbers below ten (commonfirst.cpp keeps eight).
        PlacedLayout layout;
        for (const RememberedSlice &s : it->second) {
            if (s.missed >= 0 && s.missed < 8) {
                layout.push_back({s.id, s.label, s.icon, s.role, s.priority, s.missed, int(s.lastSeenDay)});
            }
        }
        m_layouts[layoutKey].push_back(std::move(layout));
        it = levels.erase(it);
    }
    m_levels = std::move(levels);
    return true;
}

} // namespace ticktock::contextpies
