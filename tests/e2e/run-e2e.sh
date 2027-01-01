#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Milestone M5's exit check for context pies, end to end in a headless nested
# KWin (kwin_wayland --virtual, 1366x768 like the Dell's screen at scale 1;
# TICKTOCK_TEST_WIDTH and TICKTOCK_TEST_HEIGHT change it). One case per run:
#   tray   a tray app's own menu (KStatusNotifierItem over DBusMenu) opens as
#          a pie: Mute flips and the pie stays open, Open reaches the app,
#          Quit is pulled past the rim. The app runs again with its menu in
#          another order and without Mute: every slice keeps its place, Mute
#          dimmed in its slot, and Settings still reaches the app. Another
#          app's "Quit <its name>", with no icon, is pulled the same way.
#   traylive  a tray app changes its menu while its pie is open: labels, a
#          check, an entry disabled, gone or new, many times a second; the pie
#          follows with no slice moved, and reads it a few times a second.
#   files  a file's pie as eight categories (Open, Share, Organize, Mark,
#          Remove, Info, Edit, More) with KFileItemActions sorted in: Open with
#          the preferred app at the top and a service menu action; choosing
#          the service menu runs it; a second opening keeps the places.
#   menu   the dynamic fallback pie (task 5): any element's own DBusMenu,
#          here the same tray app's menu through ShowMenu.
#   ungroup  the window pie's Ungroup follows tick-tock-windows' Grouped(s) → b
#          (a stand-in service): enabled for a grouped window, else dimmed.
#   app    the app-icon pie (atlas p. 70): ShowAppActions opens an app's six
#          categories from its desktop entry; Open and its jump list run.
#   context  the Context slice (rule 1.5): ShowContextAt opens a Qt app's
#          context pie at a point (or its focused item), its hub leads home.
#   menubar  the menu-bar pie (rule 2.36): an app's menu bar, exported over the
#          appmenu protocol, opens at the pointer on the (stood-in) Alt-tap,
#          one slice per top-level menu; a window with none opens nothing.
#   menubartoggle  the window pie's Menu bar item: offered for a Qt app with
#          the bridge, it hides and shows the app's menu bar (with the app's
#          own Show Menubar action where it has one); hidden, the Alt menu-bar
#          pie still opens it; no item without the bridge or without a bar.
#   qtbridge  the Qt platform theme bridge (prototype): a Qt Widgets app's
#          QMenu::exec() context menu opens as a pie at the pointer, with ids
#          from object names and a late submenu; choosing returns the action
#          from exec(); a flip keeps it open; dismissing returns none.
#   longmenu  menus of more than eight entries (rule 2.21): a Qt app's
#          right-click menu, its tray menu and its menu bar open as a pie of
#          the most common ones and More, the A to Z reel of all of them; a
#          switch shows one state in both; Delete from the reel opens its own
#          pie, where a click runs nothing and the pull past the rim does;
#          recent boards, a pure list, stay a reel.
#   bridgesession  the Qt bridge set for the whole session, as the Tick-Tock
#          session does (tick-tock-shell#26): it stays off in KWin; with no
#          host an app keeps its own menu; it does not slow an app's start;
#          and, where Dolphin is installed, Dolphin's menus open as pies.
#   titlebarscript  the same through KWin's windowMenuRequested scripting
#          signal (patches/kwin/0001) and src/kwinscript, with no plugin: run
#          by hand with TICKTOCK_KWIN_BINARY=<a patched kwin_wayland> and
#          TICKTOCK_KWIN_SCRIPT=<src/kwinscript/contents/code/main.js>.
#   screens  two screens laid out as the workstation's (one at scale 1.25): a
#          pie opens on the screen its point is on, bound to it at its scale, and
#          its slices take input there (audit F-06).
#   newwindow  a window that opens while a pie is up (from the Menu key in a
#          Qt app with the bridge): the pie takes the keyboard back, Esc closes
#          it, and the new window is active again after; the Menu key opened
#          one pie, once.
#   paste  Paste, Cut and Copy chosen in a Qt app's pie (the Qt bridge) reach
#          the clipboard: the choice runs once the app has the keyboard back,
#          as Wayland offers an app the clipboard only then; also with the
#          animations at half speed (the pie takes longer to go), and in
#          Konsole's terminal where Konsole is installed.
#   keyboard  the text pie's Show keyboard: in More where KWin has an
#          on-screen keyboard (a stand-in for KWin's /VirtualKeyboard), not
#          without one; it asks for the keyboard once the app's window has the
#          keyboard back, turns it on first where it was off (KWin 6.6's
#          shape) or sets mode 2 (6.7's), and puts that back when Hide
#          keyboard hides it; also with the animations at half speed.
#   titlebar  the title bar's context trigger (KWin plugin ticktock-titlebar):
#          a right-click on a window's title bar, and Alt+F3, open the window
#          pie naming the window, in place of KWin's window menu.
#   titlebartouch  a finger on a title bar, with the input matrix only where
#          tick-tock-input installs it (no TICKTOCK_INPUT_MATRIX, as in a real
#          session): a hold opens the window pie; lifted in place the pie stays
#          for taps; hold, slide and lift choose in one stroke, and Close still
#          needs its pull; moved sooner, the window moves or tiles as KWin
#          does; a second finger or a lost touch chooses nothing; a title bar
#          button stays one; and every other input's trigger still opens one
#          pie, once.
#   titlebarrings  the same pie with a PC handheld's rows of the input matrix:
#          a finger's submenu is a child ring, by taps and in one stroke.
#          Skips (exit 77) with an input module without those rows.
#   tablerings  a finger's hold on the Table with the same rows: its submenus
#          are child rings too. Skips likewise.
#   tablestroke  a finger held on an app icon or a file on the Table (a
#          stand-in that keeps the touch and passes it on: ExpectStroke, Stroke,
#          CancelStroke): hold, slide and lift choose in one stroke; lifted in
#          place the pie stays for taps; a second finger or a lost touch chooses
#          nothing; an expected stroke that is late, or whose caller is gone,
#          reaches no later pie; a pie that opens after the lift, the classic
#          list, and the title bar's stroke beside it.
# The pointer is driven through KWin's fake-input protocol; the host's state
# is read from its D-Bus object (org.ticktock.ContextPies).
#
# Usage: run-e2e.sh <case> <tick-tock-context-pies> <qml import path>
#                   <fake-input> <trayapp> <e2e folder>
# TICKTOCK_TEST_KEEP=<dir> keeps the logs and snapshots there; TICKTOCK_TEST_GDB=1
# runs the host under gdb, for a backtrace in app.log.
set -u
CASE="$1"; APP="$2"; QMLPATH="$3"; FAKE="$4"; TRAYAPP="$5"; E2E="$6"; NOCORE="${7:-}"

