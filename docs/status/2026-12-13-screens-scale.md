# Pie surfaces on mixed-scale screens: in review (branch `screens-scale`)

RC audit (2026-12-13), after the pie engine thread found surfaces on a 1.25 output drawn at KWin's buffer scale of 2 and downscaled.

- **Bound to the right output:** every pie gets a new window, created hidden and bound with `setScreen` to the screen under its point before layer-shell is set up and the window shown. A pie on another screen is a new surface on that screen. Unchanged; now tested.
- **Drawn at the output's scale:** on a 1.25 output the surface's device pixel ratio is 1.25. Qt can only report that through `wp_fractional_scale_v1` with a viewport, so nothing is drawn at 2 and downscaled. The host logs the output and ratio on each pie's first frame. New test properties `SurfaceScreen` and `SurfaceScale`.
- **e2e `screens`:** two 1920×1080 virtual outputs, laid out by `kscreen-doctor` as the workstation's: the first at (0, 72), the second at scale 1.25 (1536×864 logical) at (1920, 0). A pie opens on each, bound to it at its scale, and runs an action on the scaled one. Passed on the Dell (nested).
- Where `kscreen-doctor` is missing (a CI image without it), the case logs an info line and leaves out the layout and 1.25 checks. The screen-binding checks still run.
