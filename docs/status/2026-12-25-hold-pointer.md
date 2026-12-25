# The e2e session keeps one fake input device (2026-12-25, branch `test/hold-pointer`)

tick-tock-table#141 and tick-tock-home-search#130 fixed two flakes with one cause: the nested KWin has no input device of its own. Each fake-input call adds a fake device (pointer, keyboard and touch) and removes it about 100 ms after its last event, so the seat gains and loses its pointer with every call. Qt then destroys and makes again its `wl_pointer` each time. It may drop an event it has not handed on yet (#141), and KWin sends the new pointer an old enter serial (#130).

- **Change (test only):** `tests/e2e/session.sh` starts one fake-input `sleep 600000` before any case starts its programs, as a computer keeps its mouse, and kills it when the session ends.
- **Three checks assumed no pointer between calls.** With the pointer held, a pie opened over D-Bus sees it where the last call left it, and its hub names the slice under it. Each failed in every run until changed:
  - `menu`: the swap's two pies open at (X, Y), with the pointer still where the click on Open left it, over the new pie's Open (`swap-new-is-the-other` read `Open ·`). The pointer now goes to (X, Y) first, as a click on the tray icon puts it.
  - `context`: `ShowContextAt(…, mouse)` at the plain window with the pointer elsewhere (`no-bridge-hub-names-the-window` read `Tile left ·`). The pointer now goes there first, as the right-click would.
  - `qtbridge`: `aimed_hub` jumped from the pie's centre to the slice in one move. The bridge's pie, opened under a still pointer, took that first report as where the pointer rests (`shortcut-in-the-hub` read `TT Qt app ·`). `aimed_hub` now moves halfway out first, then to the slice, as a mouse does.
- **Runs:** the whole-shell build (tick-tock-shell main, each component at its main with this branch), in the shell CI's Ubuntu 26.04 and 26.10 images, all 19 context-pies e2e tests per run. Per image: 3 unlimited runs and 1 held to two CPUs. All 8 runs pass (26.04: 3 of 3 unlimited, 1 of 1 on two CPUs; 26.10 the same), with up to ten other e2e containers running beside them. No fake-input process was left after the sessions.
- **Users:** not affected; a real seat keeps its mouse, and a real click opens its pie at the pointer.

Open points: none. Interface needs: none.
