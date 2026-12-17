# Entries that start an app show its icon (2026-12-16, branch `m5-entry-app-icons`)

Round 32, item 36. An entry that starts an app, such as Printers, showed no icon or the one its name borrows, and the look could not find the theme's icon for it: the menu did not say which app it was.

- **The model names the app.** `SourceItem::app` and `Slice::appId`: the app's desktop file id, written as the menu format's `appId` (tick-tock-pie-engine#129). The readers find it from the action:
  - its data is the app's KService (KIO's "Open with <app>");
  - its data is a desktop file, by id or path (a string or a file: URL);
  - its data is one of the app's own desktop actions with no icon of its own (one with an icon keeps it, and gets no `appId`).
  Service menus and anything else get none. `src/host/appofaction.h` does this for the QMenu reader and for the Qt bridge.
- **The Qt bridge** sends it on the item as `x-ticktock-app` (`docs/dbus-api.md`); the DBusMenu reader reads it.
- **The icon:** such an entry shows the app's own `Icon=`, and the look draws the theme's icon for the app by its id (tick-tock-themes#168), so an app that borrows `printer` or shares its icon name with another app gets its own.
- **The app-icon pie:** the hub and Open name the app; its own actions keep their icons.
- **The file pie:** Open (the preferred app) and the "Open with" apps carry it through.
- Tests: `host.readers` `appEntries` (made-up apps shaped like the cases seen: a printer app that borrows `printer`, an entry with no icon, an SMS app that shares its icon name with its parent app; a service menu, an app's own action with and without an icon, data that names nothing; the same over DBusMenu), `core.filepie`, `core.appiconpie`. All 15 tests pass locally against the engine with #129; the core tests check every document with it.

## Open points

- A slice remembered in its slot but missing from this opening (rule 2.30) keeps its label and icon but not its `appId`: the slot memory file has no field for it. It is drawn dimmed with the icon it had.
- Not checked: a real app's menu through the bridge in a session (the end-to-end cases do not look at icons). A scratch render of the QMenu reader's output with tick-tock-themes' look shows the entries' icons; pictures are with the integration session.
- Plasma's own QML menus (Kickoff's, applets') give no data the bridge can read, so their entries carry no app.

## Interface needs

- **tick-tock-pie-engine#129** must merge first: an engine without it warns about `appId`, and the core tests here require a document the engine reads without warnings.
- **tick-tock-themes#168** draws it.
