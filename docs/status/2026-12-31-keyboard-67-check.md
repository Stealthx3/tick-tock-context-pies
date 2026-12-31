# `e2e.keyboard` judged by Qt's view of the focus, not KWin's (2026-12-31, branch `fix/keyboard-67-check`)

`keyboard-67-mode-before-asked` failed again in tick-tock-shell's CI (Ubuntu 26.04, KWin 6.6, Qt 6.10; `forceActivate unfocused`), with #166 in it. This time the fault was in the test, not in the product: nothing in `src/` changes.

- **Cause:** the test's stand-in for `/VirtualKeyboard` read `QGuiApplication::focusWindow()` after one round trip to KWin. As the app reads `wl_keyboard.enter`, Qt sends KWin a `wl_display.sync` of its own and changes the focus window only once that is answered. If the host's D-Bus call was handled before the `enter` was read, the round trip brought the `enter`, but Qt's answer came after it: the stand-in said `unfocused` with the `enter` already read.
- **KWin had moved the keyboard every time** (reproduced with the protocol logs of the host, the app and KWin on). KWin's answer to the host's `wl_display.sync` carries a serial, and so does the app's `enter`: in all 117 choices logged with the old check the `enter` was the earlier one, the 7 judged `unfocused` among them. KWin's own log has the same order: its script's `windowActivated`, the pie's `leave` and the app's `enter`, then the answer. The host asks only after that answer.
- **Nothing is special about the 6.7 part:** under load, the first Show keyboard and the one at half speed failed the same way.
- **Not the cause:** the host's wait never ended by an early loss of the focus (none in the traced choices), and KWin gave the keyboard straight to the app.
- **Change:** the stand-in has a `wl_keyboard` of its own (`KeyboardByKWin` in `tests/e2e/trayapp.cpp`), on its own event queue, and goes by KWin's `enter` and `leave`. A round trip on that queue still comes first, for a call that overtook them. No timeout, retry or check changed.
- **Runs** of the whole `keyboard` case (Ubuntu 26.04, KWin 6.6), before and after under the same load:
  - Wayland protocol logging on in the host and the app: 17 of 20 before, 20 of 20 after.
  - The app's Wayland reader threads slowed (nice 10, on a core shared with two busy loops): 9 of 20 before, 20 of 20 after.
  - One core pair shared with four busy loops did not bring it out (15 of 15 before), which is why #166's runs did not show it.
- **It still fails for the real fault:** with a host that asks at once, or 300 ms after the choice, every `asked-with-the-app-focused` check fails; with one that asks after 500 ms, as before #166, the half-speed check does. No load needed.
- **The whole suite:** 43 of 43 on Ubuntu 26.04 (KWin 6.6, Qt 6.10) and 44 of 44 on Arch (KWin 6.8, Qt 6.12). KWin 6.7 was not run here.

`e2e.paste` cannot fail this way: no call from another process is judged there. Paste runs in the app itself, as Qt reports the focus (`afterKeyboardBack()`), and the check reads the same thing at that moment.

Interface needs: none.
