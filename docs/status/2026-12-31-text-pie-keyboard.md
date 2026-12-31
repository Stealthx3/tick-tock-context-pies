# Show keyboard in the text pie (2026-12-31, branch `feat/text-pie-keyboard`)

Part of the on-screen keyboard work the maintainer approved on 2026-12-31: a Keyboard item in the text pie brings up KWin's on-screen keyboard (Plasma Keyboard) for the focused field by hand. It works with a hardware keyboard connected, and from a pie opened with the mouse. Other pieces live elsewhere: automatic showing is in tick-tock-input, and the login and lock screen buttons are in tick-tock-shell and tick-tock-themes.

- **Where:** in More, as **Show keyboard** (**Hide keyboard** while the keyboard is up). The text pie's eight category slots are full and none was dropped. The keyboard isn't one of the app's actions and fits no category, so it goes where an action with no category goes. More is the A to Z list of every entry (rule 2.21), so in a plain text field it sits between Select All and Undo (Hide keyboard between Delete and Paste), and typing into the pie finds it. The text pie's own QLineEdit menu has seven entries, so with it More has eight and opens as a pie. A longer menu makes More a reel. The labels are PLACEHOLDERs until the artbook names the item. Its glyphs are Ember's `tt-virtualkeyboard` and `tt-virtualkeyboardoff` (tick-tock-themes, icon sheet 1).
- **When:** only where KWin has an on-screen keyboard set up (`org.kde.KWin` `/VirtualKeyboard` `org.kde.kwin.VirtualKeyboard` `available`). Without one, the item is left out, since that machine never offers it (rule 2.30). Its label follows `visible`. The host keeps both values current from KWin's signals (`src/host/onscreenkeyboard.h`), so opening a pie waits for nothing. Core: `TextTarget::keyboard`, `textKeyboardFor()` and `TextKeyboardAction` (`text.keyboard`) in `src/core/textpie.h`.
- **How it fires:** the host runs the choice (`run()`), not the Qt bridge, as it runs Look up's Search.
  - KWin's keyboard comes up by itself only after touch or pen input, so the item calls `forceActivate()`, as Plasma's lock screen button does.
  - KWin ties a show request to the window that has the keyboard focus at that moment, and drops the request when focus moves on (`InputMethod::setTrackedWindow()`). While the pie is open, the pie's surface has the focus. So the host waits until the pie has given the keyboard back (`afterKeyboardLeft()`: no window of the host has the focus any more, at most 500 ms). That matches the point where the Qt bridge runs Paste (#163).
  - Hide keyboard sets `active` to false at once.
  - On KWin 6.6, the keyboard runs only while `enabled` is on, and tick-tock-input's watcher turns it off while a hardware keyboard is connected. There, Show keyboard turns `enabled` on first, on the same connection so the order holds. It turns `enabled` off again once the keyboard is hidden, or after 10 s if it never came up. KWin 6.7 and later have `mode` and always run the keyboard, so `forceActivate()` alone is used there.
- **Tests:**
  - `core.textpie`: with `available` false there is no item anywhere. With it true, Show keyboard is in More only, A to Z, and every category keeps its places and contents. Hide keyboard shows while the keyboard is up. The item also appears in read-only text and next to Look up's Search.
  - `host.keyboardleft` (offscreen; Qt's private `QWindowSystemInterface` stands in for the compositor): the call waits while the pie has the keyboard and runs once it lets go, exactly once. It runs at once when the pie has no keyboard, runs after the timeout when the pie keeps it, and never runs once its owner is gone.
  - New e2e case `keyboard`: a stand-in for KWin's `/VirtualKeyboard` (trayapp `keyboard`, KWin 6.6's shape, under its own name through the test hook `TICKTOCK_TEST_KWIN_SERVICE`) sits beside a `QLineEdit` whose own menu opens as the text pie. The case checks four things:
    - Show keyboard is offered once, in More. Choosing it turns `enabled` on and then calls `forceActivate()` once, while the field's window has the keyboard (`forceActivate focused`).
    - The next pie offers Hide keyboard. Choosing it sets `active` to false, and `enabled` goes off again.
    - With `available` false, the item is gone.
    - With the wait taken out (the keyboard asked for at once in `run()`), the stand-in logs `forceActivate unfocused` and the case fails.
- **Runs:** the build and tests ran in the `ubuntu-plasma` dev image (Ubuntu 26.04, Plasma 6.6 LTS). The e2e ran in a headless nested `kwin_wayland --virtual` on a workstation with the same libraries. The pie engine, controls, input and themes modules were built at their main (`tests/e2e/lab-deps.sh`), with themes' icon folder first in `XDG_DATA_DIRS` so the new glyphs are found. All 23 unit tests pass. The e2e cases `keyboard`, `paste`, `qtbridge`, `quickbridge`, `longmenu`, `bridgesession`, `context`, `dialog`, `drop` and `newwindow` pass.

Open points:
- No real Plasma Keyboard was tried, only the stand-in. Proposal check 7 (with the keyboard plugged in, the pie's Keyboard slice brings it up) is still to do on real hardware. So is the same check under KWin 6.7 or later.
- An XWayland app's field has no Wayland text input. There `forceActivate()` gives the plain keyboard through KWin's fallback key path, as the proposal describes.
- If the host quits while it has turned `enabled` on, `enabled` stays on until the watcher or the user changes it.
- A label for the item, and whether it should move out of More into a slot of its own, are for the artbook. The item sits in More for now.

Interface needs: none (`text.keyboard` is the host's own action type, as `text.search` is).
