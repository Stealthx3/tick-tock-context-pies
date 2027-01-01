# A finger's hold on the Table chooses in one stroke (2027-01-01, branch `feat/table-stroke`)

Rules 2.17 and 2.18, approved by the maintainer. The Table's half is tick-tock-table#149; this is the other.

- **New calls:** `ExpectStroke` and `CancelStroke`, beside `Stroke` (`docs/dbus-api.md`, "A stroke from another program"). A finger held on an app icon or a file on the Table opens its pie; slid and lifted, it chooses the slice there. Lifted in place, the pie stays open for taps.
- **Neither finger chooses** once a second one lands on the pie: the stroke ends, that touch is kept from the pie until it lifts (`src/host/secondfinger.h`), and the pie stays open.
- **No stroke outlives its pie or its caller.** An expected one is forgotten after 2 s (PLACEHOLDER; the Table asks right after), when its call opens nothing, when another pie opens first, or when its caller leaves the bus.
- **The Qt bridge's and the title bar's strokes are as before.** An expected stroke is kept apart until its pie is open, so it takes nothing from one that is going on.
- **The classic list** takes the stroke too.
- As with a title bar, the mouse aims nothing in a pie a finger opened until it moves.

**Tests:** `host.secondfinger`, the e2e case `tablestroke` (a stand-in for the Table that keeps the touch, in a nested KWin with simulated touch) and, in `screens`, a stroke on a screen at scale 1.25. Runs: see the pull request.

Open points:
- Nothing here ran on a real touch screen.
- A pie that opens long after the lift still counts the stroke, as from the title bar. There is no limit on how late that may be.

Interface needs: none. tick-tock-table already sends these calls; without this change its pies open as clicked.
