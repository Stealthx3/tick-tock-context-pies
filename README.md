# tick-tock-context-pies

Context pies for Tick-Tock, the pie-driven shell for KDE Plasma. Release 1, component 5.

Part of the Tick-Tock release 1 candidate: install the [.deb from tick-tock-shell](https://github.com/Stealthx3/tick-tock-shell/releases/tag/v0.1.0-rc.20261212).

Translating every readable menu into one model; slice count, anchored verbs, sections and states; the hollow ring; the classic list; the window pie and the menu-bar pie. The context pie atlas is the build list.

| | |
|---|---|
| Depends on | tick-tock-pie-engine, tick-tock-input, tick-tock-controls. |
| Builds on | KFileItemActions and service menus, Plasma contextual actions, DBusMenu, the appmenu protocol, a Tick-Tock Qt platform theme plugin. |
| First prototype | Tray menus over DBusMenu and file actions from KFileItemActions as context pies. |
| Done when | Every readable source opens as a pie, and slices keep their places across uses of the same app. |
| Check first | The Qt platform theme bridge for Qt Widgets and Qt Quick menus; the KWin title bar hook. |
| Design sources | Artbook rules 2.17 to 2.43 (pp. 47 to 57) and the atlas (ch. 3, pp. 63 to 80); case study pp. 42 to 45. |

## Release 1 candidate, as it runs today

Screenshots from the release 1 candidate in a nested KWin session (KDE Plasma 6, the Ember theme), with real KDE apps.

<table>
<tr>
<td width="50%"><img src="docs/readme/file-pie.jpg" alt="Dolphin with a file's context pie open as a hollow ring around the file's icon, the file's name on a plate below it."></td>
<td width="50%"><img src="docs/readme/window-pie.jpg" alt="KCalc with the window pie fanned down from its title bar: maximize, keep on top, tile, move to, close and minimize."></td>
</tr>
<tr>
<td><sub><b>The file pie.</b> A right-click on a file in Dolphin opens its menu as eight categories in fixed places, as a hollow ring around the icon.</sub></td>
<td><sub><b>The window pie.</b> A right-click on a title bar opens the window's actions as a pie, in place of KWin's window menu.</sub></td>
</tr>
</table>

## Roadmap

Tick-Tock grows one form factor at a time, on the same pie engine. Every release keeps the earlier ones working.

| Release | What it adds | First hardware |
|---|---|---|
| **Release 1** (release candidate now) | The desktop and laptop shell on KDE Plasma 6 (Wayland): the home pie and search, controls inside the pie, context pies, the Timepiece, notifications, the window overview, the Table and widgets, and themes. Mouse, touchpad, keyboard, pen and touch screen. Shipped as a `.deb` for Ubuntu 26.04. | A Linux desktop and a 2016 laptop as the low-end floor |
| **Release 1.5** | Gestures and game controllers on the desktop: shared hold timings, a gesture vocabulary in the input layer, and SDL3 controllers working alongside KWin. | The same machines, plus a desktop controller |
| **Release 2** | PC handhelds: a 10-foot-friendly layout driven by the controls and the touch screen. | Steam Deck |
| **Release 3** | The living room: TV and remote, with a game mode. | A home theater PC |
| **Release 4** | Tablets. | A Linux tablet |
| **Later** | Phones, watches and XR, on thin hosts around the same portable core. | |

Alongside the releases, **Tick-Tock OS** is planned: an Ubuntu 26.04 LTS based distribution with Tick-Tock as its default session, starting after the first package release.

License: GPL-2.0-or-later.

Visibility: public on GitHub (decided 29 Nov 2026) until the project owner says otherwise.
