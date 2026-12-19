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

constexpr int copyVerb = 1;
constexpr int pasteVerb = 2;
constexpr int cutVerb = 3;
constexpr int renameVerb = 4;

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

std::string plainName(const SourceItem &item)
{
    std::string name = lower(item.name);
    std::replace(name.begin(), name.end(), '_', '-');
    return name;
}

bool isSelectAll(const SourceItem &item)
{
    return oneOf(plainName(item), {"edit-select-all", "select-all"}) || item.icon == "edit-select-all" || plainLabel(item.label) == "select all";
}

/// New, or a Create New menu.
bool makesNew(const SourceItem &item)
{
    return oneOf(plainName(item), {"file-new", "create-new", "new-menu", "create-dir"}) || oneOf(item.icon, {"document-new", "folder-new"})
        || oneOf(plainLabel(item.label), {"new", "create new", "new folder"});
}

/// An entry chosen for the pie.
struct Chosen {
    Entry entry;
    int slot = noSlot; ///< The place it has, or noSlot.
    int order = 0; ///< Its place in the app's order (absent ones last).
};

/// A direction kept empty for a verb the menu has only at times.
struct Reserved {
    Role role;
    int slot;
};
const std::string reservedPrefix = "reserved:"; // its line in the slot memory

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

/// The directions to keep empty in a right-click menu, for the verbs its
/// entries tell of and it does not have now (docs/translation.md, "Verbs that
/// come and go").
std::vector<Reserved> reservedFor(const std::vector<Entry> &entries, const CommonFirstOptions &o)
{
    if (!o.reserve || !o.anchor || o.shape != Shape::Ring) {
        return {};
    }
    const auto has = [&](Hint h) {
        return std::any_of(entries.begin(), entries.end(), [h](const Entry &e) {
            return e.hint == h;
        });
    };
    const auto hasRole = [&](Role r) {
        return std::any_of(entries.begin(), entries.end(), [r](const Entry &e) {
            return e.role == r;
        });
    };
    const bool selection = has(Hint::Selection);
    std::vector<Reserved> out;
    if (!hasRole(Role::Paste) && (selection || has(Hint::Copy) || has(Hint::New))) {
        out.push_back({Role::Paste, 2});
    }
    if (!hasRole(Role::Copy) && (selection || (has(Hint::Paste) && !has(Hint::New)))) {
        out.push_back({Role::Copy, 6});
    }
    if (!hasRole(Role::Destructive) && selection) {
        out.push_back({Role::Destructive, 4});
    }
    return out;
}

