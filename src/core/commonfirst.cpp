// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "commonfirst.h"

#include "categoryparts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <set>

namespace ticktock::contextpies::detail
{

namespace
{
constexpr std::size_t ringSlots = 8; // rule 2.21
constexpr std::size_t maxEntries = ringSlots - 1; // and More
/// More's place in a ring: 10:30, as in the built-in pies (docs/decisions.md 4).
constexpr int moreSlotInRing = 7;
/// Layouts remembered for one level: an app's context menus share one level
/// key, and each long one has a pie of its own.
constexpr std::size_t maxLayouts = 8;
constexpr int noSlot = -1;

struct Verb {
    /// Action names (KStandardAction, KIO, Qt's text widgets), '_' as '-'.
    std::initializer_list<const char *> names;
    std::initializer_list<const char *> labels; ///< English, lower case, no ellipsis.
    std::initializer_list<const char *> icons; ///< Freedesktop names.
};
// The order is the rank (docs/translation.md, "More than eight").
const std::array<Verb, 13> verbs{{
    {{"file-open", "open"}, {"open"}, {"document-open"}},
    {{"edit-copy", "copy"}, {"copy"}, {"edit-copy"}},
    {{"edit-paste", "paste"}, {"paste"}, {"edit-paste"}},
    {{"edit-cut", "cut"}, {"cut"}, {"edit-cut"}},
    {{"renamefile", "file-rename", "edit-rename", "rename"}, {"rename"}, {"edit-rename"}},
    {{"deletefile", "movetotrash", "edit-delete", "file-trash", "delete"},
     {"delete", "move to trash", "delete permanently"},
     {"edit-delete", "user-trash", "trash-empty", "edit-delete-shred"}},
    {{"edit-undo", "undo"}, {"undo"}, {"edit-undo"}},
    {{"edit-redo", "redo"}, {"redo"}, {"edit-redo"}},
    {{"file-save", "save"}, {"save"}, {"document-save"}},
    {{"edit-find", "find", "search"}, {"find", "search"}, {"edit-find"}},
    {{"properties", "file-properties"}, {"properties"}, {"document-properties"}},
    {{"options-configure", "configure", "settings", "preferences"}, {"settings", "preferences", "configure"}, {"configure", "settings-configure", "preferences-system"}},
    {{"file-quit", "quit"}, {"quit", "exit"}, {"application-exit"}},
}};
constexpr int quitVerb = 12;

bool oneOf(const std::string &s, std::initializer_list<const char *> words)
{
    return std::any_of(words.begin(), words.end(), [&](const char *w) {
        return s == w;
    });
}

bool endsInEllipsis(const std::string &s)
{
    for (const std::string tail : {"\xe2\x80\xa6", "..."}) {
        if (s.size() > tail.size() && s.compare(s.size() - tail.size(), tail.size(), tail) == 0) {
            return true;
        }
    }
    return false;
}

std::string plainLabel(const std::string &label)
{
    std::string s = lower(label);
    if (endsInEllipsis(s)) {
        s.erase(s.size() - 3); // both spellings are three bytes
    }
    while (!s.empty() && s.back() == ' ') {
        s.pop_back();
    }
    return s;
}

/// An entry chosen for the pie.
struct Chosen {
    Entry entry;
    int slot = noSlot; ///< The place it has, or noSlot.
    int order = 0; ///< Its place in the app's order (absent ones last).
};

struct Section {
    std::string id;
    std::string name;
    std::vector<std::size_t> members;
};

std::vector<Section> sectionsOf(const std::vector<Entry> &entries)
{
    std::vector<Section> sections;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].section.empty()) {
            continue;
        }
        const std::string id = "section:" + slug(entries[i].section);
        auto it = std::find_if(sections.begin(), sections.end(), [&](const Section &s) {
            return s.id == id;
        });
        if (it == sections.end()) {
            it = sections.insert(sections.end(), Section{id, entries[i].section, {}});
        }
        it->members.push_back(i);
    }
    return sections;
}

double gapBetween(double a, double b)
{
    const double d = std::fmod(std::fabs(a - b), 360.0);
    return d > 180.0 ? 360.0 - d : d;
}

/// The direction a role is anchored at in a ring (rule 2.31).
std::optional<double> directionOf(Role role)
{
    switch (role) {
    case Role::Default:
        return 0.0;
    case Role::Destructive:
        return 180.0;
    case Role::Copy:
        return 270.0;
    case Role::Paste:
        return 90.0;
    default:
        return std::nullopt;
    }
}

