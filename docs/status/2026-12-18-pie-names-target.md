# The list and the drop ring name the file (2026-12-18, branch `fix/pie-names-target`)

The themed list on Shift and right-click named the folder in its header ("Documents"), where the pie on the same file names the file; so did the hub of the ring after a drop, and any pie built from an app's menu over a selected item (Dolphin's Places panel).

- **The fix, in the core:** `targetName()` (`src/core/contextmenu.h`) gives the name for every menu: the selected item, "N items" for several, else the menu's title, with the window as the line below. The file pie used this already; `translate()`, which makes the list and the dynamic pie, now does too (rules 2.19, 2.42). A selected text is shown as one line of at most 40 characters, as in the text pie.
- **Tests:** `core.translation`, `namesTheTarget`.

## Open points

- The drop ring names what was dropped, not the folder it was dropped on, which is inside the ring.

## Interface needs

None.
