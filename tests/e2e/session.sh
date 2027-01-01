#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The nested session of run-e2e.sh: reads its settings from the environment
# KWin passes down (TT_*). Writes "check <name> ok|FAIL ..." and "info ..."
# lines to $TT_HOME/result, then "done".
export QT_QPA_PLATFORM=wayland
dbus-update-activation-environment WAYLAND_DISPLAY QT_QPA_PLATFORM XDG_RUNTIME_DIR XDG_CONFIG_HOME XDG_DATA_HOME XDG_STATE_HOME 2>/dev/null
h="$TT_HOME"; r="$h/result"; : >"$r"
X=640; Y=400

prop() {
    dbus-send --session --print-reply=literal --dest=org.ticktock.ContextPies /ContextPies org.freedesktop.DBus.Properties.Get \
        string:org.ticktock.ContextPies "string:$1" 2>/dev/null | sed 's/^ *variant *//; s/^ *//; s/ *$//'
}
ask() { # method [args...]: its reply, without the type word
    m="$1"; shift
    case "$m" in Show*) summon_pointer "$m" "$@" ;; esac
    dbus-send --session --print-reply=literal --dest=org.ticktock.ContextPies /ContextPies "org.ticktock.ContextPies.$m" "$@" 2>/dev/null \
        | sed 's/^ *//; s/ *$//; s/^boolean //'
}
# A pie that a click or a right-click summons opens where the pointer is
# (rule 2.17), and the session holds one pointer (below), which rests where
# the last call left it: over a slice, the new pie would open with that slice
# aimed and its hub naming it. So ask() puts the pointer at the point a Show*
# call asks for first, as the click that opens the pie would (for
# ShowFileActionsAround, the icon's middle). Not for the keyboard
# (ShowContextAt's "keyboard"), nor for a point below 0 (the host asks KWin
# where the pointer is), nor while $pointer_stays is set: a check of a pie
# asked for away from the pointer.
summon_pointer() { # method args...
    [ -z "${pointer_stays:-}" ] || return 0
    sp_m="$1"; shift
    [ "$sp_m" = ShowContextAt ] && [ "${3:-}" = string:keyboard ] && return 0
    sp_x=""; sp_y=""; sp_w=0; sp_h=0; sp_i=0
    for sp_a in "$@"; do
        case "$sp_a" in
            int32:*)
                sp_i=$((sp_i + 1))
                case "$sp_i" in 1) sp_x=${sp_a#int32:} ;; 2) sp_y=${sp_a#int32:} ;; 3) sp_w=${sp_a#int32:} ;; 4) sp_h=${sp_a#int32:} ;; esac ;;
        esac
    done
    [ -n "$sp_y" ] && [ "$sp_x" -ge 0 ] && [ "$sp_y" -ge 0 ] || return 0
    "$TT_FAKE" move $((sp_x + sp_w / 2)) $((sp_y + sp_h / 2)) sleep 200
}
px() { echo "$1" | cut -d, -f1; }
py() { echo "$1" | cut -d, -f2; }
check() { # name expected actual
    if [ "$3" = "$2" ]; then echo "check $1 ok $3" >>"$r"; else echo "check $1 FAIL want '$2' got '$3'" >>"$r"; fi
}
checkmatch() { # name pattern actual
    case "$3" in
        $2) echo "check $1 ok" >>"$r" ;;
        *) echo "check $1 FAIL want '$2' got '$3'" >>"$r" ;;
    esac
}
info() { echo "info $*" >>"$r"; }
# Write a ticktockrc key and send KConfig's change signal ourselves:
# kwriteconfig6 --notify can lose it (tick-tock-timepiece#76).
write_notify() { # group key value|--delete
    g="$1"; k="$2"; shift 2
    kwriteconfig6 --file ticktockrc --group "$g" --key "$k" "$@"
    gdbus emit --session --object-path /ticktockrc --signal org.kde.kconfig.notify.ConfigChanged "{'$g': [b'$k']}"
}
# Plasma's global animation speed (kdeglobals [KDE] AnimationDurationFactor),
# the shared speed since the settings moved into System Settings: written and
# announced as Plasma's Animations page does; --delete is 1x, as Plasma stores
# it. [Animation] AllEffects is only the old key now, copied into this one once
# by tick-tock-themes and then ignored (its docs/settings-conventions.md).
plasma_speed() { # factor|--delete
    kwriteconfig6 --file kdeglobals --group KDE --key AnimationDurationFactor "$@"
    gdbus emit --session --object-path /kdeglobals --signal org.kde.kconfig.notify.ConfigChanged "{'KDE': [b'AnimationDurationFactor']}"
}
waitfor() { # file line [tenths]
    i=0
    while [ "$i" -lt "${3:-50}" ]; do
        grep -qx "$2" "$1" 2>/dev/null && return 0
        sleep 0.1; i=$((i + 1))
    done
    return 1
}
waitlast() { # file pattern line [tenths]: until the last line that matches pattern is line
    i=0
    while [ "$i" -lt "${4:-50}" ]; do
        [ "$(grep "$2" "$1" 2>/dev/null | tail -n 1)" = "$3" ] && return 0
        sleep 0.1; i=$((i + 1))
    done
    return 1
}
waitprop() { # property want [tenths]: until the host's property reads want (bounded)
    i=0
    while [ "$i" -lt "${3:-50}" ]; do
        [ "$(prop "$1")" = "$2" ] && return 0
        sleep 0.1; i=$((i + 1))
    done
    return 1
}
# A person clicks a pie they see. A Show* call answers once the pie opened,
# before KWin shows its surface (the first pie of a new host can take most of
# a second on a slow runner), and the session's held pointer adds no delay of
# its own any more: a click sent before the surface is up goes to whatever is
# below. So a click, a pick and an aim wait for the open pie's surface first:
# it has the keyboard then (KeyboardReady), which KWin gives a shown surface
# only. Bounded: a pie that never takes the keyboard waits 3 s.
ready() {
    waitprop KeyboardReady "boolean true" 30
}
click() { # label
    ready
    p=$(ask SlicePoint "string:$1")
    if [ -z "$p" ]; then info "no slice $1"; return 1; fi
    "$TT_FAKE" move "$(px "$p")" "$(py "$p")" sleep 150 click left sleep 600
}

pick() { # label: turns the reel to it and clicks the hub
    ready
    c=$(prop PieCenter)
    i=0
    while [ "$i" -lt 20 ] && [ "$(prop ReelMarker)" != "$1" ]; do
        "$TT_FAKE" move "$(px "$c")" "$(py "$c")" sleep 50 scroll 11.25 sleep 350; i=$((i + 1))
    done
    check "marker-$2" "$1" "$(prop ReelMarker)"
    "$TT_FAKE" move "$(px "$c")" "$(py "$c")" sleep 200 click left sleep 700
}

outward() { # cx cy x y: fake-input moves from (x, y) straight away from (cx, cy), past the rim and the notch (rule 2.14)
    awk -v cx="$1" -v cy="$2" -v x="$3" -v y="$4" 'BEGIN {
        r = sqrt((x - cx) ^ 2 + (y - cy) ^ 2)
        for (d = 20; d <= 300; d += 20)
            printf " move %d %d sleep 20", x + (x - cx) / r * d, y + (y - cy) / r * d
    }'
}
target() { # the open pie's target: its root's label
    prop MenuDocument | sed 's/.*"menu":{"id":"[^"]*","label":"\([^"]*\)".*/\1/'
}
# The hub with a slice aimed names that slice (rule 1.3). The pointer goes
# out from the hub in two moves, as a mouse does: a pie that opens under the
# held pointer can learn where it is from the first one only.
aimed_hub() { # check name, slice label
    ready
    p=$(ask SlicePoint "string:$2"); c=$(prop PieCenter)
    "$TT_FAKE" move $((($(px "$c") + $(px "$p")) / 2)) $((($(py "$c") + $(py "$p")) / 2)) sleep 100 move "$(px "$p")" "$(py "$p")" sleep 400
    checkmatch "$1" "$2*" "$(prop Hub)"
}
start_host() {
    if [ "${TT_GDB:-0}" = 1 ]; then # TICKTOCK_TEST_GDB=1: a backtrace in app.log if the host crashes
        # The host must see the session's environment exactly as without gdb
        # (XDG_DATA_DIRS for the test service menus, the Wayland and D-Bus
        # sockets): no startup shell (it may rewrite the environment), `env`
        # with the whole environment as the program, no terminal input, the
        # signals a host uses (children, pipes, timers) passed on without
        # stopping, and children not followed.
        gdb -batch -nx -ex "set startup-with-shell off" -ex "set disable-randomization off" -ex "set follow-fork-mode parent" \
            -ex "set detach-on-fork on" -ex "handle SIGCHLD SIGPIPE SIGALRM SIGUSR1 SIGUSR2 SIGHUP nostop noprint pass" \
            -ex run -ex bt -ex "thread apply all bt" --args env QML_IMPORT_PATH="$TT_QMLPATH" "$TT_APP" </dev/null >>"$h/app.log" 2>&1 &
    elif [ -n "${TT_NOCORE_HOST:-}" ] && [ -n "${TT_NOCORE:-}" ]; then
        # A run the test crashes on purpose (and KCrash's restarts of it,
        # which inherit all this): no core and no DrKonqi (tests/e2e/no-core.c).
        (ulimit -c 0; LD_PRELOAD="$TT_NOCORE${LD_PRELOAD:+:$LD_PRELOAD}" TICKTOCK_NO_CORE_LOG=1 KDE_DEBUG=1 \
            QML_IMPORT_PATH="$TT_QMLPATH" exec "$TT_APP") >>"$h/app.log" 2>&1 &
    else
        QML_IMPORT_PATH="$TT_QMLPATH" "$TT_APP" >>"$h/app.log" 2>&1 &
    fi
    i=0
    while [ "$i" -lt 50 ] && ! dbus-send --session --print-reply --dest=org.freedesktop.DBus / org.freedesktop.DBus.NameHasOwner \
        string:org.ticktock.ContextPies 2>/dev/null | grep -q true; do
        sleep 0.1; i=$((i + 1))
    done
}
# The tray host's watcher, which KStatusNotifierItem registers with.
start_watcher() {
    : >"$h/items.log"
    "$TT_TRAYAPP" "$h/items.log" watcher >>"$h/app.log" 2>&1 &
    sleep 0.5
}
# Starts the tray app; sets $tray to the D-Bus name it registered.
start_tray() { # first|second
    : >"$h/tray.log"; : >"$h/items.log"
    "$TT_TRAYAPP" "$h/tray.log" "$1" >>"$h/app.log" 2>&1 &
    trayPid=$!
    waitfor "$h/tray.log" ready
    i=0; tray=""
    while [ "$i" -lt 50 ] && [ -z "$tray" ]; do
        tray=$(head -n 1 "$h/items.log")
        [ -n "$tray" ] || sleep 0.1; i=$((i + 1))
    done
    info "tray item $tray"
}

# One fake input device for the whole session, as a computer keeps its
# mouse: the nested KWin has none of its own, and each $TT_FAKE call adds one
# and takes it away again, so the seat would gain and lose its pointer with
# every call (tick-tock-table#141, tick-tock-home-search#130). Every case
# starts its programs after it.
"$TT_FAKE" sleep 600000 &
input_holder=$!
trap 'kill $input_holder 2>/dev/null' EXIT

case "$TT_CASE" in
tray)
    start_host
    start_watcher
    start_tray first
    check opens "true" "$(ask ShowTrayMenu "string:$tray" string:/StatusNotifierItem "int32:$X" "int32:$Y")"
    check open "boolean true" "$(prop PieOpen)"
    checkmatch tray-idle-hub "Test tray*" "$(prop Hub)"
    checkmatch tray-target "Test tray*" "$(target)"
    aimed_hub tray-aimed-hub "Open"
    # Only the D-Bus interface is on the bus, not the helpers QML calls, and
    # opening a pie logs no "Skipped method" (live walk LW-31, audit F-10).
    methods=$(gdbus introspect --session --dest org.ticktock.ContextPies --object-path /ContextPies 2>/dev/null \
        | awk '/interface org.ticktock.ContextPies /{f=1} f && /methods:/{m=1; next} m && /(signals|properties):/{exit} m && /\(/ && !/^ *@/{sub(/^ */, ""); sub(/\(.*/, ""); print}' | sort | tr '\n' ' ')
    check only-the-interface "CancelStroke ContextWindowIs ContextWindowIs CrashForTest Dismiss ExpectStroke PlaceIs PointerIs ReopenLast ShowAppActions ShowContextAt ShowFileActions ShowFileActionsAround ShowLauncherActions ShowMenu ShowMenuBar ShowTrayMenu SlicePoint Snapshot Stroke " "$methods"
    check no-skipped-methods 0 "$(grep -c 'Skipped method' "$h/app.log")"
    first=$(prop SliceAngles)
    info "first run: $first"
    info "labels: $(prop Slices)"
    checkmatch stable-ids "*action:open@*action:mute@*" "$first"
    checkmatch quit-at-the-bottom "*action:quit@180*" "$first"
    checkmatch quit-is-pulled '*"id":"action:quit"*"control":{"type":"pull"}*' "$(prop MenuDocument)"
    checkmatch mute-flips '*"id":"action:mute"*"control":{"type":"flip"}*' "$(prop MenuDocument)"
    ask Snapshot "string:$h/tray-first.png" >/dev/null
    # A click flips Mute and the pie stays open (rule 2.26).
    click Mute
    waitfor "$h/tray.log" "mute on"
    check mute-reached-the-app "mute on" "$(grep mute "$h/tray.log")"
    check stays-open "boolean true" "$(prop PieOpen)"
    click Open
    waitfor "$h/tray.log" open
    check open-reached-the-app "open" "$(grep -x open "$h/tray.log")"
    check closed "boolean false" "$(prop PieOpen)"

    # The app again: another order, no Mute, new DBusMenu ids.
    kill "$trayPid"; wait "$trayPid" 2>/dev/null
    start_tray second
    check opens-again "true" "$(ask ShowTrayMenu "string:$tray" string:/StatusNotifierItem "int32:$X" "int32:$Y")"
    second=$(prop SliceAngles)
    info "second run: $second"
    check same-places "$(echo "$first" | sed 's/\(action:mute@[0-9]*\)/\1 dim/')" "$second"
    ask Snapshot "string:$h/tray-second.png" >/dev/null
    click Settings
    waitfor "$h/tray.log" settings
    check settings-reached-the-app "settings" "$(grep -x settings "$h/tray.log")"
    checkmatch memory-saved "*ticktock-test-tray|tray|*" "$(cat "$XDG_STATE_HOME/tick-tock/context-pie-slots" 2>/dev/null | tr '\n' ' ')"
    # Forgetting on (ticktockrc [ContextMenus] ForgetSlices, audit F-09):
    # Mute, missing again, is forgotten after one opening; off, it stays.
    ask Dismiss >/dev/null; sleep 0.5
    kwriteconfig6 --file ticktockrc --group ContextMenus --key ForgetSlices afterOpenings
    kwriteconfig6 --file ticktockrc --group ContextMenus --key ForgetAfterOpenings 1
    ask ShowTrayMenu "string:$tray" string:/StatusNotifierItem "int32:$X" "int32:$Y" >/dev/null
    check forgotten-when-asked "" "$(prop SliceIds | tr '|' '\n' | grep -x action:mute)"
    ask Dismiss >/dev/null; sleep 0.5
    kwriteconfig6 --file ticktockrc --group ContextMenus --key ForgetSlices --delete
    kwriteconfig6 --file ticktockrc --group ContextMenus --key ForgetAfterOpenings --delete
    # An app's own "Quit <its name>", with no icon and first in its menu, is
    # pulled past the rim from the bottom (rule 2.29), also where the slot
    # memory of an earlier version has it as an ordinary first slice; "Exit
    # Nodes" is no Quit. A click on it runs nothing.
    kill "$trayPid"; wait "$trayPid" 2>/dev/null
    printf '[ticktock-test-tray-quit|tray|]\naction:quit-sample-player\tQuit Sample Player\t\t0\t1\t0\t0\naction:open\tOpen\t\t0\t1\t0\t0\n' \
        >>"$XDG_STATE_HOME/tick-tock/context-pie-slots"
    start_tray namedquit
    check named-quit-opens "true" "$(ask ShowTrayMenu "string:$tray" string:/StatusNotifierItem "int32:$X" int32:250)"
    # "Clear history" erases: beside Quit, and pulled too.
    check named-quit-at-the-bottom "action:open@0|action:clear-history@90|action:quit-sample-player@180|action:exit-nodes@270" "$(prop SliceAngles)"
    checkmatch named-quit-is-pulled '*"id":"action:quit-sample-player"*"icon":"tt-quit"*"control":{"type":"pull"}*' "$(prop MenuDocument)"
    checkmatch clear-is-pulled '*"id":"action:clear-history"*"control":{"type":"pull"}*' "$(prop MenuDocument)"
    check only-these-are-pulled 2 "$(prop MenuDocument | grep -o '"type":"pull"' | wc -l)"
    ask Snapshot "string:$h/tray-named-quit.png" >/dev/null
    click "Clear history"
    check click-does-not-clear "" "$(grep -x clear "$h/tray.log")"
    click "Quit Sample Player"
    check click-does-not-quit "" "$(grep -x quit "$h/tray.log")"
    check click-leaves-the-pie "boolean true" "$(prop PieOpen)"
    c=$(prop PieCenter); p=$(ask SlicePoint "string:Quit Sample Player"); info "Quit at $p, center $c"
    "$TT_FAKE" move "$(px "$p")" "$(py "$p")" sleep 200 down left sleep 150 $(outward "$(px "$c")" "$(py "$c")" "$(px "$p")" "$(py "$p")") \
        sleep 400 up left sleep 800
    check pull-quits quit "$(grep -x quit "$h/tray.log")"
    check pulled-pie-closed "boolean false" "$(prop PieOpen)"
    ;;
traylive)
    # A tray app changes its menu while its pie is open: the pie follows, and
    # no slice moves, comes or goes.
    start_host
    start_watcher
    start_tray live
    tell() { # what: the app changes its menu; then the pie has had time
        dbus-send --session --print-reply --dest=org.ticktock.TestTray /Test org.ticktock.TestTray.Do "string:$1" >/dev/null 2>&1
        sleep "${2:-0.8}"
    }
    # Every reading of the menu, from here on.
    dbus-monitor --session "type='method_call',interface='com.canonical.dbusmenu',member='GetLayout'" >"$h/reads.log" 2>/dev/null &
    monitorPid=$!
    reads() { grep -c 'member=GetLayout' "$h/reads.log"; }
    sleep 0.5
    check opens "true" "$(ask ShowTrayMenu "string:$tray" string:/StatusNotifierItem "int32:$X" "int32:$Y")"
    opened=$(prop SliceAngles)
    info "opened: $opened"
    check opens-with "Open|Sync now|Clear history|Quit Sample Sync|Notifications|Settings" "$(prop Slices)"
    # A label, with the pointer on its slice: the aim stays, the hub says it.
    p=$(ask SlicePoint "string:Sync now")
    "$TT_FAKE" move "$(px "$p")" "$(py "$p")" sleep 300
    tell label
    check label-follows "Open|Sync 3 files|Clear history|Quit Sample Sync|Notifications|Settings" "$(prop Slices)"
    checkmatch label-in-the-hub "Sync 3 files*" "$(prop Hub)"
    check label-moves-nothing "$opened" "$(prop SliceAngles)"
    tell state
    check checked-follows "action:notifications" "$(prop CheckedIds)"
    check disabled-follows "$(echo "$opened" | sed 's/\(action:settings@[0-9]*\)/\1 dim/')" "$(prop SliceAngles)"
    # An entry goes and another comes: the first is dimmed, the second waits.
    tell swap
    check gone-is-dimmed-new-waits "$(echo "$opened" | sed 's/\(action:settings@[0-9]*\)/\1 dim/')" "$(prop SliceAngles)"
    ask Snapshot "string:$h/traylive.png" >/dev/null
    # The person's own flip, and the app's answer: one state.
    click Notifications
    waitfor "$h/tray.log" "notifications off"
    sleep 0.6
    check flip-stays-flipped "" "$(prop CheckedIds)"
    # Quit and Clear history say something else now: still pulled.
    tell rename
    check renamed "Open|Sync 3 files|History, 12 entries|Finishing 2 uploads|Notifications|Settings" "$(prop Slices)"
    check renamed-still-pulled 2 "$(prop MenuDocument | grep -o '"type":"pull"' | wc -l)"
    click "Finishing 2 uploads"
    click "History, 12 entries"
    check renamed-click-runs-nothing "" "$(grep -x 'quit\|clear' "$h/tray.log")"
    check renamed-pie-stays "boolean true" "$(prop PieOpen)"
    # A hundred changes a second: a few readings a second, and the aim stays.
    p=$(ask SlicePoint "string:Sync 3 files")
    "$TT_FAKE" move "$(px "$p")" "$(py "$p")" sleep 300
    before=$(reads)
    tell fast 3
    during=$(($(reads) - before))
    info "read $during times in 3 s"
    check fast-is-collected yes "$([ "$during" -ge 4 ] && [ "$during" -le 13 ] && echo yes || echo "$during")"
    checkmatch fast-follows "Sync [0-9]*" "$(prop Hub)"
    check fast-moves-nothing "$(echo "$opened" | sed 's/\(action:settings@[0-9]*\)/\1 dim/')" "$(prop SliceAngles)"
    # Pulled while the app goes on changing: what was pulled is what runs.
    c=$(prop PieCenter); p=$(ask SlicePoint "string:Finishing 2 uploads")
    "$TT_FAKE" move "$(px "$p")" "$(py "$p")" sleep 200 down left sleep 900 $(outward "$(px "$c")" "$(py "$c")" "$(px "$p")" "$(py "$p")") \
        sleep 400 up left sleep 800
    check pull-through-the-changes quit "$(grep -x quit "$h/tray.log")"
    check pulled-pie-closed "boolean false" "$(prop PieOpen)"
    # Closed: the app goes on, and nothing reads it.
    before=$(reads)
    sleep 1.5
    check closed-reads-nothing 0 "$(($(reads) - before))"
    tell still
    info "$(grep changed "$h/tray.log")"
    check changed-all-the-time yes "$([ "$(sed -n 's/^changed //p' "$h/tray.log")" -gt 300 ] && echo yes)"
    # The next opening has what came.
    check opens-again "true" "$(ask ShowTrayMenu "string:$tray" string:/StatusNotifierItem "int32:$X" "int32:$Y")"
    checkmatch new-one-next-time "*Pair a device*" "$(prop Slices)"
    ask Dismiss >/dev/null
    kill "$monitorPid"
    ;;
menu)
    start_host
    start_watcher
    start_tray first
    menu=$(dbus-send --session --print-reply=literal --dest="$tray" /StatusNotifierItem org.freedesktop.DBus.Properties.Get \
        string:org.kde.StatusNotifierItem string:Menu 2>/dev/null | sed 's/^ *variant *//; s/^ *object path *//; s/^ *//; s/ *$//')
    info "menu path $menu"
    check opens "true" "$(ask ShowMenu "string:$tray" "string:$menu" string:ticktock-test-tray "string:Test element" string:element "int32:$X" "int32:$Y")"
    checkmatch menu-idle-hub "Test element*" "$(prop Hub)"
    checkmatch menu-target "Test element*" "$(target)"
    aimed_hub menu-aimed-hub "Open"
    check zoom-key context "$(prop ZoomKey)" # its own remembered zoom (pie-engine docs/zoom.md)
    checkmatch slices "*action:open*action:mute*action:quit*" "$(prop SliceIds)"
    click Open
    waitfor "$h/tray.log" open
    check open-reached-the-app "open" "$(grep -x open "$h/tray.log")"
    # The close motion (PieView.closeFinished): at standard speed twice slower
    # the surface stays up after the pie closes, then goes.
    sleep 1
    plasma_speed 2
    sleep 0.3
    ask ShowMenu "string:$tray" "string:$menu" string:ticktock-test-tray "string:Test element" string:element "int32:$X" "int32:$Y" >/dev/null
    sleep 1
    ask Dismiss >/dev/null
    check fold-pie-closed "boolean false" "$(prop PieOpen)"
    check fold-surface-still-up "boolean true" "$(prop SurfaceClosing)"
    sleep 2.5
    check fold-surface-gone "boolean false" "$(prop SurfaceClosing)"
    plasma_speed --delete
    # One pie opening over another takes its place (audit F-04): the first
    # folds away on its own surface (SwappingOut), the new one opens with no
    # bloom (SwappedIn), and the folded surface goes.
    sleep 0.5
    ask ShowMenu "string:$tray" "string:$menu" string:ticktock-test-tray "string:Test element" string:element "int32:$X" "int32:$Y" >/dev/null
    check first-not-swapped-in "boolean false" "$(prop SwappedIn)"
    ask ShowMenu "string:$tray" "string:$menu" string:ticktock-test-tray "string:Other element" string:element "int32:$X" "int32:$Y" >/dev/null
    check swap-old-folds "int32 1" "$(prop SwappingOut)"
    check swap-new-open "boolean true" "$(prop PieOpen)"
    check swap-new-swapped-in "boolean true" "$(prop SwappedIn)"
    checkmatch swap-new-is-the-other "Other element*" "$(prop Hub)"
    i=0; while [ "$i" -lt 40 ] && [ "$(prop SwappingOut)" != "int32 0" ]; do sleep 0.1; i=$((i + 1)); done
    check swap-old-gone "int32 0" "$(prop SwappingOut)"
    ask Dismiss >/dev/null
    sleep 0.5
    # Two menus asked at the pointer at once (x, y = -1, as the Qt bridge
    # asks): the second opens, and the first caller hears false at once
    # instead of waiting out its timeout (audit F-07).
    sleep 0.5
    # Both are sent at once, five times: when the host handles the second
    # while the first still waits for KWin's answer (most tries), one opens
    # and the other hears false; every call answers well inside its 5 s
    # timeout either way (without the fix an overlapped call timed out).
    call() { t=$(date +%s%N); r=$(gdbus call --session --timeout 5 --dest org.ticktock.ContextPies --object-path /ContextPies --method org.ticktock.ContextPies.ShowMenu \
        "$tray" "$menu" ticktock-test-tray "$1" element -- -1 -1 2>&1); echo "$r $(( ($(date +%s%N) - t) / 1000000 ))" >"$2"; }
    overlaps=0; slow=0
    for try in 1 2 3 4 5; do
        rm -f "$h/first.out" "$h/second.out"
        call First "$h/first.out" & call Second "$h/second.out" &
        i=0; while [ "$i" -lt 70 ] && { [ ! -s "$h/first.out" ] || [ ! -s "$h/second.out" ]; }; do sleep 0.1; i=$((i + 1)); done
        info "try $try: first $(cat "$h/first.out"); second $(cat "$h/second.out")"
        for f in "$h/first.out" "$h/second.out"; do
            ms=$(cut -d' ' -f2 "$f"); case "$ms" in ''|*[!0-9]*) ms=99999 ;; esac
            [ "$ms" -lt 1500 ] || slow=$((slow + 1))
        done
        grep -q '(false,)' "$h/first.out" "$h/second.out" && overlaps=$((overlaps + 1))
        ask Dismiss >/dev/null
        sleep 0.5
    done
    check pending-every-call-answered-at-once 0 "$slow"
    check pending-overlap-seen yes "$([ "$overlaps" -gt 0 ] && echo yes || echo no)"
    # A game library's tile menu (target kind "game") opens as the game-tile
    # pie (atlas p. 71): eight categories; this menu's items fit none, so
    # they wait in More and the rest are dimmed in place.
    sleep 0.5
    check game-opens "true" "$(ask ShowMenu "string:$tray" "string:$menu" string:ticktock-test-tray "string:Orbit Cafe" string:game "int32:$X" "int32:$Y")"
    check game-categories "Play|Details|Mark|Controls|Remove|Share|Manage|More" "$(prop Slices)"
    check game-zoom-key game "$(prop ZoomKey)"
    checkmatch game-hub "Orbit Cafe*" "$(prop Hub)"
    ask Dismiss >/dev/null
    sleep 0.5
    # The shared animation speed (tick-tock-controls' AnimationSpeed, from
    # Plasma's AnimationDurationFactor): standard (no key) is 1, slower 2;
    # ControlsSpeed wins over it. Written and then announced, as the settings
    # pages do, so it applies to the running host.
    sleep 0.5
    for speed in "standard 1" "slower 2" "faster 0.5"; do
        set -- $speed
        case "$1" in
            faster) write_notify Controls ControlsSpeed faster ;;
            standard) plasma_speed --delete ;;
            *) plasma_speed "$2" ;;
        esac
        ask ShowMenu "string:$tray" "string:$menu" string:ticktock-test-tray "string:Test element" string:element "int32:$X" "int32:$Y" >/dev/null
        # The change arrives over D-Bus (KConfigWatcher), and the open pie's
        # binding follows it live: wait for it.
        i=0; while [ "$i" -lt 30 ] && [ "$(prop MotionScale)" != "double $2" ]; do sleep 0.1; i=$((i + 1)); done
        check "motion-scale-$1" "double $2" "$(prop MotionScale)"
        ask Dismiss >/dev/null
        sleep 0.5
    done
    rm -f "$XDG_CONFIG_HOME/ticktockrc"
    plasma_speed --delete
    # KWin's "Scale" effect leaves every pie alone (maintainer decision,
    # 2026-12-17): it grew a pie's whole-screen surface about the middle, so
    # one near a corner slid in from there. Each pie's surface is a "utility"
    # window, here one at a corner too, as KWin's test script (kwin-kinds)
    # logs for every window KWin opens.
    check corner-opens "true" "$(ask ShowMenu "string:$tray" "string:$menu" string:ticktock-test-tray "string:Test element" string:element int32:40 int32:720)"
    sleep 1
    ask Dismiss >/dev/null
    sleep 0.5
    # The virtual desktop changes under the open pie: KWin then focuses anew,
    # from its focus chain, which holds no utility window. The pie asks for
    # the keyboard back, so Esc still closes it.
    check desktop-pie-opens "true" "$(ask ShowMenu "string:$tray" "string:$menu" string:ticktock-test-tray "string:Test element" string:element "int32:$X" "int32:$Y")"
    sleep 1
    dbus-send --session --print-reply --dest=org.kde.KWin /KWin org.kde.KWin.setCurrentDesktop int32:2 >/dev/null 2>&1
    sleep 0.5
    check desktop-changed 2 "$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /KWin org.kde.KWin.currentDesktop 2>/dev/null | awk '{print $NF}')"
    "$TT_FAKE" key 1 sleep 800
    check desktop-esc-reached-the-pie "boolean false" "$(prop PieOpen)"
    hostPid=$(dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID \
        string:org.ticktock.ContextPies 2>/dev/null | awk '{print $NF}')
    kinds=$(grep "tick-tock-kwin-kinds: pid=$hostPid " "$TT_KWINLOG")
    info "KWin's pie windows: $(printf '%s\n' "$kinds" | sed 's/.*pid=[0-9]* //' | sort | uniq -c | tr -s ' ' | tr '\n' ';')"
    check kwin-saw-the-pies yes "$([ -n "$kinds" ] && echo yes || echo no)"
    check kwin-effect-leaves-every-pie 0 "$(printf '%s\n' "$kinds" | grep -vc 'normal=false dialog=false utility=true decorated=false scaled=false')"
    ;;