/// How far a ring's slot is from a role's direction, in degrees.
double offBy(int slot, Role role)
{
    return gapBetween(slotAngle(std::size_t(slot), ringSlots), directionOf(role).value_or(0.0));
}

bool isAnchored(const Entry &e, const CommonFirstOptions &o)
{
    if (!o.anchor) {
        return false; // a menu bar's first level (rule 2.36)
    }
    if (o.shape == Shape::Fan) {
        return e.role == Role::Default || e.role == Role::Destructive; // rules 2.29, 2.37
    }
    return directionOf(e.role).has_value();
}

/// Gives every chosen entry a slot, keeping the ones it has where they are
/// free, and returns More's.
int assignSlots(std::vector<Chosen> &chosen, const CommonFirstOptions &o)
{
    std::array<bool, ringSlots> taken{};
    int more = moreSlotInRing;
    const auto give = [&](Chosen &c, int slot) {
        c.slot = slot;
        taken[std::size_t(slot)] = true;
    };
    const auto isFree = [&](int slot) {
        return slot >= 0 && slot < int(ringSlots) && !taken[std::size_t(slot)];
    };
    std::vector<Chosen *> rest;
    if (o.anchor && o.shape == Shape::Fan) {
        // Destructive entries at the far end (rule 2.29), More just before.
        std::vector<Chosen *> last;
        Chosen *first = nullptr;
        for (Chosen &c : chosen) {
            if (c.entry.role == Role::Destructive) {
                last.push_back(&c);
            } else if (c.entry.role == Role::Default && !first) {
                first = &c;
            } else {
                rest.push_back(&c);
            }
        }
        more = int(ringSlots - 1 - last.size());
        taken[std::size_t(more)] = true;
        for (std::size_t i = 0; i < last.size(); ++i) {
            give(*last[i], more + 1 + int(i));
        }
        if (first) {
            if (isFree(0)) {
                give(*first, 0);
            } else {
                rest.push_back(first);
            }
        }
    } else {
        taken[std::size_t(more)] = true;
        std::set<const Chosen *> anchored;
        if (o.anchor) {
            for (const Role role : {Role::Default, Role::Destructive, Role::Copy, Role::Paste}) {
                std::vector<Chosen *> verbs;
                for (Chosen &c : chosen) {
                    if (c.entry.role == role) {
                        verbs.push_back(&c);
                    }
                }
                // The ones with a place first.
                std::stable_partition(verbs.begin(), verbs.end(), [](const Chosen *c) {
                    return c->slot != noSlot;
                });
                if (role == Role::Default && verbs.size() > 1) {
                    verbs.resize(1); // one default action
                }
                for (Chosen *c : verbs) {
                    const bool keeps = isFree(c->slot);
                    int best = keeps ? c->slot : noSlot;
                    for (int s = 0; s < int(ringSlots); ++s) {
                        if (!keeps && isFree(s) && (best == noSlot || offBy(s, role) < offBy(best, role) - 1e-9)) {
                            best = s;
                        }
                    }
                    give(*c, best);
                    anchored.insert(c);
                }
            }
        }
        for (Chosen &c : chosen) {
            if (!anchored.count(&c)) {
                rest.push_back(&c);
            }
        }
    }
    // The others: the place they have, else the free ones clockwise from the
    // top (along the fan), important entries first, then the app's order
    // (rule 2.22).
    std::vector<Chosen *> open;
    for (Chosen *c : rest) {
        if (isFree(c->slot)) {
            give(*c, c->slot);
        } else {
            open.push_back(c);
        }
    }
    std::stable_sort(open.begin(), open.end(), [](const Chosen *a, const Chosen *b) {
        return a->entry.priority != b->entry.priority ? int(a->entry.priority) > int(b->entry.priority) : a->order < b->order;
    });
    int next = 0;
    for (Chosen *c : open) {
        while (!isFree(next)) {
            ++next;
        }
        give(*c, next);
    }
    return more;
}
} // namespace

