# Tray entries that erase are pulled (2026-12-18, branch `feat/tray-erase-pull`)

Round 37. Quit in a tray menu is pulled past the rim; the maintainer chose which others are: "Reset, Clear, Delete" (`docs/decisions.md` 27).

- **What counts:** by icon and action name, then by label, then by KDE's and GTK's own translated words, only in tray app menus. "Reset zoom", "Clear filter" and the like stay ordinary slices. The whole list, and what is left out, is in `docs/translation.md`, "Entries that erase".
- **Places:** next to Quit, which keeps a fan's far end or a ring's bottom. In a long menu's More, choosing one opens its own pie to be pulled, as for Quit.
- **Tests:** `core.translation` `eraseWordings` (both ways), `host.readers` (KDE's German words), e2e `tray` (a "Clear history" beside Quit: a click runs nothing).

Open points: without this project in the build, tick-tock-timepiece's own reader pulls only Quit. Interface needs: none.