quickbridge)
    # Qt Quick's native menus (Popup.Native) through the Qt bridge: the
    # bridge gives Qt a platform menu, and its showPopup() opens the pie.
    start_host
    : >"$h/quick.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" QT_LOGGING_RULES="ticktock.qtbridge.info=true" \
        "$TT_TRAYAPP" "$h/quick.log" quick >>"$h/app.log" 2>&1 &
    waitfor "$h/quick.log" ready
    sleep 1
    printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Quick app") { workspace.activeWindow = w; print("tt-quick client " + JSON.stringify(w.clientGeometry)); } }\n' >"$h/findq.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/findq.js" string:tt-findq 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    sleep 0.5
    geo=$(grep -o 'tt-quick client .*' "$h/kwin.log" | tail -n 1)
    info "$geo"
    qx=$(echo "$geo" | sed 's/.*{"x":\([0-9]*\),"y":\([0-9]*\).*/\1/'); qy=$(echo "$geo" | sed 's/.*{"x":[0-9]*,"y":\([0-9]*\).*/\1/')
    px=$((qx + 300)); py=$((qy + 200))
    "$TT_FAKE" move "$px" "$py" sleep 200 click right sleep 1500
    check quick-menu-asked "menu" "$(grep -x menu "$h/quick.log" | tail -n 1)"
    check quick-opens "boolean true" "$(prop PieOpen)"
    checkmatch quick-idle-hub "TT Quick app*" "$(prop Hub)"
    checkmatch quick-target "TT Quick app*" "$(target)"
    aimed_hub quick-aimed-hub "Open"
    # Back into the hub, having left it: now it leads home (rule 1.5).
    c=$(prop PieCenter)
    "$TT_FAKE" move "$(px "$c")" "$(py "$c")" sleep 400
    checkmatch quick-returned-hub-is-home "Home*" "$(prop Hub)"
    checkmatch quick-slices "*action:open*" "$(prop SliceIds)"
    checkmatch quick-quit-is-pulled '*"id":"action:quit"*"control":{"type":"pull"}*' "$(prop MenuDocument)"
    check quick-at-the-pointer "$px,$py" "$(prop PieCenter)"
    # Choosing triggers the MenuItem, and the Menu closes.
    click Open
    waitfor "$h/quick.log" "chose open"
    check quick-chose "chose open" "$(grep chose "$h/quick.log" | tail -n 1)"
    waitfor "$h/quick.log" closed
    check quick-menu-closed closed "$(tail -n 1 "$h/quick.log")"
    check quick-pie-closed "boolean false" "$(prop PieOpen)"
    # Dismissed: the Menu closes with no choice, and opens again.
    "$TT_FAKE" move "$px" "$py" sleep 200 click right sleep 1500
    check quick-opens-again "boolean true" "$(prop PieOpen)"
    ask Dismiss >/dev/null
    sleep 0.8
    check quick-dismissed "closed" "$(tail -n 1 "$h/quick.log")"
    check quick-no-choice 1 "$(grep -c chose "$h/quick.log")"
    # Shift+right-click: the classic list (rule 2.41), though this app opens its
    # menu on the release, with Shift already let go.
    sleep 0.5
    "$TT_FAKE" move "$px" "$py" sleep 200 keydown 42 sleep 100 click right keyup 42 sleep 1500
    check quick-shift-right-click-list "boolean true" "$(prop ListForm)"
    ask Dismiss >/dev/null
    sleep 0.8
    # The next plain right-click is the pie again.
    "$TT_FAKE" move "$px" "$py" sleep 200 click right sleep 1500
    check quick-plain-click-a-pie "boolean false" "$(prop ListForm)"
    check quick-plain-click-opens "boolean true" "$(prop PieOpen)"
    ask Dismiss >/dev/null
    # A menu drawn in the window (Popup.Item, Kirigami's and Plasma's text
    # field menus): the bridge opens it again as a native menu, so a pie
    # (live walk LW-75). Choosing runs its item; the menu closes.
    ask Dismiss >/dev/null; sleep 0.8
    "$TT_FAKE" move "$px" $((qy + 350)) sleep 200 click right sleep 1500
    check item-menu-asked "item menu" "$(grep -x 'item menu' "$h/quick.log" | tail -n 1)"
    check item-menu-opens "boolean true" "$(prop PieOpen)"
    checkmatch item-menu-slices "*action:paste*" "$(prop SliceIds)"
    click Paste
    waitfor "$h/quick.log" "chose paste"
    check item-menu-chose "chose paste" "$(grep 'chose paste' "$h/quick.log" | tail -n 1)"
    waitfor "$h/quick.log" "item menu closed"
    check item-menu-closed "item menu closed" "$(grep -x 'item menu closed' "$h/quick.log" | tail -n 1)"
    # With Shift held, the same menu as the themed classic list (rule 2.41).
    ask Dismiss >/dev/null; sleep 0.8
    "$TT_FAKE" move "$px" $((qy + 350)) sleep 200 keydown 42 sleep 120 click right sleep 120 keyup 42 sleep 1500
    check item-menu-shift-opens "boolean true" "$(prop PieOpen)"
    check item-menu-shift-is-the-list "boolean true" "$(prop ListForm)"
    ask Dismiss >/dev/null
    waitfor "$h/quick.log" "item menu closed"
    # A menu in its own window (Popup.Window): a pie too, and nothing of the
    # app's own menu left showing (live walk round 19: Discover).
    sleep 0.8
    "$TT_FAKE" move $((qx + 520)) $((qy + 100)) sleep 200 click right sleep 1500
    check window-menu-asked "window menu" "$(grep -x 'window menu' "$h/quick.log" | tail -n 1)"
    # Only when Qt opened the app's own menu at all: with Qt 6.12 in a
    # nested headless KWin, popup() leaves a Popup.Window menu hidden, with
    # or without the bridge (pins round 20, Arch).
    if grep -qx 'window menu shows' "$h/quick.log"; then
        check window-menu-opens "boolean true" "$(prop PieOpen)"
        checkmatch window-menu-slices "*action:rename*" "$(prop SliceIds)"
        click Rename
        waitfor "$h/quick.log" "chose rename"
        check window-menu-chose "chose rename" "$(grep 'chose rename' "$h/quick.log" | tail -n 1)"
    else
        info "window menu: Qt did not open the app's own Popup.Window menu here; not checked"
        check window-menu-no-pie "boolean false" "$(prop PieOpen)"
    fi
    # Choosing logs no D-Bus relay warning (signals with pointer arguments
    # on the exported menu; the kind of noise live walk LW-31 found).
    check no-relay-warning 0 "$(grep -c 'Cannot relay signal' "$h/app.log")"
    # The same in a QQuickWidget (System Settings' sidebar, with its search
    # field: live walk LW-75, round 19), whose scene is offscreen and whose
    # QML objects hang under the widget.
    : >"$h/qw.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" QT_LOGGING_RULES="ticktock.qtbridge.info=true" \
        "$TT_TRAYAPP" "$h/qw.log" quickwidget >>"$h/app.log" 2>&1 &
    qwPid=$!
    waitfor "$h/qw.log" ready
    if grep -qx ready "$h/qw.log"; then
        sleep 1
        printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Quick widget") { workspace.activeWindow = w; print("tt-qw client " + JSON.stringify(w.clientGeometry)); } }\n' >"$h/findqw.js"
        id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/findqw.js" string:tt-findqw 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
        sleep 0.5
        geo=$(grep -o 'tt-qw client .*' "$h/kwin.log" | tail -n 1)
        # Whole pixels: KWin may report fractions (a scaled or centred window).
        wx=$(echo "$geo" | sed 's/.*"x":\([0-9]*\).*/\1/'); wy=$(echo "$geo" | sed 's/.*"y":\([0-9]*\).*/\1/')
        "$TT_FAKE" move $((wx + 200)) $((wy + 150)) sleep 200 click right sleep 1500
        check quickwidget-menu-asked "menu" "$(grep -x menu "$h/qw.log" | tail -n 1)"
        check quickwidget-menu-opens "boolean true" "$(prop PieOpen)"
        checkmatch quickwidget-menu-slices "*action:copy*" "$(prop SliceIds)"
        click Copy
        waitfor "$h/qw.log" "chose copy"
        check quickwidget-menu-chose "chose copy" "$(grep chose "$h/qw.log" | tail -n 1)"
        ask Dismiss >/dev/null; sleep 0.8
        "$TT_FAKE" move $((wx + 200)) $((wy + 150)) sleep 200 keydown 42 sleep 120 click right sleep 120 keyup 42 sleep 1500
        check quickwidget-shift-is-the-list "boolean true" "$(prop ListForm)"
        ask Dismiss >/dev/null
    else
        info "no QQuickWidget in this build: the quickwidget check is left out"
    fi
    kill "$qwPid" 2>/dev/null
    ;;
longmenu)
    # Menus of more than eight entries (rule 2.21, the maintainer's wording of
    # 2026-12-18): the most common entries and More, never the bare reel.
    start_host
    start_watcher
    : >"$h/long.log"; : >"$h/items.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" "$TT_TRAYAPP" "$h/long.log" long >>"$h/app.log" 2>&1 &
    waitfor "$h/long.log" ready
    i=0; while [ "$i" -lt 50 ] && [ ! -s "$h/items.log" ]; do sleep 0.1; i=$((i + 1)); done
    tray=$(head -n 1 "$h/items.log")
    sleep 1
    printf 'for (const w of workspace.windowList()) { if (w.caption === "Harbor Planner") { workspace.activeWindow = w; const g = w.clientGeometry; print("tt-long " + w.internalId.toString() + " " + Math.round(g.x + g.width / 2) + " " + Math.round(g.y + g.height / 2)); } }\n' >"$h/long.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/long.js" string:tt-long 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    i=0; while [ "$i" -lt 20 ] && ! grep -q 'tt-long ' "$h/kwin.log"; do sleep 0.1; i=$((i + 1)); done
    set -- $(grep -o 'tt-long .*' "$h/kwin.log" | tail -n 1)
    window=$2; px=$3; py=$4
    info "window $window at $px,$py; tray $tray"
    rightclick() { "$TT_FAKE" move "$px" "$py" sleep 200 click right; waitprop PieOpen "boolean true" 40; sleep 0.6; }
    shot() { ask Snapshot "string:$h/$1.png" >/dev/null; }

    # The right-click menu: fourteen entries. Open at the top, Paste at 3,
    # Delete at 6, Copy at 9 and More at 10:30, with the two submenus.
    rightclick
    check card-opens "boolean true" "$(prop PieOpen)"
    card=$(prop SliceAngles)
    check card-pie "action:card-open@0|action:edit-cut@45|action:edit-paste@90|action:card-assign@135|action:edit-delete@180|action:card-label@225|action:edit-copy@270|more:all@315" "$card"
    check card-is-a-pie "int32 0" "$(prop LevelForm)"
    shot longmenu-card
    click More
    check more-is-the-reel "int32 4" "$(prop LevelForm)"
    check more-has-every-entry "Add note…|Assign to|Copy|Copy reference|Cut|Delete|Due date…|Duplicate|Label|Open|Paste|Pin to top|Print…|Watch" "$(prop ReelNames)"
    shot longmenu-card-more
    # Delete from the reel: a pie of its own, where a click runs nothing and
    # the pull past the rim, to the notch 150 px out, does (rule 2.14).
    pick Delete delete
    check delete-opens-a-pie "action:edit-delete" "$(prop SliceIds)"
    shot longmenu-card-delete
    click Delete
    sleep 0.5
    check delete-not-on-a-click "" "$(grep 'chose edit_delete' "$h/long.log")"
    check delete-pie-stays "boolean true" "$(prop PieOpen)"
    c=$(prop PieCenter); p=$(ask SlicePoint string:Delete)
    set -- $(awk -v c="$c" -v p="$p" 'BEGIN { split(c, a, ","); split(p, b, ","); dx = b[1] - a[1]; dy = b[2] - a[2]; l = sqrt(dx * dx + dy * dy)
        for (r = l; r <= 340; r += 6) printf "move %d %d sleep 16 ", a[1] + dx * r / l, a[2] + dy * r / l }')
    "$TT_FAKE" move "$(px "$p")" "$(py "$p")" sleep 200 down left sleep 150 "$@" sleep 200 up left sleep 600
    waitfor "$h/long.log" "chose edit_delete"
    check delete-on-the-pull "chose edit_delete" "$(grep 'chose edit_delete' "$h/long.log")"
    check delete-closes "boolean false" "$(prop PieOpen)"
    # An ordinary entry picked on the reel runs.
    sleep 0.6
    rightclick
    check card-same-places "$card" "$(prop SliceAngles)"
    click More
    pick Duplicate duplicate
    waitfor "$h/long.log" "chose card_duplicate"
    check reel-entry-runs "chose card_duplicate" "$(grep 'chose card_duplicate' "$h/long.log")"

    # The tray menu: eleven entries. Pause syncing is on the pie and in More,
    # and shows one state in both.
    sleep 0.6
    check tray-opens true "$(ask ShowTrayMenu "string:$tray" string:/StatusNotifierItem "int32:$X" "int32:$Y")"
    sleep 0.6
    info "tray $(prop SliceAngles)"
    checkmatch tray-quit-at-the-bottom "*@180|*" "$(prop SliceAngles | grep -o 'action:[a-z-]*quit@.*')"
    checkmatch tray-more "*more:all@315" "$(prop SliceAngles)"
    shot longmenu-tray
    click "Pause syncing"
    waitfor "$h/long.log" "tray_pause on"
    check tray-pause-on "tray_pause on" "$(grep tray_pause "$h/long.log")"
    checkmatch tray-pie-shows-it "*pause*" "$(prop CheckedIds)"
    click More
    checkmatch tray-more-shows-it "*pause*" "$(prop CheckedIds)"
    shot longmenu-tray-more
    # Recent boards, ten names: a list, so a reel with no More of its own.
    pick "Recent boards" recent
    check recent-is-a-reel "int32 4" "$(prop LevelForm)"
    check recent-names "Anchor list|Berth plan|Crane rota|Dock repairs|Fuel log|Gate times|Lighthouse|Night watch|Tide table|Winter stores" "$(prop ReelNames)"
    ask Dismiss >/dev/null
    waitprop PieOpen "boolean false" 30
    sleep 0.6

    # The menu bar: nine menus, the first seven in the app's order and More;
    # its long Edit menu in turn.
    check bar-opens true "$(ask ShowMenuBar "string:$window" "int32:$X" "int32:$Y")"
    sleep 0.6
    check bar-in-the-apps-order "File|Edit|Selection|View|Go|Boards|Tools|More" "$(prop Slices)"
    shot longmenu-bar
    click Edit
    info "edit $(prop SliceAngles)"
    check edit-pie "Undo|Redo|Paste|Cut|Delete|Find…|Copy|More" "$(prop Slices)"
    shot longmenu-edit
    click More
    checkmatch edit-more "Copy|Cut|Delete|Find…|Insert|Paste|*" "$(prop ReelNames)"
    ask Dismiss >/dev/null
    waitprop PieOpen "boolean false" 30
    sleep 0.6
    # Shift and a right-click: the classic list, the app's own menu in its order.
    "$TT_FAKE" move "$px" "$py" sleep 200 keydown 42 sleep 100 click right sleep 100 keyup 42 sleep 1000
    check list-form "boolean true" "$(prop ListForm)"
    check list-in-the-apps-order "Open|Pin to top|Watch|Cut|Copy|Copy reference|Paste|Duplicate|Assign to|Label|Due date…|Add note…|Print…|Delete" "$(prop Slices)"
    ask Dismiss >/dev/null
    ;;
