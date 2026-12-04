# Artbook walk: context pies (release plan 7.5)

2026-12-04. Plates `cp-*` (mockups v2) against this project's menu documents, rendered in Ember with tick-tock-themes' `render-state` (themes#66 branch, in the lab, offscreen, 600 × 600). A written rule wins over a plate. Rendered: file pie, folder background menu, window pie. The other plates are judged from the rules, code and tests, not seen side by side. The game-tile render failed to produce a picture.

## Plates

| Plate | Result |
|---|---|
| cp-translate | Differs, by decision: the file pie is eight categories (decisions 3, 4), not the app's items plus More. The artbook needs the update. |
| cp-stable | Same difference. Slot stability itself matches (tests). |
| cp-states | Matches: checks, radio group as one slice, dimmed item in its slot. Missing: section tick and amber arc (rule 2.25; the menu format work waits, decision 38). Look: see "Routed". |
| cp-overflow | Differs, by rule: past eight is an A to Z reel (rule 2.21), not seven and More. Plate against rule 2.21: for the artbook. |
| cp-menubar | Matches in behaviour (e2e `menubar`: pointer, one slice per menu, app order). Not rendered. |
| cp-tray | Matches in model (checks, radio ring, Quit pulled at the bottom). The fan from the icon is The Timepiece's. Not rendered. |
| cp-keys | Quick-select chips and arrow stepping are the engine's; shortcuts reach it in the documents. Not checked here: Alt+letter for slices without one. |
| cp-phone | Child rings on small screens: release 4; not checked. |
| cp-thumb | Hollow ring and layout match the approved game-tile pie (unit test). Not rendered. |
| cp-fallback | Themed list on Shift+right-click matches (e2e). Header, tick rows and radio dots are the engine's and theme's. |
| cp-sources | Diagram. Qt, DBusMenu, KFileItemActions, window and menu-bar sources are built; GTK and Electron stay their own lists. |

## Placeholders seen

- Category names and icons, the "Empty" gap slot, hub names for untitled targets.
- Categories with no artbook icon keep Breeze icons or text: Organize (shows text), Mark, Remove, Edit, More, Look up, Paste, Cut, Format, Select, Save, Manage.

## Fixed in this walk

Shell icons for standard verbs are the artbook's (`tt-copy`, `tt-delete`, `tt-quit`), and so are the file pie's built-ins and Share, Search, Favorite, Info and Uninstall where this project draws them. The window pie and category slices were done in #62. All need themes#66 for the icons to exist.

## Routed

- Themes: the plates label every slice under its icon; the render shows a label on the aimed slice only.
- Themes: the plates draw a flip slice's switch and a radio hint on the slice; check the render of checked and radio slices.

## Needs a decision

- Icons for the categories with no `ICON_FOR` label. Recommended: Organize `tt-moveto`, Mark `tt-favorite`, Remove `tt-delete`, Edit `tt-copy`, Look up `tt-search`.
- cp-translate, cp-stable and cp-overflow should be redrawn to the decisions and rule 2.21.

## Motion

This project draws no motion of its own: the pie engine and tick-tock-controls do. None was compared frame by frame here.

| Study | Owner | State here |
|---|---|---|
| Hollow ring over a thumbnail; the opening and the edge | engine | Used (ring calls tested) |
| Check items | engine and controls | Used (flip slices, pie stays open) |
| The themed list | engine | Used |
| Actions a target can't do dim in place | engine | Used (dimmed slots) |
| Animation speed setting | controls | Followed (`motionScale`, tested) |
