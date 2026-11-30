#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Builds KWin's master with patches/kwin/0001 applied and runs KWin's own
# scripting tests, in a throwaway Arch container as its root (it installs
# KWin's build dependencies from Arch's kwin PKGBUILD). Read-only towards KDE:
# it clones invent.kde.org/plasma/kwin and never pushes.
# The base is KWin's master at the time it runs; it prints the commit.
# From the lab guest, in this project's folder:
#   podman run --rm -v "$HOME/src:/src:Z" -w /src/tick-tock-context-pies \
#       --device /dev/dri/renderD128 localhost/ticktock-dev:arch-plasma sh patches/kwin/build-and-test.sh
set -eu
here=/src/tick-tock-context-pies
w="$here/build-lab/kwin"
mkdir -p "$w"
git config --global --add safe.directory '*'
pacman -Sy --noconfirm --needed base-devel git curl >/dev/null
curl -fsSL https://gitlab.archlinux.org/archlinux/packaging/packages/kwin/-/raw/main/PKGBUILD -o "$w/PKGBUILD"
deps=$(bash -c ". '$w/PKGBUILD'; echo \${depends[@]} \${makedepends[@]} \${checkdepends[@]}" | tr ' ' '\n' | sed 's/[<>=].*//' | sort -u | tr '\n' ' ')
pacman -S --noconfirm --needed $deps >/dev/null 2>&1
if [ ! -d "$w/src/.git" ]; then
    git clone -q https://invent.kde.org/plasma/kwin.git "$w/src"
fi
# The merge request targets master. Master may need frameworks newer than the
# image's (2026-11-30: kglobalaccel and KDecoration), so the patch is checked
# against master and built and tested on TICKTOCK_KWIN_BASE (default: the
# release branch the image's KDE packages match).
base="${TICKTOCK_KWIN_BASE:-Plasma/6.8}"
patch="$here/patches/kwin/0001-scripting-windowMenuRequested.patch"
git -C "$w/src" fetch -q origin master "$base"
git -C "$w/src" reset -q --hard
git -C "$w/src" clean -qfd
git -C "$w/src" checkout -q --detach origin/master
git -C "$w/src" clean -qfd
git -C "$w/src" apply --check "$patch" && echo "applies to master $(git -C "$w/src" rev-parse origin/master) ($(git -C "$w/src" log -1 --format=%cs origin/master))"
git -C "$w/src" checkout -q -B tt-windowmenu "origin/$base"
git -C "$w/src" reset -q --hard "origin/$base"
git -C "$w/src" clean -qfd
echo "build base: $base $(git -C "$w/src" rev-parse HEAD)"
# The same change rebased on the release branch, for building it here.
case "$base" in
master) git -C "$w/src" apply "$patch" ;;
*) git -C "$w/src" apply "$here/patches/kwin/0001-scripting-windowMenuRequested-$(echo "$base" | tr 'A-Z/' 'a-z-').patch" ;;
esac
git -C "$w/src" diff --stat
# Reuses an earlier build folder, so a rerun compiles only what changed.
cmake -S "$w/src" -B "$w/build" -G Ninja -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release ${TICKTOCK_KWIN_CMAKE_ARGS:-} >"$w/configure.log" 2>&1 || { tail -30 "$w/configure.log"; exit 1; }
cmake --build "$w/build" >"$w/build.log" 2>&1 || { grep -E "error|FAILED" "$w/build.log" | head -30; exit 1; }
echo "built"
# KWin's integration tests run a compositor of their own: they need a runtime folder.
export XDG_RUNTIME_DIR=/tmp/runtime-kwin-tests
mkdir -p "$XDG_RUNTIME_DIR" && chmod 700 "$XDG_RUNTIME_DIR"
QT_QPA_PLATFORM=offscreen ctest --test-dir "$w/build" -R '[Ss]cript' --output-on-failure 2>&1 | tail -40
