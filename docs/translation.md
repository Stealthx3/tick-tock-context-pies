# Translating menus into pies

How tick-tock-context-pies turns a menu an app already publishes into a pie (artbook rules 2.20 to 2.31; case study p. 43). Code: `src/core/contextmenu.h` and `src/core/slotmemory.h` (C++ standard library only). The output is a menu document in tick-tock-pie-engine's format (`docs/menu-model.md` there, version 2).

## The pipeline

1. **A reader** fills a `SourceMenu` from its source: DBusMenu (tray apps, global menus, and the Qt platform theme bridge), KFileItemActions, a Plasma applet's contextual actions. Readers remove the mnemonic marker (`stripMnemonic`: `&` for Qt and KDE, `_` for DBusMenu and GTK).
2. **`translate()`** builds the pie. The root is the hub: the target's name and a line of metadata (rule 2.19).
3. **`toMenuDocument()`** writes it for the engine.

## Ids (rules 2.30, 2.31)

An id must stay the same every time the same menu opens, including after the app restarts. Ids therefore never come from a source's own numbering: DBusMenu item ids change from run to run.

- **Key:** the item's name when the source gives one: a QAction's `objectName`, a KXMLGUI action name, a service menu's action. Otherwise its label without the mnemonic. A repeated key gets `#2`, `#3` and so on, in menu order.
- **Id:** `action:` + slug(key). The slug keeps lower-case ASCII letters and digits, turns other ASCII into single dashes and passes UTF-8 through. If two keys slug to the same id, the later one gets `-2`.
- A radio group is `choice:` + slug of its section's name, or of its first option's key when it has no section.
- **The same scheme as the Table's widget actions** (tick-tock-table#15, `ownActionKeys`), so a widget action "Ping" is `action:ping` in both.
- Every leaf's action carries `args.action` = the key, and `args.ref` = the source's own handle for this opening (for example the DBusMenu item id, used to send the click back). The rest of `args` comes from the reader (`SourceMenu::actionArgs`).

## What becomes what

