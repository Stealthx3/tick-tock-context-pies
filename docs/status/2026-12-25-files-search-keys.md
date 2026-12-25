# The file pie's search keeps every key; a modal dialog no longer blocks the pies (2026-12-25, branch `fix-files-search-race`)

`tick-tock-context-pies.e2e.files` failed now and then on tick-tock-shell's whole-shell CI, on the Ubuntu 26.04 leg only (Plasma 6.6, Qt 6.10.2, KF 6.24): `search-runs-the-targets-action` (want 2, got 1) and `first-key-after-keyboard-ready-lands` (want 3, got 0). It happened in the 12-24 daily trial and in run 51739565929 (shell#152). The same pins passed on shell#151.

## Cause

Two faults in the host. The first loses keys and the second turns that into a failure of every later check.

1. **The first search started the activity manager while keys were typed.** In the bare test session nothing starts kactivitymanagerd. The first query a pie's search sends to KRunner starts it through D-Bus. When it comes up, KWin 6.6 learns of the first activity and picks a window to focus anew. The open pie, a utility layer-shell surface, is not in KWin's focus chain, so it loses the keyboard for about 30 ms, until it asks for it back. tick-tock-home-search#120 found the same thing for the home pie. The test's first search is short: it types `T` and then Esc. The second search types `t t space h` right after that. On a fast machine the keyboard is lost between the two. On the CI runner it was lost during the second burst. With the Wayland debug log on, the second `t` press never reached the host: the pie had left the keyboard after the first `t` press (`wl_keyboard.leave`) and got it back only after the second (`enter`). The query became "t h", and Enter ran that query's top result, which opened KIO's **Choose Application** dialog.
2. **A modal dialog of the host blocked every pie opened after it.** Choose Application is application-modal (`xdg_dialog_v1.set_modal`), and Qt drops input to every other window of the process while it is up. Each later pie got the keyboard from KWin, and the host's log shows `wl_keyboard.key 20` arriving for all three tries, but Qt dropped the keys. Clicks were dropped too. `KeyboardReady` still said true. A user who opened a pie while that dialog was up would get a full-screen overlay that took no key and no click.

Reproduced in the `ubuntu:26.04` image with PR shell#152's pins and this repository at `main`. Left alone it passed every run there (16 of 16 at those pins), because the timing differs. Delaying the activity manager's D-Bus start by 50 ms (a test-only service file) moves the keyboard loss into the second burst. That run failed the same two checks the CI failed, with the same cause in the log.

## Change

- The host asks D-Bus to start `org.kde.ActivityManager` (`StartServiceByName`, up to 3 s) before it takes calls, as `tick-tock-home` does (home-search#120). A Plasma login already has it running. Elsewhere, KWin now learns of the activity before any pie opens. The log says `the activity manager started`, `was running`, or why there is none.
- A pie opened while a modal window of the host is up becomes that window's transient child. Qt never blocks a modal window's transient children, so the pie takes keys and clicks again. The surface stays a layer-shell surface, which the debug log confirms.
- `KeyboardReady` is false while a modal window of the host blocks the pie.
- New checks in `e2e files`:
  - `modal-dialog-up`, `modal-pie-keyboard-ready`, `modal-pie-takes-a-key`, `modal-pie-takes-a-click` and `modal-dialog-closed`: a pie opened over Choose Application still takes a key and a click.
  - `search-kept-the-keyboard`: no pie loses the keyboard while it is typed into.

  Against the old host, the new test fails `modal-pie-takes-a-key`, `modal-pie-takes-a-click` and `search-kept-the-keyboard` in each of 3 runs.

## Runs

In the `ubuntu:26.04` image (`ci/install-deps.sh`'s packages), whole shell at shell#152's pins with this branch as context-pies:

- `e2e files`: 30 of 30 passed, run as six parallel containers of 2 CPUs each, five runs apiece. Another 12 of 12 passed with the activity manager's start delayed by 0.05, 0.1, 0.2 and 0.5 s, three runs each; 0.05 s is the delay that reproduced the CI failure with the old host. No run logged a lost keyboard, and each logged `the activity manager started`.
- The old host with the new test: 3 of 3 runs failed `modal-pie-takes-a-key`, `modal-pie-takes-a-click` and `search-kept-the-keyboard`. One of those ran with the 0.05 s delay.
- All 40 `tick-tock-context-pies.*` tests passed, the 19 e2e cases included.
- The other components' e2e tests that start this host also passed with it. Of the 68 in home-search, input, table and timepiece, 66 passed and input's `menubar-alt` skipped in this container. Timepiece's `crash` failed under `-j6`, because its `pgrep` matched another test's Timepiece running in parallel, and passed when run on its own. All 26 of tick-tock-windows' e2e tests passed too, with a render node.

## kded

The `files` case starts no kded6 and no kded module answers in it (nothing in its logs). The `menubar` case starts kded6 itself and loads `appmenu` with an explicit `loadModule`, which does not depend on the autoload that KF < 6.26 skips without `KDE_FULL_SESSION`; its `kded-appmenu-loaded` check passes on 26.04. The tray cases run their own watcher. So none of the cases depend on kded's autoload, unlike tick-tock-timepiece#208.

Open points: none. Interface needs: none (`KeyboardReady` is a test property; docs/dbus-api.md does not list it).
