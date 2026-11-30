#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# The scripting route on the Dell lab (tick-tock-shell docs/LAB.md, "The Dell
# lab"), natively: builds KWin's release branch for the Dell's Plasma with
# patches/kwin/0001 in build-dell/kwin, runs KWin's scripting tests, builds
# this project in build-dell/check, and runs the end-to-end case
# titlebarscript with the patched kwin_wayland as the nested compositor and
# src/kwinscript as the script. Nothing is installed: the system KWin stays.
# From this project's checkout: scripts/dell.sh run 'sh patches/kwin/dell-check.sh'
set -eu
here=$(pwd)
w="$here/build-dell/kwin"
base="${TICKTOCK_KWIN_BASE:-Plasma/6.7}"
mkdir -p "$w"

# KWin's build dependencies, from Ubuntu's source packages.
if ! grep -q '^Types: deb deb-src' /etc/apt/sources.list.d/ubuntu.sources; then
    sudo sed -i 's/^Types: deb$/Types: deb deb-src/' /etc/apt/sources.list.d/ubuntu.sources
fi
sudo apt-get update -qq
sudo DEBIAN_FRONTEND=noninteractive apt-get build-dep -y -qq kwin >/dev/null
# KWin's integration tests also need libei (the distribution builds without tests).
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq libei-dev >/dev/null

if [ ! -d "$w/src/.git" ]; then
    git clone -q https://invent.kde.org/plasma/kwin.git "$w/src"
fi
git -C "$w/src" fetch -q origin "$base"
git -C "$w/src" reset -q --hard
git -C "$w/src" clean -qfd
git -C "$w/src" checkout -q -B tt-windowmenu "origin/$base"
echo "base: $base $(git -C "$w/src" rev-parse HEAD)"
git -C "$w/src" apply --3way "$here/patches/kwin/0001-scripting-windowMenuRequested-plasma-6.8.patch" \
    || { git -C "$w/src" reset -q --hard; git -C "$w/src" clean -qfd; git -C "$w/src" apply --3way "$here/patches/kwin/0001-scripting-windowMenuRequested.patch"; }
git -C "$w/src" diff --stat | tail -1
cmake -S "$w/src" -B "$w/build" -G Ninja -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release >"$w/configure.log" 2>&1 || { tail -30 "$w/configure.log"; exit 1; }
cmake --build "$w/build" >"$w/build.log" 2>&1 || { grep -E "error|FAILED" "$w/build.log" | head -30; exit 1; }
echo "kwin built"
( export XDG_RUNTIME_DIR=/tmp/runtime-kwin-tests-$$; mkdir -p "$XDG_RUNTIME_DIR"; chmod 700 "$XDG_RUNTIME_DIR"
  QT_QPA_PLATFORM=offscreen ctest --test-dir "$w/build" -R '[Ss]cript' 2>&1 | tail -8 )

# This project, against the integration build installed in /usr.
qml=/usr/lib/x86_64-linux-gnu/qt6/qml
matrix=/usr/share/tick-tock/input/desktop-release1.json
cmake -S "$here" -B "$here/build-dell/check" -G Ninja -DBUILD_TESTING=ON \
    -DTICKTOCK_PIEENGINE_QML_DIR=$qml -DTICKTOCK_CONTROLS_QML_DIR=$qml -DTICKTOCK_INPUT_QML_DIR=$qml -DTICKTOCK_INPUT_MATRIX=$matrix >/dev/null
cmake --build "$here/build-dell/check" >/dev/null
b="$here/build-dell/check/bin"
TICKTOCK_KWIN_BINARY="$w/build/bin/kwin_wayland" TICKTOCK_KWIN_SCRIPT="$here/src/kwinscript/contents/code/main.js" \
TICKTOCK_INPUT_MATRIX=$matrix TICKTOCK_TEST_KEEP="$here/build-dell/keep" \
    sh "$here/tests/e2e/run-e2e.sh" titlebarscript "$b/tick-tock-context-pies" "$b:$qml" "$b/contextpies-fake-input" "$b/contextpies-test-trayapp" "$here/tests/e2e"
