# One stroke from an app: hold, move, let go (2026-12-18, branch `feat/one-stroke`)

Change 4 of the file pie proposal, approved by the maintainer (rule 2.17).

- **Before:** the right button held, moved onto a slice and let go there chose nothing. The press belongs to the app, so the compositor gave its moves and its release to the app, and the pie opened as if clicked.
- **Now** the Qt bridge passes them on (`src/qtbridge/heldstroke.h`, `Stroke()` in `docs/dbus-api.md`) and the host gives them to the pie as the press that summoned it. Let go over a slice, it is chosen; over one with more inside, that opens under the pointer; out over the rim of the Trash or Quit, it is pulled. Let go before the pie is even open, the direction counts.
- **A click stays a click:** up to 24 px of movement (PLACEHOLDER) the pie stays open and nothing is chosen.
- The pie of a held press opens where the button went down, not where the pointer is by the time KWin answers.
- The classic list takes the stroke too.
- **Tests:** e2e `qtbridge`: a stroke, a flick, a submenu, a click that shakes.

## Open points

- Only menus that come over the Qt bridge. The desktop's file pies (`ShowFileActions`) and the title bar's window pie are summoned by other processes, which would have to pass the press on the same way.

## Interface needs

- None for other projects. New between the Qt bridge and this host: `x-ticktock-held` and `Stroke(s, i, i, b, b)`.
