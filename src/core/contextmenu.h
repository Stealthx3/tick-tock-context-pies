// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Translating readable menus into the menu model (artbook rules 2.20 to 2.31;
// case study p. 43, "Translation into one menu model"). C++ standard library
// only.
//
// A reader (DBusMenu, KFileItemActions, the Qt platform theme bridge, a
// Plasma applet's contextual actions) fills a SourceMenu with what the app
// says. translate() turns it into a pie: stable ids (rule 2.30), anchored
// verbs (rule 2.31), check items as flip slices (rule 2.26), radio groups as
// one slice (rule 2.27), dimmed items kept in their slot (rule 2.28) and
// destructive items pulled past the rim (rule 2.29). toMenuDocument() writes
// it in tick-tock-pie-engine's menu format (docs/menu-model.md there,
// version 2). The rules this file applies are in docs/translation.md.

#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace ticktock::contextpies
{

/// What an item is for, as far as placement goes (rules 2.22, 2.29, 2.31).
enum class Role {
    Standard,
    Default, ///< The default action: the top slot.
    Copy, ///< Anchored on the left (9 o'clock).
    Cut, ///< A standard verb: the shell's icon, no anchor.
    Paste, ///< Anchored on the right (3 o'clock).
    Destructive, ///< The bottom slot (or a fan's far end), pulled past the rim.
};

/// How a source marks an item's importance (rule 2.22; case study p. 43:
/// QAction::HighPriority, Kirigami KeepVisible, X-KDE-Priority=TopLevel).
enum class Priority {
    Low,
    Normal,
    High,
};

enum class Toggle {
    None,
    Check, ///< A check item: a flip slice (rule 2.26).
    Radio, ///< One option of a radio group (rule 2.27).
};

/// One entry of a menu as its source reports it.
struct SourceItem {
    enum class Kind {
        Action, ///< A leaf, or a submenu when it has children.
        Separator, ///< A plain separator (rule 2.25).
        Section, ///< A separator with a name (rule 2.25): `label` is the name.
    };
    Kind kind = Kind::Action;

    /// The name the source gives the item where it has one: a QAction's
    /// objectName, a KXMLGUI action name, a service menu's desktop action.
    /// Empty: the label stands in (the Table's scheme, tick-tock-table#15).
    std::string name;
    std::string label; ///< Mnemonic marker already removed (stripMnemonic()).
    std::string icon; ///< Freedesktop icon name, or empty.
    /// The app this item starts, as its desktop file id without ".desktop",
    /// where the source says (a QAction's data holding the app's KService or
    /// its desktop file; the Qt bridge's x-ticktock-app). Set only where the
    /// slice should show that app's icon: the reader then puts the app's own
    /// Icon= in `icon`, and the look the theme's icon for the app (appId).
    std::string app;
    std::string description;
    std::string shortcut; ///< As Qt writes it ("Ctrl+Q"), or empty.
    bool enabled = true;
    /// false: the app has the item but hides it now. It stays in its slot,
    /// dimmed (rules 2.28, 2.30; INTERPRETATION, docs/translation.md).
    bool visible = true;
    Toggle toggle = Toggle::None;
    bool checked = false;
    Role role = Role::Standard; ///< Standard: guessed from name, icon and label (guessRole()).
    Priority priority = Priority::Normal;
    /// What tells the source this item was chosen, such as a DBusMenu item
    /// id. It may change between runs; ids never come from it.
    std::string ref;
    std::vector<SourceItem> children;
    /// The source says it is a submenu, also when its items never came
    /// (`children` is empty then).
    bool submenu = false;
    /// What the item said when its pie opened, where the app has changed that
    /// since (the host's asOpened(), latecontent.h). It keeps the id it had,
    /// and one that was pulled past the rim then is pulled still.
    struct Before {
        std::string label;
        std::string icon;
        bool operator==(const Before &) const = default;
    };
    std::optional<Before> before;
};

/// KDE's hamburger menu in a context menu (KHamburgerMenu: "Menu", icon
/// application-menu, no name). The app shows it only while the window has
/// neither a menu bar nor the toolbar button, and then with its submenu;
/// hidden, it is no item of this menu, in no pie and in no slot (rule 2.30:
/// what that kind of target never offers is left out).
bool hiddenWindowMenu(const SourceItem &item);

/// How the person's language says Delete, Clear and Reset, where the host
/// knows (from KDE's and GTK's own translations, erasewords.h). The English
/// words are always known.
struct EraseWords {
    std::vector<std::string> remove; ///< "Löschen".
    std::vector<std::string> erase; ///< Clear: "Alles löschen".
    std::vector<std::string> reset; ///< "Zurücksetzen".
};

/// A whole menu as read from its source.
struct SourceMenu {
    std::string title; ///< What the pie was opened on: the hub's label (rule 2.19).
    std::string description; ///< The hub's metadata line, such as the tray app's status.
    /// What the menu was opened on, when the app says: the names of the
    /// selected items (the Qt bridge reads them from the focused view's
    /// accessibility selection; DBusMenu's root property x-ticktock-selection).
    std::vector<std::string> selection;
    /// How many items are selected (x-ticktock-selection-count); `selection`
    /// may hold only the first of them. 0: selection.size().
    std::size_t selectionCount = 0;
    /// The link the menu is for, when the app says (the Qt bridge reads it
    /// from a text view under the pointer or at its cursor; DBusMenu's root
    /// property x-ticktock-link): the link pie's hub names it.
    std::string link;
    /// How the person's language says Quit, where the host knows (it takes
    /// them from KDE's, Qt's and GTK's own translations, quitwords.h): a word
    /// ("Beenden"), or a phrase with "%1" for the app's name ("%1 beenden").
    /// "Quit" and "Exit" are always known.
    std::vector<std::string> quitWords;
    /// Other names of the app, beside `title` and TranslateOptions::app, such
    /// as its program's: for telling "Exit <the app>" from "Exit <a thing>".
    std::vector<std::string> appNames;
    /// For a tray app's menu: entries that erase something are pulled
    /// (eraseentry.h).
    EraseWords eraseWords;
    std::string actionType; ///< Every leaf's action type, e.g. "dbusmenu.event".
    std::map<std::string, std::string> actionArgs; ///< Given to every leaf, with "action" (the key) and "ref" added.
    std::vector<SourceItem> items;
};

/// What the hub, or the list's header, names (rules 2.19, 2.42): the selected
/// item, "N items" for several (PLACEHOLDER wording), with the window the menu
/// is from as the line below; the menu's own title when nothing is selected.
struct TargetName {
    std::string title;
    std::string description;
};
TargetName targetName(const SourceMenu &menu);

/// One slice of the translated pie, in the shape of the menu model's items.
struct Slice {
    std::string id;
    std::string label;
    std::string icon;
    std::string description;
    std::string shortcut;
    bool enabled = true;
    std::string control; ///< Menu format 2 control type: "", "flip" or "pull" here.
    bool checked = false;
    std::string actionType;
    std::map<std::string, std::string> actionArgs;
    std::vector<Slice> items;
    std::string kind; ///< "app": the slice is an application, so the hub previews its icon (rule 1.3).
    /// The app the slice starts, its desktop file id (menu format 2 `appId`,
    /// tick-tock-pie-engine#129): looks draw the theme's icon for that app,
    /// also where its Icon= is a name other things use ("printer").
    std::string appId;

    // Menu format 2 `separator`, `section` and `radio` (tick-tock-pie-engine,
    // rule 2.42): the classic list's separator rows and radio dots. Every
    // slice keeps its separator and section; toMenuDocument() writes them
    // only for the classic list (`inAppOrder`, TranslateOptions::appOrder):
    // a pie places its slices by rule, not in the app's order, so a separator
    // there would sit between slices it never separated (rule 2.25's rim
    // ticks are not drawn yet).
    bool separatorBefore = false; ///< A separator before this slice (rules 2.25, 2.42).
    std::string section; ///< This slice starts a named section (rule 2.25).
    bool inAppOrder = false; ///< In a classic list, in the app's order: its separator and section are written.
    /// One option of a radio group as its own row (the classic list, rule
    /// 2.42): a radio dot, filled when `checked`.
    bool radio = false;
    /// Menu format 2 `gap`: an empty slot, so the others keep their
    /// directions (rule 2.30). Nothing else is written for it.
    bool gap = false;
};

/// The id of the More slice a level of more than eight gets (rule 2.21): its
/// items are all of the level's entries, the ones on the pie too.
inline constexpr const char *moreId = "more:all";

/// How the pie is shaped, which decides where anchored verbs go.
enum class Shape {
    Ring, ///< A full pie or a hollow ring: anchored by direction (rule 2.31).
    Fan, ///< A fan from an icon or the Timepiece: default first, destructive at the far end (rules 2.29, 2.37).
};

class SlotMemory;

struct TranslateOptions {
    /// Which app the menu comes from, for slot memory: a desktop file id, a
    /// tray item's id, a D-Bus name's owner app. Positions are kept per app
    /// and target kind (rule 2.30).
    std::string app;
    std::string targetKind; ///< "tray", "menubar", "file", "widget", ... (free text).
    Shape shape = Shape::Ring;
    /// false for a menu bar's first level: one slice per menu in the app's
    /// order, no anchored verbs (rule 2.36).
    bool anchorFirstLevel = true;
    /// The themed classic list (rule 2.41): the app's own menu, every level
    /// in the app's order, nothing anchored or remembered, hidden items left
    /// out (maintainer decision 2026-12-01, docs/decisions.md 16).
    bool appOrder = false;
    /// Where positions are remembered across uses; null: this opening only.
    SlotMemory *memory = nullptr;
    /// When a remembered slice that the menu no longer shows is forgotten
    /// (its slot freed). Rule 2.30 keeps every slice, so the default is
    /// never (maintainer decision on audit F-09, 2026-12-08); the settings
    /// ([ContextMenus] ForgetSlices) can turn it on.
    struct Forgetting {
        enum Mode { Never, AfterOpenings, AfterDays };
        Mode mode = Never;
        int openings = 20; ///< AfterOpenings: missing this many openings in a row.
        int days = 30; ///< AfterDays: not in the menu for this many days.
        long long today = 0; ///< Days since 1970-01-01 (UTC), from the host.
    } forgetting;
};

/// Removes a mnemonic marker: `marker` once removes it, twice is a literal
/// (Qt and KDE use '&', DBusMenu and GTK use '_').
std::string stripMnemonic(const std::string &label, char marker);

/// The stable key of each entry: its name, else its label; a repeat gets
/// "#2", "#3" and so on. Same scheme as the Table's own actions
/// (tick-tock-table's ownActionKeys).
std::vector<std::string> actionKeys(const std::vector<std::pair<std::string, std::string>> &namesAndLabels);

/// A key as an id part: lower case ASCII letters, digits and dashes; other
/// UTF-8 passes through. The Table's slug, so "action:" + slug(key) matches
/// the ids of its Widget actions.
std::string slug(const std::string &key);

/// The role a standard verb has, from a KStandardAction name ("edit_copy"),
/// a freedesktop icon ("edit-copy") or, last, an English label ("Copy").
/// translate() knows more of Quit's wordings, from the menu (quitentry.h).
Role guessRole(const SourceItem &item);

/// The shell's icon for a standard verb, used when the app gives none (rule 2.33).
std::string verbIcon(Role role, const SourceItem &item);

/// The icon a slice for an app's action shows: the artbook's glyph
/// (`tt-<key>`, tick-tock-themes docs/icons.md) where the action is a verb
/// the artbook draws and the app names it with a generic freedesktop icon or
/// a known action name, else the app's own icon. Breeze's edit-move, for
/// example, is edit-copy with its back page faded, so Move Here read as Copy
/// Here (round 33); the artbook's Move to… glyph is a folder with an arrow.
/// The drop menu's Cancel wears Close's X (`tt-close`, as the artbook's
/// Close and Dismiss; the maintainer, 2026-12-17). Verbs the artbook does not
/// draw (Link Here, Copy To, Cut, Paste) keep the app's icon.
std::string artbookIcon(const SourceItem &item);

/// The pie for a source menu. The root is the hub (rule 2.19).
Slice translate(const SourceMenu &menu, const TranslateOptions &options);

/// The menu as a menu document (org.ticktock.menu, version 2), UTF-8 JSON.
std::string toMenuDocument(const Slice &root);

/// The clock position of each of n slices, as degrees clockwise from the top.
double slotAngle(std::size_t index, std::size_t count);

/// A category's items (maintainer decision 2026-11-30, docs/decisions.md 3):
/// its default action `first` in the slot nearest `direction` (the category
/// slice's own direction), so after the click or release that opens the
/// category, aiming straight on reaches it; the others in order clockwise in
/// the rest. Past eight, or with one
/// item, the order is left as it is.
std::vector<Slice> defaultToward(Slice first, std::vector<Slice> rest, double direction);

} // namespace ticktock::contextpies