qtbridge)
    start_host
    : >"$h/qt.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" "$TT_TRAYAPP" "$h/qt.log" qmenu >>"$h/app.log" 2>&1 &
    waitfor "$h/qt.log" ready
    sleep 1
    printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Qt app") { workspace.activeWindow = w; print("tt-qt client " + JSON.stringify(w.clientGeometry)); } }\n' >"$h/find.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/find.js" string:tt-find 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    sleep 0.5
    geo=$(grep -o 'tt-qt client .*' "$h/kwin.log" | tail -n 1)
    info "$geo"
    qx=$(echo "$geo" | sed 's/.*{"x":\([0-9]*\),"y":\([0-9]*\),"width":\([0-9]*\),"height":\([0-9]*\).*/\1/')
    qy=$(echo "$geo" | sed 's/.*{"x":[0-9]*,"y":\([0-9]*\).*/\1/')
    px=$((qx + 300)); py=$((qy + 200))
    # A right-click in the app: its QMenu::exec() becomes a pie at the pointer.
    "$TT_FAKE" move "$px" "$py" sleep 200 click right sleep 1200
    check opens "boolean true" "$(prop PieOpen)"
    check a-pie-not-the-list "boolean false" "$(prop ListForm)"
    checkmatch idle-hub "TT Qt app*" "$(prop Hub)"
    checkmatch target-is-the-window "TT Qt app*" "$(target)"
    first=$(prop SliceAngles)
    info "slices: $(prop Slices) / $first"
    # Ids from the object names (KXMLGUI's action names), placed by the rules:
    # five slots of 72 degrees, Quit nearest 6 o'clock, Copy nearest 9.
    check ids-from-object-names "action:file-open@0|action:view-wrap@72|action:file-quit@144|action:file-open-recent@216|action:edit-copy@288" "$first"
    checkmatch quit-is-pulled '*"id":"action:file-quit"*"control":{"type":"pull"}*' "$(prop MenuDocument)"
    checkmatch late-submenu '*"id":"action:recent-notes"*' "$(prop MenuDocument)"
    # Filled in later still, with the pie open: it gets there.
    checkmatch late-entry-reaches-the-open-pie '*"id":"action:recent-later"*' "$(prop MenuDocument)"
    check late-entry-placed 1 "$(grep -c 'the app changed action:file-open-recent' "$h/app.log")"
    ask Snapshot "string:$h/qtbridge.png" >/dev/null
    check pie-at-the-pointer "$px,$py" "$(prop PieCenter)"
    # A flip slice flips the app's check item and the pie stays open (rule 2.26).
    click "Wrap lines"
    waitfor "$h/qt.log" "wrap on"
    check flip-reached-the-app "wrap on" "$(grep wrap "$h/qt.log")"
    check stays-open "boolean true" "$(prop PieOpen)"
    # Choosing returns the action from exec().
    click Open
    waitfor "$h/qt.log" "chose file_open"
    check exec-returned-the-choice "chose file_open" "$(grep chose "$h/qt.log" | tail -n 1)"
    check closed "boolean false" "$(prop PieOpen)"
    # One stroke (rule 2.17): the right button pressed, dragged onto a slice
    # and let go there chooses it. The app has the press, so its moves and its
    # release come over the bridge. Open is at the top.
    chosen=$(grep -c "chose file_open" "$h/qt.log")
    "$TT_FAKE" move $((px - 5)) "$py" sleep 60 move "$px" "$py" sleep 200 down right sleep 900 move "$px" $((py - 40)) sleep 30 move "$px" $((py - 100)) sleep 200 up right sleep 900
    check one-stroke-chooses "$((chosen + 1))" "$(grep -c "chose file_open" "$h/qt.log")"
    check one-stroke-closes "boolean false" "$(prop PieOpen)"
    # A flick, let go before the pie is open: its direction counts.
    "$TT_FAKE" move $((px - 5)) "$py" sleep 60 move "$px" "$py" sleep 200 down right sleep 10 move "$px" $((py - 60)) sleep 10 move "$px" $((py - 100)) sleep 5 up right sleep 1500
    check flick-chooses "$((chosen + 2))" "$(grep -c "chose file_open" "$h/qt.log")"
    # Onto a slice with more inside: it opens there, under the pointer.
    "$TT_FAKE" move $((px - 5)) "$py" sleep 60 move "$px" "$py" sleep 200 down right sleep 900 move $((px - 30)) $((py + 40)) sleep 30 move $((px - 59)) $((py + 81)) sleep 200 up right sleep 900
    checkmatch stroke-opens-a-submenu "*action:recent-notes*" "$(prop SliceIds)"
    ask Dismiss >/dev/null; sleep 0.8
    # The shake of a click is no stroke: the pie stays open, nothing chosen.
    "$TT_FAKE" move $((px - 5)) "$py" sleep 60 move "$px" "$py" sleep 200 down right sleep 60 move $((px + 6)) $((py - 8)) sleep 60 up right sleep 1000
    check a-click-that-shakes-stays-open "boolean true" "$(prop PieOpen)"
    check a-click-that-shakes-chooses-nothing "$((chosen + 2))" "$(grep -c "chose file_open" "$h/qt.log")"
    ask Dismiss >/dev/null; sleep 0.8
    # The app's shortcuts (rules 1.11, 2.34): the aimed slice's shows in the
    # hub, and pressing one runs its slice, also one inside a submenu (F2,
    # which has no Ctrl, Alt or Meta). The app's own window has none of them.
    "$TT_FAKE" move "$px" "$py" sleep 200 click right sleep 1200
    checkmatch shortcut-in-the-menu '*"id":"action:edit-copy"*"shortcut":"Ctrl+Shift+C"*' "$(prop MenuDocument)"
    aimed_hub shortcut-in-the-hub "Open"
    checkmatch shortcut-in-the-hub-line "Open*Ctrl+O*" "$(prop Hub)"
    "$TT_FAKE" keydown 29 sleep 40 key 24 sleep 60 keyup 29 sleep 700
    check ctrl-o-runs-open "chose file_open" "$(grep chose "$h/qt.log" | tail -n 1)"
    "$TT_FAKE" move "$px" "$py" sleep 200 click right sleep 1200 key 60 sleep 700
    check f2-runs-inside-a-submenu "chose recent_notes" "$(grep chose "$h/qt.log" | tail -n 1)"
    check f2-closes-the-pie "boolean false" "$(prop PieOpen)"
    # Dismissing the pie returns nothing from exec(), and the app goes on.
    "$TT_FAKE" move "$px" "$py" sleep 200 click right sleep 1200
    check opens-again "boolean true" "$(prop PieOpen)"
    check same-places "$first" "$(prop SliceAngles)"
    ask Dismiss >/dev/null
    waitfor "$h/qt.log" "chose none"
    check dismissed-returns-none "chose none" "$(grep chose "$h/qt.log" | tail -n 1)"
    # From the keyboard (rule 2.18): the Menu key opens the pie at the focused
    # item, the app's field at (200, 120), 120 x 40, not at the pointer.
    # The dismissed pie hands the keyboard back to the app first: wait until
    # it is closed and let that settle (as for Shift+F10 below), then give the
    # pie a bounded time to open (pins round 22: on a loaded runner the key
    # came too soon after the dismissal, or the pie later than 1.2 s).
    waitprop PieOpen "boolean false" 30
    sleep 0.5
    before=$(grep -c chose "$h/qt.log")
    "$TT_FAKE" move $((qx + 520)) $((qy + 360)) sleep 300 key 127
    waitprop PieOpen "boolean true" 40
    check keyboard-opens "boolean true" "$(prop PieOpen)"
    check keyboard-at-the-focused-item "$((qx + 260)),$((qy + 140))" "$(prop PieCenter)"
    ask Dismiss >/dev/null
    # A new "chose none" line: the one before is the earlier dismissal's.
    i=0; while [ "$i" -lt 30 ] && [ "$(grep -c chose "$h/qt.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
    waitprop PieOpen "boolean false" 30
    sleep 0.5
    # The mouse, left alone low on the right, aims nothing there: the first
    # step with the arrows goes to the first slice, Open. All in one call: the
    # pointer goes with the tool that made it.
    before=$(grep -c chose "$h/qt.log")
    "$TT_FAKE" move $((qx + 520)) $((qy + 360)) sleep 300 key 127 sleep 2500 key 106 sleep 400
    checkmatch keyboard-starts-at-the-first-slice "Open*" "$(prop Hub)"
    ask Dismiss >/dev/null
    i=0; while [ "$i" -lt 30 ] && [ "$(grep -c chose "$h/qt.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
    waitprop PieOpen "boolean false" 30
    sleep 0.5
    # Shift+F10 is the keyboard's context menu key too (rule 2.18): the same
    # pie at the same focused item, though Qt itself makes no context menu
    # event of it (audit F-03; 42 = left Shift, 68 = F10), and not the list.
    before=$(grep -c chose "$h/qt.log")
    "$TT_FAKE" move $((qx + 520)) $((qy + 360)) sleep 300 keydown 42 sleep 100 key 68 sleep 100 keyup 42
    waitprop PieOpen "boolean true" 40
    check shift-f10-opens "boolean true" "$(prop PieOpen)"
    check shift-f10-at-the-focused-item "$((qx + 260)),$((qy + 140))" "$(prop PieCenter)"
    check shift-f10-not-the-list "boolean false" "$(prop ListForm)"
    ask Dismiss >/dev/null
    i=0; while [ "$i" -lt 30 ] && [ "$(grep -c chose "$h/qt.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
    sleep 0.5
    # With Shift held, a right-click shows the themed classic list instead
    # (rule 2.41; 42 = left Shift); dismissing it returns none, as the pie.
    before=$(grep -c chose "$h/qt.log")
    "$TT_FAKE" move "$px" "$py" sleep 200 keydown 42 sleep 150 click right sleep 300 keyup 42 sleep 900
    check shift-right-click-opens "boolean true" "$(prop PieOpen)"
    check shift-right-click-is-the-list "boolean true" "$(prop ListForm)"
    # A screen reader names the list a menu, not a pie (phase 7.1).
    checkmatch list-surface-title "TT Qt app* – context menu" "$(prop SurfaceTitle)"
    check list-zoom-key context "$(prop ZoomKey)"
    # The list is the app's own menu in its own order, nothing anchored
    # (decision 2026-12-01, docs/decisions.md 16).
    check list-in-the-apps-order "action:file-open|action:edit-copy|action:view-wrap|action:file-open-recent|action:file-quit" "$(prop SliceIds)"
    ask Snapshot "string:$h/list.png" >/dev/null # for the artbook walk (rule 2.42)
    ask Dismiss >/dev/null
    i=0; while [ "$i" -lt 30 ] && [ "$(grep -c chose "$h/qt.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
    check list-dismissed-returns-none "chose none" "$(grep chose "$h/qt.log" | tail -n 1)"
    sleep 0.5
    # One pie at a time (tick-tock-pie-engine docs/one-pie.md): another pie
    # opening while the app's menu is open takes over. The app's exec()
    # returns none, and the new pie stays open (the old one's late close
    # does not put it away).
    printf 'note\n' >"$h/note.txt"
    before=$(grep -c chose "$h/qt.log")
    "$TT_FAKE" move "$px" "$py" sleep 200 click right sleep 1200
    check one-pie-first-opens "boolean true" "$(prop PieOpen)"
    check one-pie-second-opens true "$(ask ShowFileActions "array:string:file://$h/note.txt" "int32:$X" "int32:$Y")"
    i=0; while [ "$i" -lt 30 ] && [ "$(grep -c chose "$h/qt.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
    check one-pie-app-hears-closed "chose none" "$(grep chose "$h/qt.log" | tail -n 1)"
    sleep 0.5
    check one-pie-second-stays-open "boolean true" "$(prop PieOpen)"
    checkmatch one-pie-second-is-the-file-pie "Open|Share|*" "$(prop Slices)"
    ask Dismiss >/dev/null
    sleep 0.5
    # A text selection (rule 2.32): the app's text field at (40, 300), 200 x
    # 30, all its text selected (Ctrl+A); a right-click on it opens the pie
    # (QLineEdit's own menu) as a hollow ring around the selection.
    "$TT_FAKE" move $((qx + 60)) $((qy + 315)) sleep 200 click left sleep 300 keydown 29 key 30 keyup 29 sleep 300 click right sleep 1500
    check selection-opens "boolean true" "$(prop PieOpen)"
    check selection-hollow-ring "boolean true" "$(prop PieHollow)"
    center=$(prop PieCenter); info "selection ring at $center"
    cx=${center%,*}; cy=${center#*,}
    if [ -n "$center" ] && [ "$cx" -gt $((qx + 40)) ] && [ "$cx" -lt $((qx + 240)) ] && [ "$cy" -ge $((qy + 300)) ] && [ "$cy" -le $((qy + 330)) ]; then
        check selection-ring-in-the-field ok ok
    else
        check selection-ring-in-the-field "inside ($((qx + 40)),$((qy + 300)) 200x30)" "$center"
    fi
    # It is the text-selection pie (atlas p. 67): eight categories, from
    # QLineEdit's own menu. Copy opens on a click, and its default, Copy,
    # runs on a second (the navigation rule, tick-tock-pie-engine#39).
    check text-pie-categories "Look up|Share|Paste|Format|Cut|Select|Copy|More" "$(prop Slices)"
    check text-pie-zoom-key text "$(prop ZoomKey)"
    click Copy
    checkmatch text-pie-copy-opens "*Copy*" "$(prop Slices)"
    click Copy
    checkmatch text-pie-copy-ran "dbusmenu.event *edit-copy*" "$(prop LastAction)"
    ask Dismiss >/dev/null
    sleep 0.8
    # An image the app shows (atlas p. 69): the image at (40, 200), 100 x 60,
    # has a browser's image menu; a right-click opens it as the image pie,
    # the file pie's eight categories, Remove dimmed (nothing deletes it).
    # Organize opens on a click; Save Image As…, its default, runs on a second.
    before=$(grep -c chose "$h/qt.log")
    "$TT_FAKE" move $((qx + 90)) $((qy + 230)) sleep 200 click right sleep 1500
    check image-pie-opens "boolean true" "$(prop PieOpen)"
    check image-pie-categories "Open|Share|Organize|Mark|Remove|Info|Edit|More" "$(prop Slices)"
    check image-pie-zoom-key image "$(prop ZoomKey)"
    checkmatch image-pie-remove-dimmed '*"id":"remove","label":"Remove","icon":"tt-delete","enabled":false*' "$(prop MenuDocument)"
    click Organize
    click "Save Image As…"
    i=0; while [ "$i" -lt 30 ] && [ "$(grep -c chose "$h/qt.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
    check image-pie-save-ran "chose save-image" "$(grep chose "$h/qt.log" | tail -n 1)"
    sleep 0.5
    # A link (atlas p. 68): the app's text browser at (300, 290) shows "a
    # link" at 24 pt; a right-click on it opens QTextBrowser's own menu as the
    # link pie, five categories. Copy opens on a click, Copy Link Location
    # runs on a second.
    "$TT_FAKE" move $((qx + 325)) $((qy + 318)) sleep 200 click right sleep 1500
    check link-pie-opens "boolean true" "$(prop PieOpen)"
    check link-pie-categories "Open|Share|Save|More|Copy" "$(prop Slices)"
    check link-pie-zoom-key link "$(prop ZoomKey)"
    # The hub names the link under the pointer (live walk LW-63).
    checkmatch link-hub-names-the-link '*"id":"link","label":"ticktock.invalid","description":"*' "$(prop MenuDocument)"
    click Copy
    info "link copy level: $(prop Slices)"
    click "Copy Link Location"
    checkmatch link-pie-copy-ran "dbusmenu.event *link*" "$(prop LastAction)"
    ask Dismiss >/dev/null
    sleep 0.8
    # Plain text in the same browser (below the link): its menu carries
    # Copy Link Location disabled, so the text pie opens, not the link pie
    # (live walk LW-73).
    "$TT_FAKE" move $((qx + 450)) $((qy + 345)) sleep 200 click right sleep 1500
    check plain-text-opens "boolean true" "$(prop PieOpen)"
    check plain-text-not-the-link-pie text "$(prop ZoomKey)"
    ask Dismiss >/dev/null
    sleep 0.8
    # The settings (ticktockrc [ContextMenus], decision 45/18): this app in
    # ListApps (its desktop file id, with or without ".desktop"), or
    # Style=list, open a plain right-click as the list; another app listed
    # leaves this one a pie. The file is written with no change signal at
    # all: the host rereads these keys from disk at every opening, so a lost
    # ConfigChanged (kwriteconfig6 --notify, tick-tock-table#117) cannot
    # leave them stale.
    app=$(basename "$TT_TRAYAPP")
    for setting in "ListApps=org.example.other,$app.desktop" "Style=list" "ListApps=org.example.other"; do
        printf '[ContextMenus]\n%s\n' "$setting" >"$XDG_CONFIG_HOME/ticktockrc"
        before=$(grep -c chose "$h/qt.log")
        "$TT_FAKE" move "$px" "$py" sleep 200 click right sleep 1200
        case "$setting" in
        *other) check "setting-$setting-a-pie" "boolean false" "$(prop ListForm)" ;;
        *) check "setting-$setting-the-list" "boolean true" "$(prop ListForm)" ;;
        esac
        check "setting-$setting-opens" "boolean true" "$(prop PieOpen)"
        ask Dismiss >/dev/null
        i=0; while [ "$i" -lt 30 ] && [ "$(grep -c chose "$h/qt.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
        sleep 0.5
    done
    rm -f "$XDG_CONFIG_HOME/ticktockrc"
    # Fallbacks: when the pie cannot open, the app's own menu opens and waits
    # in exec() as always (here until Esc). First a host that refuses, as the
    # engine refuses a menu it cannot read; then no host at all.
    hostPid=$(dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID \
        string:org.ticktock.ContextPies 2>/dev/null | awk '{print $2}')
    kill "$hostPid"; sleep 0.5
    export TICKTOCK_CONTEXTPIES_TEST_REFUSE=1; start_host; unset TICKTOCK_CONTEXTPIES_TEST_REFUSE
    for host in refusing none; do
        before=$(grep -c chose "$h/qt.log")
        "$TT_FAKE" move "$px" "$py" sleep 200 click right sleep 1500
        check "own-menu-waits-$host" "menu $before" "$(tail -n 1 "$h/qt.log") $(grep -c chose "$h/qt.log")"
        open=$(prop PieOpen); [ -n "$open" ] || open="boolean false"
        check "no-pie-$host" "boolean false" "$open"
        "$TT_FAKE" key 1 sleep 600
        check "own-menu-closes-$host" "chose none" "$(tail -n 1 "$h/qt.log")"
        hostPid=$(dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID \
            string:org.ticktock.ContextPies 2>/dev/null | awk '{print $2}')
        [ -n "$hostPid" ] && kill "$hostPid"; sleep 0.5
    done
    ;;
drop)
    # A menu after a drag and drop (KIO's Move Here, Copy Here, Link Here)
    # opens around the item the files were dropped on, not around the
    # dragged ones, which stay selected where they came from (rule 2.32).
    start_host
    : >"$h/drop.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" QT_LOGGING_RULES="ticktock.qtbridge.info=true" "$TT_TRAYAPP" "$h/drop.log" drop >>"$h/app.log" 2>&1 &
    dropPid=$!
    waitfor "$h/drop.log" ready
    sleep 1
    printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Drop app") { workspace.activeWindow = w; print("tt-drop client " + JSON.stringify(w.clientGeometry)); } }\n' >"$h/finddrop.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/finddrop.js" string:tt-finddrop 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    sleep 0.5
    geo=$(grep -o 'tt-drop client .*' "$h/kwin.log" | tail -n 1)
    info "$geo"
    qx=$(echo "$geo" | sed 's/.*{"x":\([0-9]*\),"y":\([0-9]*\).*/\1/')
    qy=$(echo "$geo" | sed 's/.*{"x":[0-9]*,"y":\([0-9]*\).*/\1/')
    # The folder Target's item in the window (x,y,width,height).
    t=$(sed -n 's/^target //p' "$h/drop.log" | head -n 1)
    tx=$(echo "$t" | cut -d, -f1); ty=$(echo "$t" | cut -d, -f2); tw=$(echo "$t" | cut -d, -f3); th=$(echo "$t" | cut -d, -f4)
    info "target item $t"
    # a.txt is the source view's first item, at its top left (20, 20).
    sx=$((qx + 20 + 40)); sy=$((qy + 20 + 30))
    dx=$((qx + tx + tw / 2)); dy=$((qy + ty + th / 2))
    # Press on a.txt, drag in steps to Target, far away, and let go.
    "$TT_FAKE" move "$sx" "$sy" sleep 300 down left sleep 200 \
        move $((sx + 10)) $((sy + 10)) sleep 100 move $((sx + 40)) $((sy + 30)) sleep 100 \
        move $(((sx + dx) / 2)) $(((sy + dy) / 2)) sleep 150 move $((dx - 10)) $((dy - 5)) sleep 150 \
        move "$dx" "$dy" sleep 300 up left sleep 1500
    check dropped-on-target "dropped on Target" "$(grep '^dropped on' "$h/drop.log" | tail -n 1)"
    waitprop PieOpen "boolean true" 30
    check drop-menu-opens "boolean true" "$(prop PieOpen)"
    checkmatch drop-menu-is-the-apps "*Move Here*" "$(prop Slices)"
    check drop-menu-hollow-ring "boolean true" "$(prop PieHollow)"
    center=$(prop PieCenter); info "drop ring at $center; dropped at $dx,$dy; dragged from $sx,$sy"
    cx=${center%,*}; cy=${center#*,}
    if [ -n "$center" ] && [ "$cx" -ge $((qx + tx)) ] && [ "$cx" -le $((qx + tx + tw)) ] && [ "$cy" -ge $((qy + ty)) ] && [ "$cy" -le $((qy + ty + th)) ]; then
        check drop-ring-around-the-target ok ok
    else
        check drop-ring-around-the-target "inside ($((qx + tx)),$((qy + ty)) ${tw}x${th})" "$center"
    fi
    ask Snapshot "string:$h/drop-ring.png" >/dev/null
    before=$(grep -c chose "$h/drop.log")
    ask Dismiss >/dev/null
    i=0; while [ "$i" -lt 30 ] && [ "$(grep -c chose "$h/drop.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
    check drop-dismissed-returns-none "chose none" "$(grep chose "$h/drop.log" | tail -n 1)"
    waitprop PieOpen "boolean false" 30
    sleep 0.5
    # Dropped on the view's empty space: no item to go around, so the pie
    # opens whole where the drop was (the pointer).
    ex=$((qx + 560 + 280)); ey=$((qy + 340 + 170))
    "$TT_FAKE" move "$sx" "$sy" sleep 300 down left sleep 200 \
        move $((sx + 10)) $((sy + 10)) sleep 100 move $((sx + 40)) $((sy + 30)) sleep 100 \
        move $(((sx + ex) / 2)) $(((sy + ey) / 2)) sleep 150 move $((ex - 10)) $((ey - 5)) sleep 150 \
        move "$ex" "$ey" sleep 300 up left sleep 1500
    check dropped-on-empty-space "dropped on " "$(grep '^dropped on' "$h/drop.log" | tail -n 1)"
    waitprop PieOpen "boolean true" 30
    check empty-drop-opens "boolean true" "$(prop PieOpen)"
    check empty-drop-not-a-ring "boolean false" "$(prop PieHollow)"
    check empty-drop-at-the-drop "$ex,$ey" "$(prop PieCenter)"
    before=$(grep -c chose "$h/drop.log")
    ask Dismiss >/dev/null
    i=0; while [ "$i" -lt 30 ] && [ "$(grep -c chose "$h/drop.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
    waitprop PieOpen "boolean false" 30
    sleep 0.5
    # A right-click after a drop is its own menu again, around a.txt, the
    # selected item it is for, not where the last drop went.
    "$TT_FAKE" move "$sx" "$sy" sleep 200 click right sleep 1500
    check right-click-after-drop-opens "boolean true" "$(prop PieOpen)"
    checkmatch right-click-after-drop-is-the-windows "*Open*" "$(prop Slices)"
    check right-click-after-drop-hollow-ring "boolean true" "$(prop PieHollow)"
    center=$(prop PieCenter); cx=${center%,*}; cy=${center#*,}
    if [ -n "$center" ] && [ "$cx" -ge $((qx + 20)) ] && [ "$cx" -le $((qx + 140)) ] && [ "$cy" -ge $((qy + 20)) ] && [ "$cy" -le $((qy + 120)) ]; then
        check right-click-after-drop-around-the-file ok ok
    else
        check right-click-after-drop-around-the-file "inside ($((qx + 20)),$((qy + 20)) 120x100)" "$center"
    fi
    ask Dismiss >/dev/null
    kill "$dropPid" 2>/dev/null
    sleep 0.5
    # Dolphin: z.txt, last of 31 files, dragged onto the folder Target, first
    # in the view and far from it. KIO's drop menu opens around Target.
    if command -v dolphin >/dev/null; then
        mkdir -p "$h/dropfiles/Target"
        i=10; while [ "$i" -lt 40 ]; do echo "$i" >"$h/dropfiles/m$i.txt"; i=$((i + 1)); done
        echo z >"$h/dropfiles/z.txt"
        QT_QPA_PLATFORMTHEME=ticktock TICKTOCK_QPA_BASE_THEME=kde QT_PLUGIN_PATH="$TT_QTPLUGINS" QT_LOGGING_RULES="ticktock.qtbridge.info=true" \
            dolphin --new-window "$h/dropfiles" >>"$h/app.log" 2>&1 &
        dolphinPid=$!
        printf 'for (const w of workspace.windowList()) { if ((w.resourceClass === "dolphin" || w.resourceClass === "org.kde.dolphin") && w.normalWindow && !w.transient) { workspace.activeWindow = w; w.setMaximize(true, true); } }\n' >"$h/maxdolphin.js"
        i=0; while [ "$i" -lt 20 ]; do
            sleep 0.5; i=$((i + 1))
            id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/maxdolphin.js" "string:tt-maxdolphin-$i" 2>/dev/null | awk '{print $2}')
            dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
        done
        sleep 4
        # Where Target and z.txt are: the middle of the hollow ring's content
        # when the Menu key opens each one's pie (rule 2.18; the ring itself
        # may shift away from an icon at the screen's edge). Typing a name's
        # first letter selects it (Dolphin's type-ahead).
        itemat() { # the last ring's content's middle, from the host's log
            grep -o 'a hollow ring around ([0-9-]*, [0-9-]*, [0-9]* x [0-9]*)' "$h/app.log" | tail -n 1 \
                | sed 's/.*(\([0-9-]*\), \([0-9-]*\), \([0-9]*\) x \([0-9]*\))/\1 \2 \3 \4/' | awk '{ printf "%d,%d", $1 + $3 / 2, $2 + $4 / 2 }'
        }
        "$TT_FAKE" key 20 sleep 600 key 127 sleep 2000
        folder=$(itemat); ask Dismiss >/dev/null; sleep 1.5
        "$TT_FAKE" key 44 sleep 600 key 127 sleep 2000
        file=$(itemat); ask Dismiss >/dev/null; sleep 1
        info "dolphin: Target at $folder, z.txt at $file"
        fx=${folder%,*}; fy=${folder#*,}; zx=${file%,*}; zy=${file#*,}
        if [ -n "$folder" ] && [ -n "$file" ] && [ "$folder" != "$file" ]; then
            rings=$(grep -c 'a hollow ring around' "$h/app.log")
            "$TT_FAKE" move "$zx" "$zy" sleep 300 down left sleep 200 \
                move $((zx + 10)) $((zy + 10)) sleep 100 move $((zx + 40)) $((zy + 30)) sleep 100 \
                move $(((zx + fx) / 2)) $(((zy + fy) / 2)) sleep 150 move $((fx + 10)) $((fy + 5)) sleep 150 \
                move "$fx" "$fy" sleep 300 up left sleep 2500
            check dolphin-drop-menu-opens "boolean true" "$(prop PieOpen)"
            info "dolphin drop pie: $(prop Hub) / $(prop Slices) / hollow $(prop PieHollow) at $(prop PieCenter)"
            check dolphin-drop-hollow-ring "boolean true" "$(prop PieHollow)"
            # Around Target: the ring's content is Target's item, as its own
            # Menu key pie had it, not z.txt's.
            check dolphin-drop-is-a-new-ring yes "$([ "$(grep -c 'a hollow ring around' "$h/app.log")" -gt "$rings" ] && echo yes)"
            check dolphin-drop-ring-around-the-target "$folder" "$(itemat)"
            ask Snapshot "string:$h/dolphin-drop-ring.png" >/dev/null
            command -v spectacle >/dev/null && timeout 10 spectacle -b -n -f -o "$h/dolphin-drop-screen.png" >/dev/null 2>&1
            ask Dismiss >/dev/null
            sleep 1
            check dolphin-nothing-moved "yes" "$([ -f "$h/dropfiles/z.txt" ] && echo yes)"
        else
            check dolphin-items-found "two places" "$folder / $file"
        fi
        kill "$dolphinPid" 2>/dev/null
    else
        info "no dolphin here: the Dolphin check is left out"
    fi
    ;;
titlebarscript)
    start_host
    "$TT_TRAYAPP" "$h/window.log" window >>"$h/app.log" 2>&1 &
    sleep 1.5
    # The scripting route: no plugin; KWin's windowMenuRequested and our script.
    check no-plugin-loaded "0" "$(dbus-send --session --print-reply --dest=org.kde.KWin /Plugins org.freedesktop.DBus.Properties.Get string:org.kde.KWin.Plugins string:LoadedPlugins 2>/dev/null | grep -c ticktock-titlebar)"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$TT_KWINSCRIPT" string:ticktock-windowmenu 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Window") { workspace.activeWindow = w; print("tt-window frame " + JSON.stringify(w.frameGeometry) + " client " + JSON.stringify(w.clientGeometry)); } }\n' >"$h/place.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/place.js" string:tt-place 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    sleep 0.5
    geo=$(grep -o 'tt-window frame .*' "$h/kwin.log" | tail -n 1)
    info "$geo"
    fx=$(echo "$geo" | sed 's/.*frame {"x":\([0-9]*\),"y":\([0-9]*\),"width":\([0-9]*\).*/\1/')
    fy=$(echo "$geo" | sed 's/.*frame {"x":[0-9]*,"y":\([0-9]*\).*/\1/')
    fw=$(echo "$geo" | sed 's/.*frame {"x":[0-9]*,"y":[0-9]*,"width":\([0-9]*\).*/\1/')
    cy=$(echo "$geo" | sed 's/.*client {"x":[0-9]*,"y":\([0-9]*\).*/\1/')
    tx=$((fx + fw / 2)); ty=$(((fy + cy) / 2))
    "$TT_FAKE" move "$tx" "$ty" sleep 200 click right sleep 800
    check opens-on-right-click "boolean true" "$(prop PieOpen)"
    checkmatch hub-names-the-window "TT Window*" "$(prop Hub)"
    check window-pie "maximize|keep-on-top|tile-right|move-to|close|minimize|tile-left|new-window" "$(prop SliceIds)"
    check zoom-key window "$(prop ZoomKey)"
    ask Dismiss >/dev/null; sleep 0.5
    "$TT_FAKE" move "$tx" $((cy + 100)) sleep 100 click left sleep 300 keydown 56 key 61 keyup 56 sleep 800
    check opens-on-alt-f3 "boolean true" "$(prop PieOpen)"
    ;;
bridgesession)
    # KWin started with the theme set (run-e2e.sh): the bridge stays off there.
    checkmatch off-in-kwin "*bridge: off in kwin_wayland*" "$(grep 'tick-tock Qt bridge' "$h/kwin.log" | tr '\n' ' ')"
    # Start time with and without the bridge, to "ready": the faster of two
    # runs each, alternating, so a cold first start counts for neither.
    # A monotonic clock (uptime): the wall clock can step (NTP) mid-run.
    ms() { awk '{ printf "%d", $1 * 1000 }' /proc/uptime; }
    start_kde=999999; start_ticktock=999999
    for round in 1 2; do
        for theme in kde ticktock; do
            : >"$h/qt-$theme.log"; t0=$(ms)
            QT_QPA_PLATFORMTHEME=$theme "$TT_TRAYAPP" "$h/qt-$theme.log" qmenu >>"$h/app.log" 2>&1 &
            pid=$!; waitfor "$h/qt-$theme.log" ready 100; took=$(($(ms) - t0))
            kill "$pid"; wait "$pid" 2>/dev/null
            eval "[ \$took -lt \$start_$theme ] && start_$theme=\$took"
        done
    done
    info "start: kde ${start_kde} ms, ticktock ${start_ticktock} ms"
    if [ "$start_ticktock" -le $((start_kde + 300)) ]; then check no-slow-start ok ok; else check no-slow-start "<= $((start_kde + 300))" "$start_ticktock"; fi
    # On a Qt other than the one it was built with, the theme refuses and
    # Qt takes its next theme: the app starts, without the bridge (audit SH-03).
    : >"$h/qt-other.log"
    TICKTOCK_TEST_QT_VERSION=6.0.0 QT_QPA_PLATFORMTHEME=ticktock "$TT_TRAYAPP" "$h/qt-other.log" qmenu >"$h/qt-other.err" 2>&1 &
    pid=$!; waitfor "$h/qt-other.log" ready 100
    check other-qt-app-starts ready "$(head -n 1 "$h/qt-other.log")"
    checkmatch other-qt-refused "*built with Qt * but running on Qt 6.0.0*" "$(tr '\n' ' ' <"$h/qt-other.err")"
    check other-qt-no-bridge 0 "$(grep -c 'bridge: on in' "$h/qt-other.err")"
    kill "$pid"; wait "$pid" 2>/dev/null
    # No host: the app's own menu, waiting in exec() until Esc.
    : >"$h/qt.log"
    "$TT_TRAYAPP" "$h/qt.log" qmenu >>"$h/app.log" 2>&1 &
    waitfor "$h/qt.log" ready
    checkmatch on-in-the-app "*bridge: on in contextpies-test-trayapp*" "$(tr '\n' ' ' <"$h/app.log")"
    sleep 1
    printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Qt app") { workspace.activeWindow = w; print("tt-qt client " + JSON.stringify(w.clientGeometry)); } }\n' >"$h/find.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/find.js" string:tt-find 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    sleep 0.5
    geo=$(grep -o 'tt-qt client .*' "$h/kwin.log" | tail -n 1)
    qx=$(echo "$geo" | sed 's/.*{"x":\([0-9]*\),"y":\([0-9]*\).*/\1/'); qy=$(echo "$geo" | sed 's/.*{"x":[0-9]*,"y":\([0-9]*\).*/\1/')
    "$TT_FAKE" move $((qx + 300)) $((qy + 200)) sleep 200 click right sleep 1000
    check own-menu-waits "menu" "$(tail -n 1 "$h/qt.log")"
    "$TT_FAKE" key 1 sleep 600
    check own-menu-closed-by-esc "chose none" "$(tail -n 1 "$h/qt.log")"
    # Dolphin with the host running: its menus open as pies.
    if command -v dolphin >/dev/null; then
        start_host
        mkdir -p "$h/files"; echo hi >"$h/files/a.txt"
        dolphin --new-window "$h/files" >>"$h/app.log" 2>&1 &
        i=0; geo=""
        while [ "$i" -lt 40 ] && [ -z "$geo" ]; do
            sleep 0.5; i=$((i + 1))
            # Maximized, so the view is large wherever Dolphin's size comes from.
            printf 'for (const w of workspace.windowList()) { if ((w.resourceClass === "dolphin" || w.resourceClass === "org.kde.dolphin") && w.normalWindow && !w.transient) { workspace.activeWindow = w; w.setMaximize(true, true); const g = w.clientGeometry; print("tt-dolphin client " + JSON.stringify({x: Math.round(g.x), y: Math.round(g.y), width: Math.round(g.width), height: Math.round(g.height)})); } }\n' >"$h/find2.js"
            id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/find2.js" "string:tt-find2-$i" 2>/dev/null | awk '{print $2}')
            dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
            sleep 0.3
            # The largest of Dolphin's windows (it may open a small second one).
            geo=$(grep -o 'tt-dolphin client .*' "$h/kwin.log" | sed 's/.*"height":\([0-9]*\).*/\1 &/' | sort -n | tail -n 1 | cut -d' ' -f2-)
            # Read again once maximized: it maps small first.
            [ "$(echo "$geo" | sed -n 's/.*"height":\([0-9]*\).*/\1/p')" -ge 300 ] 2>/dev/null || geo=""
        done
        # Let Dolphin settle (it lists the folder and starts its KIO workers)
        # and the maximize apply, then read its size again.
        sleep 5
        id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/find2.js" string:tt-find2-final 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
        sleep 0.5
        geo=$(grep -o 'tt-dolphin client .*' "$h/kwin.log" | tail -n 2 | sed 's/.*"height":\([0-9]*\).*/\1 &/' | sort -n | tail -n 1 | cut -d' ' -f2-)
        info "dolphin $geo"
        dx=$(echo "$geo" | sed 's/.*{"x":\([0-9]*\),"y":\([0-9]*\),"width":\([0-9]*\),"height":\([0-9]*\).*/\1/')
        dy=$(echo "$geo" | sed 's/.*{"x":[0-9]*,"y":\([0-9]*\).*/\1/')
        dw=$(echo "$geo" | sed 's/.*{"x":[0-9]*,"y":[0-9]*,"width":\([0-9]*\).*/\1/')
        dh=$(echo "$geo" | sed 's/.*"height":\([0-9]*\).*/\1/')
        # Empty space low in the view: the folder's own menu.
        "$TT_FAKE" move $((dx + dw * 2 / 3)) $((dy + dh * 4 / 5)) sleep 300 click right sleep 2000
        command -v spectacle >/dev/null && timeout 10 spectacle -b -n -f -o "$h/screen.png" >/dev/null 2>&1
        check dolphin-menu-as-pie "boolean true" "$(prop PieOpen)"
        info "dolphin pie: $(prop Hub) / $(prop Slices)"
        # Eight fixed places (the maintainer, 2026-12-18), by the action names
        # this Dolphin gives them.
        check dolphin-empty-space-places "new|open|paste|mark|sort|info|view|more" "$(prop SliceIds)"
        check dolphin-empty-space-size folder "$(prop ZoomKey)"
        ask Snapshot "string:$h/dolphin.png" >/dev/null
        ask Dismiss >/dev/null
        sleep 1
        # A file: select it (Ctrl+A; a.txt is the folder's only file) and open
        # its menu with the Menu key. Dolphin's item menu opens as the file
        # pie (maintainer decision 2026-11-30), its eight categories in place.
        # One press opens one pie: KMainWindow asked for a second one.
        before=$(grep -c 'context menu opened as a pie' "$h/app.log")
        "$TT_FAKE" keydown 29 key 30 keyup 29 sleep 400 key 127 sleep 2000
        check dolphin-file-pie "boolean true" "$(prop PieOpen)"
        check dolphin-menu-key-opens-once 1 "$(($(grep -c 'context menu opened as a pie' "$h/app.log") - before))"
        # The hub names the selection (from the view's accessibility); read
        # from the menu, since the pointer may aim a slice and the hub show it.
        checkmatch dolphin-file-hub '*"id":"file","label":"a.txt"*' "$(prop MenuDocument)"
        # Opened with the Menu key: at a.txt's icon (rule 2.18), top left in
        # the view, not at the pointer (still low on the right).
        center=$(prop PieCenter); info "dolphin keyboard pie at $center, pointer at $((dx + dw * 2 / 3)),$((dy + dh * 4 / 5))"
        cx=${center%,*}; cy=${center#*,}
        if [ -n "$center" ] && [ "$cx" -lt $((dx + dw / 2)) ] && [ "$cy" -lt $((dy + dh / 2)) ]; then check dolphin-keyboard-at-the-item ok ok
        else check dolphin-keyboard-at-the-item "top left half" "$center"; fi
        check dolphin-file-pie-categories "open|share|organize|mark|remove|info|edit|more" "$(prop SliceIds)"
        # Over a.txt's icon: a hollow ring around it (rule 2.32).
        check dolphin-file-hollow-ring "boolean true" "$(prop PieHollow)"
        check dolphin-file-zoom-key file "$(prop ZoomKey)"
        info "dolphin file pie: $(prop Hub) / $(prop Slices) / $(prop SliceAngles)"
        ask Snapshot "string:$h/dolphin-file.png" >/dev/null
        ask Dismiss >/dev/null
        # A right-click on a.txt's icon (the keyboard pie's middle): the file
        # pie as a hollow ring around it too.
        sleep 1
        if [ -n "$center" ]; then
            "$TT_FAKE" move "$cx" "$cy" sleep 300 click right sleep 2000
            checkmatch dolphin-right-click-file-pie '*"id":"file","label":"a.txt"*' "$(prop MenuDocument)"
            check dolphin-right-click-hollow-ring "boolean true" "$(prop PieHollow)"
            ask Snapshot "string:$h/dolphin-ring.png" >/dev/null
            ask Dismiss >/dev/null
            # Shift asks for the list, not for Dolphin's Delete: it offers the
            # Trash, as Dolphin's menu does without Shift.
            sleep 1
            "$TT_FAKE" move $((cx - 4)) "$cy" sleep 60 move "$cx" "$cy" sleep 300 keydown 42 sleep 150 click right sleep 300 keyup 42 sleep 1500
            check dolphin-shift-is-the-list "boolean true" "$(prop ListForm)"
            checkmatch dolphin-shift-list-has-the-trash "*|Move to Trash|*" "$(prop Slices)"
            check dolphin-shift-list-has-no-delete "" "$(prop Slices | tr '|' '\n' | grep -x Delete)"
            ask Dismiss >/dev/null
        fi
    else
        info "no dolphin here: the Dolphin check is left out"
    fi
    ;;
titlebar)
    start_host
    "$TT_TRAYAPP" "$h/window.log" window >>"$h/app.log" 2>&1 &
    sleep 1.5
    # Where KWin placed the window, through KWin scripting.
    printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Window") { workspace.activeWindow = w; print("tt-window frame " + JSON.stringify(w.frameGeometry) + " client " + JSON.stringify(w.clientGeometry) + " decorated " + !w.noBorder); } }\n' >"$h/place.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/place.js" string:tt-place 2>>"$h/app.log" | awk '{print $2}')
    info "placement script $id"
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >>"$h/app.log" 2>&1 \
        || dbus-send --session --print-reply --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.start >>"$h/app.log" 2>&1
    sleep 0.5
    # Where the title bar is: between the frame's top and the client's top.
    geo=$(grep -o 'tt-window frame .*' "$h/kwin.log" | tail -n 1)
    info "$geo"
    fx=$(echo "$geo" | sed 's/.*frame {"x":\([0-9]*\),"y":\([0-9]*\),"width":\([0-9]*\).*/\1/')
    fy=$(echo "$geo" | sed 's/.*frame {"x":[0-9]*,"y":\([0-9]*\).*/\1/')
    fw=$(echo "$geo" | sed 's/.*frame {"x":[0-9]*,"y":[0-9]*,"width":\([0-9]*\).*/\1/')
    cy=$(echo "$geo" | sed 's/.*client {"x":[0-9]*,"y":\([0-9]*\).*/\1/')
    tx=$((fx + fw / 2)); ty=$(((fy + cy) / 2))
    info "title bar at $tx,$ty"
    checkmatch plugin-loaded "*ticktock-titlebar*" "$(dbus-send --session --print-reply --dest=org.kde.KWin /Plugins org.freedesktop.DBus.Properties.Get string:org.kde.KWin.Plugins string:LoadedPlugins 2>/dev/null | tr '\n' ' ')"
    # A right-click on the title bar (rule 2.40): just below the frame's top edge.
    "$TT_FAKE" move "$tx" "$ty" sleep 200 click right sleep 800
    check opens-on-right-click "boolean true" "$(prop PieOpen)"
    checkmatch idle-hub "TT Window*" "$(prop Hub)"
    checkmatch target-is-the-window "TT Window*" "$(target)"
    aimed_hub aimed-hub "Close"
    check window-pie "maximize|keep-on-top|tile-right|move-to|close|minimize|tile-left|new-window" "$(prop SliceIds)"
    check zoom-key window "$(prop ZoomKey)"
    ask Snapshot "string:$h/titlebar.png" >/dev/null
    ask Dismiss >/dev/null; sleep 0.5
    check dismissed "boolean false" "$(prop PieOpen)"
    # Arranged in System Settings (ticktockrc [Layouts]): applies to the next
    # pie of the running host.
    kwriteconfig6 --file ticktockrc --group Layouts --key window item:close,empty,item:maximize
    "$TT_FAKE" move "$tx" "$ty" sleep 200 click right sleep 800
    check arranged-window-pie "close|gap-1|maximize" "$(prop SliceIds)"
    ask Dismiss >/dev/null; sleep 0.5
    kwriteconfig6 --file ticktockrc --group Layouts --key window --delete
    # With Shift held (42 = left Shift), the window pie opens as the themed
    # classic list (rule 2.41), the plugin reporting the modifier.
    "$TT_FAKE" move "$tx" "$ty" sleep 200 keydown 42 sleep 150 click right sleep 300 keyup 42 sleep 800
    check shift-right-click-opens "boolean true" "$(prop PieOpen)"
    check shift-right-click-is-the-list "boolean true" "$(prop ListForm)"
    checkmatch list-window-surface-title "?* – context menu" "$(prop SurfaceTitle)" # for screen readers (phase 7.1)
    check list-window-zoom-key window "$(prop ZoomKey)"
    ask Dismiss >/dev/null; sleep 0.5
    # Without Shift, the pie again.
    "$TT_FAKE" move "$tx" "$ty" sleep 200 click right sleep 800
    check plain-right-click-is-a-pie "boolean false" "$(prop ListForm)"
    ask Dismiss >/dev/null; sleep 0.5
    # The window operations shortcut, Alt+F3 (56 = left Alt, 61 = F3).
    "$TT_FAKE" move "$tx" $((cy + 100)) sleep 100 click left sleep 300 keydown 56 key 61 keyup 56 sleep 800
    check opens-on-alt-f3 "boolean true" "$(prop PieOpen)"
    checkmatch input-reported "*window menu asked for (mouse), handed to the window pie*window menu asked for (keyboard), handed to the window pie*" "$(grep ticktock-titlebar: "$h/kwin.log" | tr '\n' ' ')"
    # With no window pie host, KWin's own menu opens as always.
    ask Dismiss >/dev/null; sleep 0.3
    hostPid=$(dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID \
        string:org.ticktock.ContextPies 2>/dev/null | awk '{print $2}')
    kill "$hostPid"; sleep 0.5
    "$TT_FAKE" move "$tx" "$ty" sleep 200 click right sleep 600 key 1 sleep 300
    checkmatch falls-back-to-kwin "*window menu asked for (mouse), KWin's own menu*" "$(grep ticktock-titlebar: "$h/kwin.log" | tr '\n' ' ')"
    ;;
tablerings)
    # `tablestroke` with a PC handheld's rows of the input matrix (run-e2e.sh):
    # a finger held on an app icon or a file on the Table opens a pie whose
    # submenus are child rings (LevelForm 6, an arc), in one stroke and by taps.
    mkdir -p "$h/files" "$XDG_DATA_HOME/applications"
    echo hello >"$h/files/note.txt"
    printf '[Desktop Entry]\nType=Application\nName=TT App\nIcon=applications-other\nExec=true\nActions=new-window;\nStartupNotify=false\n\n[Desktop Action new-window]\nName=New Window\nExec=true\n' \
        >"$XDG_DATA_HOME/applications/tt-app.desktop"
    kbuildsycoca6 --noincremental >>"$h/app.log" 2>&1
    : >"$h/strokes.log"
    start_host
    "$TT_TRAYAPP" "$h/strokes.log" strokes tt-app "$h/files/note.txt" >>"$h/app.log" 2>&1 &
    waitfor "$h/strokes.log" ready 100; sleep 0.5
    gone() { ask Dismiss >/dev/null; waitprop PieOpen "boolean false" 50; waitprop SurfaceClosing "boolean false" 50; sleep 0.3; }
    for what in app file; do
        [ "$what" = app ] && ax=300 || ax=900
        ay=400
        # Held and lifted in place, then a tap on Open.
        "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1500 touch-up 0 touch-frame sleep 400
        waitprop PieOpen "boolean true" 50; ready
        root=$(prop SliceIds); p=$(ask SlicePoint string:id:open); ox=$(px "$p"); oy=$(py "$p")
        "$TT_FAKE" touch-down 0 "$ox" "$oy" touch-frame sleep 60 touch-up 0 touch-frame sleep 500
        inside=$(prop SliceIds)
        [ "$inside" != "$root" ] && same=no || same=yes
        check "$what-tapped-submenu-is-a-ring" "no int32 6" "$same $(prop LevelForm)"
        gone
        # Hold, slide, lift: the finger never comes to the pie's own input layer.
        "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1500 touch-move 0 $(((ax + ox) / 2)) $(((ay + oy) / 2)) touch-frame sleep 60 \
            touch-move 0 "$ox" "$oy" touch-frame sleep 200 touch-up 0 touch-frame sleep 700
        check "$what-strokes-submenu-is-a-ring" "$inside int32 6" "$(prop SliceIds) $(prop LevelForm)"
        gone
    done
    ;;
titlebarrings)
    # The title bar's pie with a PC handheld's rows of the input matrix
    # (run-e2e.sh sets them): a finger's submenu is a child ring (LevelForm 6,
    # an arc), in one stroke and by taps.
    start_host
    "$TT_TRAYAPP" "$h/window.log" window >>"$h/app.log" 2>&1 &
    sleep 1.5
    echo 'for (const w of workspace.windowList()) { if (w.caption === "TT Window") { const bar = (w.clientGeometry.y - w.frameGeometry.y) / 2; w.frameGeometry = {x: 380, y: 200, width: 600, height: 400}; workspace.activeWindow = w; print("tt-bar " + Math.round(200 + bar)); } }' >"$h/place.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/place.js" string:tt-place 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    i=0
    while [ "$i" -lt 30 ] && ! grep -q "tt-bar " "$h/kwin.log"; do sleep 0.1; i=$((i + 1)); done
    sleep 0.5
    tx=680; ty=$(grep -o "tt-bar [0-9]*" "$h/kwin.log" | tail -n 1 | awk '{print $2}'); ty=${ty:-214}
    gone() { ask Dismiss >/dev/null; waitprop PieOpen "boolean false" 30; waitprop SurfaceClosing "boolean false" 30; sleep 0.3; }
    ran() { grep -c "window pie: window.$1 not run" "$h/app.log"; }
    for n in 1 2; do # the second time the finger has been used in a pie already
        "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 1200 touch-up 0 touch-frame sleep 400
        waitprop PieOpen "boolean true" 20
        check "hold-opens-the-pie-$n" "boolean true" "$(prop PieOpen)"
        p=$(ask SlicePoint string:id:close); clx=$(px "$p"); cly=$(py "$p")
        "$TT_FAKE" touch-down 0 "$clx" "$cly" touch-frame sleep 60 touch-up 0 touch-frame sleep 500
        check "tapped-submenu-is-a-ring-$n" "force-close|close int32 6" "$(prop SliceIds) $(prop LevelForm)"
        gone
    done
    # Hold, slide, lift: the finger never comes to the pie's own input layer.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 1200 touch-move 0 "$clx" "$cly" touch-frame sleep 200 \
        touch-up 0 touch-frame sleep 700
    check the-strokes-submenu-is-a-ring "force-close|close int32 6" "$(prop SliceIds) $(prop LevelForm)"
    p=$(ask SlicePoint string:id:close); c=$(prop PieCenter)
    "$TT_FAKE" touch-down 0 "$(px "$p")" "$(py "$p")" touch-frame sleep 60 touch-up 0 touch-frame sleep 500
    check a-tap-on-close-closes-nothing "0 boolean true" "$(ran close) $(prop PieOpen)"
    # shellcheck disable=SC2046 # several arguments
    "$TT_FAKE" touch-down 0 "$(px "$p")" "$(py "$p")" touch-frame sleep 100 \
        $(outward "$tx" "$ty" "$(px "$p")" "$(py "$p")" | sed 's/move \([-0-9]* [-0-9]*\)/touch-move 0 \1 touch-frame/g') \
        sleep 300 touch-up 0 touch-frame sleep 500
    check the-pull-out-of-the-ring-closes 1 "$(ran close)"
    info "the ring's middle was $c"
    gone
    # KWin's fake pointer reaches Qt as a touchpad, which has rings there too;
    # a mouse's node chain is tst_handheld.qml's. Right after the finger:
    "$TT_FAKE" move $((tx + 40)) "$ty" sleep 100 move "$tx" "$ty" sleep 200 click right sleep 500
    waitprop PieOpen "boolean true" 20
    p=$(ask SlicePoint string:id:close)
    "$TT_FAKE" move $(($(px "$p") + 4)) "$(py "$p")" sleep 100 move "$(px "$p")" "$(py "$p")" sleep 200 click left sleep 500
    check the-touchpads-submenu-is-a-ring "force-close|close int32 6" "$(prop SliceIds) $(prop LevelForm)"
    gone
    ;;
titlebartouch)
    check no-matrix-in-the-environment "" "${TICKTOCK_INPUT_MATRIX:-}"
    start_host
    "$TT_TRAYAPP" "$h/window.log" window >>"$h/app.log" 2>&1 &
    sleep 1.5
    # Where the window is, into wx wy ww wh and the client's top cy. With
    # "place", it first goes back to where it was at the start.
    places=0
    window_is() { # [place]
        places=$((places + 1))
        {
            echo 'for (const w of workspace.windowList()) { if (w.caption === "TT Window") {'
            [ -z "${1:-}" ] || echo 'w.setMaximize(false, false); w.tile = null; w.frameGeometry = {x: 380, y: 200, width: 600, height: 400};'
            echo "workspace.activeWindow = w; const f = w.frameGeometry, c = w.clientGeometry;"
            echo "print(\"tt-place $places \" + [f.x, f.y, f.width, f.height, c.y].map(Math.round).join(\" \")); } }"
        } >"$h/place$places.js"
        id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/place$places.js" "string:tt-place$places" 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
        i=0
        while [ "$i" -lt 30 ] && ! grep -q "tt-place $places " "$h/kwin.log"; do sleep 0.1; i=$((i + 1)); done
        set -- $(grep -o "tt-place $places .*" "$h/kwin.log" | tail -n 1)
        wx=${3:-0}; wy=${4:-0}; ww=${5:-0}; wh=${6:-0}; cy=${7:-0}
    }
    put_back() { window_is place; sleep 0.5; window_is; }
    ran() { grep -c "window pie: window.$1 not run" "$h/app.log"; } # how often a choice ran (nobody runs it here)
    allran() { grep -c "window pie: window\..* not run" "$h/app.log"; }
    gone() { ask Dismiss >/dev/null; waitprop PieOpen "boolean false" 30; waitprop SurfaceClosing "boolean false" 30; sleep 0.3; }
    put_back
    tx=$((wx + ww / 2)); ty=$(((wy + cy) / 2)); home="$wx,$wy ${ww}x$wh"
    info "window $home, title bar at $tx,$ty"

    # A tap is a tap, and a press let go before the hold time too.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 60 touch-up 0 touch-frame sleep 900
    check tap-opens-nothing "boolean false" "$(prop PieOpen)"
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 250 touch-up 0 touch-frame sleep 800
    check short-press-opens-nothing "boolean false" "$(prop PieOpen)"

    # Held, with a resting finger's shake: the pie opens under the finger.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 200 touch-move 0 $((tx + 7)) $((ty + 6)) touch-frame sleep 100 \
        touch-move 0 $((tx + 2)) $((ty + 1)) touch-frame sleep 2200 touch-up 0 touch-frame sleep 600 &
    finger=$!
    waitprop PieOpen "boolean true" 20
    check hold-opens-the-window-pie "boolean true" "$(prop PieOpen)"
    check hold-pie-is-the-window-pie "maximize|keep-on-top|tile-right|move-to|close|minimize|tile-left|new-window" "$(prop SliceIds)"
    wait "$finger"
    check lifted-in-place-stays-open "boolean true" "$(prop PieOpen)"
    checkmatch lifted-in-place-aims-nothing "TT Window*" "$(prop Hub)"
    check lifted-in-place-chooses-nothing 0 "$(allran)"
    ready
    check pie-has-the-keyboard "boolean true" "$(prop KeyboardReady)"
    # Where its slices are: the later holds open the same pie.
    minimize=$(ask SlicePoint string:id:minimize); close=$(ask SlicePoint string:id:close)
    mx=$(px "$minimize"); my=$(py "$minimize"); clx=$(px "$close"); cly=$(py "$close")
    info "Minimize at $minimize, Close at $close"
    # It is there for taps.
    "$TT_FAKE" touch-down 0 "$mx" "$my" touch-frame sleep 60 touch-up 0 touch-frame sleep 300
    waitprop PieOpen "boolean false" 30
    check a-tap-then-chooses 1 "$(ran minimize)"
    gone; window_is
    check holding-moves-no-window "$home" "$wx,$wy ${ww}x$wh"

    # Esc closes a pie a finger opened, lifted or still down.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 900 touch-up 0 touch-frame sleep 300
    check esc-pie-open "boolean true" "$(prop PieOpen)"
    ready; "$TT_FAKE" key 1 sleep 200; waitprop PieOpen "boolean false" 20
    check esc-closes-it "boolean false" "$(prop PieOpen)"
    gone
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 3500 touch-up 0 touch-frame sleep 300 &
    finger=$!
    waitprop PieOpen "boolean true" 20; ready
    "$TT_FAKE" key 1 sleep 200; waitprop PieOpen "boolean false" 15
    check esc-closes-it-with-the-finger-down "boolean false" "$(prop PieOpen)"
    wait "$finger"; sleep 0.3
    check the-lift-opens-nothing "boolean false" "$(prop PieOpen)"
    check esc-chose-nothing 1 "$(allran)"
    gone; put_back

    # One stroke (rule 2.17): hold, slide, lift on a slice chooses it, and
    # moving alone does not.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 1500 touch-move 0 $(((tx + mx) / 2)) $(((ty + my) / 2)) touch-frame sleep 60 \
        touch-move 0 "$mx" "$my" touch-frame sleep 2000 touch-up 0 touch-frame sleep 300 &
    finger=$!
    sleep 2.4
    check sliding-alone-keeps-the-pie "boolean true" "$(prop PieOpen)"
    checkmatch sliding-aims-the-slice "Minimize*" "$(prop Hub)"
    check sliding-alone-chooses-nothing 1 "$(ran minimize)"
    wait "$finger"; waitprop PieOpen "boolean false" 20
    check lifting-on-a-slice-chooses-it 2 "$(ran minimize)"
    check lifting-on-a-slice-closes-the-pie "boolean false" "$(prop PieOpen)"
    gone; window_is
    check the-stroke-moves-no-window "$home" "$wx,$wy ${ww}x$wh"
    # Out and back to the middle: nothing is chosen (rule 1.4).
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 1200 touch-move 0 "$mx" "$my" touch-frame sleep 200 \
        touch-move 0 "$tx" "$ty" touch-frame sleep 200 touch-up 0 touch-frame sleep 400
    check back-to-the-middle-chooses-nothing 2 "$(allran)"
    gone

    # Close still needs its pull: the stroke opens its ring, a tap there does
    # nothing, the pull past the rim closes.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 1200 touch-move 0 "$clx" "$cly" touch-frame sleep 200 \
        touch-up 0 touch-frame sleep 700
    check the-stroke-opens-close "force-close|close" "$(prop SliceIds)"
    check the-stroke-closes-nothing 2 "$(allran)"
    p=$(ask SlicePoint string:id:close)
    "$TT_FAKE" touch-down 0 "$(px "$p")" "$(py "$p")" touch-frame sleep 60 touch-up 0 touch-frame sleep 500
    check a-tap-on-close-closes-nothing 2 "$(allran)"
    check a-tap-on-close-keeps-the-pie "boolean true" "$(prop PieOpen)"
    c=$(prop PieCenter); p=$(ask SlicePoint string:id:close)
    # shellcheck disable=SC2046 # several arguments
    "$TT_FAKE" touch-down 0 "$(px "$p")" "$(py "$p")" touch-frame sleep 100 \
        $(outward "$(px "$c")" "$(py "$c")" "$(px "$p")" "$(py "$p")" | sed 's/move \([-0-9]* [-0-9]*\)/touch-move 0 \1 touch-frame/g') \
        sleep 300 touch-up 0 touch-frame sleep 500
    check the-pull-closes 1 "$(ran close)"
    gone

    # A second finger ends it, and nothing is chosen: during the hold no pie
    # comes, during the stroke the pie stays.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 200 touch-down 1 $((tx + 60)) $((cy + 150)) touch-frame sleep 900 \
        touch-up 1 touch-frame sleep 50 touch-up 0 touch-frame sleep 400
    check second-finger-stops-the-hold "boolean false" "$(prop PieOpen)"
    gone
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 1200 touch-move 0 "$mx" "$my" touch-frame sleep 200 \
        touch-down 1 "$clx" "$cly" touch-frame sleep 200 touch-up 0 touch-frame sleep 100 touch-up 1 touch-frame sleep 500
    check second-finger-chooses-nothing 3 "$(allran)"
    check second-finger-leaves-the-pie "boolean true" "$(prop PieOpen)"
    "$TT_FAKE" touch-down 0 "$mx" "$my" touch-frame sleep 60 touch-up 0 touch-frame sleep 300
    waitprop PieOpen "boolean false" 20
    check after-a-second-finger-taps-work 3 "$(ran minimize)"
    gone
    # So does a lost touch.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 200 touch-cancel sleep 900
    check lost-touch-stops-the-hold "boolean false" "$(prop PieOpen)"
    # KWin itself still waits for that finger: a tap ends its press.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 60 touch-up 0 touch-frame sleep 800
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 1200 touch-move 0 "$mx" "$my" touch-frame sleep 200 touch-cancel sleep 500
    check lost-touch-chooses-nothing 4 "$(allran)"
    check lost-touch-leaves-the-pie "boolean true" "$(prop PieOpen)"
    "$TT_FAKE" touch-down 0 "$mx" "$my" touch-frame sleep 60 touch-up 0 touch-frame sleep 300
    waitprop PieOpen "boolean false" 20
    check after-a-lost-touch-taps-work 4 "$(ran minimize)"
    gone; window_is
    check still-no-window-moved "$home" "$wx,$wy ${ww}x$wh"

    # Moved before the hold time, the finger is KWin's to the end: it drags
    # the window, however long it then rests, and tiles it at an edge.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 100 touch-move 0 $((tx + 30)) $((ty + 20)) touch-frame sleep 50 \
        touch-move 0 $((tx + 90)) $((ty + 60)) touch-frame sleep 900 touch-up 0 touch-frame sleep 500
    check a-drag-opens-nothing "boolean false" "$(prop PieOpen)"
    window_is
    check a-drag-moves-the-window "470,260 600x400" "$wx,$wy ${ww}x$wh"
    put_back
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 100 touch-move 0 $((tx - 100)) $((ty + 50)) touch-frame sleep 50 \
        touch-move 0 200 300 touch-frame sleep 50 touch-move 0 1 300 touch-frame sleep 400 touch-up 0 touch-frame sleep 800
    window_is
    check a-drag-to-the-edge-tiles "0,0 $((${TICKTOCK_TEST_WIDTH:-1366} / 2))x${TICKTOCK_TEST_HEIGHT:-768}" "$wx,$wy ${ww}x$wh"
    check tiling-opens-nothing "boolean false" "$(prop PieOpen)"
    put_back

    # A title bar button stays one: held and let go on Maximize, the window
    # is maximized, and no pie opens.
    "$TT_FAKE" touch-down 0 $((wx + ww - 45)) "$ty" touch-frame sleep 1100 touch-up 0 touch-frame sleep 800
    check a-held-button-opens-nothing "boolean false" "$(prop PieOpen)"
    window_is
    check a-held-button-is-a-button "${TICKTOCK_TEST_WIDTH:-1366}" "$ww"
    put_back
    # So does a double tap, held or not: KWin maximizes the window.
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 60 touch-up 0 touch-frame sleep 80 \
        touch-down 0 "$tx" "$ty" touch-frame sleep 1100 touch-up 0 touch-frame sleep 800
    check a-held-double-tap-opens-nothing "boolean false" "$(prop PieOpen)"
    window_is
    check a-double-tap-maximizes "${TICKTOCK_TEST_WIDTH:-1366}" "$ww"
    # Maximized, its title bar at the screen's top edge: the pie opens there
    # as a fan, and lifting in place still chooses nothing.
    "$TT_FAKE" touch-down 0 400 $(((wy + cy) / 2)) touch-frame sleep 1100 touch-up 0 touch-frame sleep 500
    check at-the-edge-opens "boolean true" "$(prop PieOpen)"
    check at-the-edge-chooses-nothing 5 "$(allran)"
    gone; window_is
    check at-the-edge-stays-maximized "${TICKTOCK_TEST_WIDTH:-1366}" "$ww"
    put_back

    # With every menu as the classic list (rule 2.41), the same hold.
    kwriteconfig6 --file ticktockrc --group ContextMenus --key Style list
    "$TT_FAKE" touch-down 0 "$tx" "$ty" touch-frame sleep 1100 touch-up 0 touch-frame sleep 500
    check as-a-list-opens "boolean true" "$(prop PieOpen)"
    check as-a-list-is-the-list "boolean true" "$(prop ListForm)"
    check as-a-list-chooses-nothing 5 "$(allran)"
    gone
    kwriteconfig6 --file ticktockrc --group ContextMenus --key Style --delete

    # A hold that proves to be none (the plugin saw an older lift only after
    # its timer): the pie goes again.
    windowpie() { # method args...
        m="$1"; shift
        gdbus call --session --dest org.ticktock.WindowPie --object-path /WindowPie --method "org.ticktock.WindowPie.$m" "$@" 2>>"$h/app.log"
    }
    windowpie TitleBarHold tt touch 640.0 400.0 9 "{'title': <'TT Window'>}" >/dev/null
    waitprop PieOpen "boolean true" 20
    check a-hold-opens "boolean true" "$(prop PieOpen)"
    windowpie TitleBarCancel 9 true >/dev/null
    waitprop PieOpen "boolean false" 20
    check a-hold-undone-closes "boolean false" "$(prop PieOpen)"
    gone
    windowpie TitleBarHold tt mouse 640.0 400.0 9 "{'title': <'TT Window'>}" >/dev/null; sleep 0.8
    check a-row-without-a-hold-opens-nothing "boolean false" "$(prop PieOpen)"

    # Every other way in, with the installed matrix in force: one pie each.
    opened() { grep -c 'the pie is on' "$h/app.log"; }
    n=$(opened); "$TT_FAKE" move "$tx" "$ty" sleep 200 click right sleep 900
    check right-click-opens "boolean true" "$(prop PieOpen)"
    check right-click-opens-once $((n + 1)) "$(opened)"
    gone
    n=$(opened); "$TT_FAKE" move "$tx" $((cy + 100)) sleep 100 click left sleep 300 keydown 56 key 61 keyup 56 sleep 900
    check alt-f3-opens "boolean true" "$(prop PieOpen)"
    check alt-f3-opens-once $((n + 1)) "$(opened)"
    gone
    for input in mouse touchpad pen touch keyboard controller unknown; do
        n=$(opened)
        windowpie ContextTrigger tt "$input" 640.0 400.0 "{'title': <'TT Window'>}" >/dev/null
        waitprop PieOpen "boolean true" 20; ready
        check "trigger-$input-opens" "boolean true" "$(prop PieOpen)"
        sleep 0.3
        check "trigger-$input-opens-once" $((n + 1)) "$(opened)"
        gone
    done
    # Which of them hold: only the touch screen's row does.
    for input in mouse touchpad pen touch keyboard controller; do
        held=$(windowpie TitleBarPress tt "$input" 640.0 400.0 7 "{}")
        [ "$input" = touch ] && want="(500, 12.0)" || want="(-1, 12.0)"
        check "hold-of-$input" "$want" "$held"
    done
    ;;
tablestroke)
    # A finger held on an app icon or a file on the Table (rules 2.17, 2.18).
    # The stand-in's window covers the screen, keeps the touch and passes it
    # on, as the Table does (trayapp's "strokes"): an app icon on its left half,
    # a file on its right.
    mkdir -p "$h/files" "$XDG_DATA_HOME/applications"
    echo hello >"$h/files/note.txt"
    printf '#!/bin/sh\necho "app $*" >>"%s/app-runs.log"\n' "$h" >"$h/tt-app.sh"; chmod +x "$h/tt-app.sh"
    printf '[Desktop Entry]\nType=Application\nName=TT App\nIcon=applications-other\nExec=%s open\nActions=new-window;\nStartupNotify=false\n\n[Desktop Action new-window]\nName=New Window\nExec=%s new-window\n' \
        "$h/tt-app.sh" "$h/tt-app.sh" >"$XDG_DATA_HOME/applications/tt-app.desktop"
    kbuildsycoca6 --noincremental >>"$h/app.log" 2>&1
    : >"$h/app-runs.log"; : >"$h/strokes.log"
    start_host
    start_table() {
        : >"$h/strokes.log"
        "$TT_TRAYAPP" "$h/strokes.log" strokes tt-app "$h/files/note.txt" >>"$h/app.log" 2>&1 &
        tablePid=$!
        waitfor "$h/strokes.log" ready 100; sleep 0.5
    }
    start_table
    say() { # calls: the stand-in makes them, on its own connection
        gdbus call --session --dest org.ticktock.TestStrokes --object-path /Strokes --method org.ticktock.TestStrokes.Say "$1" >/dev/null 2>>"$h/app.log"
    }
    gone() { ask Dismiss >/dev/null; waitprop PieOpen "boolean false" 50; waitprop SurfaceClosing "boolean false" 50; sleep 0.3; }
    isopen() { waitprop PieOpen "boolean true" 50; ready; }
    # The open pie is still at its first level: nothing was chosen in it.
    untouched() { # name ids
        check "$1-stays-open" "boolean true" "$(prop PieOpen)"
        check "$1-chooses-nothing" "$2" "$(prop SliceIds)"
    }
    tap() { "$TT_FAKE" touch-down 0 "$1" "$2" touch-frame sleep 60 touch-up 0 touch-frame sleep 400; }
    # The first pie of a new host is the slow one; it also says where the
    # slices are. The mouse then rests on Open, and must aim nothing.
    ax=300; ay=400
    ask ShowLauncherActions string:tt-app "int32:$ax" "int32:$ay" >/dev/null; isopen
    root=$(prop SliceIds); open=$(ask SlicePoint string:id:open); info=$(ask SlicePoint string:id:info)
    ox=$(px "$open"); oy=$(py "$open"); ix=$(px "$info"); iy=$(py "$info")
    info "app pie $root, Open at $open, Info at $info"
    gone
    "$TT_FAKE" move "$ox" "$oy" sleep 200

    # The app icon: held and lifted in place.
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1500 touch-move 0 $((ax + 5)) $((ay + 4)) touch-frame sleep 100 touch-up 0 touch-frame sleep 500
    isopen
    untouched lifted-in-place "$root"
    checkmatch lifted-in-place-aims-nothing "TT App*" "$(prop Hub)"
    tap "$ox" "$oy"
    inside=$(prop SliceIds)
    check a-tap-then-chooses "Open|New Window" "$(prop Slices)"
    gone
    # Held, slid, lifted: one stroke.
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1500 touch-move 0 $(((ax + ox) / 2)) $(((ay + oy) / 2)) touch-frame sleep 60 \
        touch-move 0 "$ox" "$oy" touch-frame sleep 2500 touch-up 0 touch-frame sleep 400 &
    finger=$!
    sleep 3
    untouched sliding-alone "$root"
    checkmatch sliding-aims-the-slice "Open*" "$(prop Hub)"
    wait "$finger"
    check lifting-on-a-slice-chooses-it "$inside" "$(prop SliceIds)"
    # Now it is a pie like any other: a tap runs Open's own Open.
    p=$(ask SlicePoint string:Open); tap "$(px "$p")" "$(py "$p")"
    waitfor "$h/app-runs.log" "app open"
    check the-next-tap-runs-it "app open" "$(cat "$h/app-runs.log")"
    gone

    # A second finger on the pie: neither chooses, and it stays for taps.
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1500 touch-move 0 "$ox" "$oy" touch-frame sleep 200 \
        touch-down 1 "$ix" "$iy" touch-frame sleep 200 touch-up 0 touch-frame sleep 200 touch-up 1 touch-frame sleep 500
    untouched second-finger "$root"
    tap "$ox" "$oy"
    check after-a-second-finger-taps-work "$inside" "$(prop SliceIds)"
    gone
    # The second finger lifts first.
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1500 touch-move 0 "$ox" "$oy" touch-frame sleep 200 \
        touch-down 1 "$ix" "$iy" touch-frame sleep 200 touch-up 1 touch-frame sleep 200 touch-move 0 "$ix" "$iy" touch-frame sleep 100 touch-up 0 touch-frame sleep 500
    untouched second-finger-first "$root"
    gone
    # The pie goes with the second finger still down: the next pie's first tap
    # is that pie's own.
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1500 touch-down 1 "$ix" "$iy" touch-frame sleep 1500 \
        touch-up 1 touch-frame sleep 100 touch-up 0 touch-frame sleep 200 &
    finger=$!
    sleep 2.2; ask Dismiss >/dev/null; wait "$finger"; gone
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1200 touch-up 0 touch-frame sleep 300; isopen
    tap "$ox" "$oy"
    check the-next-pie-takes-its-first-tap "$inside" "$(prop SliceIds)"
    gone

    # A lost touch.
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1500 touch-move 0 "$ox" "$oy" touch-frame sleep 200 touch-cancel sleep 500
    check the-touch-was-lost "touch lost" "$(tail -n 1 "$h/strokes.log")"
    untouched lost-touch "$root"
    tap "$ox" "$oy"
    check after-a-lost-touch-taps-work "$inside" "$(prop SliceIds)"
    gone

    # A file: a hollow ring around its icon.
    fx=1000; fy=400
    ask ShowFileActionsAround "array:string:file://$h/files/note.txt" int32:$((fx - 32)) int32:$((fy - 32)) int32:64 int32:64 >/dev/null; isopen
    froot=$(prop SliceIds); p=$(ask SlicePoint string:id:open); fox=$(px "$p"); foy=$(py "$p")
    gone
    "$TT_FAKE" touch-down 0 $fx $fy touch-frame sleep 1500 touch-up 0 touch-frame sleep 500; isopen
    untouched file-lifted-in-place "$froot"
    check file-opens-as-a-ring "boolean true" "$(prop PieHollow)"
    tap "$fox" "$foy"
    finside=$(prop SliceIds)
    check file-a-tap-then-chooses different "$([ "$finside" != "$froot" ] && echo different)"
    gone
    "$TT_FAKE" touch-down 0 $fx $fy touch-frame sleep 1500 touch-move 0 "$fox" "$foy" touch-frame sleep 300 touch-up 0 touch-frame sleep 500
    check file-one-stroke-chooses "$finside" "$(prop SliceIds)"
    gone
    "$TT_FAKE" touch-down 0 $fx $fy touch-frame sleep 1500 touch-move 0 "$fox" "$foy" touch-frame sleep 200 touch-cancel sleep 500
    untouched file-lost-touch "$froot"
    gone

    # The host is busy, and the pie opens only after the finger has lifted: the
    # stroke still counts, as from the title bar; lifted in place it stays open.
    hostPid=$(dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID \
        string:org.ticktock.ContextPies 2>/dev/null | awk '{print $2}')
    kill -STOP "$hostPid"
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 900 touch-move 0 "$ox" "$oy" touch-frame sleep 60 touch-up 0 touch-frame sleep 300
    waitlast "$h/strokes.log" touch "touch ended"; kill -CONT "$hostPid"; isopen
    waitprop SliceIds "$inside" 20
    check late-pie-a-stroke-chooses "$inside" "$(prop SliceIds)"
    gone
    kill -STOP "$hostPid"
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 900 touch-up 0 touch-frame sleep 300
    waitlast "$h/strokes.log" touch "touch ended"; kill -CONT "$hostPid"; isopen; sleep 0.5
    untouched late-pie-lifted-in-place "$root"
    gone

    # The calls alone, as the stand-in makes them when told to. "slide" is a
    # whole stroke onto Open.
    slide() { echo "stroke $1 $ox $oy 1 0;stroke $1 $ox $oy 1 1"; }
    show="launcher tt-app $ax $ay"
    say "expect a $ax $ay;$show;$(slide a)"; isopen; waitprop SliceIds "$inside" 20
    check said-at-once-chooses "$inside" "$(prop SliceIds)"
    gone
    # Nobody else's: another caller with the stroke's name moves nothing.
    say "expect a $ax $ay;$show"; isopen
    ask Stroke string:a "int32:$ox" "int32:$oy" boolean:true boolean:false >/dev/null
    ask Stroke string:a "int32:$ox" "int32:$oy" boolean:true boolean:true >/dev/null
    ask CancelStroke string:a boolean:true >/dev/null; sleep 0.3
    untouched another-callers-stroke "$root"
    say "$(slide a)"; waitprop SliceIds "$inside" 20
    check its-own-stroke-goes-on "$inside" "$(prop SliceIds)"
    gone
    # Another caller's pie is not the expected one, and the one after it is not
    # either.
    say "expect a $ax $ay"; ask ShowLauncherActions string:tt-app "int32:$ax" "int32:$ay" >/dev/null; isopen
    say "$(slide a)"; sleep 0.5
    untouched another-callers-pie "$root"
    gone
    say "expect a $ax $ay"; ask ShowLauncherActions string:tt-app "int32:$ax" "int32:$ay" >/dev/null; isopen
    say "$show;$(slide a)"; sleep 1; isopen
    untouched the-pie-after-another "$root"
    gone
    # No pie asked for in time: a later one is an ordinary one.
    say "expect a $ax $ay"; sleep 2.6; say "$show"; isopen; say "$(slide a)"; sleep 0.5
    untouched a-stale-stroke "$root"
    gone
    # Cancelled before its pie was asked for, the same.
    say "expect a $ax $ay;cancel a 0;$show;$(slide a)"; isopen; sleep 0.5
    untouched cancelled-before "$root"
    gone
    say "expect a $ax $ay;cancel a 1;$show"; isopen
    untouched undone-before "$root"
    gone
    # The pie does not open (no such app, no such file): nor does the next one
    # get the stroke.
    say "expect a $ax $ay;launcher tt-no-such-app $ax $ay;$show;$(slide a)"; isopen; sleep 0.5
    untouched after-no-app "$root"
    gone
    say "expect a $ax $ay;file - $ax $ay 64 64;$show;$(slide a)"; isopen; sleep 0.5
    untouched after-no-file "$root"
    gone
    # No hold after all: the pie goes.
    say "expect a $ax $ay;$show"; isopen
    say "cancel a 1"; waitprop PieOpen "boolean false" 30
    check undone-closes-the-pie "boolean false" "$(prop PieOpen)"
    gone
    # Another pie takes this one's place: the stroke does not go over to it.
    say "expect a $ax $ay;$show;stroke a $ox $oy 1 0"; isopen
    ask ShowLauncherActions string:tt-app "int32:$ax" "int32:$ay" >/dev/null; isopen
    say "$(slide a)"; sleep 0.5
    untouched a-newer-pie "$root"
    gone
    # A finger on a title bar goes on, whatever the Table expects meanwhile.
    windowpie() { # method args...
        m="$1"; shift
        gdbus call --session --dest org.ticktock.WindowPie --object-path /WindowPie --method "org.ticktock.WindowPie.$m" "$@" >/dev/null 2>>"$h/app.log"
    }
    windowpie TitleBarHold tt touch 640.0 400.0 9 "{'title': <'TT Window'>}"; isopen
    p=$(ask SlicePoint string:id:minimize)
    say "expect a $ax $ay"
    windowpie TitleBarMove 9 "$(px "$p").0" "$(py "$p").0"
    windowpie TitleBarRelease 9 "$(px "$p").0" "$(py "$p").0"
    waitprop PieOpen "boolean false" 30
    check the-title-bars-stroke-goes-on 1 "$(grep -c "window pie: window.minimize not run" "$h/app.log")"
    gone; sleep 2

    # Every menu as the classic list (rule 2.41): the same finger.
    kwriteconfig6 --file ticktockrc --group ContextMenus --key Style list
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1500 touch-up 0 touch-frame sleep 500; isopen
    check as-a-list "boolean true" "$(prop ListForm)"
    untouched as-a-list-lifted-in-place "$root"
    p=$(ask SlicePoint string:id:open)
    gone
    "$TT_FAKE" touch-down 0 "$ax" "$ay" touch-frame sleep 1500 touch-move 0 "$(px "$p")" "$(py "$p")" touch-frame sleep 300 touch-up 0 touch-frame sleep 500
    check as-a-list-one-stroke-chooses "$inside" "$(prop SliceIds)"
    gone
    kwriteconfig6 --file ticktockrc --group ContextMenus --key Style --delete

    # The Table goes with the finger over a slice (plasmashell restarts): the
    # pie stays, nothing is chosen, and its first tap is no second finger.
    say "expect a $ax $ay;$show;stroke a $ox $oy 1 0"; isopen
    kill "$tablePid"; wait "$tablePid" 2>/dev/null; sleep 0.5
    untouched the-table-gone "$root"
    tap "$ox" "$oy"
    check the-table-gone-taps-work "$inside" "$(prop SliceIds)"
    gone
    check nothing-else-ran "app open" "$(cat "$h/app-runs.log")"
    ;;
files)
    # A test app for text files and two service menus, all writing to a log.
    mkdir -p "$h/files" "$XDG_DATA_HOME/applications" "$XDG_DATA_HOME/kio/servicemenus"
    echo hello >"$h/files/note.txt"
    for tool in viewer hello compress; do
        printf '#!/bin/sh\necho "%s $(basename "$1")" >>"%s"\n' "$tool" "$h/files.log" >"$h/tt-$tool.sh"
        chmod +x "$h/tt-$tool.sh"
    done
    printf '[Desktop Entry]\nType=Application\nName=TT Viewer\nExec=%s %%f\nMimeType=text/plain;\nStartupNotify=false\n' "$h/tt-viewer.sh" \
        >"$XDG_DATA_HOME/applications/tt-viewer.desktop"
    printf '#!/bin/sh\necho "folders $(basename "$1")" >>"%s"\n' "$h/files.log" >"$h/tt-folders.sh"; chmod +x "$h/tt-folders.sh"
    printf '[Desktop Entry]\nType=Application\nName=TT Folders\nExec=%s %%u\nMimeType=inode/directory;\nStartupNotify=false\n' "$h/tt-folders.sh" \
        >"$XDG_DATA_HOME/applications/tt-folders.desktop"
    printf '[Default Applications]\ntext/plain=tt-viewer.desktop\ninode/directory=tt-folders.desktop\n' >"$XDG_CONFIG_HOME/mimeapps.list"
    # TT Hello says nothing about what it does (More); Compress with TT is an
    # archive action (Organize, inside Compress).
    printf '[Desktop Entry]\nType=Service\nMimeType=text/plain;\nActions=ttHello;ttCompress\nX-KDE-ServiceTypes=KonqPopupMenu/Plugin\nStartupNotify=false\n\n[Desktop Action ttHello]\nName=TT Hello\nIcon=help-about\nExec=%s %%f\n\n[Desktop Action ttCompress]\nName=Compress with TT\nIcon=archive-insert\nExec=%s %%f\n' \
        "$h/tt-hello.sh" "$h/tt-compress.sh" >"$XDG_DATA_HOME/kio/servicemenus/tt-hello.desktop"
    chmod +x "$XDG_DATA_HOME/kio/servicemenus/tt-hello.desktop"
    kbuildsycoca6 --noincremental >>"$h/app.log" 2>&1
    export TICKTOCK_TEST_CRASH=1 # the host's CrashForTest, at the end of this case
    TT_NOCORE_HOST=1 # ... which leaves no core and no DrKonqi
    start_host
    url="file://$h/files/note.txt"
    check opens "true" "$(ask ShowFileActions "array:string:$url" "int32:$X" "int32:$Y")"
    checkmatch hub-names-the-file "note.txt*" "$(prop Hub)"
    check zoom-key file "$(prop ZoomKey)"
    # The overlay's window is named, for screen readers: Qt gives a window's
    # title to its accessible object (audit F-19).
    check surface-title "note.txt – context pie" "$(prop SurfaceTitle)"
    # Eight categories in fixed places (maintainer decision; PLACEHOLDER layout).
    # By id: a category with one thing in it has that thing's name.
    check categories "open|share|organize|mark|remove|info|edit|more" "$(prop SliceIds)"
    checkmatch info-is-properties '*"id":"info","label":"Properties"*"type":"file.properties"*' "$(prop MenuDocument)"
    checkmatch remove-is-the-trash '*"id":"remove","label":"Move to trash"*"control":{"type":"pull"}*' "$(prop MenuDocument)"
    # A slice found by its id as well as by its label (audit F-20).
    check slice-point-by-id "$(ask SlicePoint string:Organize)" "$(ask SlicePoint string:id:organize)"
    # Edit wears the copy glyph, as rule 2.22 and the atlas pages of artbook
    # 5.17 draw it (the maintainer, 2026-12-17; #124 replaced audit F-13's
    # document-edit).
    check edit-wears-the-copy-icon yes "$(prop MenuDocument | grep -o '"id":"edit","label":"Edit","icon":"[^"]*"' | grep -q tt-copy && echo yes || echo no)"
    first=$(prop SliceAngles)
    info "first: $first"
    ask Snapshot "string:$h/files.png" >/dev/null
    # More holds every entry, those of the categories too (the maintainer,
    # 2026-12-18), and the service menu that fits nowhere else.
    click More
    info "more: $(prop ReelNames)"
    check more-is-the-reel "int32 4" "$(prop LevelForm)"
    checkmatch more-holds-tt-hello "*|TT Hello" "$(prop ReelNames)"
    checkmatch more-holds-the-categories-entries "*|Copy|*|Open|*|Properties|*" "$(prop ReelNames)"
    pick "TT Hello" tt-hello
    waitfor "$h/files.log" "hello note.txt"
    check service-menu-ran "hello note.txt" "$(grep hello "$h/files.log")"
    check closed "boolean false" "$(prop PieOpen)"
    # By the screen's top-left corner the file pie opens as a quarter fan in
    # the corner, away from the pointer, which then rests over one of its
    # slices: moved to fit, the pie aims nothing until the pointer moves (the
    # maintainer, 2026-12-25; the pie engine's aimWaitsForMotion()). The
    # first open finds where Properties' slice is (the middle of its band);
    # the second is summoned there, so the pointer rests on that slice. Then
    # a few pixels' motion aims it, and the hub names it.
    check corner-opens "true" "$(ask ShowFileActions "array:string:$url" int32:100 int32:100)"
    ready
    check corner-is-moved-to-fit "0,0" "$(prop PieCenter)"
    corner=$(ask SlicePoint string:id:info)
    ask Dismiss >/dev/null
    waitprop PieOpen "boolean false" 30
    check corner-opens-on-a-slice "true" "$(ask ShowFileActions "array:string:$url" "int32:$(px "$corner")" "int32:$(py "$corner")")"
    ready; sleep 0.5
    check corner-is-moved-again "0,0" "$(prop PieCenter)"
    checkmatch corner-aims-nothing-at-rest "note.txt*" "$(prop Hub)"
    "$TT_FAKE" move $(($(px "$corner") + 3)) $(($(py "$corner") + 2)) sleep 400
    checkmatch corner-aims-once-moved "Properties*" "$(prop Hub)"
    info "corner: rested at $corner; $(prop SliceAngles)"
    ask Dismiss >/dev/null
    waitprop PieOpen "boolean false" 30
    # Organize: Move to… nearest 3 o'clock (of three slots, 120), in its
    # category's own direction; Compress opens a child pie of the archive
    # actions (decision 33), here the service menu's.
    check opens-again "true" "$(ask ShowFileActions "array:string:$url" "int32:$X" "int32:$Y")"
    check same-places "$first" "$(prop SliceAngles)"
    click Organize
    info "organize: $(prop SliceAngles)"
    # Three slots of 120: Move to… in the one nearest 3 o'clock. No Back
    # slice (open point 16: the maintainer removed it for now).
    # Plugins of the machine's own (Dolphin's Move to new folder, Ark's
    # Compress to…) add items here, outside this test's reach (they are not in
    # XDG_DATA_DIRS): so the rule is checked, not one layout: Copy to… leads at
    # the top, and Move to… is the slice nearest 3 o'clock, whatever else is in.
    check default-in-its-direction "copy-to@0 move-to-nearest-90" "$(prop SliceAngles | awk -F'|' '{
        best = ""; bd = 1e9; first = ""
        for (i = 1; i <= NF; i++) { split($i, a, "@"); if (i == 1) first = $i
            d = a[2] - 90; if (d < 0) d = -d; if (d > 180) d = 360 - d
            if (a[1] == "move-to") mv = d; else if (d < bd) bd = d }
        print first, (mv <= bd ? "move-to-nearest-90" : "move-to-not-nearest") }')"
    check no-back-slice "" "$(prop BackSlice)"
    ask Snapshot "string:$h/organize.png" >/dev/null
    # The test's own archive action: the only one, it is the slice itself; with
    # the machine's own, such as Ark's, they are in Compress.
    case "$(prop Slices)" in
        *"Compress with TT"*) ;;
        *) click Compress ;;
    esac
    checkmatch compress-opens-its-targets "*Compress with TT*" "$(prop Slices)"
    info "compress at $(ask SlicePoint "string:Compress with TT"), center $(prop PieCenter)"
    click "Compress with TT"
    waitfor "$h/files.log" "compress note.txt"
    info "after: open=$(prop PieOpen) last=$(prop LastAction) slices=$(prop Slices)"
    check archive-ran "compress note.txt" "$(grep compress "$h/files.log")"
    # Open: the preferred app is Open, at the top.
    ask ShowFileActions "array:string:$url" "int32:$X" "int32:$Y" >/dev/null
    click Open
    checkmatch open-on-top "open@0*" "$(prop SliceAngles)"
    click Open
    waitfor "$h/files.log" "viewer note.txt"
    check viewer-ran "viewer note.txt" "$(grep viewer "$h/files.log")"
    # The file pie's own actions run (audit F-02): Duplicate, Copy and then a
    # folder's Paste into, Open in new window, and Rename and Move to… (their
    # dialogs open; closed again through KWin).
    mkdir -p "$h/files/sub"
    windows() { # every window's caption, from KWin; with "close <pattern>", closes those
        printf 'var o=[];for (const w of workspace.windowList()) { o.push(w.caption); if ("%s" && w.caption.indexOf("%s") >= 0) { w.closeWindow(); } } print("tt-windows " + JSON.stringify(o));\n' \
            "${1:-}" "${1:-}" >"$h/wl.js"
        n=tt-wl$(date +%s%N) # a new name each time: called in $(…), a counter would not last
        id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/wl.js" "string:$n" 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
        sleep 0.3; grep -o 'tt-windows .*' "$h/kwin.log" | tail -n 1
        dbus-send --session --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript "string:$n" >/dev/null 2>&1
    }
    choose() { # category leaf [url]
        ask ShowFileActions "array:string:${3:-$url}" "int32:$X" "int32:$Y" >/dev/null
        waitprop PieOpen "boolean true"
        click "$1"; click "$2"
    }
    count() { ls "$h/files" | grep -c '^note.*\.txt$'; }
    choose Edit Duplicate
    i=0; while [ "$i" -lt 30 ] && [ "$(count)" -lt 2 ]; do sleep 0.1; i=$((i + 1)); done
    check duplicate-ran 2 "$(count)"
    rm -f "$h/files/note ("*").txt"
    choose Edit Copy
    choose Edit "Paste into" "file://$h/files/sub"
    i=0; while [ "$i" -lt 30 ] && [ ! -e "$h/files/sub/note.txt" ]; do sleep 0.1; i=$((i + 1)); done
    check paste-into-ran yes "$([ -e "$h/files/sub/note.txt" ] && echo yes || echo no)"
    choose Open "Open in new window" "file://$h/files/sub"
    waitfor "$h/files.log" "folders sub"
    check open-in-new-window-ran "folders sub" "$(grep folders "$h/files.log")"
    choose Edit Rename "file://$h/files/sub/note.txt"
    i=0; while [ "$i" -lt 20 ] && ! windows | grep -q Rename; do sleep 0.2; i=$((i + 1)); done
    checkmatch rename-dialog-opens "*Rename*" "$(windows Rename)"
    choose Organize "Move to…" "file://$h/files/sub/note.txt"
    i=0; while [ "$i" -lt 20 ] && ! windows | grep -q "Move to"; do sleep 0.2; i=$((i + 1)); done
    checkmatch move-to-dialog-opens "*Move to*" "$(windows "Move to")"
    sleep 0.5
    # Where the trash takes nothing (a file not on this machine), Move to
    # trash is dimmed and Delete stays; a failed action shows KIO's error
    # instead of nothing (audit F-11).
    t=$(date +%s%N)
    ask ShowFileActions "array:string:sftp://192.0.2.1/x.txt" "int32:$X" "int32:$Y" >/dev/null
    info "remote file pie in $(( ($(date +%s%N) - t) / 1000000 )) ms"
    check remote-trash-dimmed yes "$(prop MenuDocument | grep -o '"id":"trash"[^{}]*' | grep -q '"enabled":false' && echo yes || echo no)"
    check remote-delete-stays yes "$(prop MenuDocument | grep -o '"id":"delete"[^{}]*' | grep -q '"enabled":false' && echo no || echo yes)"
    ask Dismiss >/dev/null; sleep 0.5
    echo gone >"$h/files/gone.txt"
    choose Edit "" "file://$h/files/gone.txt"
    rm -f "$h/files/gone.txt"
    click Duplicate
    i=0; while [ "$i" -lt 20 ] && ! windows | grep -q Error; do sleep 0.2; i=$((i + 1)); done
    checkmatch failed-action-shows-an-error "*Error*" "$(windows Error)"
    sleep 0.5
    # On the Table's folder card (ShowFileActionsAround): a hollow ring around
    # the file's icon, 64 x 64 at (600, 370), centred on it (rule 2.32); an
    # icon over 200 px gets the full pie at its middle.
    check around-opens true "$(ask ShowFileActionsAround "array:string:$url" int32:600 int32:370 int32:64 int32:64)"
    check around-hollow-ring "boolean true" "$(prop PieHollow)"
    check around-centred-on-the-icon "632,402" "$(prop PieCenter)"
    ask Dismiss >/dev/null
    sleep 0.5
    check around-large-opens true "$(ask ShowFileActionsAround "array:string:$url" int32:400 int32:200 int32:400 int32:300)"
    check around-large-full-pie "boolean false" "$(prop PieHollow)"
    check around-large-at-its-middle "600,350" "$(prop PieCenter)"
    ask Dismiss >/dev/null
    sleep 0.5
    # The host started the activity manager before any pie: the first search
    # started it otherwise (KRunner's runners), and KWin, learning the first
    # activity, took the keyboard from the open pie while keys were typed
    # (the 26.04 CI failure). No pie loses the keyboard while typed into
    # (search-kept-the-keyboard, below); the first search is the next one.
    info "$(grep -m 1 'activity manager' "$h/app.log")"
    lost=$(grep -c 'lost the keyboard' "$h/app.log")
    # A modal window of the host ("Open With…" shows KIO's Choose
    # Application) blocked Qt's input to every pie opened while it was up:
    # no key and no click reached it, yet KeyboardReady said yes (in
    # tick-tock-shell's CI on Plasma 6.6 a key lost in the search below made
    # Enter open Choose Application, and every later key check failed). The
    # pie is now the dialog's transient child, which Qt does not block.
    choose Open "Open With…"
    i=0; while [ "$i" -lt 20 ] && ! windows | grep -q "Choose Application"; do sleep 0.2; i=$((i + 1)); done
    checkmatch modal-dialog-up "*Choose Application*" "$(windows "")"
    ask ShowFileActions "array:string:$url" "int32:$X" "int32:$Y" >/dev/null
    waitprop KeyboardReady "boolean true"
    check modal-pie-keyboard-ready "boolean true" "$(prop KeyboardReady)"
    "$TT_FAKE" key 20
    waitprop SearchActive "boolean true" 20
    check modal-pie-takes-a-key "boolean true" "$(prop SearchActive)"
    "$TT_FAKE" key 1
    waitprop SearchActive "boolean false"
    # Esc gave the pie back (a click into a search still up would be lost).
    check modal-esc-ends-the-search "boolean false" "$(prop SearchActive)"
    click Organize
    # Organize's own entries first; the machine's own plugins (Dolphin's Move
    # to New Folder…) may follow, as for default-in-its-direction above.
    checkmatch modal-pie-takes-a-click "Copy to…|Move to…|Compress with TT*" "$(prop Slices)"
    ask Dismiss >/dev/null; sleep 0.6
    windows "Choose Application" >/dev/null; sleep 0.5
    i=0; while [ "$i" -lt 20 ] && windows | grep -q "Choose Application"; do sleep 0.2; i=$((i + 1)); done
    check modal-dialog-closed no "$(windows "" | grep -q 'Choose Application' && echo yes || echo no)"
    # Typing into the pie (rules 2.44, 2.48): tick-tock-home-search's overlay
    # takes its place, the file as the chip; Esc brings the pie back (rule
    # 2.49); the target's own actions come first, so "tt h" and Enter run the
    # service menu's TT Hello (20 = T, 57 = space, 35 = H, 28 = Enter, 1 = Esc).
    ask ShowFileActions "array:string:$url" "int32:$X" "int32:$Y" >/dev/null
    waitprop KeyboardReady "boolean true" # PieOpen is true before the keyboard is (audit F-08)
    "$TT_FAKE" key 20
    waitprop SearchActive "boolean true"
    check typing-opens-the-search "boolean true" "$(prop SearchActive)"
    check search-chip-names-the-file "note.txt" "$(prop SearchChip)"
    "$TT_FAKE" key 1
    waitprop SearchActive "boolean false"
    check esc-brings-the-pie-back "boolean false" "$(prop SearchActive)"
    waitprop KeyboardReady "boolean true"
    check pie-still-open "boolean true" "$(prop PieOpen)"
    before=$(grep -c hello "$h/files.log")
    "$TT_FAKE" key 20 key 20 key 57 key 35 sleep 1500 key 28 sleep 1000
    i=0; while [ "$i" -lt 30 ] && [ "$(grep -c hello "$h/files.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
    check search-runs-the-targets-action "$((before + 1))" "$(grep -c hello "$h/files.log")"
    check search-closed-the-pie "boolean false" "$(prop PieOpen)"
    # Once KeyboardReady, the very next key lands (audit F-08): three tries.
    landed=0
    for try in 1 2 3; do
        ask ShowFileActions "array:string:$url" "int32:$X" "int32:$Y" >/dev/null
        waitprop KeyboardReady "boolean true"
        "$TT_FAKE" key 20
        waitprop SearchActive "boolean true" 20 && landed=$((landed + 1))
        ask Dismiss >/dev/null; sleep 0.6
    done
    check first-key-after-keyboard-ready-lands 3 "$landed"
    check search-kept-the-keyboard "$lost" "$(grep -c 'lost the keyboard' "$h/app.log")"
    # Turned off (ticktockrc [Home] TypeToSearch): typing stays with the pie.
    kwriteconfig6 --file ticktockrc --group Home --key TypeToSearch false
    # The keyboard is the pie's first: a lost key would pass this check for
    # the wrong reason (audit F-14); the same key opened the search above.
    ask ShowFileActions "array:string:$url" "int32:$X" "int32:$Y" >/dev/null
    waitprop KeyboardReady "boolean true"
    check type-to-search-off-keyboard-ready "boolean true" "$(prop KeyboardReady)"
    "$TT_FAKE" key 20 sleep 600
    check type-to-search-off "boolean false" "$(prop SearchActive)"
    check type-to-search-off-pie-stays "boolean true" "$(prop PieOpen)"
    ask Dismiss >/dev/null
    kwriteconfig6 --file ticktockrc --group Home --key TypeToSearch --delete
    sleep 0.5
    # No file to name (audit F-01): an empty list, or an empty URL, opens
    # nothing and the host lives on (it crashed inside KFileItemActions).
    before=$(dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID \
        string:org.ticktock.ContextPies 2>/dev/null | awk '{print $2}')
    check no-urls-no-pie "(false,)" "$(gdbus call --session --dest org.ticktock.ContextPies --object-path /ContextPies \
        --method org.ticktock.ContextPies.ShowFileActions "@as []" 640 400 2>&1)"
    check empty-url-no-pie "(false,)" "$(gdbus call --session --dest org.ticktock.ContextPies --object-path /ContextPies \
        --method org.ticktock.ContextPies.ShowFileActions "['']" 640 400 2>&1)"
    sleep 0.5
    check no-urls-host-lives "$before" "$(dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID \
        string:org.ticktock.ContextPies 2>/dev/null | awk '{print $2}')"
    # Crash recovery (phase 7.2): SIGSEGV on the host, and KCrash restarts it
    # (src/host/main.cpp); within 5 s the name is back, and a file pie opens
    # and runs an action again. The e2e session has no DrKonqi; KCrash starts
    # the program itself then.
    hostPid=$(dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID \
        string:org.ticktock.ContextPies 2>/dev/null | awk '{print $2}')
    # CrashForTest wants this in the host's environment (set before start_host).
    # Two earlier auto-restarts, seconds ago, so that the restart below is the third (the guard).
    mkdir -p "$XDG_RUNTIME_DIR/tick-tock"
    printf '%s\n%s\n' "$(($(date +%s) - 6))" "$(($(date +%s) - 3))" >"$XDG_RUNTIME_DIR/tick-tock/tick-tock-context-pies.crashes"
    crash() { gdbus call --session --dest org.ticktock.ContextPies --object-path /ContextPies --method org.ticktock.ContextPies.CrashForTest >/dev/null 2>&1; }
    # Each intended crash leaves no core: the preload ran in that very process,
    # and the kernel made the files in its /proc entry root's, as for any
    # undumpable process (unless the test runs as root). run-e2e.sh then asks
    # systemd-coredump for an entry for each pid in $h/crashed.
    nocore() { # pid
        if [ -z "${TT_NOCORE:-}" ]; then info "no no-core library: $1 not checked"; return; fi
        check "no-core-preload-$1" 1 "$(grep -c "tick-tock-no-core: pid $1 core limit 0, undumpable" "$h/app.log")"
        [ "$(id -u)" = 0 ] || check "no-core-undumpable-$1" 0 "$(stat -c %u "/proc/$1/status" 2>/dev/null)"
        echo "$1 $(date +%s)" >>"$h/crashed"
    }
    nocore "$hostPid"
    crash
    i=0
    while [ "$i" -lt 50 ]; do
        newPid=$(dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID \
            string:org.ticktock.ContextPies 2>/dev/null | awk '{print $2}')
        [ -n "$newPid" ] && [ "$newPid" != "$hostPid" ] && break
        sleep 0.1; i=$((i + 1))
    done
    info "restart after $i x 0.1 s (old $hostPid, new ${newPid:-none})"
    check crash-host-back-within-5s ok "$([ -n "${newPid:-}" ] && [ "$newPid" != "$hostPid" ] && echo ok || echo none)"
    check crash-restart-opens true "$(ask ShowFileActions "array:string:$url" "int32:$X" "int32:$Y")"
    : >"$h/files.log"
    click Open # the category opens; its default is one more click
    click Open
    waitfor "$h/files.log" "viewer note.txt"
    check crash-restart-runs-an-action "viewer note.txt" "$(grep viewer "$h/files.log")"
    # The crash-loop guard: this run was the third auto-restart within 60 s
    # (two were seeded below), so it started without AutoRestart: its crash
    # stays down, and the crashes file holds the three times.
    owner() { dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.GetConnectionUnixProcessID \
        string:org.ticktock.ContextPies 2>/dev/null | awk '{print $2}'; }
    sleep 1
    # A real fault (CrashForTest), not a signal: without DrKonqi (CI images)
    # KCrash's handler returns from a SIGSEGV sent with kill. KCrash does not
    # restart a run that crashes soon after its start, so 11 s pass first: the
    # run would restart were the guard not off.
    sleep 11
    gp=$(owner); nocore "$gp"; crash
    i=0; while [ "$i" -lt 50 ] && [ "$(owner)" = "$gp" ]; do sleep 0.2; i=$((i + 1)); done
    sleep 3
    check crash-guard-stays-down "" "$(owner)"
    check crash-guard-noted 3 "$(wc -l <"$XDG_RUNTIME_DIR/tick-tock/tick-tock-context-pies.crashes")"
    TT_NOCORE_HOST=
    start_host
    ;;
screens)
    # Two screens laid out as the workstation's (RC audit, 2026-12-13): the
    # first, 1920x1080 at scale 1, at (0, 72); the second, 1920x1080 at
    # scale 1.25 (1536x864 logical), at (1920, 0); kscreen-doctor sets the
    # second's scale and both positions before the host starts. A point on
    # either screen opens the pie there, centred on it, on a surface bound
    # to that output and drawn at its scale (1.25 through
    # wp_fractional_scale_v1, not 2 downscaled); its slices take input there
    # (audit F-06); a point on no screen opens on the primary one.
    mkdir -p "$h/files" "$XDG_DATA_HOME/applications"
    echo hello >"$h/files/note.txt"
    printf '#!/bin/sh\necho "viewer $(basename "$1")" >>"%s"\n' "$h/files.log" >"$h/tt-viewer.sh"; chmod +x "$h/tt-viewer.sh"
    printf '[Desktop Entry]\nType=Application\nName=TT Viewer\nExec=%s %%f\nMimeType=text/plain;\nStartupNotify=false\n' "$h/tt-viewer.sh" \
        >"$XDG_DATA_HOME/applications/tt-viewer.desktop"
    printf '[Default Applications]\ntext/plain=tt-viewer.desktop\n' >"$XDG_CONFIG_HOME/mimeapps.list"
    kbuildsycoca6 --noincremental >>"$h/app.log" 2>&1
    : >"$h/files.log"
    screens() { # "name@x,y,wxh scale" for each screen, from KWin
        n=tt-screens$(date +%s%N)
        printf 'var o=[];for (const s of workspace.screens) { o.push(s.name + "@" + s.geometry.x + "," + s.geometry.y + "," + s.geometry.width + "x" + s.geometry.height + "*" + s.devicePixelRatio); } print("%s " + o.join(" "));\n' "$n" >"$h/screens.js"
        id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/screens.js" "string:$n" 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
        sleep 0.5
        grep -o "$n .*" "$h/kwin.log" | tail -n 1 | cut -d' ' -f2-
    }
    before=$(screens)
    info "screens at start: $before"
    first=$(echo "$before" | cut -d' ' -f1 | cut -d@ -f1); second=$(echo "$before" | cut -d' ' -f2 | cut -d@ -f1)
    scaled=0
    if command -v kscreen-doctor >/dev/null; then
        kscreen-doctor "output.$second.scale.1.25" "output.$first.position.0,72" "output.$second.position.1920,0" >>"$h/app.log" 2>&1
        sleep 1.5
        after=$(screens)
        info "screens laid out: $after"
        check layout "$first@0,72,1920x1080*1 $second@1920,0,1536x864*1.25" "$after"
        scaled=1
    else
        info "no kscreen-doctor here: both screens stay at scale 1, side by side; the 1.25 checks are left out"
    fi
    start_host
    url="file://$h/files/note.txt"
    # The scaled screen: bound to it, at its scale once the surface draws.
    check second-screen-opens true "$(ask ShowFileActions "array:string:$url" int32:2300 int32:400)"
    check second-screen-centre "2300,400" "$(prop PieCenter)"
    check second-screen-bound "$second" "$(prop SurfaceScreen)"
    if [ "$scaled" = 1 ]; then
        i=0; while [ "$i" -lt 20 ] && [ "$(prop SurfaceScale)" != "double 1.25" ]; do sleep 0.1; i=$((i + 1)); done
        check second-screen-scale "double 1.25" "$(prop SurfaceScale)"
    fi
    ask Snapshot "string:$h/second.png" >/dev/null
    click Open
    click Open
    waitfor "$h/files.log" "viewer note.txt"
    check second-screen-runs "viewer note.txt" "$(grep viewer "$h/files.log")"
    # The first screen, after the second: a new surface, bound to the first.
    check first-screen-opens true "$(ask ShowFileActions "array:string:$url" int32:640 int32:400)"
    check first-screen-centre "640,400" "$(prop PieCenter)"
    check first-screen-bound "$first" "$(prop SurfaceScreen)"
    sleep 0.5
    check first-screen-scale "double 1" "$(prop SurfaceScale)"
    ask Dismiss >/dev/null; sleep 0.5
    check nowhere-opens true "$(ask ShowFileActions "array:string:$url" int32:640 int32:5000)"
    checkmatch nowhere-on-the-primary "640,*" "$(prop PieCenter)"
    ask Dismiss >/dev/null
    # A finger's stroke from another program (ExpectStroke): its points are
    # the whole desktop's, also on the scaled screen.
    "$TT_TRAYAPP" "$h/strokes.log" strokes tt-app "$h/files/note.txt" >>"$h/app.log" 2>&1 &
    strokesPid=$!
    waitfor "$h/strokes.log" ready 100
    say() { gdbus call --session --dest org.ticktock.TestStrokes --object-path /Strokes --method org.ticktock.TestStrokes.Say "$1" >/dev/null 2>>"$h/app.log"; }
    for at in "2300 400 $second" "640 500 $first"; do
        # shellcheck disable=SC2086 # three words
        set -- $at
        ask Dismiss >/dev/null; sleep 0.5
        say "expect a $1 $2;file $h/files/note.txt $(($1 - 32)) $(($2 - 32)) 64 64"
        waitprop PieOpen "boolean true"; ready
        check "stroke-on-$3-bound" "$3" "$(prop SurfaceScreen)"
        root=$(prop SliceIds); p=$(ask SlicePoint string:id:open)
        say "stroke a $(px "$p") $(py "$p") 1 0"; sleep 0.3
        checkmatch "stroke-on-$3-aims" "Open*" "$(prop Hub)"
        say "stroke a $(px "$p") $(py "$p") 1 1"; sleep 0.5
        check "stroke-on-$3-chooses" different "$([ "$(prop PieOpen)" = "boolean true" ] && [ "$(prop SliceIds)" != "$root" ] && echo different)"
    done
    ask Dismiss >/dev/null; kill "$strokesPid"; sleep 0.8
    # The Context slice on the second, scaled screen (RC check, 2026-12-13):
    # a window there, and ShowContextAt at a global point inside it (home
    # sends global logical points, as KWin gives window positions), opens
    # its pie on that screen. First a Qt app with the bridge (its own menu),
    # then a window whose app has none (its window pie).
    place() { # caption: move that window to (2800, 420), 600x400, on the second screen
        printf 'for (const w of workspace.windowList()) { if (w.caption === "%s") { w.frameGeometry = {x: 2800, y: 420, width: 600, height: 400}; workspace.activeWindow = w; } }\n' "$1" >"$h/place.js"
        # Where it is once KWin has moved it, read by a second script.
        printf 'for (const w of workspace.windowList()) { if (w.caption === "%s") { const g = w.frameGeometry; print("tt-placed " + Math.round(g.x) + "," + Math.round(g.y) + " " + w.output.name); } }\n' "$1" >"$h/where.js"
        for js in place where; do
            n=tt-$js$(date +%s%N)
            id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/$js.js" "string:$n" 2>/dev/null | awk '{print $2}')
            dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
            sleep 0.8
        done
        info "$(grep -o 'tt-placed .*' "$h/kwin.log" | tail -n 1)"
    }
    : >"$h/qt.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" "$TT_TRAYAPP" "$h/qt.log" qmenu >>"$h/app.log" 2>&1 &
    qtPid=$!
    waitfor "$h/qt.log" ready
    sleep 1
    place "TT Qt app"
    check qt-window-on-the-second "tt-placed 2800,420 $second" "$(grep -o 'tt-placed .*' "$h/kwin.log" | tail -n 1)"
    check context-second-screen-opens true "$(ask ShowContextAt int32:3311 int32:670 string:mouse)"
    checkmatch context-second-screen-the-apps-menu "*action:file-open*" "$(prop SliceIds)"
    check context-second-screen-at-the-point "3311,670" "$(prop PieCenter)"
    check context-second-screen-bound "$second" "$(prop SurfaceScreen)"
    ask Dismiss >/dev/null
    waitfor "$h/qt.log" "chose none"
    kill "$qtPid"; sleep 0.8
    "$TT_TRAYAPP" "$h/plain.log" window >>"$h/app.log" 2>&1 &
    plainPid=$!
    sleep 1.5
    place "TT Window"
    check plain-window-on-the-second "tt-placed 2800,420 $second" "$(grep -o 'tt-placed .*' "$h/kwin.log" | tail -n 1)"
    check context-second-screen-no-bridge-opens true "$(ask ShowContextAt int32:3311 int32:670 string:mouse)"
    check context-second-screen-window-pie window "$(prop ZoomKey)"
    check context-second-screen-no-bridge-bound "$second" "$(prop SurfaceScreen)"
    ask Dismiss >/dev/null
    kill "$plainPid"
    info "$(grep 'the pie is on' "$h/app.log" | sed 's/.*the pie is on/pie on/' | tr '\n' ';')"
    ;;
