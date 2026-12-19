# The Shift list offers the Trash (2026-12-18, branch `feat/shift-list-trash`)

Change 8 of the file pie proposal, approved by the maintainer.

- **Before:** Shift with a right-click opened Dolphin's menu as a list with Delete, for good, and without Move to Trash: Dolphin swaps the two while Shift is down.
- **Now** the list shows the menu as Dolphin shows it without Shift. The Qt bridge tells the menu that Shift was let go before it reads it, with the key event Dolphin's menu itself acts on. Delete shows beside the Trash where KDE's own setting asks for it.
- It holds for any app that changes its menu with Shift: the list is the menu without it.
- **Test:** e2e `bridgesession`, with Dolphin.

## Open points

None.

## Interface needs

None.
