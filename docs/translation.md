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
| Hidden item (`visible` false) | Dimmed in its slot. INTERPRETATION: the app has the item for this kind of target but not now. Except KDE's hamburger menu ("Menu"), hidden while the window shows its button: left out (`hiddenWindowMenu()`) | 2.28, 2.30 |
| Check item | A flip slice (`control: flip`, `checked`) | 2.26 |
| Radio options in a row, with no separator between | One slice. Its label is the section's name (PLACEHOLDER: an unnamed group shows the current choice); its description is the current choice; the options open from it as flip slices, the current one checked. INTERPRETATION: DBusMenu and QMenu do not name a group | 2.27 |
| Radio options, in the classic list | Each option a row of its own, in the app's order: `radio` with `checked` on the current choice (a radio dot, rule 2.42); a lone radio option too. The group's separator or section goes on its first option | 2.42 |
| A lone radio option | A flip slice | 2.26 |
| Destructive leaf (delete, move to trash, Quit: see "Quit" below) | `control: pull`: pulled past the rim through tick-tock-controls' `ControlHost`, never run by a click | 2.14, 2.29 |
| Separator, named section | In the classic list (`appOrder`): written as the menu format's `separator` and `section` on the item after it (tick-tock-pie-engine#130), a row of ticks with the name (rule 2.42). In a pie: not written, since its slices leave the app's order (rule 2.25's rim ticks are not drawn) | 2.25, 2.42 |

**Roles** come from the source where it has them, and otherwise from `guessRole()`. It checks, in order: a KStandardAction name (`edit_copy`, `edit_paste`, `edit_cut`, `file_quit`, `deletefile`, `movetotrash`), then the icon (`edit-copy`, `edit-paste`, `edit-cut`, `edit-delete`, `trash-empty`, `application-exit`), then the English label (Copy, Paste, Cut, Delete, Move to Trash, Quit, Exit). The label check is a fallback only: translated apps rely on names and icons. Quit has more wordings, below.

### Quit (rule 2.29)

Tray menus often write the app's Quit as "Quit <the app>", with no icon and no name. `isQuitEntry()` (`src/core/quitentry.h`) tells it. These count, whatever the case, with a trailing ellipsis or an East Asian mnemonic ("(Q)") aside:

- **By icon:** `application-exit` or `gtk-quit`, also `-symbolic`.
- **By name:** KStandardAction's `file_quit`, and `quit`, `exit`, `fileExit`, `app.quit`, `actionQuit`, `actionExit`, `quitAction`, `exitAction`.
- **By label:** "Quit" or "Exit", alone or followed by the app's name.
- **In the person's language:** KDE's and GTK's word for Quit, alone or with the app's name before or after it, and Qt's "Quit %1" phrase with the app's name in it. The host takes them from the catalogs that are installed (`src/host/quitwords.h`: `kconfigwidgets6`, `gtk30`, `qtbase`) and hands them over in `SourceMenu::quitWords`. An app that speaks another language than the person's is told by its icon or name only.
- **"Quit <Some Name>"** at the first level of a tray menu, also when the name is not one the app is known by. INTERPRETATION: many tray items have an Id and title that say nothing of the app, and leaving a thing inside an app is worded "Exit" or "Leave". The name starts with a capital, a digit or a non-ASCII letter and has at most four words, so "Quit and install the update" stays ordinary.

**The app's name** is the menu's title, `TranslateOptions::app` (a desktop file id also by its last part), or the name of the program that owns the menu's D-Bus service. The host asks the bus for that program only when a label needs it (`SourceMenu::appNames`). Case, spaces, punctuation, a trailing version and a trailing "app", "client" or "desktop" do not matter, and the first whole words of a longer name are enough ("Exit Foo" for `foo_status_icon_1`). "The application" counts too.

**Left out**, so an ordinary slice: a submenu, a check or radio item, anything about full screen or ending in "mode", and "Exit <something>" where that is not the app ("Exit Nodes" are a VPN's servers). When it is not clear the slice stays ordinary, so these are missed:

- "Exit <the app>" when the app goes by another name everywhere (a sandboxed app's D-Bus connection can belong to its proxy);
- a translated "Quit <the app>" with the same problem, or worded in another way than KDE, GTK and Qt do;
- an app whose name ends in "Mode", with no icon.

A Quit is a pull with the icon `tt-quit`. It sits at a fan's far end, after any other destructive item, and in a tray's ring it takes the bottom before another destructive item. In the classic list it keeps the app's place.

## Where slices go (rules 2.22, 2.29, 2.31, 2.37)

Rules 2.21 and 2.24 make a level of **more than eight** slices a reel. The engine lays a reel out A to Z, so the translator keeps the app's order there and anchors nothing.

**Rings** (full pies and hollow rings). There are n slots, evenly spaced clockwise from 12 o'clock:

1. The anchored verbs take the free slot nearest their direction, in this order: the default action at 12 o'clock, destructive at 6, Copy at 9, Paste at 3. On a tie between two slots, the earlier slot clockwise wins.
2. The remaining items fill the free slots clockwise from the top. Items the app marks as important (`Priority::High`) go first, then the app's order.

**Fans** (a tray app's fan from its icon, rule 2.37). The default action comes first and destructive items sit at the far end (rule 2.29). In between come important items, then the app's order. INTERPRETATION: Copy and Paste are not anchored in a fan, since a fan has no left and right of a hub.

**The menu-bar pie** (rule 2.36, `menuBarPie()`): the first level is one slice per menu in the app's order, with no anchors. Each menu opens as a node, and its verbs are anchored as anywhere else.

## Slot memory (rule 2.30)

Rule 2.30: "Positions come from every item a menu can show for that kind of target, kept per app and target type by stable ids." `SlotMemory` keeps, for every app, kind of target and submenu path, every slice that level has shown, in the order first seen. Each entry holds its id, label, icon, role and priority.

- On each opening the ring is laid out from all of them. A slice missing this time stays in its slot, dimmed, with its remembered label and icon, and without an action.
- A new slice joins at the end of the order. The ring is laid out again once, and holds from then on. The layout is a pure function of the remembered list, so the same list always gives the same pie.
- Slices are never reordered by use.
- Once the remembered list passes eight, the level is a reel. A reel is A to Z, so missing items are left out rather than dimmed.
- Labels, icons and roles are refreshed from the current menu each time, so a Quit that an earlier version remembered as an ordinary slice moves to its place at the next opening.
- **One Quit.** A remembered Quit that the menu no longer has is forgotten when the menu has another one: its wording changed (a version in it, another language), and a dimmed twin would take its place at the bottom. INTERPRETATION of rule 2.30. With no Quit in the menu, the remembered one stays, dimmed, where a Quit sits.
- **Forgetting** (maintainer decision on audit F-09, 2026-12-08): never by default, so a slice stays dimmed in its slot for good. `ticktockrc` `[ContextMenus]` `ForgetSlices=afterOpenings` forgets a slice missing `ForgetAfterOpenings` (default 20) openings in a row; `ForgetSlices=afterDays` forgets one not shown for `ForgetAfterDays` (default 30) days. Its slot is freed and the level is laid out again.

**File format** (`SlotMemory::save()`, version 1): UTF-8 text. The first line is `ticktock-context-pie-slots 1`. Each level is a line `[<app>|<target kind>|<path>]`, followed by one line per slice: `id`, `label`, `icon`, `role`, `priority`, `missed` (openings in a row it was missing) and `lastSeenDay` (days since 1970-01-01, UTC, 0 when not known), separated by tabs. Files written before the last two (five fields) still read. In each field `\`, tab, newline and carriage return are escaped as `\\`, `\t`, `\n` and `\r`. The path is empty for the first level, and `/action:file` and so on below it. The host chooses where the file lives (PLACEHOLDER until the settings storage is decided, plan section 10).

Open points this adds are in `docs/status.md`.
