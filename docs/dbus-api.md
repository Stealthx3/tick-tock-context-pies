# Opening context pies: the D-Bus API

**For other components** (The Timepiece, the Table, tick-tock-windows, the Qt bridge). The program `tick-tock-context-pies` (`src/host/main.cpp`) owns `org.ticktock.ContextPies` on the session bus, with the object `/ContextPies` and the interface `org.ticktock.ContextPies`. Every method opens a pie on a full-screen layer-shell overlay at (x, y), in screen coordinates. It returns `true` when a pie opened, and `false` when the menu could not be read or was empty.

| Method | Opens |
|---|---|
| `ShowMenu(s service, s path, s app, s title, s targetKind, i x, i y) → b` | **The dynamic fallback pie** (task 5, maintainer decision of 2026-11-30): the element's own context menu, read over DBusMenu from `service` at `path`. Use it wherever no case-specific pie exists. `app` and `targetKind` key the slot memory: pass a stable app id (a desktop file id) and a kind of element, for example `"element"` or `"menubar"`. `title` is the hub's label. The Qt platform theme bridge calls it with the QMenu it exports. `x` or `y` below 0 opens the pie at the pointer: the host loads a short KWin script that reads `workspace.cursorPos` and calls back `PointerIs(s x, s y)` on this object. Without an answer in 500 ms, the pie opens at the screen's middle. DBusMenu items may carry `x-ticktock-name`, a stable key (the bridge sends each QAction's `objectName`). Opened from the keyboard (the Menu key, Shift+F10), the root carries `x-ticktock-anchor` (`"x,y,width,height"`: the focused item or text caret in the caller's window); the pie then opens on that item's middle (rule 2.18), and the host asks KWin where the caller's window is (by its process id, the active window first; `PlaceIs(s x, s y, s windowX, s windowY)` is the script's callback). With a selection, the root also carries `x-ticktock-target` (`"x,y,width,height"` in the caller's window: the selected item the menu is for); a file pie then opens as a hollow ring around it when it is at most 200 px each way (rule 2.32). With `x-ticktock-form` = `"list"` on the root, the menu opens as the **themed classic list** beside the pointer instead of the pie (rule 2.41; the bridge sends it for a right-click with Shift held). The root (id 0) may carry `x-ticktock-selection` (`as`, the selected items' names, at most 20) and `x-ticktock-selection-count` (`i`): the file pie's hub names them. **A file manager's item menu** (Dolphin's: it has `edit_copy` and one of `renamefile`, `movetotrash`, `deletefile`) opens as the **file pie** or folder pie instead, filled with the app's own actions, which run in the app (maintainer decision of 2026-11-30, `docs/decisions.md` 7). |
| `ShowTrayMenu(s service, s path, i x, i y) → b` | A StatusNotifierItem's own menu (rule 2.37). The hub is the item's `Title` and `Status`; the slot memory is keyed by its `Id`. PLACEHOLDER: a ring at (x, y); the fan from the icon is The Timepiece's placement. |
| `ShowFileActions(as urls, i x, i y) → b` | The file pie, or the folder pie for one folder: eight categories (Open, Share, Organize, Mark, Remove, Info, Edit, More; PLACEHOLDER layout, `docs/status.md`, "Categories"). KFileItemActions' own actions are sorted into them: Open with… in Open, and each service menu in the category it fits, or More (A to Z). On images, Set as Wallpaper is Organize's default. |
| `Dismiss()` | Closes the open pie. |

How the pie behaves:

- **Choosing a slice runs it.** A DBusMenu item gets the `Event` "clicked"; a KFileItemActions entry has its QAction triggered.
- **Flip slices** (check items) send the same click, and the pie stays open (rule 2.26).
- **Closing without a choice:** a pie from a DBusMenu that closes with nothing chosen sends `Event(0, "closed")`. An app waiting in `QMenu::exec()` then returns.
- **Destructive items** (Quit, Delete, Move to Trash) run only when pulled past the rim (rule 2.14).
- **The pie** is the renderer's `ContextPie` (`org.ticktock.contextpies`): the pie engine's pie behind tick-tock-controls' `ControlHost` and tick-tock-input's `PieInputArea`. It opens in the mouse row's node chain, as if clicked (PLACEHOLDER).

**Remembered zoom:** each pie keeps its own size, an accessibility setting of tick-tock-pie-engine (its `docs/zoom.md`, `ticktockrc [Pie][Zoom]`). The host passes a key on every opening: `file`, `folder` or `image` for the file pie (an image when its MIME type is `image/*`, or when Dolphin's menu offers Set as Wallpaper), `context` for the dynamic pie and tray menus, `window` for the window pie. Root ids are never used as keys. Needs tick-tock-pie-engine with `zoomKey` (#10).

**Slot memory:** `$XDG_STATE_HOME/tick-tock/context-pie-slots` (format in `docs/translation.md`). PLACEHOLDER location until the settings storage is decided.
- **Several processes share it** (this host and The Timepiece's tray fans). Every read-modify-write goes through `updateSlotMemory(path, update)` in `TickTock::ContextPiesHost` (`menureaders.h`).
- `updateSlotMemory` takes a lock file next to the slots file (`QLockFile`, stale after 10 s), reads the memory, calls `update`, and saves atomically (`QSaveFile`).
- It returns false when the lock is not had in time (2 s by default); then nothing has run.

**For tests only:** the properties `PieOpen`, `Hub`, `Slices`, `SliceIds`, `SliceAngles` (`id@degrees`, with ` dim` for dimmed slices), `LastAction` and `MenuDocument`, and the methods `SlicePoint(label)` and `Snapshot(path)`.

**Linking instead of calling:** in the integration build, `TickTock::ContextPiesHost` (`src/host/menureaders.h`, not installed yet) has the readers. `fetchDBusMenu`, `dbusMenuSource`, `qmenuSource` and `FileActions` give a `SourceMenu` for the core's `translate()`. The Timepiece can use them for its tray fans with `Shape::Fan`.