realapps)
    # Real KDE apps, where installed (the Dell; CI images have none): a right-
    # click gives the pie, Shift with it the themed classic list (rule 2.41),
    # on every path the Qt bridge covers. Each path also logs a PATH line.
    start_host
    geo_of() { # resourceClass substring -> "x y w h" of its client area, or ""
        printf 'for (const w of workspace.windowList()) { if (String(w.resourceClass).indexOf("%s") >= 0 && w.normalWindow) { const g = w.clientGeometry; print("tt-geo %s " + Math.round(g.x) + " " + Math.round(g.y) + " " + Math.round(g.width) + " " + Math.round(g.height)); workspace.activeWindow = w; } }\n' "$1" "$1" >"$h/geo.js"
        n=tt-geo$(date +%s%N)
        id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/geo.js" "string:$n" 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
        sleep 0.4
        dbus-send --session --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.unloadScript "string:$n" >/dev/null 2>&1
        grep -o "tt-geo $1 .*" "$h/kwin.log" | tail -n 1 | cut -d' ' -f3-
    }
    wait_geo() { i=0; g=""; while [ "$i" -lt 40 ] && [ -z "$g" ]; do g=$(geo_of "$1"); [ -n "$g" ] || sleep 0.5; i=$((i + 1)); done; echo "$g"; }
    outcome() { echo "pie=$(prop PieOpen | awk '{print $2}') list=$(prop ListForm | awk '{print $2}') hub=$(prop Hub | head -c 40) ids=$(prop SliceIds | head -c 60)"; }
    shiftclick() { # name x y
        "$TT_FAKE" move "$2" "$3" sleep 200 keydown 42 sleep 120 click right sleep 120 keyup 42 sleep 1800
        echo "PATH $1 shift+right: $(outcome)" >>"$r"
        check "$1-shift-is-the-list" "boolean true" "$(prop ListForm)"
        checkmatch "$1-shift-list-named" "?* – context menu" "$(prop SurfaceTitle)" # for screen readers (phase 7.1)
        ask Dismiss >/dev/null; "$TT_FAKE" key 1 sleep 500
    }
    plainclick() { # name x y
        "$TT_FAKE" move "$2" "$3" sleep 200 click right sleep 1800
        echo "PATH $1 right: $(outcome)" >>"$r"
        check "$1-right-is-a-pie" "boolean true boolean false" "$(prop PieOpen) $(prop ListForm)"
        checkmatch "$1-right-pie-named" "?* – context pie" "$(prop SurfaceTitle)" # for screen readers (phase 7.1)
        ask Dismiss >/dev/null; "$TT_FAKE" key 1 sleep 500
    }
    keypath() { # name keys...
        n=$1; shift
        "$TT_FAKE" "$@" sleep 1800
        echo "PATH $n: $(outcome)" >>"$r"
        check "$n-opens-a-pie" "boolean true boolean false" "$(prop PieOpen) $(prop ListForm)"
        ask Dismiss >/dev/null; "$TT_FAKE" key 1 sleep 500
    }
    export QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}" QT_LOGGING_RULES="ticktock.qtbridge.info=true"
    mkdir -p "$h/files"; echo hi >"$h/files/a.txt"
    run_app() { # class command...
        cls=$1; shift
        "$@" >>"$h/apps.log" 2>&1 &
        appPid=$!
        g=$(wait_geo "$cls"); echo "info $cls at [$g]" >>"$r"
        [ -n "$g" ] && sleep 2
    }
    stop_app() { kill "$appPid" 2>/dev/null; sleep 1; }
    xy() { set -- $g; echo $(( $1 + $3 * $5 / 100 )) $(( $2 + $4 * $6 / 100 )); } # g + px% py%
    at() { set -- $g "$1" "$2"; echo $(( $1 + $3 * $5 / 100 )) $(( $2 + $4 * $6 / 100 )); }
    # Dolphin: a file, and the view's background
    if command -v dolphin >/dev/null; then
        run_app dolphin dolphin --new-window "$h/files"
        if [ -n "$g" ]; then
            set -- $(at 30 25); shiftclick dolphin-file "$1" "$2"; plainclick dolphin-file "$1" "$2"
            set -- $(at 70 80); shiftclick dolphin-background "$1" "$2"
            keypath dolphin-menu-key key 127
            keypath dolphin-shift-f10 keydown 42 key 68 keyup 42
        fi
        stop_app
    fi
    # Kate: the editor
    if command -v kate >/dev/null; then
        run_app kate kate -b -n "$h/files/a.txt"
        if [ -n "$g" ]; then
            set -- $(at 50 50); shiftclick kate-editor "$1" "$2"; plainclick kate-editor "$1" "$2"
        fi
        stop_app
    fi
    # KCharSelect: its search field (a QLineEdit)
    if command -v kcharselect >/dev/null; then
        run_app kcharselect kcharselect
        [ -n "$g" ] && { set -- $(at 40 6); shiftclick kcharselect-search-field "$1" "$2"; plainclick kcharselect-search-field "$1" "$2"; }
        stop_app
    fi
    # System Settings: the sidebar's search field (a QQuickWidget), and a page
    if command -v systemsettings >/dev/null; then
        run_app systemsettings systemsettings
        if [ -n "$g" ]; then
            # A Kirigami text field opens its menu once it has the focus.
            set -- $(at 12 6); "$TT_FAKE" move "$1" "$2" sleep 200 click left sleep 500
            # Recorded, not checked: in a nested headless session System
            # Settings' sidebar opens no menu of its own at all (its
            # QQuickWidget scene), so this path is the live walk's.
            "$TT_FAKE" move "$1" "$2" sleep 200 click right sleep 1800
            echo "info systemsettings-search-field right: $(outcome)" >>"$r"
            ask Dismiss >/dev/null; "$TT_FAKE" key 1 sleep 500
            set -- $(at 60 50); echo "info systemsettings page: $(outcome)" >>"$r"
        fi
        stop_app
    fi
    # Discover: Kirigami; its search field at the top
    if command -v plasma-discover >/dev/null; then
        run_app discover plasma-discover
        if [ -n "$g" ]; then
            set -- $(at 15 5); "$TT_FAKE" move "$1" "$2" sleep 200 click left sleep 500
            plainclick discover-search-field "$1" "$2"; shiftclick discover-search-field "$1" "$2"
        fi
        stop_app
    fi
    # A GTK window (no Qt bridge, as GTK and Electron apps), where Python
    # has GTK 3: the Context slice gives its window pie (RC report,
    # 2026-12-13).
    if python3 -c 'import gi; gi.require_version("Gtk", "3.0")' 2>/dev/null; then
        run_app tt-gtk-window python3 -c 'import gi; gi.require_version("Gtk", "3.0"); from gi.repository import Gtk, GLib; GLib.set_prgname("tt-gtk-window"); w = Gtk.Window(title="TT GTK window"); w.set_default_size(600, 400); w.connect("destroy", Gtk.main_quit); w.show_all(); Gtk.main()'
        if [ -n "$g" ]; then
            set -- $(at 50 50)
            check gtk-context-opens true "$(ask ShowContextAt "int32:$1" "int32:$2" string:mouse)"
            echo "PATH gtk context: $(outcome) zoom=$(prop ZoomKey)" >>"$r"
            check gtk-context-is-the-window-pie window "$(prop ZoomKey)"
            checkmatch gtk-context-hub-names-the-window "TT GTK window*" "$(prop Hub)"
            ask Dismiss >/dev/null; "$TT_FAKE" key 1 sleep 500
        fi
        stop_app
    fi
    # A title bar (with the KWin plugin)
    if command -v kcalc >/dev/null && [ -n "${TICKTOCK_KWIN_PLUGINS:-}" ]; then
        run_app kcalc kcalc
        [ -n "$g" ] && { set -- $g; shiftclick titlebar $(( $1 + $3 / 2 )) $(( $2 - 15 )); plainclick titlebar $(( $1 + $3 / 2 )) $(( $2 - 15 )); }
        stop_app
    fi
    grep -i -E "bridge|ShowMenu" "$h/apps.log" | sort | uniq -c | sort -rn | head -12 | sed 's/^/info apps: /' >>"$r"
    ;;
