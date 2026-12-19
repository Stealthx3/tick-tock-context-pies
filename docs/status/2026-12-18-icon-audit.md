# Uploads in Share… no longer wear the Paste icon (2026-12-18, branch `fix/icon-audit`)

Found by the icon audit, in the running file pie.

## Done

- Purpose's upload plugins (Pastebin, Imgur) carry the icon `edit-paste`, so "Upload Publicly to…" was drawn as Paste. In Share…, such a target now draws Share's glyph (`group()`, `categoryparts.cpp`). It looks at the place, not the words, so it holds in every language.

## Checked

- `ringicons_test`: the upload draws Share's glyph, the e-mail target keeps its icon, and a real Paste keeps Paste's. It fails without the fix.

## Open points

- An Upload glyph of its own is on the icon audit's contact sheet for the maintainer.
- Delete and Move to trash draw the same glyph side by side: also on the sheet.

## Interface needs

- None. "Copy to Clipboard" and "Send via Email" become Ember's once tick-tock-themes's `fix/icon-audit` is in.
