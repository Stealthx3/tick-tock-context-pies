# What an app fills in late reaches the open pie (2026-12-18, branch `fix/late-entries`)

Found with the file pie: Dolphin reads its Activities while its menu says "Loading…", and the pie kept "Loading…" for as long as it was open, whatever the app's menu said by then.

- **Bridge:** a submenu with a single entry is hovered as the menu is read: Dolphin starts reading its Activities only then. The exported menu tells the host when the app adds, removes or changes an entry in it or in a menu inside it (DBusMenu's `LayoutUpdated`, several changes at once as one).
- **Host:** listens from before it reads the menu until the pie closes, reads it again on a change, and gives the open pie only the slices that differ (`src/host/latecontent.h`, the pie engine's `setItem()`). No slice moves, comes or goes under the pointer: on the first ring an entry that is gone is dimmed, and a new one waits for the next opening (a long menu has it in More at once). The slot memory is read, not written.
- A submenu that is open while it fills in changes when it is left; the pie engine keeps a slice in use as it is.
- **Tests:** `host.latecontent`; e2e `qtbridge` (`late-entry-reaches-the-open-pie`).

## Open points

- Tray menus are not followed yet (an app may change those every second); only menus that come over `ShowMenu`.

## Interface needs

None.