ungroup)
    # The window pie's Ungroup asks tick-tock-windows' Grouped(s) → b (here a
    # stand-in, trayapp "windows"): enabled for a window in a custom group,
    # dimmed for one that is not, and dimmed with no such service at all.
    start_host
    trigger() { # window: the title bar's context trigger, as KWin's hook sends it
        gdbus call --session --dest org.ticktock.WindowPie --object-path /WindowPie --method org.ticktock.WindowPie.ContextTrigger \
            "$1" mouse "$X" "$Y" "{'title': <'TT Window'>}" >/dev/null 2>&1
        i=0
        while [ "$i" -lt 30 ] && [ "$(prop PieOpen)" != "boolean true" ]; do sleep 0.1; i=$((i + 1)); done
    }
    ungroupSlice() { prop MenuDocument | grep -o '"id":"ungroup","label":"Ungroup","icon":"tt-ungroup","[a-z]*"'; }
    trigger "{tt-grouped}"
    check no-service-pie-opens "boolean true" "$(prop PieOpen)"
    checkmatch no-service-ungroup-dim '*"enabled"' "$(ungroupSlice)"
    ask Dismiss >/dev/null
    : >"$h/windows.log"
    "$TT_TRAYAPP" "$h/windows.log" windows >>"$h/app.log" 2>&1 &
    waitfor "$h/windows.log" ready
    trigger "{tt-grouped}"
    check grouped-asked "grouped {tt-grouped}" "$(grep '^grouped' "$h/windows.log" | tail -n 1)"
    checkmatch grouped-ungroup-enabled '*"action"' "$(ungroupSlice)"
    check grouped-zoom-key window "$(prop ZoomKey)"
    ask Dismiss >/dev/null
    trigger "{tt-other}"
    checkmatch ungrouped-ungroup-dim '*"enabled"' "$(ungroupSlice)"
    ask Dismiss >/dev/null
    # The hub names the app as people know it, from its desktop entry, not
    # by its window class (live walk LW-41).
    mkdir -p "$XDG_DATA_HOME/applications"
    printf '[Desktop Entry]\nType=Application\nName=TT Editor\nExec=true\n' >"$XDG_DATA_HOME/applications/org.example.tteditor.desktop"
    kbuildsycoca6 --noincremental >>"$h/app.log" 2>&1
    gdbus call --session --dest org.ticktock.WindowPie --object-path /WindowPie --method org.ticktock.WindowPie.ContextTrigger \
        "{tt-named}" mouse "$X" "$Y" "{'title': <'notes.txt'>, 'app': <'org.example.tteditor'>, 'appId': <'org.example.tteditor'>}" >/dev/null 2>&1
    waitprop PieOpen "boolean true" 30
    checkmatch hub-names-the-app '*"id":"window","label":"notes.txt","description":"TT Editor"*' "$(prop MenuDocument)"
    ask Dismiss >/dev/null
    ;;
