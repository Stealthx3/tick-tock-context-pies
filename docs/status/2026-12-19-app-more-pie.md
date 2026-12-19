# The app pie's test takes More as a pie or a reel (2026-12-19, branch `fix/app-more-pie`)

More holds every entry of the pie since `feat/more-everywhere`, and opens as a pie with eight entries or fewer, else as a reel. e2e `app` expected a reel, but how many entries an app has depends on what is installed, and on all three of `tick-tock-shell`'s legs it was a pie. The test now takes either.

## Open points

None.

## Interface needs

None.
