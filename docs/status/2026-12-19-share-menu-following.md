# Following a menu, for every host (2026-12-19, branch `feat/share-menu-following`)

The Timepiece opens its tray fans itself and is to follow them as `ShowTrayMenu`'s pie does. The part of that which was in `src/host/main.cpp` is now in `TickTock::ContextPiesHost`, so there is one version of it. Nothing behaves differently.

- `src/host/latecontent.h` has `followMenu()` (the app's menu now, as slices to replace in the open document), `around()` (the submenus that hold them), `switchesOf()` and `setSwitches()` (a switch, in every place it has). `main.cpp` uses them.
- **Tests:** `host.latecontent` `followed()`; e2e `traylive` as before.

Open points: none. Interface needs: tick-tock-timepiece's `feat/tray-pies-follow` needs this one, in the same pin bump or before it.