VerbMatch commonVerb(const SourceItem &item, Role role)
{
    // An app, a submenu or a switch is not a verb, whatever its name.
    if (!item.app.empty() || !item.children.empty() || item.toggle != Toggle::None) {
        return {};
    }
    std::string name = lower(item.name);
    std::replace(name.begin(), name.end(), '_', '-');
    const std::string label = plainLabel(item.label);
    VerbMatch best;
    for (std::size_t i = 0; i < verbs.size(); ++i) {
        const int strength = oneOf(name, verbs[i].names) ? 3 : oneOf(label, verbs[i].labels) ? 2 : oneOf(item.icon, verbs[i].icons) ? 1 : 0;
        if (strength > best.strength) {
            best = {int(i), strength};
        }
    }
    // What the translator pulls past the rim is a Delete or a Quit, also
    // where only guessRole() knows its name.
    if (best.verb < 0 && role == Role::Destructive) {
        best = {quitVerb, 1};
    }
    return best;
}

void rankEntries(std::vector<Entry> &entries, const std::vector<const SourceItem *> &sources)
{
    // A name several items share was given by a loop over a list.
    std::map<std::string, int> names;
    for (const SourceItem *s : sources) {
        if (s && !s->name.empty()) {
            ++names[s->name];
        }
    }
    std::array<int, verbs.size()> owner;
    owner.fill(-1);
    std::array<int, verbs.size()> strength{};
    for (std::size_t i = 0; i < entries.size(); ++i) {
        Entry &e = entries[i];
        const SourceItem *s = sources[i];
        const VerbMatch match = s ? commonVerb(*s, e.role) : VerbMatch{};
        if (match.verb >= 0 && match.strength > strength[std::size_t(match.verb)]) {
            owner[std::size_t(match.verb)] = int(i);
            strength[std::size_t(match.verb)] = match.strength;
        }
        const bool group = !s || !s->children.empty();
        e.rank = e.role == Role::Default ? Rank::Default
            : e.priority == Priority::High ? Rank::Important
            : s && !s->visible             ? Rank::Hidden
            : group                        ? Rank::Group
            : e.priority == Priority::Low  ? Rank::Low
                                           : Rank::Plain;
        // A switch says nothing either way: a menu of check boxes (a table's
        // columns) is a list, and a View menu has other entries that tell.
        const bool told = s && s->app.empty() && s->toggle == Toggle::None
            && ((!s->name.empty() && names[s->name] == 1) || !s->shortcut.empty() || endsInEllipsis(s->label));
        e.action = match.verb >= 0 || e.rank <= Rank::Important || group || told;
    }
    for (std::size_t v = 0; v < owner.size(); ++v) {
        if (owner[v] >= 0) {
            Entry &e = entries[std::size_t(owner[v])];
            e.rank = std::min(e.rank, Rank::Verb + int(v));
        }
    }
}

bool isMenuOfActions(const std::vector<Entry> &entries, bool firstLevel)
{
    const auto actions = std::size_t(std::count_if(entries.begin(), entries.end(), [](const Entry &e) {
        return e.action;
    }));
    return firstLevel ? actions > 0 : actions * 3 >= entries.size();
}

Slice forReel(Slice slice)
{
    if (slice.control != "pull") {
        return slice;
    }
    Slice opens = slice;
    opens.control.clear();
    opens.actionType.clear();
    opens.actionArgs.clear();
    opens.shortcut.clear();
    opens.items = {std::move(slice)};
    return opens;
}

