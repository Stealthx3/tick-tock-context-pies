# Patches waiting for upstream

The standing rules allow a temporary patch here only while its change is an upstream merge request, linked below (KDE foundations, pp. 9 and 11). Nothing in Tick-Tock builds from this folder; until KWin carries the change, the compiled stopgap is `src/kwinplugin` (`docs/decisions.md` 2).

| Patch | Project | Merge request | State |
|---|---|---|---|
| `kwin/0001-scripting-windowMenuRequested.patch` | KWin, against master (checked: applies to 6b0d564, 2026-11-30) | Not filed yet: the maintainer files it under their own KDE account. The text is in `kwin/0001-scripting-windowMenuRequested.md`. | **Ready to file.** Built and tested through its backport on `Plasma/6.8` (d54aba0) with `kwin/build-and-test.sh`: KWin's scripting tests, including the new `testScriptingWindowMenu`, pass 5/5. Master itself needs unreleased kglobalaccel and KDecoration, so KDE's CI builds that. |
| `kwin/0001-scripting-windowMenuRequested-plasma-6.8.patch` | KWin `Plasma/6.8` | — | The same change on the release branch, for building it in the lab. |
