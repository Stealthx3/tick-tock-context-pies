# Cross-repo follow-ups after pins round 22: in review (branch `cross-repo-followups`)

The three follow-ups the integration session sent to every component, in one PR.

## Strict string casts

- The top-level `CMakeLists.txt` defines `QT_NO_CAST_FROM_ASCII`, `QT_NO_CAST_TO_ASCII` and `QT_NO_URL_CAST_FROM_STRING` for every target, tests included. It sets them itself, so they no longer depend on ECM's compiler-settings level.
- ECM's `KDECompilerSettings` already set all three for this project: all 68 of its C++ objects in the Dell's integration build had them. So the build flags nothing new, and no `.arg()` on a char array or implicit `const char *` cast is left.

## Settings a lost change signal could leave stale (tick-tock-table#117)

- `[ContextMenus]` `Style`, `ListApps`, `ForgetSlices`, `ForgetAfterOpenings` and `ForgetAfterDays` are read through `ContextMenuSettings::self()->load()` at every opening. `load()` reads from disk (`KCoreConfigSkeleton`), not from the cached object.
- `[Layouts]` and `[Home] TypeToSearch` call `reparseConfiguration()` at each opening or key.
- No code change was needed: no setting the host owns waits on `ConfigChanged`.
- The e2e already writes these keys with no change signal: `qtbridge`'s settings step writes the file, and the forgetting, layout and type-to-search steps use plain `kwriteconfig6`. Each then checks the reread on the next opening; a comment in `qtbridge` now says so.
- The only signal-driven setting is the animation speed (`[Animation] AllEffects`, `[Controls] ControlsSpeed`). It comes from tick-tock-controls' `AnimationSpeed`; the host doesn't read it. The e2e sends that signal itself with `gdbus emit` (`write_notify`), not through `kwriteconfig6 --notify`.

## Status entries

- From this PR on, each PR adds its own file here, `docs/status/<YYYY-MM-DD>-<short-branch>.md`, and `docs/status.md` is no longer added to. Its older sections stay where they are.
- tick-tock-context-pies#112 (the qtbridge Menu key race, listed in `docs/status.md` as in review) has merged.
- `CLAUDE.md`: the maintainer approved this in this session. Four lines changed: the rule line and the end-of-session step now name the per-PR entry file, and the start-of-session steps read `docs/status/` alongside `docs/status.md`.
