# More holds every entry, in every built-in pie (2026-12-18, branch `feat/more-everywhere`)

The maintainer's answer to the open point of `feat/common-actions-first` (`docs/decisions.md` 28).

- **Before:** More in a category pie held only what fits no category, so on most files it was a dead slice.
- **Now** it holds every entry of the pie, those in its categories included, A to Z: `fillMore()` in `src/core/categoryparts.h`, for the file, folder, image, text-selection, link, app-icon and game-tile pies (the pie on empty space does the same itself). An entry with entries of its own, such as Compress or Share…, is one entry.
- **The Trash** and whatever else has to be pulled opens a small pie of its own from the reel, as in long menus (`forReel()`).
- **Typing into the pie** finds each entry once: the host leaves out of More what the pie has elsewhere, by what it does (`withoutRepeats()`), not by its id.
- **Tests:** `core.*` of all seven pies (`tests/morecheck.h`).

## Open points

- With eight entries or fewer (a link, an app icon) More opens as a pie, not a reel.

## Interface needs

- tick-tock-controls: the reel's hub shows the marked entry's whole name (its branch `feat/reel-full-names`), since "Move to Trash" and "Move to New Folder…" are cut to the same on the rim.