if [ -n "${TICKTOCK_TEST_KEEP:-}" ]; then
    home="$TICKTOCK_TEST_KEEP/$CASE"; rm -rf "$home"; mkdir -p "$home"
else
    home=$(mktemp -d); trap 'rm -rf "$home"' EXIT
fi
mkdir -p "$home/config" "$home/data" "$home/state"
# The runtime folder holds sockets (KIO's workers among them), whose paths a
# Unix socket limits to 108 bytes: keep it short, in /tmp, whatever $home is.
runtime=$(mktemp -d /tmp/tt-rt.XXXXXX)
ln -s "$runtime" "$home/runtime"
# The bridge for the whole session, KWin included (tick-tock-shell#26).
if [ "$CASE" = bridgesession ] && [ -n "${TICKTOCK_QT_PLUGINS:-}" ]; then
    export QT_QPA_PLATFORMTHEME=ticktock QT_LOGGING_RULES="ticktock.qtbridge.info=true"
    export QT_PLUGIN_PATH="$TICKTOCK_QT_PLUGINS${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
fi
# KWin's test script, which logs the kind of each window it opens and
# whether its "Scale" effect animates it (the menu case checks the pies').
mkdir -p "$home/data/kwin/scripts"
cp -r "$E2E/kwin-kinds" "$home/data/kwin/scripts/tick-tock-kwin-kinds"
printf '[Plugins]\ntick-tock-kwin-kindsEnabled=true\n' >"$home/config/kwinrc"
# The title bar hook: KWin loads it from QT_PLUGIN_PATH when kwinrc enables it.
if [ -n "${TICKTOCK_KWIN_PLUGINS:-}" ]; then
    printf 'ticktock-titlebarEnabled=true\n' >>"$home/config/kwinrc"
    export QT_PLUGIN_PATH="$TICKTOCK_KWIN_PLUGINS${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
fi

if [ "$CASE" = titlebarrings ] || [ "$CASE" = tablerings ]; then
    if ! grep -q '"pc-handheld"' "$TICKTOCK_INPUT_MATRIX"; then
        echo "skip: this tick-tock-input has no rows for a handheld"
        exit 77
    fi
    export TICKTOCK_HANDHELD=1 TICKTOCK_INPUT_DEVICE=auto
