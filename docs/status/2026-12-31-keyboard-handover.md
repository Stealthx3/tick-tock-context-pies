# A pie's choice ran before the app had the keyboard back (2026-12-31, branch `fix/keyboard-handover`)

Two end-to-end checks failed once each in tick-tock-shell's CI, in code that had passed a few hours before: `keyboard-67-mode-before-asked` (Ubuntu 26.04, KWin 6.6: `forceActivate unfocused`) and `paste-fires-with-the-keyboard` (Ubuntu 26.10, KWin 6.7: `paste fired inactive`). Both had the same cause, and it was in the product, not in the tests.

- **Cause:** #163 and #164 assumed that the pie gives the keyboard back as it closes, because the host sets the layer surface's keyboard interactivity to none then. KWin ignores that while the surface is mapped: `LayerShellV1Window::handleAcceptsFocusChanged()` (the same in 6.6.7, 6.7.6 and 6.8.4) only ever activates a window. The keyboard moves on when the surface goes, after the look's close motion.
  - At the standard animation speed that took about 400 ms with no load, and both waits gave up after 500 ms, counted from the choice. On a busy computer the 100 ms left ran out. **With Plasma's animations at half speed the surface stays 800 ms, so both waits ran out every time, with no load at all.**
  - The host's wait ended by its 500 ms in all 73 traced choices, never by the focus leaving: when the surface is destroyed, Qt (6.10) drops the focus window without `focusWindowChanged`. So the on-screen keyboard was always asked for 500 ms after the choice, whether the pie had gone or not.
- **What people could see:** with slower animations (Plasma's own setting) or on a busy computer, Paste from a Qt app's pie pasted nothing, and over a selection it deleted the selection. Cut and Copy still reached the clipboard (KWin takes a selection from an app without the focus). For Show keyboard no visible effect was found: with the real Plasma Keyboard (KWin 6.6.7 with `KWIN_IM_SHOW_ALWAYS=1`, and KWin 6.8.4) the panel came up at both speeds although KWin was asked too early, probably because `enabled` or `mode` 2, set first, brings it up when the field gets the focus.
- **Why the CI's Paste arrived although the window was inactive** (shown by a stall put in on purpose; the CI run itself left no trace): the app's timer was due while the keyboard's return was already read but not yet handled. Qt takes the new clipboard offer as it reads the Wayland socket, but reports the focus change one turn of the event loop later, and the due timer came between the two. Stalling the app from 300 to 600 ms after the choice gives exactly the CI's result every time (`paste fired inactive`, then `text tt pasted`). In the other order, with the surface still up at 500 ms, nothing is pasted.
- **Change:**
  - `src/host/keyboardhandover.{h,cpp}` (new): what needs the app to have the keyboard waits for the pie's surface to go, not for a time. The host then asks KWin for an answer (`wl_display.sync`) on the same connection, so KWin has handled the unmap and moved the keyboard before anything runs. If KWin ever takes the keyboard from the closing surface at once, the wait ends then.
  - Show keyboard goes through it, in place of `afterKeyboardLeft()` and its 500 ms.
  - A choice in a menu of the Qt bridge goes through it too: the host sends DBusMenu's "clicked" then, not before. A check item still flips at once in the open pie. Other apps' menus (tray items, menu bars) get "clicked" at once, as before.
  - The bridge's `afterKeyboardBack()` keeps its 500 ms, which now start when KWin has already moved the keyboard. They only cover how far the app is behind in reading its Wayland socket, and a window that never gets the keyboard. They are counted in ten ticks, so a stalled app reads its events before the time is up.
  - The host links libwayland-client (already a build dependency of the shell's packages).
- **Measured** (Ubuntu 26.04, KWin 6.6, one processor core shared with three busy loops): the surface was gone 408 to 1003 ms after the choice (median 494). In all 98 choices through the bridge the app had the keyboard when "clicked" came: the 500 ms were never needed.
- **Tests:**
  - `e2e.paste` and `e2e.keyboard` run a part at half animation speed. That fails on the code before this change with no load at all.
  - `keyboard`'s stand-in for `/VirtualKeyboard` reads what KWin has sent (a round trip) before it says whether its window has the keyboard. The host's call comes over D-Bus and the keyboard over the Wayland socket, so the stand-in could read the call first, which the real KWin, asked and moving the keyboard itself, cannot. While the pie has the keyboard there is nothing to read, and it still says `unfocused`. (One round trip was not enough for what Qt reports: `docs/status/2026-12-31-keyboard-67-check.md`.)
  - `paste` waits for the field's last text, not for any earlier line with the same text.
  - `host.keyboardhandover` replaces `host.keyboardleft`; `host.keyboardback` has a new case, an app stalled for longer than the timeout.
- **Runs** (nested KWin in the dev images; the loaded ones on Ubuntu 26.04, KWin 6.6):
  - One core shared with three busy loops: before, `paste` passed 10 of 12 and `keyboard` 9 of 12, with the CI's `keyboard-67-mode-before-asked` and `paste fired inactive` among the failures; after, 22 of 22 each in a row.
  - The same with the rest of the computer busy as well, after: `keyboard` 24 of 24, `paste` 12 of 16, all four for another reason (first open point).
  - One core shared with six: `keyboard` 6 of 6. `paste` 3 of 6, for that same other reason; no choice ran without the keyboard.
  - With the waiting taken out of the host and the bridge, both cases fail with no load, at standard speed too.
  - The whole suite: 43 of 43 on Ubuntu 26.04 (KWin 6.6, Qt 6.10) and 44 of 44 on Arch (KWin 6.8, Qt 6.12).

Open points:
- On a computer busy enough, the first pie takes longer than the 3 s the bridge gives the host to answer (`ShowMenu`), and the app's own menu opens instead ("context menu kept: the pie did not open"). `e2e.paste` then fails its first four checks with `paste fired` empty, not `inactive`. The code before this change does it too. Not changed here.
- KWin 6.7 was not run here (no image for it). Its layer-shell code is the same in this place, and the half-speed parts run there in the shell's CI.
- A choice in a Qt window that never takes the keyboard (a panel) should now run about 0.9 s after the choice, before 0.5 s (not measured): the close motion, then the bridge's 500 ms.
- Paste from the menu-bar pie of an app without the bridge gets "clicked" at once, while the pie has the keyboard, so it likely finds no clipboard either. Not looked at here.
- The Timepiece has its own `afterKeyboardLeft()` with a 3 s limit (tick-tock-timepiece). Whether it also only ever ends by its limit was not checked.
- KWin could hand the keyboard on as a mapped surface gives it up. Then a choice would run without waiting for the close motion.

Interface needs: none.
