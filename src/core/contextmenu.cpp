// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "contextmenu.h"
#include "commonfirst.h"
#include "eraseentry.h"
#include "quitentry.h"
#include "slotmemory.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <numeric>
#include <set>

#include "categoryparts.h"

namespace ticktock::contextpies
{

using detail::Entry;

namespace
{
constexpr std::size_t maxSlices = 8; // rule 2.21: more gets a More slice, or is a reel, laid out A to Z by the engine
/// Levels the engine draws as pies (its Metrics::maxPieDepth); below them the
/// rest opens as lists (rule 2.23), which hold every entry.
constexpr std::size_t maxPieDepth = 4;

std::string lower(std::string s)
{
    for (auto &c : s) {
        c = char(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

/// A label as a verb: lower case, without a trailing ellipsis.
std::string verb(const std::string &label)
{
    std::string s = lower(label);
    for (const std::string tail : {"\xe2\x80\xa6", "..."}) { // "…"
        if (s.size() >= tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0) {
            s.erase(s.size() - tail.size());
        }
    }
    while (!s.empty() && s.back() == ' ') {
        s.pop_back();
    }
    return s;
}

struct Unit {
    const SourceItem *item = nullptr; ///< A plain item, or null for a radio group.
    std::vector<const SourceItem *> radios; ///< The options of a radio group.
    bool separatorBefore = false;
    std::string section;
};

std::vector<Unit> unitsOf(const std::vector<SourceItem> &items)
{
    std::vector<Unit> units;
    bool separator = false;
    std::string section;
    for (const SourceItem &item : items) {
        if (item.kind == SourceItem::Kind::Separator) {
            separator = true;
            continue;
        }
        if (item.kind == SourceItem::Kind::Section) {
            separator = true;
            section = item.label;
            continue;
        }
        // An action with no text and no name is something a pie cannot show,
        // such as a widget embedded in the menu (rule 2.43: those stay in the
        // app's list); left out. Its slot would have no label at all.
        if (item.label.empty() && item.name.empty() && item.children.empty()) {
            continue;
        }
        // Consecutive radio options with no separator between them are one
        // group (INTERPRETATION: DBusMenu and QMenu do not name the group).
        const bool radio = item.toggle == Toggle::Radio && item.children.empty();
        if (radio && !units.empty() && !units.back().item && !separator && section.empty()) {
            units.back().radios.push_back(&item);
            continue;
        }
        Unit u;
        if (radio) {
            u.radios.push_back(&item);
        } else {
            u.item = &item;
        }
        u.separatorBefore = separator;
        u.section = section;
        separator = false;
        section.clear();
        units.push_back(std::move(u));
    }
    // A lone radio option is a check item of its own.
    for (Unit &u : units) {
        if (!u.item && u.radios.size() == 1) {
            u.item = u.radios.front();
            u.radios.clear();
        }
    }
    return units;
}

std::string levelKey(const TranslateOptions &o, const std::string &path)
{
    return o.app + '|' + o.targetKind + '|' + path;
}

/// What tells the app's Quit at a level of the menu.
QuitContext quitContext(const SourceMenu &menu, const TranslateOptions &o, const std::string &path)
{
    QuitContext c{menu.quitWords, menu.appNames, o.targetKind == "tray" && path.empty()};
    c.apps.push_back(menu.title);
    c.apps.push_back(o.app);
    return c;
}

Slice leafFor(const SourceItem &item, const std::string &id, const std::string &key, const SourceMenu &menu)
{
    Slice s;
    s.id = id;
    // The engine needs a label: the item's, else its key, else a PLACEHOLDER.
    s.label = !item.label.empty() ? item.label : !key.empty() ? key : std::string("\xe2\x80\xa6");
    s.icon = artbookIcon(item);
    s.appId = item.app;
    s.description = item.description;
    s.shortcut = item.shortcut;
    s.enabled = item.enabled && item.visible;
    if (!menu.actionType.empty()) {
        s.actionType = menu.actionType;
        s.actionArgs = menu.actionArgs;
        s.actionArgs["action"] = key;
        if (!item.ref.empty()) {
            s.actionArgs["ref"] = item.ref;
        }
    }
    return s;
}

/// What an item's key comes from: its name, else its label, the one it had when
/// its pie opened (SourceItem::before).
std::pair<std::string, std::string> namesOf(const SourceItem &item)
{
    return {item.name, item.before ? item.before->label : item.label};
}

/// Whether `test` holds for an item as it is, or as it was when its pie opened.
template<typename Test>
bool isOrWas(const SourceItem &item, const Test &test)
{
    if (test(item)) {
        return true;
    }
    if (!item.before) {
        return false;
    }
    SourceItem was = item;
    was.label = item.before->label;
    was.icon = item.before->icon;
    return test(was);
}

std::vector<Slice> translateLevel(const std::vector<SourceItem> &items, const SourceMenu &menu, const TranslateOptions &o, const std::string &path, bool anchor);

std::vector<Entry> entriesOf(const std::vector<SourceItem> &items, const SourceMenu &menu, const TranslateOptions &o, const std::string &path)
{
    const std::vector<Unit> units = unitsOf(items);

    std::vector<std::pair<std::string, std::string>> names;
    for (const Unit &u : units) {
        if (u.item) {
            names.push_back(namesOf(*u.item));
        } else {
            // A group is named by its section, else by its first option.
            const SourceItem &first = *u.radios.front();
            const auto [name, label] = namesOf(first);
            names.emplace_back(u.section.empty() ? (name.empty() ? label : name) : u.section, std::string());
        }
    }
    const std::vector<std::string> keys = actionKeys(names);
    const QuitContext quits = quitContext(menu, o, path);

    std::vector<Entry> entries;
    std::vector<const SourceItem *> sources; // of each entry; null for a radio group
    std::set<std::string> usedIds;
    std::string section; // a named section goes on to the next separator
    for (std::size_t i = 0; i < units.size(); ++i) {
        const Unit &u = units[i];
        if (u.separatorBefore) {
            section = u.section;
        }
        std::string id = (u.item ? "action:" : "choice:") + slug(keys[i]);
        // Two keys can share a slug ("Save" and "save"): keep ids unique.
        for (int n = 2; usedIds.count(id); ++n) {
            id = (u.item ? "action:" : "choice:") + slug(keys[i]) + '-' + std::to_string(n);
        }
        usedIds.insert(id);

        Entry e;
        if (u.item) {
            const SourceItem &item = *u.item;
            e.role = item.role != Role::Standard ? item.role : guessRole(item);
            if (item.before && isOrWas(item, [](const SourceItem &i) {
                    return guessRole(i) == Role::Destructive;
                })) {
                e.role = Role::Destructive;
            }
            bool erases = false;
            if (e.role == Role::Standard || e.role == Role::Destructive) {
                e.quit = isOrWas(item, [&quits](const SourceItem &i) {
                    return isQuitEntry(i, quits);
                });
                // In a tray menu also what erases something (the maintainer,
                // 2026-12-18).
                erases = !e.quit && e.role == Role::Standard && o.targetKind == "tray" && isOrWas(item, [&menu](const SourceItem &i) {
                    return isEraseEntry(i, menu.eraseWords);
                });
                if (e.quit || erases) {
                    e.role = Role::Destructive; // rule 2.29
                }
            }
            e.priority = item.priority;
            if (!item.children.empty()) {
                Slice s = leafFor(item, id, keys[i], menu);
                s.actionType.clear();
                s.actionArgs.clear();
                s.items = translateLevel(item.children, menu, o, path + '/' + id, true);
                // A submenu that is only a radio group is that group's one
                // slice (rule 2.27): its options are this ring, and the
                // current choice is its hint.
                if (s.items.size() == 1 && s.items.front().id.rfind("choice:", 0) == 0) {
                    Slice group = std::move(s.items.front());
                    s.description = group.description;
                    s.items = std::move(group.items);
                }
                if (s.items.empty()) {
                    s.enabled = false; // an empty submenu: dimmed in its slot
                }
                e.slice = std::move(s);
                if (e.role == Role::Destructive) {
                    e.role = Role::Standard; // only a leaf can be pulled past the rim
                }
            } else {
                e.slice = leafFor(item, id, keys[i], menu);
                if (item.toggle == Toggle::Radio && o.appOrder) {
                    e.slice.radio = true; // the classic list: a radio dot (rule 2.42)
                    e.slice.checked = item.checked;
                } else if (item.toggle != Toggle::None) {
                    e.slice.control = "flip"; // rule 2.26
                    e.slice.checked = item.checked;
                } else if (e.role == Role::Destructive && !e.slice.actionType.empty()) {
                    e.slice.control = "pull"; // rules 2.14, 2.29
                }
            }
            if (e.quit) {
                e.slice.icon = "tt-quit";
            } else if (e.slice.icon.empty() && !erases) { // the trash would be wrong on a Reset: its label (rule 2.33)
                e.slice.icon = verbIcon(e.role, item);
            }
        } else if (o.appOrder) {
            // The classic list keeps the app's own items (rule 2.42): each
            // option its own row with a radio dot, the current one filled.
            bool first = true;
            std::vector<std::pair<std::string, std::string>> optionNames;
            for (const SourceItem *r : u.radios) {
                optionNames.push_back(namesOf(*r));
            }
            const std::vector<std::string> optionKeys = actionKeys(optionNames);
            for (std::size_t k = 0; k < u.radios.size(); ++k) {
                std::string optionId = "action:" + slug(optionKeys[k]);
                for (int n = 2; usedIds.count(optionId); ++n) {
                    optionId = "action:" + slug(optionKeys[k]) + '-' + std::to_string(n);
                }
                usedIds.insert(optionId);
                Entry option;
                option.slice = leafFor(*u.radios[k], optionId, optionKeys[k], menu);
                option.slice.radio = true;
                option.slice.checked = u.radios[k]->checked;
                if (first) {
                    option.slice.separatorBefore = u.separatorBefore;
                    option.slice.section = u.section;
                    first = false;
                }
                entries.push_back(std::move(option));
                sources.push_back(u.radios[k]);
            }
            continue;
        } else {
            // A radio group: one slice showing the current choice as a hint;
            // its options open from it, the current one checked (rule 2.27).
            Slice s;
            s.id = id;
            const SourceItem *current = nullptr;
            std::vector<std::pair<std::string, std::string>> optionNames;
            for (const SourceItem *r : u.radios) {
                optionNames.push_back(namesOf(*r));
                if (r->checked && !current) {
                    current = r;
                }
            }
            const std::vector<std::string> optionKeys = actionKeys(optionNames);
            bool anyEnabled = false;
            std::set<std::string> optionIds;
            for (std::size_t k = 0; k < u.radios.size(); ++k) {
                std::string optionId = "action:" + slug(optionKeys[k]);
                for (int n = 2; optionIds.count(optionId); ++n) {
                    optionId = "action:" + slug(optionKeys[k]) + '-' + std::to_string(n);
                }
                optionIds.insert(optionId);
                Slice option = leafFor(*u.radios[k], optionId, optionKeys[k], menu);
                option.control = "flip";
                option.checked = u.radios[k]->checked;
                anyEnabled = anyEnabled || option.enabled;
                s.items.push_back(std::move(option));
            }
            // PLACEHOLDER: an unnamed group shows its current choice as its name.
            s.label = !u.section.empty() ? u.section : current ? current->label : u.radios.front()->label;
            s.description = current ? current->label : std::string();
            s.enabled = anyEnabled;
            e.slice = std::move(s);
        }
        e.slice.separatorBefore = u.separatorBefore;
        e.slice.section = u.section;
        e.section = section;
        entries.push_back(std::move(e));
        sources.push_back(u.item);
    }
    detail::rankEntries(entries, sources);
    return entries;
}

bool isRememberedQuit(const RememberedSlice &r, const QuitContext &quits)
{
    if (Role(r.role) != Role::Standard && Role(r.role) != Role::Destructive) {
        return false;
    }
    SourceItem item;
    item.label = r.label;
    item.icon = r.icon;
    return isQuitEntry(item, quits);
}

/// Rule 2.30: lay the level out from every slice the app has shown for this
/// kind of target, with the missing ones dimmed in their slots.
std::vector<Entry> withMemory(std::vector<Entry> current, const SourceMenu &menu, const TranslateOptions &o, const std::string &path)
{
    if (!o.memory) {
        return current;
    }
    const std::string key = levelKey(o, path);
    std::vector<RememberedSlice> known = o.memory->level(key);
    // Files from before an app's wording counted as Quit hold it as an
    // ordinary slice: gone from the menu now, it is still a Quit.
    const QuitContext quits = quitContext(menu, o, path);
    const auto isQuit = [&quits](const RememberedSlice &r) {
        return isRememberedQuit(r, quits);
    };
    const bool quitNow = std::any_of(current.begin(), current.end(), [](const Entry &e) {
        return e.quit;
    });
    std::vector<RememberedSlice> kept;
    for (RememberedSlice &r : known) {
        const bool present = std::any_of(current.begin(), current.end(), [&r](const Entry &e) {
            return e.slice.id == r.id;
        });
        if (!present && isQuit(r)) {
            // Its wording changed (a version in it, another language): the
            // menu's Quit is this one, and a dimmed twin would take its place
            // at the bottom or the fan's far end.
            if (quitNow) {
                continue;
            }
            r.role = int(Role::Destructive);
            r.icon = "tt-quit";
        }
        kept.push_back(std::move(r));
    }
    known = std::move(kept);
    std::set<std::string> knownIds;
    for (const auto &r : known) {
        knownIds.insert(r.id);
    }
    for (const Entry &e : current) {
        if (!knownIds.count(e.slice.id)) {
            known.push_back({e.slice.id, e.slice.label, e.slice.icon, int(e.role), int(e.priority)});
            knownIds.insert(e.slice.id);
        }
    }
    // Refresh what is remembered of the slices present now, and count the
    // openings the others have been missing.
    const auto &f = o.forgetting;
    for (auto &r : known) {
        bool present = false;
        for (const Entry &e : current) {
            if (e.slice.id == r.id) {
                r = {e.slice.id, e.slice.label, e.slice.icon, int(e.role), int(e.priority), 0, f.today};
                present = true;
            }
        }
        if (!present) {
            ++r.missed;
            if (r.lastSeenDay == 0) {
                r.lastSeenDay = f.today; // not known (an older file): count from now
            }
        }
    }
    // Forgetting, only when the settings ask for it (audit F-09): a slice
    // gone long enough frees its slot, and the level is laid out again.
    if (f.mode != TranslateOptions::Forgetting::Never) {
        known.erase(std::remove_if(known.begin(), known.end(),
                                   [&](const RememberedSlice &r) {
                                       if (r.missed == 0) {
                                           return false;
                                       }
                                       return f.mode == TranslateOptions::Forgetting::AfterOpenings ? r.missed >= std::max(1, f.openings)
                                                                                                    : f.today - r.lastSeenDay >= std::max(1, f.days);
                                   }),
                    known.end());
    }
    o.memory->setLevel(key, known);

    if (known.size() > maxSlices) {
        // A reel is laid out A to Z (rule 2.21), so places hold without the
        // missing items; they are left out. A pie with More keeps its own
        // places (commonFirst()).
        return current;
    }
    std::vector<Entry> out;
    for (const auto &r : known) {
        const auto it = std::find_if(current.begin(), current.end(), [&](const Entry &e) {
            return e.slice.id == r.id;
        });
        if (it != current.end()) {
            out.push_back(std::move(*it));
        } else {
            Entry e;
            e.slice.id = r.id;
            e.slice.label = r.label.empty() ? r.id : r.label;
            e.slice.icon = r.icon;
            e.slice.enabled = false; // rule 2.28: not on this target, or not now
            e.role = Role(r.role);
            e.priority = Priority(r.priority);
            e.quit = isQuit(r);
            out.push_back(std::move(e));
        }
    }
    return out;
}

double angularDistance(double a, double b)
{
    const double d = std::fmod(std::fabs(a - b), 360.0);
    return d > 180.0 ? 360.0 - d : d;
}

std::vector<Slice> place(std::vector<Entry> entries, const TranslateOptions &o, bool anchor)
{
    const std::size_t n = entries.size();
    std::vector<Slice> out;
    if (!anchor || n > maxSlices || n < 2) {
        for (auto &e : entries) {
            out.push_back(std::move(e.slice));
        }
        return out;
    }
    auto byPriority = [](const Entry &a, const Entry &b) {
        return int(a.priority) > int(b.priority);
    };

    if (o.shape == Shape::Fan) {
        // A fan: default first, destructive at the far end (rules 2.29, 2.37),
        // important items next, then the app's order (rule 2.22).
        std::vector<Entry> first, middle, last;
        for (auto &e : entries) {
            (e.role == Role::Default && first.empty() ? first : e.role == Role::Destructive ? last : middle).push_back(std::move(e));
        }
        std::stable_sort(middle.begin(), middle.end(), byPriority);
        std::stable_partition(last.begin(), last.end(), [](const Entry &e) {
            return !e.quit; // Quit is the farthest of them
        });
        for (auto *group : {&first, &middle, &last}) {
            for (auto &e : *group) {
                out.push_back(std::move(e.slice));
            }
        }
        return out;
    }

    // A ring: anchored verbs take the free slot nearest their direction
    // (rule 2.31), in this order: the default action, destructive, Copy, Paste.
    std::vector<int> slotOf(n, -1);
    std::vector<bool> taken(n, false);
    const std::array<std::pair<Role, double>, 4> anchors{{{Role::Default, 0.0}, {Role::Destructive, 180.0}, {Role::Copy, 270.0}, {Role::Paste, 90.0}}};
    // A tray menu's Quit has the bottom before another destructive item.
    std::vector<std::size_t> order(n);
    std::iota(order.begin(), order.end(), std::size_t(0));
    if (o.targetKind == "tray") {
        std::stable_partition(order.begin(), order.end(), [&entries](std::size_t i) {
            return entries[i].quit;
        });
    }
    for (const auto &[role, direction] : anchors) {
        for (const std::size_t i : order) {
            if (entries[i].role != role || slotOf[i] >= 0) {
                continue;
            }
            int best = -1;
            for (std::size_t s = 0; s < n; ++s) {
                if (!taken[s] && (best < 0 || angularDistance(slotAngle(s, n), direction) < angularDistance(slotAngle(best, n), direction) - 1e-9)) {
                    best = int(s);
                }
            }
            slotOf[i] = best;
            taken[best] = true;
            if (role == Role::Default) {
                break; // one default action
            }
        }
    }
    // The rest fill the free slots clockwise from the top: important items
    // first, then the app's order (rule 2.22).
    std::vector<std::size_t> rest;
    for (std::size_t i = 0; i < n; ++i) {
        if (slotOf[i] < 0) {
            rest.push_back(i);
        }
    }
    std::stable_sort(rest.begin(), rest.end(), [&](std::size_t a, std::size_t b) {
        return byPriority(entries[a], entries[b]);
    });
    std::size_t next = 0;
    for (const std::size_t i : rest) {
        while (taken[next]) {
            ++next;
        }
        slotOf[i] = int(next);
        taken[next] = true;
    }
    out.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
        out[slotOf[i]] = std::move(entries[i].slice);
    }
    return out;
}

/// A level's entries as slices: a ring or a fan of at most eight, a pie of
/// the most common ones and More, or a reel (rules 2.21, 2.24).
std::vector<Slice> layOut(std::vector<Entry> entries, const SourceMenu &menu, const TranslateOptions &o, const std::string &path, bool anchor)
{
    const std::string key = levelKey(o, path);
    const std::vector<RememberedSlice> was = o.memory ? o.memory->level(key) : std::vector<RememberedSlice>{};
    entries = withMemory(std::move(entries), menu, o, path);
    const std::vector<RememberedSlice> known = o.memory ? o.memory->level(key) : std::vector<RememberedSlice>{};
    // The level as it was: a ring that grows past eight keeps its places. Its
    // slices as they count now, without one that was dropped (an old Quit).
    detail::Before before;
    if (was.size() <= maxSlices) {
        const QuitContext quits = quitContext(menu, o, path);
        std::vector<Entry> ring;
        std::map<std::string, Entry> byId;
        for (const RememberedSlice &w : was) {
            const auto r = std::find_if(known.begin(), known.end(), [&](const RememberedSlice &k) {
                return k.id == w.id;
            });
            if (r == known.end()) {
                continue;
            }
            Entry e;
            e.slice.id = r->id;
            e.slice.label = r->label;
            e.slice.icon = r->icon;
            e.role = Role(r->role);
            e.priority = Priority(r->priority);
            e.quit = isRememberedQuit(*r, quits);
            byId[r->id] = e;
            ring.push_back(std::move(e));
        }
        for (const Slice &s : place(std::move(ring), o, anchor)) {
            before.slots.push_back(byId[s.id]);
        }
    }
    const std::string layoutKey = key + (o.shape == Shape::Fan ? "|fan" : "|ring");
    const auto depth = std::size_t(std::count(path.begin(), path.end(), '/')); // slug() leaves no '/' in an id
    const bool overfull = entries.size() > maxSlices;
    if (o.memory ? known.size() <= maxSlices : !overfull) {
        if (o.memory) {
            o.memory->setLayouts(layoutKey, {}); // forgotten down to eight: an ordinary ring again
        }
        return place(std::move(entries), o, anchor);
    }
    std::vector<PlacedLayout> layouts;
    if (o.memory) {
        // What is forgotten (audit F-09) or dropped (an old Quit, KDE's hidden
        // Menu) frees its slot here too.
        for (PlacedLayout layout : o.memory->layouts(layoutKey)) {
            std::erase_if(layout, [&](const PlacedSlice &p) {
                return p.id.rfind("section:", 0) != 0 && p.id.rfind("reserved:", 0) != 0 && std::none_of(known.begin(), known.end(), [&](const RememberedSlice &r) {
                    return r.id == p.id;
                });
            });
            if (!layout.empty()) {
                layouts.push_back(std::move(layout));
            }
        }
    }
    if (depth < maxPieDepth && (!overfull || detail::isMenuOfActions(entries, path.empty()))) {
        // In the order first seen, so an app that shuffles its menu does not
        // change which entries are chosen.
        std::vector<Entry> ordered = entries;
        std::stable_sort(ordered.begin(), ordered.end(), [&](const Entry &a, const Entry &b) {
            const auto seen = [&](const Entry &e) {
                return std::find_if(known.begin(), known.end(), [&](const RememberedSlice &r) {
                    return r.id == e.slice.id;
                });
            };
            return seen(a) < seen(b);
        });
        detail::CommonFirstOptions options;
        options.shape = o.shape;
        options.anchor = anchor;
        options.tray = o.targetKind == "tray";
        options.reserve = path.empty() && o.targetKind != "tray" && o.targetKind != "menubar";
        options.layOut = [&](const std::string &id, std::vector<Entry> members) {
            return layOut(std::move(members), menu, o, path + '/' + id, true);
        };
        std::vector<Slice> pie = detail::commonFirst(std::move(ordered), options, before, o.memory ? &layouts : nullptr);
        if (o.memory) {
            o.memory->setLayouts(layoutKey, std::move(layouts));
        }
        if (!pie.empty()) {
            return pie;
        }
    }
    std::vector<Slice> out = place(std::move(entries), o, anchor);
    if (overfull && depth < maxPieDepth) { // a list pulls a slice itself
        std::transform(out.begin(), out.end(), out.begin(), detail::forReel);
    }
    return out;
}

std::vector<Slice> translateLevel(const std::vector<SourceItem> &items, const SourceMenu &menu, const TranslateOptions &o, const std::string &path, bool anchor)
{
    if (std::any_of(items.begin(), items.end(), hiddenWindowMenu)) {
        std::vector<SourceItem> kept;
        for (const SourceItem &i : items) {
            if (!hiddenWindowMenu(i)) {
                kept.push_back(i);
            } else if (o.memory) {
                // Remembered by a version that gave it a slot: free it.
                const std::string key = levelKey(o, path);
                std::vector<RememberedSlice> known = o.memory->level(key);
                const std::string id = "action:" + slug(i.label);
                const auto gone = std::remove_if(known.begin(), known.end(), [&](const RememberedSlice &r) {
                    return r.id == id;
                });
                if (gone != known.end()) {
                    known.erase(gone, known.end());
                    o.memory->setLevel(key, known);
                }
            }
        }
        return translateLevel(kept, menu, o, path, anchor);
    }
    if (o.appOrder) {
        // The classic list: what the app shows, as it orders it.
        std::vector<SourceItem> shown;
        std::copy_if(items.begin(), items.end(), std::back_inserter(shown), [](const SourceItem &i) {
            return i.visible;
        });
        std::vector<Slice> list = place(entriesOf(shown, menu, o, path), o, false);
        for (Slice &s : list) {
            s.inAppOrder = true; // its separators are written (toMenuDocument())
        }
        return list;
    }
    return layOut(entriesOf(items, menu, o, path), menu, o, path, anchor);
}

void appendJsonString(std::string &out, const std::string &s)
{
    out += '"';
    for (const char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        switch (c) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\t':
            out += "\\t";
            break;
        case '\r':
            out += "\\r";
            break;
        default:
            if (c < 0x20) {
                static const char hex[] = "0123456789abcdef";
                out += "\\u00";
                out += hex[c >> 4];
                out += hex[c & 0xf];
            } else {
                out += ch;
            }
        }
    }
    out += '"';
}

void appendSlice(std::string &out, const Slice &s)
{
    if (s.gap) {
        out += "{\"gap\":true}";
        return;
    }
    out += "{\"id\":";
    appendJsonString(out, s.id);
    out += ",\"label\":";
    appendJsonString(out, s.label);
    for (const auto &[key, value] : {std::pair{"icon", &s.icon}, {"description", &s.description}, {"shortcut", &s.shortcut}}) {
        if (!value->empty()) {
            out += ",\"";
            out += key;
            out += "\":";
            appendJsonString(out, *value);
        }
    }
    if (!s.kind.empty()) {
        out += ",\"kind\":";
        appendJsonString(out, s.kind);
    }
    if (!s.appId.empty()) {
        out += ",\"appId\":";
        appendJsonString(out, s.appId);
    }
    if (!s.enabled) {
        out += ",\"enabled\":false";
    }
    // Only where the slices keep the app's order (the classic list): a pie
    // places its slices by rule, and a separator there would sit between
    // slices it never separated.
    if (s.inAppOrder && s.separatorBefore) {
        out += ",\"separator\":true";
    }
    if (s.inAppOrder && !s.section.empty()) {
        out += ",\"section\":";
        appendJsonString(out, s.section);
    }
    if (s.radio) {
        out += s.checked ? ",\"radio\":true,\"checked\":true" : ",\"radio\":true";
    }
    if (!s.control.empty()) {
        out += ",\"control\":{\"type\":";
        appendJsonString(out, s.control);
        out += '}';
        if (s.control == "flip") {
            out += s.checked ? ",\"checked\":true" : ",\"checked\":false";
        }
    }
    if (!s.items.empty()) {
        out += ",\"items\":[";
        for (std::size_t i = 0; i < s.items.size(); ++i) {
            if (i) {
                out += ',';
            }
            appendSlice(out, s.items[i]);
        }
        out += ']';
    } else if (!s.actionType.empty()) {
        out += ",\"action\":{\"type\":";
        appendJsonString(out, s.actionType);
        out += ",\"args\":{";
        bool first = true;
        for (const auto &[k, v] : s.actionArgs) {
            if (!first) {
                out += ',';
            }
            first = false;
            appendJsonString(out, k);
            out += ':';
            appendJsonString(out, v);
        }
        out += "}}";
    }
    out += '}';
}
} // namespace

bool hiddenWindowMenu(const SourceItem &item)
{
    return !item.visible && item.name.empty() && item.children.empty() && item.icon == "application-menu";
}

std::string stripMnemonic(const std::string &label, char marker)
{
    std::string out;
    for (std::size_t i = 0; i < label.size(); ++i) {
        if (label[i] == marker) {
            if (i + 1 < label.size() && label[i + 1] == marker) {
                out += marker;
                ++i;
            }
            continue;
        }
        out += label[i];
    }
    return out;
}

std::vector<std::string> actionKeys(const std::vector<std::pair<std::string, std::string>> &namesAndLabels)
{
    std::vector<std::string> keys;
    std::map<std::string, int> seen;
    for (const auto &[name, label] : namesAndLabels) {
        std::string key = name.empty() ? label : name;
        const int n = ++seen[key];
        if (n > 1) {
            key += "#" + std::to_string(n);
        }
        keys.push_back(std::move(key));
    }
    return keys;
}

std::string slug(const std::string &key)
{
    std::string out;
    for (const unsigned char c : key) {
        if (std::isalnum(c)) {
            out += char(std::tolower(c));
        } else if (c >= 0x80) {
            out += char(c); // UTF-8 passes through
        } else if (!out.empty() && out.back() != '-') {
            out += '-';
        }
    }
    while (!out.empty() && out.back() == '-') {
        out.pop_back();
    }
    return out.empty() ? "action" : out;
}

Role guessRole(const SourceItem &item)
{
    const std::string n = lower(item.name);
    const std::string &i = item.icon;
    const std::string v = verb(item.label);
    if (n == "edit_copy" || i == "edit-copy" || v == "copy") {
        return Role::Copy;
    }
    if (n == "edit_cut" || i == "edit-cut" || v == "cut") {
        return Role::Cut;
    }
    if (n == "edit_paste" || i == "edit-paste" || v == "paste") {
        return Role::Paste;
    }
    // Rule 2.29: delete, move to trash, and Quit in a tray menu.
    if (isPlainQuit(item) || n == "deletefile" || n == "movetotrash" || n == "edit_delete" || i == "edit-delete" || i == "trash-empty" || i == "edit-delete-shred"
        || v == "delete" || v == "move to trash" || v == "delete permanently") {
        return Role::Destructive;
    }
    return Role::Standard;
}

std::string verbIcon(Role role, const SourceItem &item)
{
    switch (role) {
    case Role::Copy:
        return "tt-copy";
    case Role::Cut:
        return "tt-cut";
    case Role::Paste:
        return "tt-paste";
    case Role::Destructive:
        return isPlainQuit(item) ? "tt-quit" : "tt-delete";
    default:
        return {};
    }
}

std::string artbookIcon(const SourceItem &item)
{
    if (!item.app.empty()) {
        return item.icon; // an app: its own icon (appId)
    }
    const std::string n = lower(item.name);
    const std::string &i = item.icon;
    const std::string v = verb(item.label);
    const auto startsWith = [](const std::string &s, const char *head) {
        return s.rfind(head, 0) == 0;
    };
    // Copy to… (the maintainer's pick, 2026-12-18): KIO's Copy To menu (no
    // icon) and Gwenview's (Copy's own edit-copy). By name, not by label: "Copy
    // to Clipboard" is not it.
    if (n == "copyto_submenu" || n == "file_copy_to") {
        return "tt-copyto";
    }
    if (startsWith(v, "copy to")) {
        return i;
    }
    // Move to… (artbook p. 18): KIO's drop menu (edit-move, or go-jump in a
    // theme without it), KIO's Move To menu (no icon) and Gwenview's.
    if (n == "moveto_submenu" || n == "file_move_to" || i == "edit-move" || (i == "go-jump" && startsWith(v, "move"))) {
        return "tt-moveto";
    }
    if (n == "edit_copy" || i == "edit-copy") {
        return "tt-copy";
    }
    if (n == "renamefile" || n == "file_rename" || i == "edit-rename") {
        return "tt-rename";
    }
    // Delete for good (the maintainer's pick, 2026-12-18), only where the app
    // says so: KStandardAction's and Gwenview's own names, the shred icon, or
    // the words. Any other Delete may go to the trash: it keeps the bin.
    if (n == "deletefile" || n == "file_delete" || i == "edit-delete-shred" || v == "delete permanently") {
        return "tt-deleteforever";
    }
    // Move to trash, and Delete: rule 2.22's delete icon.
    if (n == "movetotrash" || n == "file_trash" || i == "user-trash" || i == "trash-empty" || i == "edit-delete") {
        return "tt-delete";
    }
    if (n == "open_in_new_window" || n == "file_open_in_new_window" || i == "window-new") {
        return "tt-newwindow";
    }
    if (i == "document-open") {
        return "tt-open";
    }
    // Open with… (KIO's submenu, its Other Application…, and a file
    // dialog's Open With…); "Open with <app>" is an app and keeps its icon.
    if (n == "openwith_submenu" || n == "openwith_browse" || (n == "openwith" && v == "open with")) {
        return "tt-openwith";
    }
    // Save link as… (a tray with an arrow into it): Download Here and Save.
    if (i == "download" || i == "document-save" || i == "document-save-as") {
        return "tt-save";
    }
    if (i == "archive-insert") {
        return "tt-archive";
    }
    if (i == "archive-extract") {
        return "tt-extract";
    }
    if (v.find("wallpaper") != std::string::npos || i == "preferences-desktop-wallpaper") {
        return "tt-picture"; // the Table pie's Wallpaper glyph
    }
    // Cancel (KIO's drop menu: process-stop) is the artbook's Close and
    // Dismiss X (the maintainer, 2026-12-17). Not every process-stop: a
    // Stop is not a Cancel.
    if (i == "process-stop" && startsWith(v, "cancel")) {
        return "tt-close";
    }
    if (i == "view-more-symbolic" || i == "overflow-menu") {
        return "tt-more";
    }
    // The icon set's edit and browser glyphs (artbook edition 5.17, p. 18,
    // "Files, text and links").
    if (i == "edit-cut") {
        return "tt-cut";
    }
    if (i == "edit-paste") {
        return "tt-paste";
    }
    if (n == "edit_select_all" || i == "edit-select-all") {
        return "tt-selectall";
    }
    if (i == "tab-new" || i == "tab-new-background") {
        return "tt-newtab";
    }
    if (i == "view-private" || i == "view-private-symbolic") {
        return "tt-privatewindow";
    }
    if (i == "bookmark-new" || i == "bookmarks" || i == "bookmark-add") {
        return "tt-bookmark";
    }
    return i;
}

std::vector<Slice> defaultToward(Slice first, std::vector<Slice> rest, double direction)
{
    std::vector<Slice> all;
    all.push_back(std::move(first));
    for (auto &r : rest) {
        all.push_back(std::move(r));
    }
    const std::size_t n = all.size();
    if (n > 8 || n < 2) {
        return all; // a reel is A to Z (rule 2.21); one item has no direction
    }
    std::size_t best = 0;
    double bestGap = 361;
    for (std::size_t s = 0; s < n; ++s) {
        const double d = std::fmod(std::fabs(slotAngle(s, n) - direction), 360.0);
        const double gap = std::min(d, 360.0 - d);
        if (gap < bestGap - 1e-9) {
            bestGap = gap;
            best = s;
        }
    }
    std::vector<Slice> out(n);
    out[best] = std::move(all[0]);
    std::size_t next = 0;
    for (std::size_t i = 1; i < n; ++i) {
        if (next == best) {
            ++next;
        }
        out[next++] = std::move(all[i]);
    }
    return out;
}

double slotAngle(std::size_t index, std::size_t count)
{
    return count ? 360.0 * double(index) / double(count) : 0.0;
}

TargetName targetName(const SourceMenu &menu)
{
    const std::size_t count = std::max(menu.selectionCount, menu.selection.size());
    if (count == 1 && !menu.selection.empty() && !menu.selection.front().empty()) {
        return {menu.selection.front(), menu.title};
    }
    if (count > 1) {
        return {std::to_string(count) + " items", menu.title};
    }
    return {menu.title, menu.description};
}

Slice translate(const SourceMenu &menu, const TranslateOptions &options)
{
    Slice root;
    root.id = "context";
    const TargetName target = targetName(menu);
    root.label = target.title.empty() ? std::string("Menu") : target.title; // PLACEHOLDER name for an untitled target
    if (root.label != menu.title) {
        root.label = detail::hubText(root.label); // a selected text can be long, with several lines
    }
    root.description = target.description;
    root.items = translateLevel(menu.items, menu, options, std::string(), options.anchorFirstLevel);
    return root;
}

std::string toMenuDocument(const Slice &root)
{
    std::string out = "{\"format\":\"org.ticktock.menu\",\"version\":2,\"menu\":";
    appendSlice(out, root);
    out += '}';
    return out;
}

} // namespace ticktock::contextpies
