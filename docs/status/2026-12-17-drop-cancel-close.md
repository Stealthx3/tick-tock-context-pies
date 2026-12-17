# The drop menu's Cancel wears Close's X (2026-12-17, branch `drop-cancel-close`)

Round 33 follow-up to #124. The maintainer's answer to its open points (2026-12-17): of the suggested stand-ins only one, the drop menu's Cancel as `tt-close`, the X the artbook draws for Close and Dismiss. Edit keeps the copy icon (artbook 5.17 over audit F-13).

- `artbookIcon()`: an action named `process-stop` whose label is Cancel (KIO's drop menu) wears `tt-close`. Another `process-stop` (a Stop) keeps the app's icon.
- Still the apps' icons until the glyph set covers them (the maintainer): Copy To, Properties, Duplicate, Copy Location; also Link Here and Link To….
- Test: `core.ringicons` checks the drop menu's Cancel is `tt-close` and that a Stop keeps `process-stop`.

## Open points

- None new. The glyphs the artbook lacks are listed in `2026-12-17-ring-artbook-icons.md`.

## Interface needs

None: `tt-close` is in tick-tock-themes main.
