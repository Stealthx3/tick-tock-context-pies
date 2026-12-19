# Artbook walk: context pies (release plan 7.5)

2026-12-04. Plates `cp-*` (mockups v2) against this project's menu documents, rendered in Ember with tick-tock-themes' `render-state` (themes main, in the lab, offscreen, 600 × 600). A written rule wins over a plate. The tool draws no hollow ring and no list form, so those two were not rendered as such.

## Plates

| Plate | Rendered | Result |
|---|---|---|
| cp-translate | yes | **Decided** (decisions 3, 4, 7 in docs/decisions.md; the maintainer's file pie of eight categories). Re-checked 2026-12-06. |
| cp-stable | yes | **Decided** (decisions 3, 4); the two files keep every slot, as the plate means. Re-checked 2026-12-06 (e2e `files`, core `translation`). |
| cp-overflow | yes | Differs by rule 2.21: past eight opens as a list of every item, not seven and More. Rule 2.21 says an A to Z reel; the render tool shows a plain list in app order: to check in a live session. **2026-12-06: still differs.** Past eight, the translation keeps the app's order and the engine's reel sorts A to Z only for the file pie's More (decision 7); a plain menu past eight is not an A to Z reel in the lab. Needs a live check and, if it differs, a pie-engine request (reel for any ninth-and-later slices). **2026-12-18:** as the plate now, seven and More (`docs/decisions.md` 26), with every entry in More's A to Z reel; a pure list stays a reel. |
| cp-states | yes | Checks, dimmed slot and radio group are there. **Still differs (2026-12-06):** section tick and arc (rule 2.25) wait on the menu format (interface need, unchanged). Checked slices show as filled, not the plate's switch (themes). |
| cp-keys | yes | Slots match in kind; no combination chips (opened by pointer in the tool). **Not confirmed (2026-12-06):** the render tool cannot open by keys, so the combination chips are a hand check on the sheet (open a pie with Menu or Alt and look). |
| cp-menubar | yes | Matches: one slice per menu, app order. **Re-checked 2026-12-12** after the audit kept Qt apps' menu bars in their windows (#106): e2e `menubar` on the Dell, the bar stays in the window and the Alt pie still has one slice per menu in app order, through the global menu and through the bridge. |
| cp-tray | yes | Model matches, Quit at the bottom. The fan from the icon is The Timepiece's. |
| cp-phone | yes (child ring) | Found and fixed: a radio-only submenu nested its choices one level too deep. |
| cp-thumb | layout only | Eight game categories as approved; the hollow ring is tested (unit tests), not rendered. |
| cp-fallback | snapshot | **Re-checked 2026-12-12** (e2e `qtbridge` snapshot of the list, Dell nested): matches in the app's order, the pie's theme, and the pull (Quit) tinted. **Still differs** from rule 2.42: no header naming the target, and a check item (Wrap lines, on) shows no check box. Both are drawn by the pie engine's list look, so they are routed to tick-tock-pie-engine and tick-tock-themes. Shift on real apps gives the list (e2e `realapps`), and the list's window is named as a menu for screen readers (fixed here). |
| cp-sources | no | A diagram. |

## Placeholders seen

- Category names and icons, the "Empty" gap slot, hub names for untitled targets.
- Categories with no artbook icon keep Breeze icons or text: Organize (shows text), Mark, Remove, Edit, More, Look up, Paste, Cut, Format, Select, Save, Manage.

## Fixed in this walk

Shell icons for standard verbs are the artbook's (`tt-copy`, `tt-delete`, `tt-quit`), and so are the file pie's built-ins and Share, Search, Favorite, Info and Uninstall where this project draws them. The window pie and category slices were done in #62. All need themes#66 for the icons to exist.

## Routed

- Themes: the plates label every slice under its icon; the render shows a label on the aimed slice only.
- Themes: the plates draw a flip slice's switch and a radio hint on the slice; check the render of checked and radio slices.
- Pie engine and themes (2026-12-12): the classic list has no header naming the target and draws no check box for a check item (rule 2.42).

## Decided

- Categories with no artbook label (integration session's default, 2026-12-04, the maintainer can change it): Organize `tt-moveto`, Mark `tt-favorite`, Remove `tt-delete`, Edit `tt-copy`, Look up `tt-search`. The app-icon pie's Edit keeps its own (it edits the launcher).
- cp-translate, cp-stable, cp-overflow are not redrawn: rules win.

## Motion

This project draws no motion: the pie engine's look and tick-tock-controls do. Compared with `motion-brief.md` ("Timing", shown values) and `motion-studies.html`, by reading the engine's look.

| Motion | Study | Built | Result |
|---|---|---|---|
| Bloom out of the hub | 280 ms, 55 % to 100 %, ease-out, fading in | 280 ms, 0.55 to 1, OutCubic, fade | matches |
| Close (bloom in reverse) | 220 ms, ease-in | the look's (engine#57); the host waits for `closeFinished` | host fixed; look timing not re-measured |
| Aimed fill / drain | 120 / 180 ms | 120 / 180 ms | matches |
| Rim flash on crossing a slice | 320 ms | none found | missing (engine) |
| Submenu / restored level | not in the brief's table | 200 ms pause, 280 ms bloom | not compared |
| Flip (check items) | no number found | 360 ms, ease in then out | not compared |
| Themed list; dim in place; hollow ring opening | no numbers found | engine | not compared |
| Animation speed setting | each effect and a master | followed | matches |
