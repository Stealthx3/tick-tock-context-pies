# Open opens several files (2026-12-18, branch `fix/open-several`)

With several files of different kinds selected, the file pie's Open asked "Choose Application" instead of opening them, and the action that does open them sat next to it (on the desktop as a second "Open").

- **The cause:** for one file KIO names its "Open with <app>" `openwith`, and the pie takes that as Open. For several kinds it gives that name to "Open With…", which asks for an app, and leaves the one before it ("Open", each with its own app, or "Open with <app>") without a name.
- **The fix, in the core (`filePie()`):** the unnamed entry right before KIO's "Open With…" is Open. "Open With…" stays inside, under its own name. Where it is all there is (KDE's file dialog), it is still the default, but says "Open With…" rather than "Open"; the desktop's file pie then uses its own Open.
- **Tests:** `core.filepie`, several files as Dolphin and the desktop offer them, and the file dialog's label. Checked with Dolphin 26.08 on the Dell.

## Open points

None.

## Interface needs

None.
