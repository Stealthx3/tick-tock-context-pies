# The hollow rings wear the artbook's glyphs (2026-12-17, branch `ring-artbook-icons`)

Round 33. The maintainer, using the installed build: some icons in the hollow rings do not say what they do; Move looked like Copy. Checked against artbook edition 5.17 (the default icon set, pp. 18 and 19; rule 2.22; the context pie atlas, pp. 70 to 76).

- **The cause:** a drop's menu (KIO's drop menu, read over the Qt bridge) asks for `edit-move` for Move Here. Ember draws no `edit-move`, so Breeze Dark's shows, and Breeze's `edit-move` is `edit-copy` with its back page faded. Copy Here next to it showed `edit-copy`. The artbook draws Move to… as a folder with an arrow, and Ember has that drawing (`tt-moveto`).
- **The fix, in the core (`artbookIcon()`, `contextmenu.h`):** an app's action that is a verb the artbook draws wears the artbook's glyph where the app names it with a generic freedesktop icon or a known action name. It applies to the dynamic pie (the translator) and to the app's actions in the category pies (`appSlice()`):
  - Move to… (`tt-moveto`): `edit-move`, `go-jump` on a move, KIO's Move To menu (no icon), Gwenview's Move To…;
  - Copy (`tt-copy`): `edit-copy`, `edit_copy`, also Copy Link Location (the artbook's Copy link is the same glyph);
  - Rename (`tt-rename`), Move to trash and Delete (`tt-delete`, rule 2.22's delete icon), New window (`tt-newwindow`), Open with… (`tt-openwith`: KIO's Open With menu, Other Application…, a dialog's Open With…), Save link as… (`tt-save`: Download Here, `document-save`), Archive (`tt-archive`), Extract (`tt-extract`), Wallpaper (`tt-picture`: Set as Wallpaper), More (`tt-more`).
  - An app's own entry (`SourceItem::app`) keeps its icon. Copy To keeps the app's (not in the artbook), even Gwenview's `edit-copy`.
- **Categories (rule 2.22, the atlas):** Edit wears the copy icon (file, folder and app-icon pies; this reverses audit F-13's `document-edit`, by the rule's text in edition 5.17); More the three dots (`tt-more`, every category pie); the text pie's Format the brush (`tt-brush`, atlas p. 72); Organize on an image its default's, Set as wallpaper's (`tt-picture`, atlas p. 74), or Save image as…'s on a web image (`tt-save`). The built-ins: Open in new window `tt-newwindow`, Compress `tt-archive`, Copy launcher `tt-copy`. The descriptors (`src/host/pies/*.json`) follow.
- **Not changed (the artbook has no glyph):** Link Here and Link To…, Cancel, Copy To, Properties, Duplicate, Copy Location, Undo and Redo, an app's own format actions, Version and source, Edit application…. **The artbook draws them, Ember not yet:** Cut, Paste, Select all, Open in new tab, Bookmark (Add to Places), Add to Favorites, Add to Table, the game pie's Manage. They keep the app's or Breeze's icon until the theme draws them.
- **Side effect:** the translator is shared, so a tray app's or menu bar's Copy, Rename or Delete wears the artbook's glyph too.
- Tests: `core.ringicons` pins each fixed action to its glyph (the drop menu, Dolphin, Gwenview, the Table card's file and folder, the image, text, link, game and app-icon pies) and checks that the actions without a glyph keep the app's icon; `core.filepie`'s F-13 case now checks Edit's copy icon. All core tests pass locally (Arch, Plasma); this build had no pie engine to check documents with.

## Open points

- For the maintainer (the artbook): a glyph for Link (Link Here, Link To…), Cancel, Copy to…, Properties, Duplicate, Copy location; the round 33 report suggests the nearest existing ones.
- For tick-tock-themes: drawings for Cut, Paste, Select all, Open in new tab, Bookmark, Add to Favorites, Add to Table, Manage; `tt-widgetactions` differs from the artbook's Widget actions.
- Not checked in a live session: the drop menu through the Qt bridge on a real drop. Checked with the core's output drawn by the installed look offscreen.

## Interface needs

None: the glyphs named here are all in tick-tock-themes main.
