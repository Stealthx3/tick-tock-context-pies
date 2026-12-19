# An open tray app's pie follows its menu (2026-12-19, branch `feat/tray-menus-follow`)

The open point of `2026-12-18-late-entries.md`: only menus that come over `ShowMenu` were followed. Now `ShowTrayMenu`'s are too, with the same code. A label, an icon, a check or an entry switched on or off shows in the open pie; no slice moves, comes or goes. An entry that is gone is dimmed, a new one waits for the next opening.

- **A new label is the same slice.** Tray menus give their entries no names, so ids come from labels. An entry is known again by its DBusMenu id and keeps the id it opened with (`asOpened()` in `src/host/latecontent.h`, `SourceItem::before`). A menu the app built anew, with other numbers, is known by its labels.
- **Pulled stays pulled.** A Quit, or an entry that erases, that says something else now is still pulled past the rim. The engine keeps a slice as it is while it is being pulled.
- **Many changes a second:** `MenuWatch` (`src/host/menuwatch.h`) also hears DBusMenu's `ItemsPropertiesUpdated`. It collects changes for 40 ms and reads the menu at most every 300 ms, one reading at a time, only while the pie is open. `ShowMenu`'s menus use it too.
- **The person's own flip** counts as what the pie shows, so an answer already on its way does not flip it back.
- Two faults of the first version, for every followed menu: a ninth entry no longer dims one of a pie's eight, and a radio group that is open shows its new choice at once. A pie that comes back from home is followed again.
- **Tests:** `host.latecontent` (renamed entries, a menu built anew, the pace); e2e `traylive` (a label under the pointer; a check; an entry off, gone and new; Quit renamed; a hundred changes a second, with a pull in the middle; nothing read once closed).

## Open points

- The Timepiece opens its tray fans itself and does not follow them yet (below).
- INTERPRETATION: an entry with the DBusMenu id of one that is gone, and of the same kind, is that one renamed.
- A radio group with no section is named by its first option: when that one goes, the group's slice is dimmed until the next opening.
- The hub's title and status line stay as they were when the pie opened.

## Interface needs

- **tick-tock-timepiece:** to follow its tray fans, use `MenuWatch`, `asOpened()` and `lateChanges()` from `TickTock::ContextPiesHost`, and the pie engine's `setItem()`, as `src/host/main.cpp` does.
