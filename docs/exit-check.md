# Exit check: context pies (plan 5.5, task 7.6 pre-run, 2026-12-06)

**Done when:** every source marked Yes opens as a pie, and slices keep their places across uses of the same app (plan 5.5; case study p. 45).
Run in the lab (Arch, Plasma current, 29 of 29 tests, 2026-12-06); the Dell was not used for this pre-run. "Hand" rows are for the maintainer's sheet.

| # | Check | Result | Proof |
|---|-------|--------|-------|
| 1 | Tray menus (DBusMenu, StatusNotifierItem) open as a pie | pass | e2e `tray` |
| 2 | Any DBusMenu (`ShowMenu`), the dynamic fallback, opens and runs | pass | e2e `menu`, `host.readers` |
| 3 | Files and folders: KFileItemActions and service menus open as the file/folder pie, Open with runs | pass | e2e `files`, core `filepie` |
| 4 | Global menu bar (menu-bar pie) | pass | e2e `menubar` |
| 5 | App-icon, launcher, game-tile and image pies | pass | core `appiconpie`, `gamepie`, `imagepie`; e2e `app` |
| 6 | Text-selection and link pies | pass | core `textpie`, `linkpie`; e2e `context` |
| 7 | Qt Widgets menus through the Qt platform theme bridge | pass | e2e `qtbridge`, `bridgesession` |
| 8 | Qt Quick Controls menus through the bridge | pass | e2e `quickbridge` |
| 9 | KDE's file dialog (KDirOperator) | pass | e2e `dialog` |
| 10 | Kirigami and KXMLGUI menus | hand: open a Kirigami app's menu (e.g. a KDE app with a hamburger) and KXMLGUI app (Kate): the pie opens | not provable in the lab: no such app installed |
| 11 | KWin's window menu: the title bar's context trigger opens the window pie | pass | e2e `titlebar`, core `windowpie`; hand: real KWin title bar right-click |
| 12 | The classic list (Shift+right-click, `[ContextMenus] Style=list`), in the app's order | pass | core `classiclist`, `translation`; e2e `qtbridge`, `quickbridge`; hand: Dolphin Shift+right-click (passed on the Dell walk, 2026-12-06) |
| 13 | Hollow ring over file icons and selections | pass | e2e `files` (ring, centring); hand: Dolphin icon (passed on the Dell walk); selection ring in Kate or KWrite |
| 14 | Slices keep their places per app (stable ids, slot memory) | pass | core `translation`; e2e `files` (same angles on a second opening) |
| 15 | An item a target cannot do stays dimmed in its slot | pass | core `translation`, `filepie`, `textpie`; e2e `ungroup` |
| 16 | Typing into a pie opens the search with the target as the chip; Esc returns the pie | pass (with the overlay of home-search main) | e2e `files` (intermittent crash under investigation, home-search; #75 adds the auto-repeat guard) |
| 17 | Crash recovery: the host restarts after SIGSEGV (phase 7.2) | pass in the lab: back in 1.3 s, a pie opens and runs | e2e `files`, #76; hand: the same on the Dell with DrKonqi, including a second crash at once (restart-loop guard not confirmed) |
| 18 | GTK 4 and Electron in-app menus stay the app's own lists | by design; hand: right-click in a GTK 4 app opens its own menu | nothing to prove in code |
| 19 | Plasma contextual actions (desktop and panel right-click) | not provable yet: Plasma's own menus have no stable bus interface; the Table's and launchers' pies cover the Tick-Tock surfaces | open point with the integration session |

## Open points

- Row 19 needs a decision: which Plasma contextual menus count as "readable sources marked Yes" beyond DBusMenu and KFileItemActions.
- Rows 10, 13 (selection), 17 (second crash) and the hand parts of 11 and 18 go on the maintainer's sheet.
- Accessibility (7.1): this repository has no non-pie surface; the search overlay and its chip are home-search's.
