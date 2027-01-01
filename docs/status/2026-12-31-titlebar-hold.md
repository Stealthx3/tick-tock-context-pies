# A finger's hold on a title bar opens the window pie, and chooses in one stroke (2026-12-31, branch `fix/titlebar-hold`)

From the touch audit for release 2. Both faults reproduced in a nested KWin 6.8.4 before the fix, and so was the audit's open question about Esc.

- **The matrix was never loaded in an installed session.** The host opened only the file `TICKTOCK_INPUT_MATRIX` names, which no session sets, so no row had a hold. It now falls back to the installed `tick-tock/input/desktop-release1.json`, as tick-tock-input's `defaultMatrixPath()` does. That function is private to tick-tock-input's QML module, so the lookup is repeated here.
- **Hold, slide and lift chose nothing** (rule 2.17, gesture vocabulary rule 3). A touch belongs to where it went down, so the pie never saw the finger, and KWin moved the window with it under the pie. The KWin plugin now takes the touch at the hold, ends KWin's move, and passes the finger on; the host gives it to the pie as it does a right-press's stroke. The timing moved from the host to the plugin (`src/kwinplugin/touchhold.h`, no KWin in it, tested alone), since only there do the events carry their times.
- **Esc did not close a pie opened by a finger: a real fault, fixed by the same change.** KWin gives no window the keyboard while it moves one, and it had begun to move the held window just before the pie appeared. The pie never got the keyboard, also after the lift.

Found on the way, and fixed with it, since holds are now live for the first time:

- A held title bar button opened the pie too. It stays a button now, and the second press of a double tap stays KWin's.
- A finger resting 10 to 12 px off its start counted for KWin as a drag and for the host as a hold.
- The pie opened with the slice nearest the idle mouse aimed. As from the Menu key, the mouse aims nothing until it moves.

**What changes per input, now that the installed matrix applies:**

| Input | Opens the window pie | Change |
|---|---|---|
| Mouse, touchpad | right button | none: the row has `summon-context` |
| Pen | barrel button | none |
| Keyboard | Alt+F3 | none |
| Touch screen | press and hold, 500 ms within 12 px | new. An app that asks KWin for its window menu by touch still opens it |
| Controller, unknown | whatever asks as such | none. The matrix has no row for them; the rule as written would have stopped a controller, so an input without a row now opens the pie |

- **Tests:** `kwinplugin.touchhold` (the logic by event times) and the e2e case `titlebartouch`, which has no `TICKTOCK_INPUT_MATRIX` and the matrix only in an installed data folder. `fakeinput.c` gained `touch-cancel`.
- **Runs:** see the pull request.

Open points:
- 500 ms and 12 px are still the matrix's guess. Nothing here ran on a real touch screen.
- After a touch is lost before the hold time, KWin ignores the next touch on a title bar (its own press waits for the lost finger's lift). That is KWin's, with or without the plugin.
- The scripting route (`src/kwinscript`, once KWin has `windowMenuRequested`) has no hold: the signal does not report touches, and the plugin stands down there.

Interface needs: none. The `TitleBar…` calls changed (`docs/window-pie.md`); the plugin and the host come from this repository. A session that still runs the old plugin with the new host opens no pie by touch until the next login, as before.
