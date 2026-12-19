# A category with one thing in it is that thing (2026-12-18, branch `feat/one-thing-inside`)

Change 2 of the file pie proposal, approved by the maintainer. The file, folder and image-file pies, in Dolphin and from the desktop.

- **Before:** Info, Remove and Share each opened a pie with a single slice, one press more and 110 to 220 px further, with Move to Trash at its top.
- **Now:** the category's slice is that one thing, in the same place, with the category's id (so edited layouts and slot places stay). Info runs Properties, Remove is the Trash, pulled past the rim from the first ring, and Share opens its targets. With a second thing in it, the category opens again.
  - It has the thing's name. With the category's own default it keeps the category's glyph; another lone thing brings its own (Compress alone in Organize is Compress).
  - An app's submenu alone in a category opens there, under its own name.
  - Share…, Compress and Favorite (decision 33) with a single entry are that entry: Favorite in Mark is Add to Places.
- **Delete on the desktop** (`ShowFileActions`): beside Move to trash only where KDE's own setting asks for it (`kdeglobals` `[KDE]` `ShowDeleteCommand`, as Dolphin does), or where there is no trash. `FileTarget::showDelete`.
- **Tests:** `core.filepie`, `core.ringicons`; e2e `files` and `dialog` check the categories by id.

## Open points

- The text, link, app icon and game pies have categories with one thing in them too (Copy in a text selection). They are as before: the proposal was about files.

## Interface needs

None.
