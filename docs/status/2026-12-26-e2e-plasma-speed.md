# e2e menu sets Plasma's animation speed (2026-12-26, branch `test/e2e-plasma-speed`)

The menu case read `motion-scale-standard` as 2, not 1, on the mains of 2026-12-26 (both Ubuntu images). Cause: since tick-tock-themes#200, each ThemeSettings that is created copies `[Animation] AllEffects` once into Plasma's kdeglobals `[KDE] AnimationDurationFactor` and sets `[Animation] MovedToPlasma=true`. After that, AllEffects is ignored, as the settings conventions say. The case wrote `AllEffects=slower` for the fold check, and the pie opened after it loaded tick-tock-themes, which copied 2 into Plasma's key. Every later AllEffects write then had no effect. The controls' AnimationSpeed (tick-tock-controls#121) and the pie engine read it correctly.

- **Change (test only):** a `plasma_speed` helper writes and announces kdeglobals `[KDE] AnimationDurationFactor`, as Plasma's Animations page does (`--delete` is 1x, as Plasma stores it). The fold check uses 2. The speed loop uses no key for standard, 2 for slower, and `[Controls] ControlsSpeed` for faster as before. The key is removed after the loop. `docs/status.md`'s host line names the new source.
- **Runs:** the whole-shell build (tick-tock-shell main, every component at its main of 2026-12-26, this branch as context-pies) in the shell CI's Ubuntu 26.04 image (podman, `libkf6globalaccel-dev` added). The old script fails exactly as reported (`motion-scale-standard want 'double 1' got 'double 2'`); this one passes. Not run on the 26.10 image (the change does not depend on the image).

Open points: none. Interface needs: none.
