# No dead "Menu" entry in Dolphin's pies (2026-12-18, branch `fix/hidden-menu`)

Two small faults in what Dolphin 26.08's menus bring.

- **A dimmed "Menu"** was the only thing in the file pie's More, and an entry of the pie on empty space, every time. It is KDE's hamburger menu (KHamburgerMenu), which an app puts in its context menus and shows there only while the window has neither a menu bar nor the toolbar button. A hidden item otherwise keeps its slot, dimmed (`docs/translation.md`); this one is now left out (`hiddenWindowMenu()`), and a slot an older version remembered for it is freed. Shown, it stays.
- **Move to Trash** wore Breeze's bin, not the artbook's, and was not known as the file pie's own Trash: Dolphin names its icon `trash-empty` now, not `user-trash`.
- **Tests:** `core.filepie` and `core.translation`.

## Open points

None. More is now empty, and so dimmed, for a file with no service menus of its own.

## Interface needs

None.