| Source | Pie | Rule |
|---|---|---|
| Action | A slice; the source's icon, else the shell's icon for a standard verb (`edit-copy`, `edit-paste`, `edit-cut`, `edit-delete`, `application-exit`). A verb the artbook draws, named by a generic freedesktop icon or a known action name, wears the artbook's glyph instead (`artbookIcon()`: Move to… for `edit-move` and KIO's Move To, Copy for `edit-copy`, Rename, Move to trash and Delete, New window, Open with…, Save link as… for `download`, Archive, Extract, Wallpaper, More, and Close's X for the drop menu's Cancel); a verb it does not draw (Link Here, Copy To, Cut, Paste) keeps the source's. An entry that starts an app (the reader found the app: `SourceItem::app`) shows that app's own `Icon=` and carries its desktop file id as `appId`, so the look draws the theme's icon for the app (an app that borrows `printer`, or shares its icon with another app) | 2.33 |
| Submenu | A slice with its items; an empty one stays dimmed | 2.23 |
| Disabled item | Dimmed in its slot | 2.28 |
| Hidden item (`visible` false) | Dimmed in its slot. INTERPRETATION: the app has the item for this kind of target but not now | 2.28, 2.30 |
| Check item | A flip slice (`control: flip`, `checked`) | 2.26 |
| Radio options in a row, with no separator between | One slice. Its label is the section's name (PLACEHOLDER: an unnamed group shows the current choice); its description is the current choice; the options open from it as flip slices, the current one checked. INTERPRETATION: DBusMenu and QMenu do not name a group | 2.27 |
| Radio options, in the classic list | Each option a row of its own, in the app's order: `radio` with `checked` on the current choice (a radio dot, rule 2.42); a lone radio option too. The group's separator or section goes on its first option | 2.42 |
| A lone radio option | A flip slice | 2.26 |
| Destructive leaf (delete, move to trash, Quit) | `control: pull`: pulled past the rim through tick-tock-controls' `ControlHost`, never run by a click. In a reel: a submenu with that one slice ("More than eight") | 2.14, 2.29 |
| Separator, named section | In the classic list (`appOrder`): written as the menu format's `separator` and `section` on the item after it (tick-tock-pie-engine#130), a row of ticks with the name (rule 2.42). In a pie: not written, since its slices leave the app's order (rule 2.25's rim ticks are not drawn) | 2.25, 2.42 |

**Roles** come from the source where it has them, and otherwise from `guessRole()`. It checks, in order: a KStandardAction name (`edit_copy`, `edit_paste`, `edit_cut`, `file_quit`, `deletefile`, `movetotrash`), then the icon (`edit-copy`, `edit-paste`, `edit-cut`, `edit-delete`, `trash-empty`, `application-exit`), then the English label (Copy, Paste, Cut, Delete, Move to Trash, Quit, Exit). The label check is a fallback only: translated apps rely on names and icons.

## Where slices go (rules 2.22, 2.29, 2.31, 2.37)

A level of **more than eight** entries is a pie of its most common ones with More, or, for a pure list, a reel: "More than eight" below. This section is about the rest, levels of at most eight.

**Rings** (full pies and hollow rings). There are n slots, evenly spaced clockwise from 12 o'clock:

1. The anchored verbs take the free slot nearest their direction, in this order: the default action at 12 o'clock, destructive at 6, Copy at 9, Paste at 3. On a tie between two slots, the earlier slot clockwise wins.
2. The remaining items fill the free slots clockwise from the top. Items the app marks as important (`Priority::High`) go first, then the app's order.

**Fans** (a tray app's fan from its icon, rule 2.37). The default action comes first and destructive items sit at the far end (rule 2.29). In between come important items, then the app's order. INTERPRETATION: Copy and Paste are not anchored in a fan, since a fan has no left and right of a hub.

**The menu-bar pie** (rule 2.36, `menuBarPie()`): the first level is one slice per menu in the app's order, with no anchors. Each menu opens as a node, and its verbs are anchored as anywhere else.

## More than eight (rules 2.21 and 2.24)

The maintainer, 2026-12-18 (`docs/decisions.md` 26): the first level shows the most common actions, their subcategories, and a More slice with the A to Z reel of all entries. Code: `src/core/commonfirst.h`. It applies to every level the engine draws as a pie, the first one and submenus; below them the rest opens as a list of everything (rule 2.23). The classic list keeps the app's own menu.

**A menu or a list.** A pure list, where no entry is more common than another, stays a reel: recent documents, Open with, fonts, a long radio group, a table's columns, a Back button's history. The translator counts the entries that read as actions: a standard verb, a submenu or radio group, an entry the app marks as its default or as important, and one with an action name of its own, a shortcut or an ellipsis. An entry that starts an app, a check box and a name several entries share do not count.

- The **first level** is a menu as soon as one entry reads as an action.
- A **submenu** is a menu when at least a third of its entries do, so "Open…" and "Clear List" under ten recent documents leave it a list.

**Which seven.** By what an entry is, never by how often it is used (rule 2.30), whether it is enabled now, or its place in this opening's menu:

1. the default action;
2. the standard verbs, in this order: open, copy, paste, cut, rename, delete or move to trash, undo, redo, save, find, properties, settings, quit. A verb is known by its action name, else its English label, else its icon, so it works in any language. Each verb counts once: of Copy, Copy link and Copy image, all with Copy's icon, one is the verb;
3. entries the app marks as important (`Priority::High`);
4. submenus, radio groups and named sections, in the app's order. A named section of two or more entries that are none of the above becomes one slice with those entries behind it (`section:<slug>`), but only while the pie stays full;
5. the rest in the app's order, then entries it marks as minor, then those it hides now.

**Where they go.** As in a ring of eight: the anchored verbs at their directions, the rest clockwise from the top, important ones first, then the app's order.

- **More** (`more:all`) is at 10:30, as in the built-in pies. In a fan it is the last slice before the destructive ones, which keep the far end (rule 2.29), or the end when there are none. A full ring that a screen edge turns into a fan keeps its order, so More is the fan's last slice, as the built-in pies' is.
- A menu bar's first level has its first seven menus in the app's order, with no anchors (rule 2.36).

**More's reel** holds every entry of the level, the ones on the pie too. The host keeps a switch that is on both in step, and the search in a pie lists each action once.

**Destructive entries in a reel** (rule 2.14). A reel cannot pull, and choosing a pull slice there did nothing at all, so Delete or Quit in a long menu could not be reached. Choosing one now opens a pie with that one slice, which is pulled past the rim. A click never runs it. This holds in the reel of a pure list too.

## Slot memory (rule 2.30)

Rule 2.30: "Positions come from every item a menu can show for that kind of target, kept per app and target type by stable ids." `SlotMemory` keeps, for every app, kind of target and submenu path, every slice that level has shown, in the order first seen. Each entry holds its id, label, icon, role and priority.

- On each opening the ring is laid out from all of them. A slice missing this time stays in its slot, dimmed, with its remembered label and icon, and without an action.
- A new slice joins at the end of the order. The ring is laid out again once, and holds from then on. The layout is a pure function of the remembered list, so the same list always gives the same pie.
- Slices are never reordered by use.
- Once the remembered list passes eight, the level is a reel or a pie with More. A reel is A to Z, so missing items are left out rather than dimmed. A pie with More keeps places of its own:
  - **What is remembered** is its slices and their slots (`SlotMemory::layouts()`), for a ring and for a fan apart.
  - **Growing from eight to nine**, every slice stays where it is except one: the slice at 10:30 (in a fan, the last one before the destructive ones) gives its place to More. From fewer than eight the angles change; each slice takes the slot nearest its old direction, once.
  - **Coming and going:** a slice missing this time stays, dimmed, and what is in More stays there. One exception, once: a common action (1 to 3 above) that the menu never had before, such as Copy with the first selection, takes its direction, and the least common slice goes into More.
  - **Back to eight or fewer** entries, the places still hold. One entry without a place takes 10:30, and there is no More. With two or more, More stays. With none, 10:30 is empty (the menu format's `gap`). INTERPRETATION.
  - **Several menus under one key:** all context menus of a Qt app share one (`qmenu`). A remembered pie is used for a menu that has at least half of its slices; another long menu gets its own, up to eight per key, the oldest use dropped first. A short menu that fits none is a ring of its own entries, as before.
  - A level **remembered as a reel** from before this rule has no places yet: it is laid out once, in the order first seen.
- Labels and icons are refreshed from the current menu each time.
- **Forgetting** (maintainer decision on audit F-09, 2026-12-08): never by default, so a slice stays dimmed in its slot for good. `ticktockrc` `[ContextMenus]` `ForgetSlices=afterOpenings` forgets a slice missing `ForgetAfterOpenings` (default 20) openings in a row; `ForgetSlices=afterDays` forgets one not shown for `ForgetAfterDays` (default 30) days. Its slot is freed and the level is laid out again.

**File format** (`SlotMemory::save()`, version 1): UTF-8 text. The first line is `ticktock-context-pie-slots 1`. Each level is a line `[<app>|<target kind>|<path>]`, followed by one line per slice: `id`, `label`, `icon`, `role`, `priority`, `missed` (openings in a row it was missing) and `lastSeenDay` (days since 1970-01-01, UTC, 0 when not known), separated by tabs. Files written before the last two (five fields) still read. A pie with More is a level `[<app>|<target kind>|<path>|ring|<n>]` (or `fan`), whose last two fields are the slot and the rank; an older version reads it as a level it never asks for, and keeps it. In each field `\`, tab, newline and carriage return are escaped as `\\`, `\t`, `\n` and `\r`. The path is empty for the first level, and `/action:file` and so on below it. The host chooses where the file lives (PLACEHOLDER until the settings storage is decided, plan section 10).

Open points this adds are in `docs/status.md`.
