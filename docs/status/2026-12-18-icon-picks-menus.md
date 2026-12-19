# Copy to… and Delete for good in the app menus (2026-12-18, branch `fix/icon-picks-menus`)

The rest of the maintainer's choice from the icon audit's contact sheet, after `2026-12-18-icon-picks.md`.

- **`artbookIcon()`:** KIO's Copy To menu (`copyto_submenu`) and Gwenview's (`file_copy_to`) draw `tt-copyto`. An app's delete draws `tt-deleteforever` where the app says it is for good: `deletefile`, `file_delete`, the icon `edit-delete-shred`, or "Delete Permanently". Any other Delete may go to the trash and keeps the bin.
- **Tests:** `ringicons_test`: both, and what must not change ("Copy to Clipboard", a plain Delete, Move to Trash). The end-to-end case `menubartoggle` wanted no icon on the window pie's Menu bar item, which has drawn `tt-menubar` since #139: it now checks for that glyph. CI does not run that case.

## Open points

- The file pie's built-in Delete (`filepie.cpp`) still draws the bin: that file is its own session's.

## Interface needs

None: tick-tock-themes has both glyphs (#185).
