# The Context slice on a second, scaled screen: tested (branch `screens-context`)

- RC check (2026-12-13): on the workstation, home sent `ShowContextAt(3311, 670)`, a global point on DP-2 (scale 1.25 at 1920,0), and the host answered "Context: no window there".
- The lookup works in global logical coordinates, with no fix needed. KWin's script compares the point with each window's `frameGeometry`, which is global and logical on any output; nothing is per output or in device pixels.
- e2e `screens` now proves it on the two-output layout (the second at scale 1.25):
  - a window moved to (2800, 420) on the second screen;
  - `ShowContextAt` at 3311,670 opens a bridged Qt app's own menu there, bound to that output;
  - the same for an app without the bridge opens its window pie (#117).
- So the live "no window there" most likely means no usable window was under that point: the wallpaper, or a window that isn't a normal window or dialog. Since #117, a window without a readable menu gives its window pie instead.
