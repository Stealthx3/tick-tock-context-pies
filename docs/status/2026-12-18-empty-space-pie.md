# Empty space gets eight fixed places (2026-12-18, branch `feat/empty-space-pie`)

Change 3 of the file pie proposal, option B, approved by the maintainer: Dolphin's menu on a folder's empty space is a pie with fixed places instead of an A to Z reel.

- **The places** (`src/core/viewpie.h`), clockwise from the top: New, Open, Paste, Mark, Sort by, Properties, View, More. Paste is dimmed in its place with nothing to paste, so nothing moves after a Copy. Mark, Properties and More are where the file pie has them.
- **What is in them** is the app's own, under the app's own words, sorted by action name (the same in every language) and then as in the file pie. A category with one thing in it is that thing, so Properties and Paste run on one click and New opens on Folder, straight on.
- **More** holds every entry the menu shows, A to Z.
- **Known by** Dolphin's Sort By and Change View Mode, which no menu on a file has (`isFolderViewMenu()`). Any other background menu stays with the general rule.
- **In System Settings:** the descriptor `folder-view`; its places can be rearranged as the other category pies'. Its size is the folder pie's.
- `becomeOnly()` moved from the file pie to `categoryparts.h`.
- **Tests:** `core.viewpie`; e2e `bridgesession` opens it in the real Dolphin.

## Open points

- The desktop's own empty space is the Table pie, not this one.

## Interface needs

None: Sort by and View have their glyphs, `tt-sort` and `tt-view` (the maintainer's pick, "B for both"; tick-tock-themes#188, `feat/sort-view-icons` here).