dialog)
    # A file in KDE's file dialog (atlas pp. 65, 66: "in a file manager, a
    # dialog or on the Table"): QFileDialog under Plasma's theme is KDE's
    # KFileWidget; its item menu, through the bridge, opens as the file pie.
    mkdir -p "$h/dialog"
    echo hello >"$h/dialog/a.txt"
    start_host
    : >"$h/dialog.log"
    QT_QPA_PLATFORMTHEME=ticktock TICKTOCK_QPA_BASE_THEME=kde QT_PLUGIN_PATH="$TT_QTPLUGINS" QT_LOGGING_RULES="ticktock.qtbridge.info=true" \
        "$TT_TRAYAPP" "$h/dialog.log" dialog "$h/dialog" >>"$h/app.log" 2>&1 &
    waitfor "$h/dialog.log" "menu asked" 80
    info "$(grep -E '^view|no view' "$h/dialog.log")"
    i=0; while [ "$i" -lt 30 ] && [ "$(prop PieOpen)" != "boolean true" ]; do sleep 0.1; i=$((i + 1)); done
    check dialog-menu-opens "boolean true" "$(prop PieOpen)"
    info "dialog slices: $(prop SliceIds)"
    check dialog-file-pie "open|share|organize|mark|remove|info|edit|more" "$(prop SliceIds)"
    # The hub names the file (one row selected, not one per column).
    checkmatch dialog-hub-names-the-file '*"id":"file","label":"a.txt"*' "$(prop MenuDocument)"
    ask Dismiss >/dev/null
    ;;
