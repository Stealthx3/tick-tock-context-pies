# The classic list carries separators, sections and radio rows (2026-12-17, branch `list-separators-radios`)

Round 33, fault 2 from the maintainer's use of the installed build: the Shift+right-click list works but lacks its look. Rule 2.42 and plate p. 60 (artbook ed. 5.17) draw separators as rows of ticks with a section's name on them, and a radio group as rows with radio dots. The translator kept separators and sections but could not write them: menu format 2 had no field for them until tick-tock-pie-engine#130.

- **The classic list (`TranslateOptions::appOrder`):**
  - A separator or named section before an item is written on it, as the format's `separator` and `section`.
  - A radio group's options are each a row of their own in the app's order, `radio` with `checked` on the current choice; a lone radio option too. The group's separator or section goes on its first option.
  - Check items stay flip rows (check boxes).
- **A pie** writes none of these (they stay on its slices, `inAppOrder` false). Its slices are placed by rule (anchored verbs, slot memory), not in the app's order, so a separator there would sit between slices it never separated. A radio group stays one slice (rule 2.27). Rule 2.25's rim ticks and section arcs are not drawn by any look yet.
- `docs/translation.md` updated.
- **Tests:** `core.translation` `classicListSeparatorsAndRadios` checks the ids in the app's order, the separator and section flags, the radio rows and their states, a lone option, the document's keys, the engine reading it without warnings, and none of it in the pie. e2e `qtbridge` (`list-in-the-apps-order`) passes unchanged; all 17 non-e2e tests pass, against tick-tock-pie-engine#130 and tick-tock-themes#173, on Arch.

## Open points

- A section at the very top of a menu has no row before it, so the list shows no separator row there and its name is not drawn.

## Interface needs

- **tick-tock-pie-engine#130 must merge first:** an engine without it warns about `separator`, `section` and `radio`, and the core tests here require a document the engine reads without warnings.
- tick-tock-themes' themed list (branch `themed-list-look`) draws them.
