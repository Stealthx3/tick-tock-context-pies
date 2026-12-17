# From a context pie to the home pie, in place (2026-12-16, branch `context-to-home`)

The approved motion study of the same name, with tick-tock-home-search's and tick-tock-themes' parts.

- A click on the hub folds this pie's slices into it at once (`ContextPie.giveWay()`). The empty disc stays until the home pie answers that it is on the screen (`SwapFromContext`), and then goes. At the latest it goes after 2.5 s.
- Only where the home pie's disc will be at the same place: one whole pie with its hub. A chain of submenus, a ring round content and the classic list close as before.
- The app whose menu it is hears "closed" only when the home pie closes without a way back, as before: while this pie gives way, its own release of `org.ticktock.ActivePie` does not count as that.
- **If home does not open,** the same pie is there again (`ReopenLast`), and its app's menu is still open. With an older home pie or look everything is as before.
- The other way, a context pie in the home pie's place, no longer gets KWin's own opening effect over the disc either (the scope `utility`).
- **Tests:** `e2e.context`: the disc waits for a home pie that is slow, goes when it answers, and the pie is back when home refuses. With a look that has no `swapHolds` that part is left out; with one, leaving it out is a failure.

## Open points

- Back from the home pie ("← notes.txt") is not in the study: there the pies still change as before.
