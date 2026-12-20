# `e2e.newwindow` no longer fails on a busy machine (2026-12-20, branch `fix/newwin-check`)

On the shell's main, at pins round 39, `e2e.newwindow` failed once on Ubuntu 26.04: `new-window-activated` got nothing. Every other check passed, so the pie did what it should.

- **The cause:** the check waited for the new window to say it was active. KWin activates the window and the pie takes the keyboard back at once. When the window is busy just after its first paint, it reads both changes together and never reports being active.
- **Reproduced:** with the test window held for 1.5 s after its first paint, the same single check failed 3 times of 3, with the same 35 s run.
- **The fix, in the test only:** that KWin activated the window is read from the host's log line about losing the keyboard, which the host writes whenever it happens. The wait for the window to be inactive again went too; `keyboard-back` waits for the pie's `KeyboardReady`.
- **Runs** (Ubuntu image, Plasma 6.6, the shell's combined build at round 39): passes with the window held (3 of 3) and without (4 of 4). With the host's call to take the keyboard back removed, `keyboard-back`, `esc-closes`, `esc-dismissed`, `no-key-in-the-new-window` and `new-window-active-after` fail, so it still finds the fault it is for. Not run on the Dell, which was off, nor on Arch or Debian here.

Open points: none. Interface needs: none.