app)
    # The app-icon pie (atlas p. 70): ShowAppActions on an app's desktop file
    # id opens six categories from its desktop entry. Open opens on a click,
    # and its default, Open, launches the app on a second; the entry's own
    # action (New Window) is inside Open.
    mkdir -p "$XDG_DATA_HOME/applications"
    printf '#!/bin/sh\necho "app $*" >>"%s/app-runs.log"\n' "$h" >"$h/tt-app.sh"
    chmod +x "$h/tt-app.sh"
    printf '[Desktop Entry]\nType=Application\nName=TT App\nGenericName=Test app\nIcon=applications-other\nExec=%s open\nActions=new-window;\nStartupNotify=false\n\n[Desktop Action new-window]\nName=New Window\nExec=%s new-window\n' \
        "$h/tt-app.sh" "$h/tt-app.sh" >"$XDG_DATA_HOME/applications/tt-app.desktop"
    kbuildsycoca6 --noincremental >>"$h/app.log" 2>&1
    : >"$h/app-runs.log"
    start_host
    check opens true "$(ask ShowAppActions string:tt-app "int32:$X" "int32:$Y")"
    checkmatch hub-names-the-app "TT App*" "$(prop Hub)"
    check categories "Open|Pin|Info|Remove|Edit|More" "$(prop Slices)"
    check zoom-key app "$(prop ZoomKey)"
    checkmatch nothing-to-pin '*"id":"pin","label":"Pin","icon":"tt-pin","enabled":false*' "$(prop MenuDocument)"
    click Open
    check open-holds-the-jump-list "Open|New Window" "$(prop Slices)"
    click Open
    waitfor "$h/app-runs.log" "app open"
    check open-launched "app open" "$(grep -x 'app open' "$h/app-runs.log")"
    check with-.desktop-too true "$(ask ShowAppActions string:tt-app.desktop "int32:$X" "int32:$Y")"
    click Open
    click "New Window"
    waitfor "$h/app-runs.log" "app new-window"
    check jump-list-action-ran "app new-window" "$(grep -x 'app new-window' "$h/app-runs.log")"
    # Categories arranged in System Settings (ticktockrc [Layouts] app).
    ask Dismiss >/dev/null; sleep 0.5
    kwriteconfig6 --file ticktockrc --group Layouts --key app item:info,item:open
    ask ShowAppActions string:tt-app "int32:$X" "int32:$Y" >/dev/null
    check arranged-app-pie "info|open" "$(prop SliceIds)"
    ask Dismiss >/dev/null; sleep 0.5
    kwriteconfig6 --file ticktockrc --group Layouts --key app --delete
    check no-such-app false "$(ask ShowAppActions string:tt-no-such-app "int32:$X" "int32:$Y")"
    # Pin ▸ Add to Table, once the Table offers it (tick-tock-table's
    # AddLauncher; here a stand-in on org.kde.plasmashell).
    : >"$h/table.log"
    "$TT_TRAYAPP" "$h/table.log" table >>"$h/app.log" 2>&1 &
    waitfor "$h/table.log" ready
    ask ShowAppActions string:tt-app "int32:$X" "int32:$Y" >/dev/null
    click Pin
    check pin-holds-add-to-table "Add to Table" "$(prop Slices)"
    click "Add to Table"
    waitfor "$h/table.log" "launcher tt-app"
    check add-to-table-reached-the-table "launcher tt-app" "$(grep launcher "$h/table.log")"
    # A Table launcher: More ▸ Widget actions asks the Table for its widget
    # pie, with the app string unchanged.
    ask Dismiss >/dev/null; sleep 0.5
    check launcher-opens true "$(ask ShowLauncherActions string:tt-app.desktop "int32:$X" "int32:$Y")"
    click More
    # A pie up to eight entries, a reel above: how many the app has depends on
    # what is installed (a menu editor, a package manager).
    if [ -n "$(prop ReelNames)" ]; then
        checkmatch more-holds-widget-actions "*Add to Table|*Widget actions*" "$(prop ReelNames)"
        pick "Widget actions" widget-actions
    else
        checkmatch more-holds-widget-actions "*Add to Table|*Widget actions*" "$(prop Slices | tr '|' '\n' | LC_ALL=C sort | tr '\n' '|')"
        click "Widget actions"
    fi
    waitfor "$h/table.log" "widgetpie tt-app.desktop"
    check widget-pie-asked "widgetpie tt-app.desktop" "$(grep widgetpie "$h/table.log")"
    # Esc at the top of an app pie: back to the home pie's search it may have
    # come from (org.ticktock.Home ReturnToSearch, home-search#80; live walk
    # LW-56). Not for another kind of pie, nor for a choice.
    ask Dismiss >/dev/null; sleep 0.5
    : >"$h/home.log"
    "$TT_TRAYAPP" "$h/home.log" home >>"$h/app.log" 2>&1 &
    homePid=$!
    waitfor "$h/home.log" ready
    ask ShowAppActions string:tt-app "int32:$X" "int32:$Y" >/dev/null
    waitprop KeyboardReady "boolean true"
    "$TT_FAKE" key 1
    waitfor "$h/home.log" "return to search"
    check esc-returns-to-search "return to search" "$(grep -x 'return to search' "$h/home.log")"
    : >"$h/home.log"
    ask ShowAppActions string:tt-app "int32:$X" "int32:$Y" >/dev/null
    click Open
    click Open
    sleep 1
    check a-choice-does-not-return 0 "$(grep -c 'return to search' "$h/home.log")"
    kill "$homePid"
    ;;
context)
    # The Context slice (rule 1.5): ShowContextAt opens the context pie of
    # what is at a point, through KWin (which window) and the Qt bridge in
    # that app (a context menu event there, no synthetic input); its hub
    # leads home (rule 1.4: org.ticktock.Home SummonAt, here a stand-in).
    start_host
    : >"$h/qt.log"; : >"$h/home.log"
    "$TT_TRAYAPP" "$h/home.log" home >>"$h/app.log" 2>&1 &
    waitfor "$h/home.log" ready
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" "$TT_TRAYAPP" "$h/qt.log" qmenu >>"$h/app.log" 2>&1 &
    waitfor "$h/qt.log" ready
    sleep 1
    printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Qt app") { workspace.activeWindow = w; print("tt-ctx client " + JSON.stringify(w.clientGeometry)); } }\n' >"$h/findc.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/findc.js" string:tt-findc 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    sleep 0.5
    geo=$(grep -o 'tt-ctx client .*' "$h/kwin.log" | tail -n 1)
    info "$geo"
    qx=$(echo "$geo" | sed 's/.*{"x":\([0-9]*\),"y":\([0-9]*\).*/\1/'); qy=$(echo "$geo" | sed 's/.*{"x":[0-9]*,"y":\([0-9]*\).*/\1/')
    px=$((qx + 300)); py=$((qy + 200))
    # A Tick-Tock window over everything (the home pie's, still up as it
    # hands over to the Context slice, with the Qt bridge loaded): the
    # context pie is the app's under it, not that window's (audit LW-02),
    # from the mouse and from the keyboard.
    : >"$h/homewin.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" "$TT_TRAYAPP" "$h/homewin.log" homewindow >>"$h/app.log" 2>&1 &
    homewin=$!
    waitfor "$h/homewin.log" ready
    sleep 0.5
    check own-window-mouse-opens true "$(ask ShowContextAt "int32:$px" "int32:$py" string:mouse)"
    checkmatch own-window-looked-past "*action:file-open*" "$(prop SliceIds)"
    ask Dismiss >/dev/null
    waitfor "$h/qt.log" "chose none"
    sleep 0.5
    check own-window-keyboard-opens true "$(ask ShowContextAt "int32:$px" "int32:$py" string:keyboard)"
    checkmatch own-window-keyboard-looked-past "*action:file-open*" "$(prop SliceIds)"
    check own-window-no-menu-of-its-own 0 "$(grep -c 'home window menu' "$h/homewin.log")"
    ask Dismiss >/dev/null
    kill "$homewin"
    sleep 1
    # The pointer is elsewhere: the pie opens at the asked point anyway.
    "$TT_FAKE" move 20 20 sleep 100
    pointer_stays=1
    check mouse-opens true "$(ask ShowContextAt "int32:$px" "int32:$py" string:mouse)"
    pointer_stays=
    check mouse-pie-open "boolean true" "$(prop PieOpen)"
    checkmatch mouse-the-apps-menu "*action:file-open*" "$(prop SliceIds)"
    check mouse-at-the-point "$px,$py" "$(prop PieCenter)"
    # In the home pie's place (it folded into its hub as it handed over): no bloom (audit F-04).
    check mouse-swapped-in "boolean true" "$(prop SwappedIn)"
    # The hub leads home (SummonFromContext, with the target's name); the
    # stand-in takes over as the active pie. The app is not told "closed",
    # so ReopenLast brings the same pie back and its action still runs.
    before=$(grep -c chose "$h/qt.log")
    ready; "$TT_FAKE" move "$px" "$py" sleep 200 click left sleep 800
    waitfor "$h/home.log" "from $px $py TT Qt app"
    checkmatch hub-leads-home "from $px $py *" "$(grep '^from' "$h/home.log" | tail -n 1)"
    check home-took-over "boolean false" "$(prop PieOpen)"
    check app-menu-still-waits "$before" "$(grep -c chose "$h/qt.log")"
    # In its place: the slices have folded by now, and the empty disc waits
    # until home is on the screen (the stand-in answers after 1.5 s).
    if grep -q '^swap' "$h/home.log"; then
        check home-disc-waits "int32 1" "$(prop SwappingOut)"
        i=0; while [ "$i" -lt 30 ] && [ "$(prop SwappingOut)" != "int32 0" ]; do sleep 0.1; i=$((i + 1)); done
        check home-disc-goes "int32 0" "$(prop SwappingOut)"
    else
        # Only with a look that cannot keep its disc.
        check home-no-swap-with-an-older-look 0 "$(cat "$TT_QMLPATH"/org/ticktock/themes/ThemedLook.qml 2>/dev/null | grep -c 'property bool swapHolds')"
    fi
    check reopens true "$(ask ReopenLast "int32:$px" "int32:$py")"
    checkmatch reopened-the-same-menu "*action:file-open*" "$(prop SliceIds)"
    click Open
    waitfor "$h/qt.log" "chose file_open"
    check reopened-action-ran "chose file_open" "$(grep chose "$h/qt.log" | tail -n 1)"
    check nothing-left-to-reopen false "$(ask ReopenLast "int32:$px" "int32:$py")"
    # Home does not open: the same pie is there again, and its app waits.
    if grep -q '^swap' "$h/home.log"; then
        ask ShowContextAt "int32:$px" "int32:$py" string:mouse >/dev/null
        before=$(grep -c chose "$h/qt.log")
        : >"$h/home.log.refuse"
        ready; "$TT_FAKE" move "$px" "$py" sleep 200 click left sleep 1200
        rm "$h/home.log.refuse"
        check home-refused-pie-back "boolean true" "$(prop PieOpen)"
        checkmatch home-refused-same-pie "*action:file-open*" "$(prop SliceIds)"
        check home-refused-app-waits "$before" "$(grep -c chose "$h/qt.log")"
        ask Dismiss >/dev/null
        sleep 0.8
    fi
    # Home closing without coming back tells the app "closed".
    ask ShowContextAt "int32:$px" "int32:$py" string:mouse >/dev/null
    before=$(grep -c chose "$h/qt.log")
    ready; "$TT_FAKE" move "$px" "$py" sleep 200 click left sleep 800
    dbus-send --session --print-reply --dest=org.ticktock.Home /Home org.ticktock.Home.Done >/dev/null 2>&1
    i=0; while [ "$i" -lt 30 ] && [ "$(grep -c chose "$h/qt.log")" = "$before" ]; do sleep 0.1; i=$((i + 1)); done
    check app-hears-closed-after-home "chose none" "$(grep chose "$h/qt.log" | tail -n 1)"
    check no-way-back-then false "$(ask ReopenLast "int32:$px" "int32:$py")"
    # A file pie whose file is deleted has no way back.
    echo x >"$h/gone.txt"
    ask ShowFileActions "array:string:file://$h/gone.txt" "int32:$X" "int32:$Y" >/dev/null
    sleep 0.5
    ready; "$TT_FAKE" move "$X" "$Y" sleep 200 click left sleep 800
    rm "$h/gone.txt"
    check deleted-file-no-way-back false "$(ask ReopenLast "int32:$X" "int32:$Y")"
    dbus-send --session --print-reply --dest=org.ticktock.Home /Home org.ticktock.Home.Done >/dev/null 2>&1
    sleep 0.8
    # From the keyboard: the focused item (the app's field at (200, 120),
    # 120 x 40), not the point.
    check keyboard-opens true "$(ask ShowContextAt "int32:$px" "int32:$py" string:keyboard)"
    check keyboard-at-the-focused-item "$((qx + 260)),$((qy + 140))" "$(prop PieCenter)"
    ask Dismiss >/dev/null
    sleep 0.8
    # Look up's own Search (the text-selection pie): with the field's text
    # selected (Ctrl+A), Look up's default searches for it through
    # org.ticktock.Home Search at the pie (two clicks: the category, then it).
    "$TT_FAKE" move $((qx + 60)) $((qy + 315)) sleep 200 click left sleep 300 keydown 29 key 30 keyup 29 sleep 300 click right sleep 1500
    check lookup-text-pie "Look up|Share|Paste|Format|Cut|Select|Copy|More" "$(prop Slices)"
    checkmatch lookup-hub-names-the-text '*"id":"text","label":"hello ring","description":"*' "$(prop MenuDocument)"
    click "Look up"
    click Search
    i=0; while [ "$i" -lt 30 ] && ! grep -q '^search' "$h/home.log"; do sleep 0.1; i=$((i + 1)); done
    checkmatch lookup-searches-the-text "search hello ring *" "$(grep '^search' "$h/home.log" | tail -n 1)"
    ask Dismiss >/dev/null
    sleep 0.8
    # A window whose app has no Qt bridge (GTK, Electron; here the test
    # app's plain window without the platform theme): that window's pie, as
    # its title bar gives it, in the home pie's place; never nothing (RC
    # report, 2026-12-13).
    "$TT_TRAYAPP" "$h/plain.log" window >>"$h/app.log" 2>&1 &
    plainPid=$!
    sleep 1.5
    printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Window") { workspace.activeWindow = w; print("tt-plain client " + JSON.stringify(w.clientGeometry)); } }\n' >"$h/findp.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/findp.js" string:tt-findp 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    sleep 0.5
    geo=$(grep -o 'tt-plain client .*' "$h/kwin.log" | tail -n 1)
    wx=$(echo "$geo" | sed 's/.*"x":\([0-9]*\).*/\1/'); wy=$(echo "$geo" | sed 's/.*"y":\([0-9]*\).*/\1/')
    wx=$((wx + 300)); wy=$((wy + 200))
    check no-bridge-opens true "$(ask ShowContextAt "int32:$wx" "int32:$wy" string:mouse)"
    check no-bridge-is-the-window-pie window "$(prop ZoomKey)"
    checkmatch no-bridge-hub-names-the-window "TT Window*" "$(prop Hub)"
    check no-bridge-at-the-point "$wx,$wy" "$(prop PieCenter)"
    check no-bridge-swapped-in "boolean true" "$(prop SwappedIn)"
    ask Dismiss >/dev/null
    sleep 0.5
    # From the keyboard too: the active window's pie.
    check no-bridge-keyboard-opens true "$(ask ShowContextAt "int32:$wx" "int32:$wy" string:keyboard)"
    check no-bridge-keyboard-is-the-window-pie window "$(prop ZoomKey)"
    ask Dismiss >/dev/null
    kill "$plainPid"
    sleep 0.8
    # Nothing there: no window at the screen's top left corner. The Table's
    # pie would be the answer, but tick-tock-table has no interface to open
    # it from here yet: false, and the caller goes on.
    check nothing-there false "$(ask ShowContextAt int32:2 int32:2 string:mouse)"
    check nothing-there-no-pie "boolean false" "$(prop PieOpen)"
    ;;
