# Child rings for a finger on a PC handheld (2026-12-31, branch `feat/handheld-rings`)

Every context pie was opened as a node chain, whatever the input matrix said. The device matrix gives a handheld's touch screen child rings.

- **`ContextPie.summonInput`:** the host names the input that asked for the pie, and the pie opens in that row's mode. It is known for a finger held on a title bar or on the Table (an expected stroke, `ExpectStroke`, is a finger's), for the Context slice and for `ContextTrigger`.
- **Where it is not known** (the other D-Bus calls for files, text, apps and links do not say) the pie opens as a node chain, and tick-tock-input tells it the mode of the first input on it, before the first submenu opens.
- **On a desktop,** and with a tick-tock-input that has no handheld rows, everything is a node chain as before.

**Tests:** `renderer.contextpie-handheld` and `renderer.contextpie` run `tests/qml/tst_handheld.qml` as a handheld and as a desktop: a tap, one stroke, the screen edges and corners, and a change of input on an open pie. `e2e.titlebarrings` holds a finger on a real title bar, `e2e.tablerings` on a stand-in for the Table's app icon and file.

**Open points**

- The D-Bus calls could name the input; nothing needs it now.
- In the nested KWin a fake pointer is a touchpad to Qt, which has rings on a handheld too, so the mouse's node chain is tested without KWin only.
- Not tried on a real handheld.
