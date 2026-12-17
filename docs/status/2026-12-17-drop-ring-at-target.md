# A drop's menu rings the drop target (2026-12-17, branch `drop-ring-at-target`)

Round 33, fault 1 from the maintainer's use of the installed build: after a drag and drop of files, the hollow ring with Move Here, Copy Here and Link Here opened around the item the files were dragged from, not where they were dropped.

- **Why:** a drop menu (KIO's `DropMenu`, which Dolphin shows) is an ordinary context menu to the Qt bridge. The bridge sent the view's selection as the ring's target (`x-ticktock-target`), and after a drag that is still the dragged items, in the view they came from.
- **The fix, in the Qt bridge:** it notes every drop in the app (a `QEvent::Drop` on a widget or on a Qt Quick window): when, and the item under the drop point, read from the accessibility tree (the deepest view under the point, an interface with a selection as Dolphin's and Qt's item views have, and its child there). The next context menu within 10 s, with no mouse press, key or context menu event in between, takes that item as its target instead of the selection:
  - dropped on an item (a folder): the hollow ring goes around that item (rule 2.32);
  - dropped on a view's empty space: no item to go around, so no ring; the pie opens whole at the pointer, which is where the drop was.
  The hub still names the dragged items (the selection), which is what the menu is about.
- **Tests:** new e2e case `drop`, with a test window (`contextpies-test-trayapp … drop`): a.txt in an icon view at the top left, the folder Target in another at the bottom right, and a drop menu shown a moment after the drop, with `exec()`, as KIO does. A real drag with fake input, about 640 px:
  - onto Target: a hollow ring, centred inside Target's item;
  - onto the empty space beside it: a whole pie at the drop point;
  - a right-click afterwards is its own menu again, ringed around a.txt;
  - with Dolphin installed: z.txt, the last of 31 files, dragged onto the folder Target, first in the view; KIO's drop menu rings Target, within 40 px of its middle, and nothing is moved.
  Against main's bridge the case fails as reported (the ring at a.txt, 275,172, for a drop at 818,491). With the fix it passes on Arch (Plasma 6.8); `qtbridge` still passes. The images have no Dolphin, so its part ran on the Dell (see the PR).

## Open points

- The host finds the caller's window by process id, the active one first. A drop into another window of the same process that is not active (Dolphin with two windows in one process) is placed in the active window's coordinates. Not seen; the drop target's window could be sent along if it is.
- A drop from another app onto a view's empty space is a whole pie at the pointer, as any menu without a target is.
- Drop menus that Plasma's QML views show (the Table's folder card) go through the bridge in plasmashell only when it runs with the bridge; the Qt Quick window case is handled the same way but not tested here.

## Interface needs

None: the bridge sends the same `x-ticktock-target` with another rectangle.
