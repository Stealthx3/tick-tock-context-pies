# Sort by and View have Ember's glyphs (2026-12-18, branch `feat/sort-view-icons`)

The maintainer picked "B for both": two arrows for Sort by (`tt-sort`), a window split into panes for View (`tt-view`). The pie on a folder's empty space names them, in `src/core/viewpie.cpp` and its descriptor `folder-view.json`, instead of Breeze's `view-sort` and `view-list-icons`. The entries inside keep the app's icons.

- **Test:** `core.viewpie`.

## Interface needs

- tick-tock-themes#188, which has the two glyphs. Pin them together: without it the two slices have no icon.
