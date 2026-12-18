# The Menu key opens one pie in KDE apps (2026-12-18, branch `fix/menukey-twice`)

Round 36. The Menu key in Dolphin opened the context pie twice: the first pie opened, then a second one took its place a moment later. Seen once on 2026-12-17 and not reproduced then (`2026-12-17-newwin-keys.md`).

- **How often:** every press of the Menu key in Dolphin, with a file selected, with nothing selected and with the pointer over the view's empty space. Shift+F10 opened one pie. The second pie has the same menu and takes the first one's place within about 0.1 s, which is easy to miss.
- **The cause:** Qt's Wayland plugin makes two events of one Menu key press, a context menu event and then the key press (`QWaylandInputDevice::Keyboard::handleKey`). The first opens Dolphin's menu, as a pie. With an ordinary menu the key press then goes to that popup. A menu open as a pie is not on the screen (`WA_DontShowOnScreen`), so the press went on to the window, and `KMainWindow::keyPressEvent` answers an unhandled Menu key with a keyboard context menu event of its own: a second menu inside the first one's `exec()`, and a second `ShowMenu`. Any app with a KDE main window has that handler. Plain Dolphin, without the bridge, opens its menu once.
- **The fix:** the Qt bridge knows the menu open as a pie (`m_openMenu`) and stops a Menu key press that reaches the app meanwhile.
- **Tests:** `e2e.newwindow`'s test app now answers an unhandled Menu key as `KMainWindow` does, so `menu-key-opens-once` covers it without Dolphin. `e2e.bridgesession`, where Dolphin is installed, checks `dolphin-menu-key-opens-once`.
- **Runs** on the Dell, in a headless KWin with the whole shell at its pins and Dolphin 26.08 (Plasma 6.7.5, Qt 6.11.2), counting `ShowMenu` calls and the owners of `org.ticktock.ActivePie`. 20 presses each of the Menu key and of Shift+F10, in each of the three cases: before, all 60 Menu key presses opened two pies and the 60 of Shift+F10 one; after, all 120 opened one. This project's tests: all 35 pass; without the fix the two checks above fail.

Open points: none. Interface needs: none.