std::vector<Slice> commonFirst(std::vector<Entry> entries, const CommonFirstOptions &o, const Before &before, std::vector<PlacedLayout> *layouts)
{
    const std::vector<Section> sections = sectionsOf(entries);
    const auto indexOf = [&](const std::string &id) {
        const auto it = std::find_if(entries.begin(), entries.end(), [&](const Entry &e) {
            return e.slice.id == id;
        });
        return it == entries.end() ? -1 : int(it - entries.begin());
    };
    const auto sectionOf = [&](const std::string &id) {
        const auto it = std::find_if(sections.begin(), sections.end(), [&](const Section &s) {
            return s.id == id;
        });
        return it == sections.end() ? nullptr : &*it;
    };
    const auto isThere = [&](const std::string &id) {
        return indexOf(id) >= 0 || sectionOf(id) != nullptr;
    };
    // The order of a section is just before its first entry's.
    const auto chooseEntry = [&](int i, int slot) {
        return Chosen{entries[std::size_t(i)], slot, 2 * i + 1};
    };
    const auto chooseSection = [&](const Section &s, int slot) {
        Chosen c;
        c.entry.slice.id = s.id;
        c.entry.slice.label = s.name;
        std::vector<Entry> members;
        for (const std::size_t m : s.members) {
            members.push_back(entries[m]);
            members.back().section.clear();
        }
        c.entry.slice.enabled = std::any_of(members.begin(), members.end(), [](const Entry &e) {
            return e.slice.enabled;
        });
        c.entry.slice.items = o.layOut(s.id, std::move(members));
        c.entry.rank = Rank::Group;
        c.slot = slot;
        c.order = 2 * int(s.members.front());
        return c;
    };
    const auto mostThere = [](std::size_t there, std::size_t all) {
        return all > 0 && there * 2 >= all; // at least half: the same menu
    };

    // The places this menu has from before: the remembered layout most of
    // whose slices it has.
    std::vector<Chosen> chosen;
    std::optional<std::size_t> layout;
    if (layouts) {
        std::size_t most = 0;
        for (std::size_t l = 0; l < layouts->size(); ++l) {
            const PlacedLayout &p = (*layouts)[l];
            const auto there = std::size_t(std::count_if(p.begin(), p.end(), [&](const PlacedSlice &s) {
                return isThere(s.id);
            }));
            if (mostThere(there, p.size()) && there > most) {
                most = there;
                layout = l;
            }
        }
    }
    if (!layout && entries.size() <= ringSlots) {
        return {};
    }
    const auto dimmed = [&](const std::string &id, const std::string &label, const std::string &icon, int slot) {
        Chosen c;
        c.entry.slice.id = id;
        c.entry.slice.label = label.empty() ? id : label;
        c.entry.slice.icon = icon;
        c.entry.slice.enabled = false; // rule 2.28: not on this target, or not now
        c.slot = slot;
        c.order = 2 * int(entries.size());
        return c;
    };
    if (layout) {
        for (const PlacedSlice &p : (*layouts)[*layout]) {
            if (const int i = indexOf(p.id); i >= 0) {
                chosen.push_back(chooseEntry(i, p.slot));
            } else if (const Section *s = sectionOf(p.id)) {
                chosen.push_back(chooseSection(*s, p.slot));
            } else {
                chosen.push_back(dimmed(p.id, p.label, p.icon, p.slot));
                chosen.back().entry.role = Role(p.role);
                chosen.back().entry.priority = Priority(p.priority);
                chosen.back().entry.rank = p.rank;
            }
        }
    } else {
        // Grown from a ring of at most eight: its slices keep their places.
        const auto there = std::size_t(std::count_if(before.slots.begin(), before.slots.end(), [&](const Entry &e) {
            return indexOf(e.slice.id) >= 0;
        }));
        const std::size_t n = before.slots.size();
        if (mostThere(there, n)) {
            // In a full ring one slice gives its place to More.
            std::size_t given = n;
            if (n == ringSlots) {
                given = std::size_t(moreSlotInRing);
                while (o.anchor && o.shape == Shape::Fan && given > 0 && before.slots[given].role == Role::Destructive) {
                    --given;
                }
            }
            for (std::size_t s = 0; s < n; ++s) {
                if (s == given) {
                    continue;
                }
                const Entry &was = before.slots[s];
                int slot = int(s);
                if (o.shape == Shape::Ring && n != ringSlots) {
                    // Other angles: the slot nearest the old direction, and
                    // the anchored verbs find theirs.
                    slot = isAnchored(was, o) ? noSlot : int(std::lround(slotAngle(s, n) / 45.0)) % int(ringSlots);
                }
                if (const int i = indexOf(was.slice.id); i >= 0) {
                    chosen.push_back(chooseEntry(i, slot));
                } else {
                    chosen.push_back(dimmed(was.slice.id, was.slice.label, was.slice.icon, slot));
                    chosen.back().entry.role = was.role;
                    chosen.back().entry.priority = was.priority;
                    chosen.back().entry.rank = was.role == Role::Standard ? Rank::Plain : Rank::Verb;
                }
            }
        }
    }

    // Named sections as groups (rule 2.25), where they save slices: not so
    // many that the pie has room left.
    const auto isIn = [](const std::vector<const Section *> &used, const std::string &name) {
        return std::any_of(used.begin(), used.end(), [&](const Section *s) {
            return !name.empty() && s->id == "section:" + slug(name);
        });
    };
    const auto isCovered = [&](const std::vector<const Section *> &used, const Entry &e) {
        return e.rank > Rank::Important && isIn(used, e.section);
    };
    std::vector<const Section *> used;
    if (chosen.empty()) {
        for (const Section &s : sections) {
            if (std::count_if(s.members.begin(), s.members.end(), [&](std::size_t m) {
                    return entries[m].rank > Rank::Important;
                }) >= 2) {
                used.push_back(&s);
            }
        }
        while (!used.empty()) {
            const auto open = std::size_t(std::count_if(entries.begin(), entries.end(), [&](const Entry &e) {
                return !isCovered(used, e);
            }));
            if (open + used.size() >= maxEntries) {
                break;
            }
            used.erase(std::min_element(used.begin(), used.end(), [](const Section *a, const Section *b) {
                return a->members.size() < b->members.size();
            }));
        }
    } else {
        for (const Chosen &c : chosen) {
            if (const Section *s = sectionOf(c.entry.slice.id)) {
                used.push_back(s);
            }
        }
    }

    const auto isChosen = [&](const std::string &id) {
        return std::any_of(chosen.begin(), chosen.end(), [&](const Chosen &c) {
            return c.entry.slice.id == id;
        });
    };
    struct Candidate {
        int rank;
        int order;
        int index; ///< Of the entry, or -1.
        const Section *section;
    };
    std::vector<Candidate> candidates;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (!isChosen(entries[i].slice.id) && !isCovered(used, entries[i])) {
            candidates.push_back({entries[i].rank, 2 * int(i) + 1, int(i), nullptr});
        }
    }
    for (const Section *s : used) {
        if (!isChosen(s->id)) {
            candidates.push_back({Rank::Group, 2 * int(s->members.front()), -1, s});
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const Candidate &a, const Candidate &b) {
        return a.rank != b.rank ? a.rank < b.rank : a.order < b.order;
    });
    for (const Candidate &c : candidates) {
        int slot = noSlot;
        if (chosen.size() >= maxEntries) {
            // A common action the menu did not have before takes the place of
            // the least common slice, once; nothing else moves a slice out.
            const auto least = std::max_element(chosen.begin(), chosen.end(), [](const Chosen &a, const Chosen &b) {
                return a.entry.rank != b.entry.rank ? a.entry.rank < b.entry.rank : a.order < b.order;
            });
            if (c.rank > Rank::Important || least->entry.rank <= c.rank) {
                break; // the candidates after it are less common still
            }
            slot = least->slot;
            chosen.erase(least);
        }
        Chosen added = c.section ? chooseSection(*c.section, slot) : chooseEntry(c.index, slot);
        if (isAnchored(added.entry, o)) {
            added.slot = noSlot; // its direction (rule 2.31), not just any free place
        }
        chosen.push_back(std::move(added));
    }
    std::stable_sort(chosen.begin(), chosen.end(), [](const Chosen &a, const Chosen &b) {
        return a.order < b.order;
    });
    const int more = assignSlots(chosen, o);

    if (layouts) {
        PlacedLayout placed;
        for (const Chosen &c : chosen) {
            const Slice &s = c.entry.slice;
            placed.push_back({s.id, s.label, s.icon, int(c.entry.role), int(c.entry.priority), c.slot, c.entry.rank});
        }
        if (layout) {
            layouts->erase(layouts->begin() + std::ptrdiff_t(*layout));
        }
        layouts->push_back(std::move(placed)); // the last one used is the last one dropped
        if (layouts->size() > maxLayouts) {
            layouts->erase(layouts->begin());
        }
    }

    // What the pie has no place for. With eight entries or fewer now, one
    // such entry fits where More would be.
    std::vector<std::size_t> left;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (!isChosen(entries[i].slice.id) && !isCovered(used, entries[i])) {
            left.push_back(i);
        }
    }
    std::vector<Slice> pie(ringSlots);
    for (Slice &s : pie) {
        s.gap = true; // an empty slot keeps the others' directions
    }
    Slice &last = pie[std::size_t(more)];
    if (entries.size() > ringSlots || left.size() > 1) {
        last = Slice{};
        last.id = moreId;
        last.label = "More";
        last.icon = "tt-more";
        for (const Entry &e : entries) {
            last.items.push_back(forReel(e.slice));
        }
    } else if (left.size() == 1) {
        last = entries[left.front()].slice;
    }
    for (Chosen &c : chosen) {
        pie[std::size_t(c.slot)] = std::move(c.entry.slice);
    }
    return pie;
}

} // namespace ticktock::contextpies::detail
