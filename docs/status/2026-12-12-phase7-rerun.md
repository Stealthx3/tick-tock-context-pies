# Phase 7, second pass: in review (branch `phase7-rerun`)

- On the Dell, nested, every repository at its main of 2026-12-11: `ctest -R '^tick-tock-context-pies\.' --no-tests=error` gives 30 of 30, the 14 e2e among them (`docs/exit-check.md`, re-run).
- 7.1: the pie engine's AT-SPI survey passes for a pie and for the list form. The list's window was named "– context pie"; it is now "<target> – context menu". The e2e checks the title on every `realapps` path, the `qtbridge` list and the title-bar list.
- 7.2: `files` brings the host back in 1.5 s, an action runs, and the loop guard holds.
- 7.5: cp-menubar matches, re-checked. cp-fallback still differs: no header and no check box in the list; routed to the pie engine and themes. `qtbridge` now snapshots the list.
- Follow-up F-2 (milestone check): Kate's editor menu (dumped on the Dell) has Cut, Copy and Paste at the top level but no Select All anywhere, so `textItemMenu()` must match it another way (for example Cut, Copy and Paste at the top level). Not done here.
- Follow-up for tick-tock-pie-engine: the list form's root panel is still named "Pie menu".
