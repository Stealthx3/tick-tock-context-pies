# The file pie names and rings the file you clicked (2026-12-18, branch `fix/ring-wrong-file`)

Found while going through the file pie in Dolphin. A right-click on a file could open a pie with another file's name in its hub and the hollow ring around that other file. What the pie then did, it did to the file clicked: only the name and the place were wrong.

- **How often:** in Dolphin 26.08, with a right-click on one unselected file after another, 9 of 25 pies. With several files selected, every ring was around the last of them, wherever the click was.
- **The cause, one file:** Dolphin's item view keeps a list of its accessible items and adds an item it is asked for with `QList::insert()` where it means to replace an empty place (`KItemListViewAccessible::accessibleDelegate()`, in 24.12 to 26.08 and on its main branch). Every item after it moves on by one, so the view answers with another file from then on. The bridge reads the selection there.
- **The cause, several files:** the view's `selectedItem(i)` knows only the last selected item, and the bridge took the first answer.
- **The fix, in the Qt bridge** (`src/qtbridge/viewselection.h`): before any other question it asks Dolphin's view for every item once, first to last, which keeps the list in order (folders up to 5000 items). It then reads the selected items itself: the menu's item is the selected one under the pointer, from the keyboard the current one. An item that does not say it is selected is not believed. If the right one cannot be found, the hub shows the window's title and the pie opens whole at the pointer, rather than naming another file.
- A menu asked for with the pointer is about what is under it (the context menu event's widget and point, which is not always where the pointer is: the home pie's Context slice names a point): a right-click on the location bar no longer rings an item selected in the panel that has the keyboard.
- The same order is kept for the drop target and for the Menu key's place.
- **Tests:** `host.viewselection` gives the bridge a view with both of Dolphin's slips. With the old reading it fails. With real Dolphin on the Dell: 0 of 55 wrong after, and with three files selected the ring is around the one clicked, each of the three. `e2e.dialog`, `context`, `qtbridge`, `drop` and `bridgesession` pass on the Dell.

## Open points

- The slip belongs in a KDE merge request (one line each for `accessibleDelegate()` and `selectedItem()`); a screen reader gets the wrong files too. Not filed: for the maintainer.
- In a folder of more than 5000 items the hub may show the folder's name and the pie open whole.

## Interface needs

None.
