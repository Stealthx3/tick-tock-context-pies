# The Menu key's pie starts unaimed (2026-12-18, branch `fix/resting-pointer`)

Opened with the Menu key or Shift+F10, the pie pointed at the slice nearest the mouse, wherever that was left, and the arrow keys went on from there. The host now tells `ContextPie` (`openedByKey()`), which tells tick-tock-input's `PieInputArea`, that the pointer it will find is only resting. The first arrow goes to the first slice again.

- **Test:** e2e `qtbridge`, `keyboard-starts-at-the-first-slice`.

## Open points

None.

## Interface needs

- tick-tock-input#62 (`PieInputArea.openedByKey()`). Without it nothing changes, and the new check fails.