menubartoggle)
    # The window pie's Menu bar item (the maintainer's decision of
    # 2026-12-17): offered only where the window's app can show and hide its
    # menu bar, which is a Qt app with the bridge; it uses the app's own Show
    # Menubar action where there is one, so the app remembers it. With the bar
    # hidden, the Alt menu-bar pie still opens it (from the bridge).
    start_host
    winid() { # caption pid: the KWin internalId of that process's window
        # (named by the pid: this runs in a subshell, and KWin loads a script
        # name only once)
        printf 'for (const w of workspace.windowList()) { if (w.caption === "%s" && w.pid === %s && !w.deleted) { print("tt-id%s " + w.internalId.toString()); } }\n' "$1" "$2" "$2" >"$h/id$2.js"
        id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/id$2.js" "string:tt-id$2" 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
        i=0; while [ "$i" -lt 20 ] && ! grep -q "tt-id$2 " "$h/kwin.log"; do sleep 0.1; i=$((i + 1)); done
        grep -o "tt-id$2 .*" "$h/kwin.log" | tail -n 1 | awk '{print $2}'
    }
    trigger() { # window caption: the title bar's context trigger, as KWin's hook sends it
        gdbus call --session --dest org.ticktock.WindowPie --object-path /WindowPie --method org.ticktock.WindowPie.ContextTrigger \
            "$1" mouse "$X" "$Y" "{'title': <'$2'>}" >/dev/null 2>&1
        waitprop PieOpen "boolean true" 30
    }
    barItem() { prop MenuDocument | grep -o '"id":"menu-bar","label":"Menu bar"[^]]*'; }
    barChecked() { barItem | grep -o '"checked":[a-z]*' | head -n 1; }
    toggle() { # [snapshot name]: opens Maximize and flips Menu bar, then closes the pie
        # The category's ring opens on the click; wait for it (bounded), and
        # click once more if the first click came before the pie took input.
        for try in 1 2; do
            click Maximize
            i=0; while [ "$i" -lt 30 ] && [ -z "$(ask SlicePoint "string:Menu bar")" ]; do sleep 0.1; i=$((i + 1)); done
            [ -n "$(ask SlicePoint "string:Menu bar")" ] && break
        done
        [ -n "${1:-}" ] && ask Snapshot "string:$h/$1.png" >/dev/null
        click "Menu bar"
        ask Dismiss >/dev/null
        waitprop PieOpen "boolean false" 30
    }
    bridged() { # log mode...: a Qt app with the bridge
        log=$1; shift
        : >"$log"
        QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" "$TT_TRAYAPP" "$log" "$@" >>"$h/app.log" 2>&1 &
        appPid=$!
        i=0; while [ "$i" -lt 50 ] && ! grep -q '^ready' "$log"; do sleep 0.1; i=$((i + 1)); done
        sleep 1.5
    }
    # 1. The app's own Show Menubar action.
    bridged "$h/bar1.log" menubar showaction
    id=$(winid "TT Menu app" "$appPid")
    info "window $id"
    trigger "$id" "TT Menu app"
    check own-pie-opens "boolean true" "$(prop PieOpen)"
    checkmatch own-item-offered '"id":"menu-bar","label":"Menu bar"*' "$(barItem)"
    checkmatch own-item-in-maximize '*"id":"no-border"*"id":"menu-bar"*"id":"keep-on-top"*' "$(prop MenuDocument)"
    check own-item-checked '"checked":true' "$(barChecked)"
    check own-item-icon '"icon":"tt-menubar"' "$(barItem | grep -o '"icon":"[^"]*"' | head -n 1)"
    toggle window-pie-menu-bar
    waitfor "$h/bar1.log" "show-menubar action off"
    check own-action-hides "show-menubar action off" "$(grep show-menubar "$h/bar1.log" | tail -n 1)"
    check own-bar-hidden "bar hidden" "$(grep '^bar' "$h/bar1.log" | tail -n 1)"
    # Hidden, the Alt menu-bar pie still opens it, and choosing reaches the app.
    check hidden-alt-opens true "$(ask ShowMenuBar "string:$id" "int32:$X" "int32:$Y")"
    checkmatch hidden-alt-menus "File*Edit*View*" "$(prop Slices)"
    click File
    click Open
    waitfor "$h/bar1.log" "chose file_open"
    check hidden-alt-chose "chose file_open" "$(grep chose "$h/bar1.log" | tail -n 1)"
    waitprop PieOpen "boolean false" 30
    # The item now reads hidden, and shows the bar again.
    trigger "$id" "TT Menu app"
    check own-item-unchecked '"checked":false' "$(barChecked)"
    toggle
    waitfor "$h/bar1.log" "show-menubar action on"
    check own-action-shows "show-menubar action on" "$(grep show-menubar "$h/bar1.log" | tail -n 1)"
    check own-bar-shown "bar shown" "$(grep '^bar' "$h/bar1.log" | tail -n 1)"
    kill "$appPid"; wait "$appPid" 2>/dev/null; sleep 1
    # 2. No toggle of the app's own: the bar itself shows and hides.
    bridged "$h/bar2.log" menubar
    id=$(winid "TT Menu app" "$appPid")
    trigger "$id" "TT Menu app"
    check plain-item-checked '"checked":true' "$(barChecked)"
    toggle
    waitfor "$h/bar2.log" "bar hidden"
    check plain-bar-hidden "bar hidden" "$(grep '^bar' "$h/bar2.log" | tail -n 1)"
    trigger "$id" "TT Menu app"
    check plain-item-unchecked '"checked":false' "$(barChecked)"
    toggle
    waitfor "$h/bar2.log" "bar shown"
    check plain-bar-shown "bar shown" "$(grep '^bar' "$h/bar2.log" | tail -n 1)"
    kill "$appPid"; sleep 1
    # 3. Where it could do nothing, there is no item: a Qt app without the
    # bridge, and a bridged window with no menu bar.
    : >"$h/bar3.log"
    QT_QPA_PLATFORMTHEME=kde "$TT_TRAYAPP" "$h/bar3.log" menubar >>"$h/app.log" 2>&1 &
    appPid=$!
    i=0; while [ "$i" -lt 50 ] && ! grep -q '^ready' "$h/bar3.log"; do sleep 0.1; i=$((i + 1)); done
    sleep 1.5
    trigger "$(winid "TT Menu app" "$appPid")" "TT Menu app"
    check unbridged-pie-opens "boolean true" "$(prop PieOpen)"
    check unbridged-no-item "" "$(barItem)"
    ask Dismiss >/dev/null; waitprop PieOpen "boolean false" 30
    kill "$appPid"; sleep 1
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" "$TT_TRAYAPP" "$h/plain.log" window >>"$h/app.log" 2>&1 &
    appPid=$!
    sleep 2
    trigger "$(winid "TT Window" "$appPid")" "TT Window"
    check no-bar-pie-opens "boolean true" "$(prop PieOpen)"
    check no-bar-no-item "" "$(barItem)"
    ask Dismiss >/dev/null
    kill "$appPid"
    ;;
menubar)
    # The menu-bar pie (rule 2.36): in an app that exports its menu bar (the
    # appmenu protocol; Qt does while a global menu registrar is on the bus),
    # Alt tapped alone opens it at the pointer, one slice
    # per top-level menu. The input layer's Alt-tap is stood in for by the
    # KWin script proposed to it (PLACEHOLDER interface, docs/status.md).
    # The registrar is Plasma's own (kded's appmenu module), not a stand-in:
    # it starts only once a menu view owns org.kde.kappmenuview, which the
    # host does (audit LW-03). Without kded's appmenu the case fails.
    : >"$h/menubar.log"; : >"$h/plain.log"
    owned() { dbus-send --session --print-reply=literal --dest=org.freedesktop.DBus / org.freedesktop.DBus.NameHasOwner "string:$1" 2>/dev/null | awk '{print $2}'; }
    kded6 >>"$h/app.log" 2>&1 &
    kded=$!
    i=0; while [ "$i" -lt 50 ] && [ "$(owned org.kde.kded6)" != true ]; do sleep 0.1; i=$((i + 1)); done
    dbus-send --session --print-reply --dest=org.kde.kded6 /kded org.kde.kded6.loadModule string:appmenu >/dev/null 2>&1
    i=0; while [ "$i" -lt 30 ] && [ "$(owned org.kde.kappmenu)" != true ]; do sleep 0.1; i=$((i + 1)); done
    check kded-appmenu-loaded true "$(owned org.kde.kappmenu)"
    check no-registrar-without-a-view false "$(owned com.canonical.AppMenu.Registrar)"
    start_host
    i=0; while [ "$i" -lt 50 ] && [ "$(owned com.canonical.AppMenu.Registrar)" != true ]; do sleep 0.1; i=$((i + 1)); done
    check host-is-the-menu-view true "$(owned org.kde.kappmenuview)"
    check real-registrar true "$(owned com.canonical.AppMenu.Registrar)"
    QT_QPA_PLATFORMTHEME=kde "$TT_TRAYAPP" "$h/menubar.log" menubar >>"$h/app.log" 2>&1 &
    menuPid=$!
    i=0; while [ "$i" -lt 50 ] && ! grep -q '^ready' "$h/menubar.log"; do sleep 0.1; i=$((i + 1)); done
    info "menu app: $(grep '^ready' "$h/menubar.log" | head -n 1)"
    sleep 1.5
    altTap() { # n caption: activates that window, then does what the Alt-tap script does
        n=$1
        cat >"$h/alt$n.js" <<JS
for (const w of workspace.windowList()) { if (w.caption === "$2") { workspace.activeWindow = w; } }
const w = workspace.activeWindow; const p = workspace.cursorPos;
print("tt-alt$n " + (w ? w.caption + " " + w.hasApplicationMenu + " " + w.internalId.toString() : "none"));
if (w && w.hasApplicationMenu) {
    callDBus("org.ticktock.ContextPies", "/ContextPies", "org.ticktock.ContextPies", "ShowMenuBar", w.internalId.toString(), p.x, p.y);
}
JS
        id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/alt$n.js" "string:tt-alt$n" 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
        i=0
        while [ "$i" -lt 20 ] && [ "$(prop PieOpen)" != "boolean true" ]; do sleep 0.1; i=$((i + 1)); done
        grep -o "tt-alt$n .*" "$h/kwin.log" | tail -n 1
    }
    "$TT_FAKE" move "$X" "$Y" sleep 200
    seen=$(altTap 1 "TT Menu app")
    info "$seen"
    checkmatch has-application-menu "tt-alt1 TT Menu app true *" "$seen"
    check opens "boolean true" "$(prop PieOpen)"
    check at-the-pointer "$X,$Y" "$(prop PieCenter)"
    checkmatch one-slice-per-menu "File*Edit*View*" "$(prop Slices)"
    check zoom-key context "$(prop ZoomKey)"
    info "hub: $(prop Hub)"
    # Alt tapped again over the open pie: no second menu-bar pie (audit IN-6).
    menuId=$(echo "$seen" | awk '{print $NF}')
    check no-menu-bar-pie-over-a-pie false "$(ask ShowMenuBar "string:$menuId" "int32:$X" "int32:$Y")"
    check the-open-pie-stays "boolean true" "$(prop PieOpen)"
    # Each top-level menu opens as a node; choosing reaches the app.
    click File
    click Open
    waitfor "$h/menubar.log" "chose file_open"
    check chose-reached-the-app "chose file_open" "$(grep chose "$h/menubar.log" | tail -n 1)"
    check closed "boolean false" "$(prop PieOpen)"
    # A window with no menu bar: the tap stays the app's own Alt (no call),
    # and asked anyway, the host opens nothing.
    "$TT_TRAYAPP" "$h/plain.log" window >>"$h/app.log" 2>&1 &
    sleep 1.5
    seen=$(altTap 2 "TT Window")
    info "$seen"
    checkmatch no-menu-no-call "tt-alt2 TT Window false *" "$seen"
    check no-menu-no-pie "boolean false" "$(prop PieOpen)"
    plainId=$(echo "$seen" | awk '{print $NF}')
    check no-menu-refused false "$(ask ShowMenuBar "string:$plainId" "int32:$X" "int32:$Y")"
    # A Qt app with the bridge (the ticktock theme) keeps its menu bar in its
    # window, and exports none to the registrar; the menu-bar pie gets it
    # from the app's own bridge (maintainer decision on live walk LW-72).
    kill "$menuPid"; sleep 1
    : >"$h/menubar2.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" "$TT_TRAYAPP" "$h/menubar2.log" menubar >>"$h/app.log" 2>&1 &
    i=0; while [ "$i" -lt 50 ] && ! grep -q '^ready' "$h/menubar2.log"; do sleep 0.1; i=$((i + 1)); done
    check bridged-bar-stays-in-the-window ready "$(grep '^ready' "$h/menubar2.log" | head -n 1)"
    sleep 1.5
    seen=$(altTap 3 "TT Menu app")
    info "$seen"
    bridgedId=$(echo "$seen" | awk '{print $NF}')
    check bridged-bar-opens true "$(ask ShowMenuBar "string:$bridgedId" "int32:$X" "int32:$Y")"
    checkmatch bridged-bar-one-slice-per-menu "File*Edit*View*" "$(prop Slices)"
    # By id: the same app's bar, read through the registrar above, left its
    # label-keyed ids in the slot memory, dimmed in their places.
    click id:action:file
    click id:action:file-open
    waitfor "$h/menubar2.log" "chose file_open"
    check bridged-bar-chose-reached-the-app "chose file_open" "$(grep chose "$h/menubar2.log" | tail -n 1)"
    kill "$kded" 2>/dev/null
    ;;
newwindow)
    # A window that opens while a pie is up: KWin activates it, keyboard and
    # all (round 34). The pie takes the keyboard back, Esc still reaches it,
    # and once it closes, the new window is active again. The pie opens from
    # the Menu key in a Qt app (rule 2.18), so the host has had no press or
    # key of its own: QWindow::requestActivate() then asked KWin for nothing,
    # and the keys went to the new window. The Menu key opens one pie, once.
    start_host
    : >"$h/qt.log"; : >"$h/new.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" "$TT_TRAYAPP" "$h/qt.log" qmenu >>"$h/app.log" 2>&1 &
    waitfor "$h/qt.log" ready
    sleep 1
    printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Qt app") { workspace.activeWindow = w; } }\n' >"$h/find.js"
    id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/find.js" string:tt-find 2>/dev/null | awk '{print $2}')
    dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$id" org.kde.kwin.Script.run >/dev/null 2>&1
    sleep 0.5
    "$TT_FAKE" key 127
    waitprop PieOpen "boolean true" 40
    check menu-key-opens "boolean true" "$(prop PieOpen)"
    waitprop KeyboardReady "boolean true" 30
    check keyboard-ready "boolean true" "$(prop KeyboardReady)"
    sleep 1
    check menu-key-opens-once 1 "$(grep -cx menu "$h/qt.log")"
    # That KWin activated it is read from the pie, which logs that it lost the
    # keyboard. The window itself may never know: on a busy machine the pie has
    # the keyboard back before the window has read that it was active.
    lost='tick-tock-context-pies: the open pie lost the keyboard; asking for it back'
    before=$(grep -cF "$lost" "$h/app.log")
    "$TT_TRAYAPP" "$h/new.log" newwindow >>"$h/app.log" 2>&1 &
    i=0; while [ "$i" -lt 150 ] && [ "$(grep -cF "$lost" "$h/app.log")" -le "$before" ]; do sleep 0.1; i=$((i + 1)); done
    check new-window-activated yes "$([ "$(grep -cF "$lost" "$h/app.log")" -gt "$before" ] && echo yes || echo no)"
    # KWin activates a full-screen overlay surface without a token from
    # Plasma 6.6 on (Workspace::mayActivate); before, the pie cannot take
    # the keyboard back from a window that opens.
    kwin=$(kwin_wayland --version 2>/dev/null | awk '{print $2}')
    if [ "$(printf '%s\n6.6\n' "$kwin" | sort -V | head -n 1)" != 6.6 ]; then
        info "KWin $kwin is older than 6.6: the keyboard checks after the new window are skipped"
        echo "check keyboard-back skipped (KWin $kwin)" >>"$r"
        ask Dismiss >/dev/null
    else
        # The pie takes the keyboard back.
        waitprop KeyboardReady "boolean true" 150
        check keyboard-back "boolean true" "$(prop KeyboardReady)"
        "$TT_FAKE" key 1
        waitprop PieOpen "boolean false" 50
        check esc-closes "boolean false" "$(prop PieOpen)"
        waitfor "$h/qt.log" "chose none"
        check esc-dismissed "chose none" "$(grep chose "$h/qt.log" | tail -n 1)"
        check no-key-in-the-new-window "" "$(grep '^key' "$h/new.log" | tr '\n' ' ')"
        i=0; while [ "$i" -lt 150 ] && [ "$(tail -n 1 "$h/new.log")" != active ]; do sleep 0.1; i=$((i + 1)); done
        check new-window-active-after "active" "$(tail -n 1 "$h/new.log")"
    fi
    ;;
paste)
    # Paste, Cut and Copy chosen in a Qt app's pie (the Qt bridge). On Wayland
    # an app is offered the clipboard only while it has the keyboard, and the
    # open pie has it: a choice runs in the app once its window has the
    # keyboard back, or Paste finds the clipboard empty (Konsole's terminal,
    # 2026-12-31). Another app, the clipboard's owner, copies first.
    start_host
    : >"$h/paste.log"; : >"$h/clip.log"
    activate() { # caption
        printf 'for (const w of workspace.windowList()) { if (w.caption === "%s") { workspace.activeWindow = w; print("tt-geo " + JSON.stringify(w.clientGeometry)); } }\n' "$1" >"$h/act.js"
        a_id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/act.js" "string:tt-act$2" 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$a_id" org.kde.kwin.Script.run >/dev/null 2>&1
        sleep 0.5
    }
    choose() { # label: right-click in the field, then the slice (in the text
        # pie a category of that name, then the entry in it)
        "$TT_FAKE" move "$fx" "$fy" sleep 200 click right
        waitprop PieOpen "boolean true" 30
        info "$1 from: $(prop Slices)"
        motion=$(prop MotionScale)
        click "$1"
        if [ "$(prop PieOpen)" = "boolean true" ]; then
            info "$1 then from: $(prop Slices)"
            click "$1"
        fi
        waitprop PieOpen "boolean false" 30
    }
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" QT_LOGGING_RULES="ticktock.qtbridge.info=true" "$TT_TRAYAPP" "$h/paste.log" paste >>"$h/app.log" 2>&1 &
    waitfor "$h/paste.log" ready
    "$TT_TRAYAPP" "$h/clip.log" clipboard "tt pasted" >>"$h/app.log" 2>&1 &
    clip_pid=$!
    sleep 1
    activate "TT Clipboard" 1
    waitfor "$h/clip.log" copied 50
    check copied copied "$(cat "$h/clip.log")"
    activate "TT Paste app" 2
    geo=$(grep -o 'tt-geo .*' "$h/kwin.log" | tail -n 1)
    # KWin's geometry may have fractions: the whole pixels.
    fx=$(echo "$geo" | sed 's/.*{"x":\([0-9]*\).*/\1/'); fy=$(echo "$geo" | sed 's/.*,"y":\([0-9]*\).*/\1/')
    fx=$((fx + 300)); fy=$((fy + 150))
    choose Paste
    waitlast "$h/paste.log" '^text' "text tt pasted"
    check paste-fires-with-the-keyboard "paste fired active" "$(grep 'paste fired' "$h/paste.log" | tail -n 1)"
    check paste-pastes "text tt pasted" "$(grep '^text' "$h/paste.log" | tail -n 1)"
    # Cut: the field's text, with an x typed after it, goes to the clipboard;
    # Paste brings it back.
    "$TT_FAKE" key 45 sleep 200 keydown 29 sleep 40 key 30 sleep 40 keyup 29 sleep 300
    choose Cut
    waitlast "$h/paste.log" '^text' "text "
    check cut-empties "text " "$(grep '^text' "$h/paste.log" | tail -n 1)"
    choose Paste
    waitlast "$h/paste.log" '^text' "text tt pastedx"
    check cut-then-paste "text tt pastedx" "$(grep '^text' "$h/paste.log" | tail -n 1)"
    # Copy: with a y typed after it, copied, the field emptied, pasted back.
    "$TT_FAKE" key 21 sleep 200 keydown 29 sleep 40 key 30 sleep 40 keyup 29 sleep 300
    choose Copy
    "$TT_FAKE" keydown 29 sleep 40 key 30 sleep 40 keyup 29 sleep 100 key 111 sleep 300
    check emptied "text " "$(grep '^text' "$h/paste.log" | tail -n 1)"
    choose Paste
    waitlast "$h/paste.log" '^text' "text tt pastedxy"
    check copy-then-paste "text tt pastedxy" "$(grep '^text' "$h/paste.log" | tail -n 1)"
    # With Plasma's animations at half speed, the closing pie stays up, with
    # the keyboard, for longer than the app ever waits for it: Paste and Cut
    # still run once the app has it back. Another app's text again: an app
    # needs no offer to read what it copied itself.
    kill "$clip_pid" 2>/dev/null
    plasma_speed 2
    : >"$h/clip.log"
    "$TT_TRAYAPP" "$h/clip.log" clipboard "tt slow" >>"$h/app.log" 2>&1 &
    clip_pid=$!
    sleep 1
    activate "TT Clipboard" 3
    waitfor "$h/clip.log" copied 50
    activate "TT Paste app" 4
    "$TT_FAKE" keydown 29 sleep 40 key 30 sleep 40 keyup 29 sleep 300
    choose Paste
    waitlast "$h/paste.log" '^text' "text tt slow"
    check paste-slow-motion-scale "double 2" "$motion"
    check paste-slow-fires-with-the-keyboard "paste fired active" "$(grep 'paste fired' "$h/paste.log" | tail -n 1)"
    check paste-slow-pastes "text tt slow" "$(grep '^text' "$h/paste.log" | tail -n 1)"
    "$TT_FAKE" keydown 29 sleep 40 key 30 sleep 40 keyup 29 sleep 300
    choose Cut
    waitlast "$h/paste.log" '^text' "text "
    choose Paste
    waitlast "$h/paste.log" '^text' "text tt slow"
    check cut-slow-then-paste "text tt slow" "$(grep '^text' "$h/paste.log" | tail -n 1)"
    plasma_speed --delete
    # Konsole's terminal, where it is installed: its own menu, through the
    # bridge, pastes into the program in it (cat, writing what it reads).
    if command -v konsole >/dev/null 2>&1; then
        : >"$h/konsole.out"
        QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" konsole --separate --hide-menubar --hide-tabbar \
            -e sh -c "stty -icanon; exec cat >'$h/konsole.out'" >>"$h/apps.log" 2>&1 &
        konsole_pid=$!
        sleep 3
        printf 'for (const w of workspace.windowList()) { if (w.resourceClass === "konsole" || w.resourceClass === "org.kde.konsole") { workspace.activeWindow = w; print("tt-konsole " + JSON.stringify(w.clientGeometry)); } }\n' >"$h/act.js"
        k_id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/act.js" string:tt-konsole 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$k_id" org.kde.kwin.Script.run >/dev/null 2>&1
        sleep 0.5
        geo=$(grep -o 'tt-konsole .*' "$h/kwin.log" | tail -n 1)
        info "konsole $geo"
        if [ -n "$geo" ]; then
            fx=$(echo "$geo" | sed 's/.*{"x":\([0-9]*\).*/\1/'); fy=$(echo "$geo" | sed 's/.*,"y":\([0-9]*\).*/\1/')
            fx=$((fx + 200)); fy=$((fy + 150))
            choose Paste
            sleep 1
            check konsole-pastes "tt slow" "$(cat "$h/konsole.out")"
        else
            check konsole-window found "not found"
        fi
        kill "$konsole_pid" 2>/dev/null
    else
        info "no Konsole here: its terminal is not checked"
    fi
    ;;
keyboard)
    # The text pie's Show keyboard (the on-screen keyboard work the maintainer
    # approved on 2026-12-31): in More where KWin has an on-screen keyboard,
    # not there without one. KWin shows it for the window that has the
    # keyboard as it is asked, so the host asks once the pie has given the
    # keyboard back to the app: the stand-in logs whether the field's window
    # had it then. Like KWin 6.6 it runs the keyboard only while `enabled`
    # is on (tick-tock-input's watcher turns it off with a hardware
    # keyboard): the item turns it on, and off again once it is hidden.
    export TICKTOCK_TEST_KWIN_SERVICE=org.ticktock.test.KWin
    : >"$h/kbd.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" QT_LOGGING_RULES="ticktock.qtbridge.info=true" "$TT_TRAYAPP" "$h/kbd.log" keyboard >>"$h/app.log" 2>&1 &
    kbd_pid=$!
    waitfor "$h/kbd.log" ready
    start_host
    shot() { ask Snapshot "string:$h/$1.png" >/dev/null; }
    activate_field() { # the field's window active; sets fx, fy inside it
        printf 'for (const w of workspace.windowList()) { if (w.caption === "TT Keyboard app") { workspace.activeWindow = w; print("tt-geo " + JSON.stringify(w.clientGeometry)); } }\n' >"$h/act.js"
        a_id=$(dbus-send --session --print-reply=literal --dest=org.kde.KWin /Scripting org.kde.kwin.Scripting.loadScript "string:$h/act.js" "string:tt-act$1" 2>/dev/null | awk '{print $2}')
        dbus-send --session --print-reply --dest=org.kde.KWin "/Scripting/Script$a_id" org.kde.kwin.Script.run >/dev/null 2>&1
        sleep 0.5
        geo=$(grep -o 'tt-geo .*' "$h/kwin.log" | tail -n 1)
        fx=$(echo "$geo" | sed 's/.*{"x":\([0-9]*\).*/\1/'); fy=$(echo "$geo" | sed 's/.*,"y":\([0-9]*\).*/\1/')
        fx=$((fx + 300)); fy=$((fy + 150))
    }
    activate_field 1
    textpie() { # the field's own menu, as the text pie
        "$TT_FAKE" move "$fx" "$fy" sleep 200 click right
        waitprop PieOpen "boolean true" 30
        ready
    }
    keyboards() { # how many keyboard items the open pie has
        prop MenuDocument | grep -o '"id":"keyboard"' | grep -c .
    }
    more() { # the entries of the open More: a pie of up to eight, else the A to Z reel
        if [ "$(prop LevelForm)" = "int32 4" ]; then prop ReelNames; else prop Slices; fi
    }
    choose_in_more() { # label check-name
        if [ "$(prop LevelForm)" = "int32 4" ]; then pick "$1" "$2"; else click "$1"; fi
    }
    # Available: Show keyboard, once, in More.
    textpie
    check keyboard-text-pie text "$(prop MenuDocument | sed 's/.*"menu":{"id":"\([^"]*\)".*/\1/')"
    check keyboard-offered-once 1 "$(keyboards)"
    shot text-pie-keyboard
    click More
    checkmatch keyboard-in-more "*Show keyboard*" "$(more)"
    shot text-pie-keyboard-more
    choose_in_more "Show keyboard" show-keyboard
    waitprop PieOpen "boolean false" 30
    waitfor "$h/kbd.log" "forceActivate focused" 30 || waitfor "$h/kbd.log" "forceActivate unfocused" 5
    check keyboard-turned-on "enabled true" "$(grep -m 1 '^enabled' "$h/kbd.log")"
    check keyboard-asked-once 1 "$(grep -c '^forceActivate' "$h/kbd.log")"
    check keyboard-asked-with-the-app-focused "forceActivate focused" "$(grep '^forceActivate' "$h/kbd.log" | tail -n 1)"
    check keyboard-on-before-asked "enabled true|forceActivate focused" "$(grep -E '^(enabled|forceActivate)' "$h/kbd.log" | head -n 2 | paste -sd '|')"
    check keyboard-last-action "text.keyboard" "$(prop LastAction)"
    # Up: Hide keyboard in its place; hidden, it is turned off again.
    sleep 0.3
    textpie
    check keyboard-hide-offered-once 1 "$(keyboards)"
    click More
    checkmatch keyboard-hide-in-more "*Hide keyboard*" "$(more)"
    choose_in_more "Hide keyboard" hide-keyboard
    waitprop PieOpen "boolean false" 30
    waitfor "$h/kbd.log" "active false" 30
    waitfor "$h/kbd.log" "enabled false" 30
    check keyboard-hidden "active false" "$(grep '^active' "$h/kbd.log" | tail -n 1)"
    check keyboard-turned-off-again "enabled false" "$(grep '^enabled' "$h/kbd.log" | tail -n 1)"
    # Not available: no item at all.
    dbus-send --session --print-reply --dest=org.ticktock.test.KWin /VirtualKeyboard org.freedesktop.DBus.Properties.Set \
        string:org.kde.kwin.VirtualKeyboard string:available variant:boolean:false >/dev/null 2>&1
    waitfor "$h/kbd.log" "available false" 30
    sleep 0.3
    textpie
    check keyboard-not-offered 0 "$(keyboards)"
    click More
    check keyboard-not-in-more "" "$(more | grep -o 'keyboard')"
    "$TT_FAKE" key 1 sleep 300 key 1 sleep 600
    # KWin 6.7's shape: `mode` instead of a writable `enabled`, and
    # forceActivate() shows it only in mode 2 (any input) after a mouse
    # press. The item sets mode 2 first and puts the mode back once hidden.
    kill "$kbd_pid" 2>/dev/null; sleep 0.5
    : >"$h/kbd67.log"
    QT_QPA_PLATFORMTHEME=ticktock QT_PLUGIN_PATH="$TT_QTPLUGINS" "$TT_TRAYAPP" "$h/kbd67.log" keyboard 6.7 >>"$h/app.log" 2>&1 &
    waitfor "$h/kbd67.log" ready
    sleep 0.5
    activate_field 2
    textpie
    check keyboard-67-offered-once 1 "$(keyboards)"
    click More
    choose_in_more "Show keyboard" show-keyboard-67
    waitprop PieOpen "boolean false" 30
    waitfor "$h/kbd67.log" "forceActivate focused" 30
    check keyboard-67-mode-before-asked "mode 2|forceActivate focused" "$(grep -E '^(mode|forceActivate|enabled)' "$h/kbd67.log" | head -n 2 | paste -sd '|')"
    sleep 0.3
    textpie
    check keyboard-67-up "Hide keyboard" "$(prop MenuDocument | grep -o 'Hide keyboard' | head -n 1)"
    click More
    choose_in_more "Hide keyboard" hide-keyboard-67
    waitprop PieOpen "boolean false" 30
    waitfor "$h/kbd67.log" "mode 1" 30
    check keyboard-67-mode-put-back "active false|mode 1" "$(grep -E '^(active|mode)' "$h/kbd67.log" | tail -n 2 | paste -sd '|')"
    # With Plasma's animations at half speed, the closing pie keeps the
    # keyboard longer: it is still asked for only once the app has it back.
    plasma_speed 2
    sleep 0.3
    : >"$h/kbd67.log"
    textpie
    check keyboard-slow-motion-scale "double 2" "$(prop MotionScale)"
    click More
    choose_in_more "Show keyboard" show-keyboard-slow
    waitprop PieOpen "boolean false" 30
    waitfor "$h/kbd67.log" "forceActivate focused" 30
    check keyboard-slow-asked-with-the-app-focused "mode 2|forceActivate focused" "$(grep -E '^(mode|forceActivate|enabled)' "$h/kbd67.log" | head -n 2 | paste -sd '|')"
    plasma_speed --delete
    ;;
esac
echo done >>"$r"