fi
# The matrix only in an installed data folder, as a real session has it.
if [ "$CASE" = titlebartouch ]; then
    mkdir -p "$home/share/tick-tock/input"
    cp "$TICKTOCK_INPUT_MATRIX" "$home/share/tick-tock/input/desktop-release1.json"
    unset TICKTOCK_INPUT_MATRIX
    export XDG_DATA_DIRS="$home/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
fi
# Two virtual desktops for the menu case: one changes under an open pie.
[ "$CASE" = menu ] && printf '\n[Desktops]\nNumber=2\nRows=1\n' >>"$home/config/kwinrc"
# Two screens for the screens case, 1920x1080 each, which session.sh lays
# out as the workstation's (one at scale 1.25).
outputs=""
width=${TICKTOCK_TEST_WIDTH:-1366}; height=${TICKTOCK_TEST_HEIGHT:-768}
[ "$CASE" = screens ] && { outputs="--output-count 2"; width=1920; height=1080; }
# Real apps start slowly: more time for that case.
limit=150
[ "$CASE" = realapps ] && limit=360
# Most of a minute of holds: room for a busy machine.
[ "$CASE" = titlebartouch ] && limit=300
[ "$CASE" = tablestroke ] && limit=300

TICKTOCK_TEST_HOOKS=1 TT_NOCORE="$NOCORE" TT_KWINSCRIPT="${TICKTOCK_KWIN_SCRIPT:-}" TT_QTPLUGINS="${TICKTOCK_QT_PLUGINS:-}" TT_GDB="${TICKTOCK_TEST_GDB:-0}" TT_HOME="$home" TT_KWINLOG="$home/kwin.log" TT_CASE="$CASE" TT_APP="$APP" TT_QMLPATH="$QMLPATH" TT_FAKE="$FAKE" TT_TRAYAPP="$TRAYAPP" \
XDG_CONFIG_HOME="$home/config" XDG_DATA_HOME="$home/data" XDG_STATE_HOME="$home/state" XDG_RUNTIME_DIR="$runtime" \
XDG_MENU_PREFIX=plasma- KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 LIBGL_ALWAYS_SOFTWARE=1 QT_FORCE_STDERR_LOGGING=1 \
    timeout "$limit" dbus-run-session -- "${TICKTOCK_KWIN_BINARY:-kwin_wayland}" --virtual --width "$width" --height "$height" $outputs --no-lockscreen \
    --exit-with-session "$E2E/session.sh" >"$home/kwin.log" 2>&1

# A crash (the files case sends SIGSEGV) leaves DrKonqi and its coredump
# launcher behind where DrKonqi is installed: stop those of this build only
# (--apppath <this build's bin>), anchored so no other command line matches.
pkill -f "^[^ ]*drkonqi[^ ]* .*--apppath $(dirname "$APP")( |\$)" 2>/dev/null
pkill -f "^[^ ]*drkonqi-coredump-launcher[^ ]* .*$(dirname "$APP")( |\$)" 2>/dev/null
# The files case's intended crashes left no systemd-coredump entry: an
# entry, even with no core stored, starts DrKonqi's notification in the real
# session. Where systemd-coredump doesn't run (CI containers), nothing to ask.
if [ -s "$home/crashed" ]; then
    if command -v coredumpctl >/dev/null 2>&1 && [ -d /run/systemd/system ] && grep -q systemd-coredump /proc/sys/kernel/core_pattern; then
        sleep 3
        while read -r pid at; do
            n=$(coredumpctl --no-pager list --no-legend --since="@$((at - 1))" "$pid" 2>/dev/null | grep -c .)
            if [ "$n" = 0 ]; then echo "check no-coredump-$pid ok 0" >>"$home/result"
            else echo "check no-coredump-$pid FAIL want '0' got '$n'" >>"$home/result"; fi
        done <"$home/crashed"
    else
        echo "info no systemd-coredump here: entries not checked" >>"$home/result"
    fi
fi
echo "--- result ($CASE)"; cat "$home/result" 2>/dev/null
rm -rf "$runtime"
if [ -s "$home/result" ] && ! grep -q '^check .* FAIL' "$home/result" && grep -q '^done' "$home/result"; then
    echo "ok: $CASE"
    exit 0
fi
# KIO's file actions need FUSE (the file case); without it (CI containers) the
# case is skipped, not failed.
if [ "$CASE" = files ] && grep -q 'fuse init failed' "$home/app.log" "$home/kwin.log" 2>/dev/null; then
    echo "skip: $CASE: no FUSE here"
    exit 77
fi
echo "--- app"; tail -n 30 "$home/app.log" 2>/dev/null
echo "--- kwin"; grep -v '^dbus-daemon' "$home/kwin.log" | tail -n 15
exit 1
