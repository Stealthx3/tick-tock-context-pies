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
    dbus-send --session --print-reply=literal --dest=org.ticktock.ContextPies /ContextPies "org.ticktock.ContextPies.$m" "$@" 2>/dev/null \
        | sed 's/^ *//; s/ *$//; s/^boolean //'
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
waitfor() { # file line [tenths]
    i=0
    while [ "$i" -lt "${3:-50}" ]; do
        grep -qx "$2" "$1" 2>/dev/null && return 0
        sleep 0.1; i=$((i + 1))
    done
    return 1
}
click() { # label
    p=$(ask SlicePoint "string:$1")
    if [ -z "$p" ]; then info "no slice $1"; return 1; fi
    "$TT_FAKE" move "$(px "$p")" "$(py "$p")" sleep 150 click left sleep 600
}

start_host() {
    if [ "${TT_GDB:-0}" = 1 ]; then # TICKTOCK_TEST_GDB=1: a backtrace in app.log if the host crashes
        QML_IMPORT_PATH="$TT_QMLPATH" gdb -batch -ex run -ex bt --args "$TT_APP" >>"$h/app.log" 2>&1 &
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

case "$TT_CASE" in
tray)
    start_host
    start_watcher
    start_tray first
    check opens "true" "$(ask ShowTrayMenu "string:$tray" string:/StatusNotifierItem "int32:$X" "int32:$Y")"
    check open "boolean true" "$(prop PieOpen)"
    checkmatch hub-names-the-app "Test tray*" "$(prop Hub)"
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
    ;;
menu)
    start_host
    start_watcher
    start_tray first
    menu=$(dbus-send --session --print-reply=literal --dest="$tray" /StatusNotifierItem org.freedesktop.DBus.Properties.Get \
        string:org.kde.StatusNotifierItem string:Menu 2>/dev/null | sed 's/^ *variant *//; s/^ *object path *//; s/^ *//; s/ *$//')
    info "menu path $menu"
    check opens "true" "$(ask ShowMenu "string:$tray" "string:$menu" string:ticktock-test-tray "string:Test element" string:element "int32:$X" "int32:$Y")"
    checkmatch hub "Test element*" "$(prop Hub)"
    checkmatch slices "*action:open*action:mute*action:quit*" "$(prop SliceIds)"
    click Open
    waitfor "$h/tray.log" open
    check open-reached-the-app "open" "$(grep -x open "$h/tray.log")"
    ;;
files)
    # A test app for text files and a service menu, both writing to a log.
    mkdir -p "$h/files" "$XDG_DATA_HOME/applications" "$XDG_DATA_HOME/kio/servicemenus"
    echo hello >"$h/files/note.txt"
    printf '#!/bin/sh\necho "viewer $(basename "$1")" >>"%s"\n' "$h/files.log" >"$h/tt-viewer.sh"
    printf '#!/bin/sh\necho "hello $(basename "$1")" >>"%s"\n' "$h/files.log" >"$h/tt-hello.sh"
    chmod +x "$h/tt-viewer.sh" "$h/tt-hello.sh"
    printf '[Desktop Entry]\nType=Application\nName=TT Viewer\nExec=%s %%f\nMimeType=text/plain;\nStartupNotify=false\n' "$h/tt-viewer.sh" \
        >"$XDG_DATA_HOME/applications/tt-viewer.desktop"
    printf '[Default Applications]\ntext/plain=tt-viewer.desktop\n' >"$XDG_CONFIG_HOME/mimeapps.list"
    printf '[Desktop Entry]\nType=Service\nMimeType=text/plain;\nActions=ttHello\nX-KDE-ServiceTypes=KonqPopupMenu/Plugin\nStartupNotify=false\n\n[Desktop Action ttHello]\nName=TT Hello\nIcon=dialog-information\nExec=%s %%f\n' \
        "$h/tt-hello.sh" >"$XDG_DATA_HOME/kio/servicemenus/tt-hello.desktop"
    chmod +x "$XDG_DATA_HOME/kio/servicemenus/tt-hello.desktop"
    kbuildsycoca6 --noincremental >>"$h/app.log" 2>&1
    start_host
    check opens "true" "$(ask ShowFileActions "array:string:file://$h/files/note.txt" "int32:$X" "int32:$Y")"
    checkmatch hub-names-the-file "note.txt*" "$(prop Hub)"
    first=$(prop SliceAngles)
    info "slices: $(prop Slices)"
    info "first: $first"
    checkmatch preferred-app-on-top "Open with TT Viewer*" "$(prop Slices)"
    checkmatch service-menu "*TT Hello*" "$(prop Slices)"
    checkmatch service-menu-id "*action:tt-hello@*" "$first"
    ask Snapshot "string:$h/files.png" >/dev/null
    click "TT Hello"
    waitfor "$h/files.log" "hello note.txt"
    check service-menu-ran "hello note.txt" "$(grep hello "$h/files.log")"
    check closed "boolean false" "$(prop PieOpen)"
    check opens-again "true" "$(ask ShowFileActions "array:string:file://$h/files/note.txt" "int32:$X" "int32:$Y")"
    check same-places "$first" "$(prop SliceAngles)"
    click "Open with TT Viewer"
    waitfor "$h/files.log" "viewer note.txt"
    check viewer-ran "viewer note.txt" "$(grep viewer "$h/files.log")"
    ;;
esac
echo done >>"$r"