/// Gives every chosen entry a slot, keeping the ones it has where they are
/// free, and returns More's. Nothing goes to a reserved direction.
int assignSlots(std::vector<Chosen> &chosen, const std::vector<Reserved> &reserved, const CommonFirstOptions &o)
{
    std::array<bool, ringSlots> taken{};
    for (const Reserved &r : reserved) {
        taken[std::size_t(r.slot)] = true;
    }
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
        std::stable_partition(last.begin(), last.end(), [](const Chosen *c) {
            return !c->entry.quit; // Quit is the farthest of them
        });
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
                if (o.tray) {
                    // Of the ones new here, Quit has the bottom.
                    std::stable_partition(verbs.begin(), verbs.end(), [](const Chosen *c) {
                        return c->slot != noSlot || c->entry.quit;
                    });
                }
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

VerbMatch commonVerb(const SourceItem &item, Role role, bool quit)
{
    if (quit) {
        return {quitVerb, 3}; // in any wording (quitentry.h)
    }
    // An app, a submenu or a switch is not a verb, whatever its name.
    if (!item.app.empty() || !item.children.empty() || item.submenu || item.toggle != Toggle::None) {
        return {};
    }
    const std::string name = plainName(item);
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
        const VerbMatch match = s ? commonVerb(*s, e.role, e.quit) : VerbMatch{};
        if (match.verb >= 0 && match.strength > strength[std::size_t(match.verb)]) {
            owner[std::size_t(match.verb)] = int(i);
            strength[std::size_t(match.verb)] = match.strength;
        }
        const bool group = !s || !s->children.empty() || s->submenu;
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
        // Copy's icon is also on Copy link and the like: not enough for a hint.
        const bool sure = match.strength > 1;
        e.hint = !s || !s->app.empty()                                                       ? Hint::None
            : (sure && (match.verb == cutVerb || match.verb == renameVerb)) || isSelectAll(*s) ? Hint::Selection
            : sure && match.verb == copyVerb                                                   ? Hint::Copy
            : sure && match.verb == pasteVerb                                                  ? Hint::Paste
            : makesNew(*s)                                                                     ? Hint::New
                                                                                               : Hint::None;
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

    const auto isReserved = [](const PlacedSlice &p) {
        return p.id.rfind(reservedPrefix, 0) == 0;
    };
    const auto isChosen = [&](const std::vector<Chosen> &in, const std::string &id) {
        return std::any_of(in.begin(), in.end(), [&](const Chosen &c) {
            return c.entry.slice.id == id;
        });
    };

    // The places this menu has from before: the remembered layout most of
    // whose slices it has.
    std::vector<Chosen> chosen;
    std::vector<Reserved> reserved;
    std::optional<std::size_t> layout;
    if (layouts) {
        std::size_t most = 0;
        for (std::size_t l = 0; l < layouts->size(); ++l) {
            const PlacedLayout &p = (*layouts)[l];
            const auto there = std::size_t(std::count_if(p.begin(), p.end(), [&](const PlacedSlice &s) {
                return isThere(s.id);
            }));
            const auto all = p.size() - std::size_t(std::count_if(p.begin(), p.end(), isReserved));
            if (mostThere(there, all) && there > most) {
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
        c.entry.quit = icon == "tt-quit";
        c.slot = slot;
        c.order = 2 * int(entries.size());
        return c;
    };
    if (layout) {
        for (const PlacedSlice &p : (*layouts)[*layout]) {
            if (isReserved(p)) {
                reserved.push_back({Role(p.role), p.slot});
                continue;
            }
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
            // Known for a verb only now (a Quit in another wording): it
            // goes to its direction.
            Chosen &c = chosen.back();
            if (c.entry.role != Role(p.role) && isAnchored(c.entry, o)) {
                c.slot = noSlot;
                std::erase_if(reserved, [&](const Reserved &r) {
                    return r.role == c.entry.role;
                });
            }
        }
    } else {
        // Grown from a ring of at most eight: its slices keep their places,
        // but for the one where More goes, and the one in the direction of a
        // verb that comes with this opening. Those two go into More.
        const std::size_t n = before.slots.size();
        const auto inBefore = [&](const std::string &id) {
            return std::any_of(before.slots.begin(), before.slots.end(), [&](const Entry &e) {
                return e.slice.id == id;
            });
        };
        const auto hadRole = [&](Role role) {
            return std::any_of(before.slots.begin(), before.slots.end(), [&](const Entry &e) {
                return e.role == role;
            });
        };
        const auto there = std::size_t(std::count_if(before.slots.begin(), before.slots.end(), [&](const Entry &e) {
            return indexOf(e.slice.id) >= 0;
        }));
        if (mostThere(there, n)) {
            std::set<std::size_t> given;
            std::vector<int> verbsNow; // the entries that take a direction
            std::set<Role> taking;
            for (std::size_t i = 0; i < entries.size(); ++i) {
                const Entry &e = entries[i];
                if (inBefore(e.slice.id) || !isAnchored(e, o)) {
                    continue;
                }
                if (o.shape == Shape::Fan && e.role == Role::Destructive) {
                    verbsNow.push_back(int(i));
                } else if (!hadRole(e.role) && taking.insert(e.role).second) {
                    verbsNow.push_back(int(i));
                    if (n == ringSlots || o.shape == Shape::Fan) {
                        given.insert(o.shape == Shape::Fan ? 0 : std::size_t(std::lround(*directionOf(e.role) / 45.0)));
                    }
                }
            }
            if (o.anchor && o.shape == Shape::Fan) {
                // Room for More and the new destructive ones before the old.
                for (std::size_t s = n; s-- > 0 && n - given.size() + verbsNow.size() + 1 > ringSlots;) {
                    if (before.slots[s].role != Role::Destructive) {
                        given.insert(s);
                    }
                }
            } else if (n == ringSlots) {
                given.insert(std::size_t(moreSlotInRing));
            }
            for (std::size_t s = 0; s < n; ++s) {
                if (given.count(s)) {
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
            for (const int i : verbsNow) {
                if (chosen.size() < maxEntries) {
                    chosen.push_back(chooseEntry(i, noSlot));
                }
            }
            for (const Reserved &r : reservedFor(entries, o)) {
                if (chosen.size() + reserved.size() < maxEntries) { // only where there is room
                    reserved.push_back(r);
                }
            }
        } else {
            reserved = reservedFor(entries, o);
        }
    }
    const std::size_t room = maxEntries - reserved.size();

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
            if (open + used.size() >= room) {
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

    struct Candidate {
        int rank;
        int order;
        int index; ///< Of the entry, or -1.
        const Section *section;
    };
    std::vector<Candidate> candidates;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        if (!isChosen(chosen, entries[i].slice.id) && !isCovered(used, entries[i])) {
            candidates.push_back({entries[i].rank, 2 * int(i) + 1, int(i), nullptr});
        }
    }
    for (const Section *s : used) {
        if (!isChosen(chosen, s->id)) {
            candidates.push_back({Rank::Group, 2 * int(s->members.front()), -1, s});
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const Candidate &a, const Candidate &b) {
        return a.rank != b.rank ? a.rank < b.rank : a.order < b.order;
    });
    // What has a place keeps it: only a free one is filled. A verb whose
    // direction is kept for it takes that; one that comes too late for a place
    // is in More only.
    for (const Candidate &c : candidates) {
        Chosen added = c.section ? chooseSection(*c.section, noSlot) : chooseEntry(c.index, noSlot);
        const auto kept = std::find_if(reserved.begin(), reserved.end(), [&](const Reserved &r) {
            return r.role == added.entry.role;
        });
        if (kept != reserved.end()) {
            reserved.erase(kept);
        } else if (chosen.size() + reserved.size() >= maxEntries) {
            continue;
        } else if (layout && o.shape == Shape::Fan && isAnchored(added.entry, o) && added.entry.role == Role::Destructive) {
            // At the far end it would push More, and what is there, inward.
            const auto ends = int(std::count_if(chosen.begin(), chosen.end(), [](const Chosen &x) {
                return x.entry.role == Role::Destructive;
            }));
            const int more = int(ringSlots) - 2 - ends;
            if (std::any_of(chosen.begin(), chosen.end(), [more](const Chosen &x) {
                    return x.entry.role != Role::Destructive && x.slot >= more;
                })) {
                continue;
            }
        }
        chosen.push_back(std::move(added));
    }
    std::stable_sort(chosen.begin(), chosen.end(), [](const Chosen &a, const Chosen &b) {
        return a.order < b.order;
    });
    const int more = assignSlots(chosen, reserved, o);

    if (layouts) {
        PlacedLayout placed;
        for (const Chosen &c : chosen) {
            const Slice &s = c.entry.slice;
            placed.push_back({s.id, s.label, s.icon, int(c.entry.role), int(c.entry.priority), c.slot, c.entry.rank});
        }
        for (const Reserved &r : reserved) {
            placed.push_back({reservedPrefix + std::to_string(r.slot), {}, {}, int(r.role), int(Priority::Normal), r.slot, Rank::Plain});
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
        if (!isChosen(chosen, entries[i].slice.id) && !isCovered(used, entries[i])) {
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
