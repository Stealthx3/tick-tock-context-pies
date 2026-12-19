# Long menus open as the most common actions and More (2026-12-18, branch `feat/common-actions-first`)

The maintainer's new general rule (`docs/decisions.md` 26): a menu of more than eight entries opened straight into an A to Z reel. Now its first level is a pie of at most seven entries, the most common ones, and **More**, the A to Z reel of all of them. Approved by the maintainer from pictures, 2026-12-18.

- **What changed:** `src/core/commonfirst.h` chooses and places the entries, for the first level and for submenus that are menus of actions; a pure list stays a reel. How, and what the slot memory keeps, is in `docs/translation.md`, "More than eight" and "Slot memory". Eight entries or fewer are laid out as before.
- **Found on the way:** in a reel, a destructive entry (Delete, Quit) did nothing when chosen, by click or by Enter: the engine only aims a pull slice, and a reel has no pull. It never ran on a click, but it could not be reached either. Choosing one in a reel now opens a pie with that one slice, to be pulled past the rim (rule 2.14).
- **No slice moves** (rule 2.30): found with Dolphin's menu on empty space, where Paste comes after a Copy, took the place of Sort By and sent that to another direction. Now a slice on a pie with More never moves or leaves, and a right-click menu keeps the direction of a verb its entries tell of empty until it comes (`docs/translation.md`, "Verbs that come and go"). It costs one entry for each empty direction: one in Dolphin's menu.
- **Tests:** `core.commonfirst` (the choice, the anchors, More, sections, lists against menus, slot memory) and `e2e.longmenu` (a right-click menu, a tray menu and a menu bar, More's reel, Delete from the reel, a switch on both, the classic list). New read-only test properties on the host: `CheckedIds`, `LevelForm`, `ReelNames`, `ReelMarker`.

Open points:
- **The built-in pies' More** is to hold every entry too (the maintainer, 2026-12-18). The file-pie work builds that; nothing here changes them.
- **tick-tock-timepiece** gets this rule for tray menus with the next pin. A switch is on the pie and in More: this project's host keeps both in step (`sameSwitches()`), The Timepiece does it from its `fix/tray-switch-in-more` on.
- **A tray menu of an app that runs the Qt bridge:** in a nested session, reading the menu for The Timepiece made the bridge open its own pie at the pointer first (a ring squeezed into a fan, with Quit in the middle), and The Timepiece then opened nothing. It is so without this change too; not looked into further.

Interface needs: none. The menu format's `gap` (tick-tock-pie-engine) is now used here.
