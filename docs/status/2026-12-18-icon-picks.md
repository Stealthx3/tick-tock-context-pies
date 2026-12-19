# The window pie draws only Ember's glyphs (2026-12-18, branch `feat/icon-picks`)

The maintainer's choice from the icon audit's contact sheet.

- **Window pie:** Restore, No border (no icon theme has the name it asked for, so it showed its label), Menu bar, Keep below, the four quarters (left and right looked the same), Force close, Shortcut and Window rules. In the pie and its descriptor.
- **Share…:** an upload draws Upload's glyph.
- **Tests:** `windowpie_test`: every slice wears a `tt-` glyph and no two side by side the same, also maximized; `ringicons_test`: Upload.

## Open points

- The app menus' own items (`artbookIcon()`: Copy To, Delete for good) follow once the open branches in `contextmenu.cpp` are in. The file pie's built-in slices are its own session's.

## Interface needs

tick-tock-themes' `feat/icon-picks` first.
