# Exit check: context pies (plan 5.5, task 7.6; re-run 2026-12-12)

**Done when:** every source marked Yes opens as a pie, and slices keep their places across uses of the same app (plan 5.5; case study p. 45).
Re-run 2026-12-12 (phase 7, second pass): on the Dell, nested and headless, every repository at its main of 2026-12-11 (shell c856c39), `ctest -R '^tick-tock-context-pies\.' --no-tests=error`: 30 of 30, the 14 e2e among them. The e2e `realapps` drives the Dell's real Dolphin, Kate, KCharSelect, System Settings, Discover and KCalc. First run: the lab (Arch, 29 of 29, 2026-12-06). "Hand" rows are for the maintainer's sheet.

| # | Check | Result | Proof |
|---|-------|--------|-------|
| 1 | Tray menus (DBusMenu, StatusNotifierItem) open as a pie | pass | e2e `tray` |
| 2 | Any DBusMenu (`ShowMenu`), the dynamic fallback, opens and runs | pass | e2e `menu`, `host.readers` |
| 3 | Files and folders: KFileItemActions and service menus open as the file/folder pie, Open with runs | pass | e2e `files`, core `filepie` |
| 4 | Global menu bar (menu-bar pie) | pass | e2e `menubar` |
| 5 | App-icon, launcher, game-tile and image pies | pass | core `appiconpie`, `gamepie`, `imagepie`; e2e `app` |
| 6 | Text-selection and link pies | pass | core `textpie`, `linkpie`; e2e `context` |
| 7 | Qt Widgets menus through the Qt platform theme bridge | pass | e2e `qtbridge`, `bridgesession`; `realapps` (Dolphin, KCharSelect, Kate) |
| 8 | Qt Quick Controls menus through the bridge | pass | e2e `quickbridge` |
| 9 | KDE's file dialog (KDirOperator) | pass | e2e `dialog` |
| 10 | Kirigami and KXMLGUI menus | pass (2026-12-12); hand: System Settings' sidebar search field, and a Kirigami hamburger menu (H5-2) | e2e `realapps` on the Dell: Kate and Dolphin (KXMLGUI) and Discover's search field (Kirigami) open the pie, and the list with Shift. Nested, System Settings' sidebar opens no menu at all, so that path is the live walk's |
| 11 | KWin's window menu: the title bar's context trigger opens the window pie | pass | e2e `titlebar`, core `windowpie`; `realapps` (KCalc's title bar with the KWin plugin, pie and Shift list); hand: real KWin title bar right-click |
| 12 | The classic list (Shift+right-click, `[ContextMenus] Style=list`), in the app's order | pass | core `classiclist`, `translation`; e2e `qtbridge`, `quickbridge`, `titlebar`; `realapps`: Shift on Dolphin, Kate, KCharSelect, Discover and a title bar gives the list. Settings are reread at every opening (#113) |
| 13 | Hollow ring over file icons and selections | pass | e2e `files` (ring, centring), `qtbridge` (selection ring in a field); hand: selection ring in Kate or KWrite |
| 14 | Slices keep their places per app (stable ids, slot memory) | pass | core `translation`; e2e `files` (same angles on a second opening) |
| 15 | An item a target cannot do stays dimmed in its slot | pass | core `translation`, `filepie`, `textpie`; e2e `ungroup` |
| 16 | Typing into a pie opens the search with the target as the chip; Esc returns the pie | pass (with the overlay of home-search main) | e2e `files`; no crash in the 2026-12-12 runs |
| 17 | Crash recovery: the host restarts after a crash (phase 7.2) | pass (2026-12-12, Dell nested): back in 1.5 s, a file pie opens and runs an action, and the third restart within 60 s stays down (loop guard). No core and no DrKonqi from the intended crashes (#110) | e2e `files`. The Qt bridge and the KWin plugin look `org.ticktock.ContextPies` up at each use, so they reattach by design; hand: four `kill -SEGV` in a row in the live session (gone after the fourth) |
| 18 | GTK 4 and Electron in-app menus stay the app's own lists | by design; hand: right-click in a GTK 4 app opens its own menu | nothing to prove in code |
| 19 | Plasma contextual actions (desktop and panel right-click) | not provable yet: Plasma's own menus have no stable bus interface; the Table's and launchers' pies cover the Tick-Tock surfaces | open point with the integration session |
| 20 | Accessibility (phase 7.1): each pie and the classic list have a role and a name | pass (2026-12-12) | The pie engine's AT-SPI survey (`atspi-hosts.sh`, host `context`) on the Dell, nested: the window named "<target> – context pie", the level a named popup menu, every slice a named menu item, and the aim announced. The same with `Style=list`: the window is "<target> – context menu" (fixed here; it said "context pie"). e2e: the title on every `realapps` path, the `qtbridge` list and the title-bar list |

## Open points

- Row 19 needs a decision: which Plasma contextual menus count as "readable sources marked Yes" beyond DBusMenu and KFileItemActions.
- Hand checks for the maintainer's sheet: row 10 (System Settings' sidebar field; a Kirigami hamburger menu, H5-2), 13 (the selection ring in Kate), 17 (four crashes in a row, live), and the live parts of 11 and 18.
- Accessibility (7.1): the list form's root panel is still named "Pie menu" by the pie engine's look; a follow-up for tick-tock-pie-engine. The search overlay and its chip are home-search's.
