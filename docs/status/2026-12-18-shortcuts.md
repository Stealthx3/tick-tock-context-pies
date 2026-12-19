# The app's shortcuts in its pies (2026-12-18, branch `feat/shortcuts`)

Change 7 of the file pie proposal, approved by the maintainer (rules 1.11, 2.34).

- **The Qt bridge** sends each entry's shortcut (DBusMenu's `shortcut`), which it never did. The aimed slice shows it in the hub, and the classic list on the right of its row (rule 2.42).
- **Pressed while the pie is open** a shortcut runs its slice, wherever it is in the pie: Ctrl+C copies from the first ring. F2, Delete and the other function keys have no Ctrl, Alt or Meta, so `ContextPie` offers them to the pie itself, before the search takes letters. Delete only points at the Trash, which still has to be pulled.
- **The category pies** kept no shortcuts of the app's entries; they do now. The desktop's own actions have KDE's standard ones (Ctrl+C, Ctrl+X, Ctrl+V, F2, Del, Shift+Del, Ctrl+D, Alt+Return).
- **Tests:** `core.filepie`; e2e `qtbridge` (`shortcut-*`, `ctrl-o-runs-open`, `f2-runs-inside-a-submenu`).

## Open points

None.

## Interface needs

- tick-tock-pie-engine's branch `feat/shortcuts-inside` shows them in the hub and reaches inside submenus. Without it only the open level's shortcuts work, and the two last e2e checks fail.
