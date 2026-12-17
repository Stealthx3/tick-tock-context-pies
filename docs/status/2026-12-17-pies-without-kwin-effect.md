# Context pies without KWin's opening effect (2026-12-17, branch `pies-without-kwin-effect`)

Maintainer decision of 2026-12-17: KWin's "Scale" effect is off for Tick-Tock's pies, and only for them; every other window keeps it.

- **Before.** The effect, on by default, grows every ordinary window from 80 % about its middle and fades it in, over 200 ms. KWin takes a layer surface whose scope it does not know for an ordinary window, and a context pie's scope was `tick-tock-context-pie`. The pie's surface is the whole screen, so a pie near an edge or a corner slid in from the middle of the screen.
- **Now.** Every context pie's surface has the scope `utility`, a kind of window that none of KWin's opening effects animates. Before, it had that scope only in another pie's place. Every pie (context, file, window, app icon, menu bar, the classic list) opens with only its theme's own motion.
- **Tests:** `e2e.menu` ends with a pie near a corner. A test script for KWin (`tests/e2e/kwin-kinds`, enabled in every case) logs the kind of each window KWin opens, and whether the Scale effect animates it, by that effect's own rule. Every surface of the host in that case is a utility window that the effect leaves alone, swaps included.
