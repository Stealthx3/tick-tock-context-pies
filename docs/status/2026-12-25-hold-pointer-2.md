# The held pointer, part 2: pies open at the pointer, clicks wait for the pie (2026-12-25, branch `test/hold-pointer-files-realapps`)

#158 gave every e2e session one fake pointer for its whole life (`2026-12-25-hold-pointer.md`). In tick-tock-shell#158's run 51817796108, two more context-pies checks failed with it:

- **Arch, `realapps`, `gtk-context-hub-names-the-window`** (read `New window ·`). `ShowContextAt(…, mouse)` at the GTK window's middle, with the pointer still on System Settings' search field, where the walk before had left it. The window pie opened with the slice in that direction aimed, and its hub named that slice. This is the same thing #158 fixed in `context`'s no-bridge check. It failed in every run here with `main`'s script (2 of 2: Arch and Ubuntu 26.10 images with GTK 3 for Python).
- **Ubuntu 26.04, `files`, `modal-pie-takes-a-click`** (the pie stayed at its top level). The resting pointer is not the cause here. The click before ("Open With…", the default in the Open ring's hub) leaves it at (640, 400), the new pie's hub, so nothing is aimed (the hub read `note.txt · Plain text document` in each run here). This exact check did not fail here in 84 tries (72 in a loop of just this sequence, at 1 and 2 CPUs too). The same kind of failure did show up twice in the other `files` checks, under load with 1 or 2 CPUs: a click that the host never received. The input debug log of one of them (`crash-restart-runs-an-action`) shows why. The first click on the new host's first pie was sent a few hundred milliseconds before KWin showed the pie's surface; the pointer's next report came only with the surface, already over the slice, and the second click opened the category the first should have. A Show* call answers once the pie is open, which comes before its surface is up. Before #158, each fake-input call first added a pointer to the seat, and that delay hid this. With the held pointer, a click goes out right away.

## Change (test only)

- `ask()` puts the held pointer at the point a Show* call asks for, as the click or right-click that opens that pie would. For `ShowFileActionsAround` that is the icon's middle. It does not move the pointer for the keyboard (`ShowContextAt`'s `keyboard`), for a point below 0 (the pointer's own place), or while `$pointer_stays` is set. `context`'s "the pointer is elsewhere" check sets that. This covers realapps' GTK check and every other Show* call: tray, menu (the game pie's hub), files, app (its hub), screens, menubar, context. #158's two moves (the menu swap, context's no-bridge pie) are now part of it.
- `click`, `pick` and `aimed_hub`, and context's four clicks on a hub, first wait for the open pie's surface (`KeyboardReady`, at most 3 s), as a person clicks a pie they can see. Here no wait took longer than 0.2 s.
- `files`: the modal check now also checks that Esc ended the search (`modal-esc-ends-the-search`), so a lost Esc can be told apart from a lost click. `modal-pie-takes-a-click` accepts the machine's own plugins after Organize's entries, as `default-in-its-direction` does. With Dolphin installed, Organize also lists Dolphin's Move to New Folder….
- The other checks were reviewed for the same assumption, that a pie opens with nothing aimed. The pies that apps open (qtbridge, quickbridge, longmenu, titlebar, bridgesession, newwindow, drop) open at a real right-click, which already puts the pointer there. Pies opened from the keyboard rest by design (`openedByKey`).

## Runs

Whole shell at shell#158's round-45 pins, with this branch as context-pies, all 19 context-pies e2e cases per run:

- **Ubuntu 26.04** (`tt-trayrules:u2604` image, `-DTICKTOCK_THEMES_GTK=OFF`): 5 of 5 pass, one of them with 2 CPUs. That image has no real apps, so `realapps` checks nothing there.
- **Ubuntu 26.10** (`ticktock-hsorder:ubuntu-26.10-full`, which has GTK 3 for Python): 5 of 5 pass, one with 2 CPUs.
- **Arch** (the local `ticktock-dev:arch-plasma` image plus GTK 3 for Python; it has System Settings, as CI's Arch job does): 5 of 5 pass, one with 2 CPUs.
- `realapps` with Dolphin, Kate, KCharSelect, System Settings, KCalc and the GTK window, in a derived image of each of the three: 6 of 6 pass (two per image, one with 2 CPUs), 23 checks each.
- `files` alone, 8 at once with 1 or 2 CPUs each: 8 of 8 pass. With `main`'s script, 2 of about 12 loaded runs had lost a click.

The suite runs ran up to six at a time, beside other e2e containers.

Open points:
- In realapps' info lines, which nothing checks, the hub named a slice right after a real right-click on KCharSelect's search field (near the top of the screen) and on System Settings' sidebar field. Likely the pie moved to fit on the screen and the pointer then rested over a slice. That is the product question the maintainer already answered for the file pie ("don't aim at once"). It is not changed here.

Interface needs: none.
