#!/bin/sh
# SPDX-FileCopyrightText: Tick-Tock contributors
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Lab helper (run inside a container, from this project's folder): builds
# tick-tock-pie-engine, tick-tock-controls, tick-tock-input, tick-tock-themes and
# tick-tock-home-search (its search overlay, renderer only) at their GitHub
# main into build-lab/deps/<image>, for the end-to-end tests of a standalone
# build of this project. The integration build does not need it. Sources are
# shared in build-lab/deps/src; an image that cannot reach GitHub (ubuntu-plasma
# has no CA certificates) builds the checkouts an earlier run left there.
set -eu
image="$1"
deps="build-lab/deps"
mkdir -p "$deps/src"
for repo in tick-tock-pie-engine tick-tock-controls tick-tock-input tick-tock-themes tick-tock-home-search; do
    if [ -d "$deps/src/$repo/.git" ]; then
        git -C "$deps/src/$repo" pull -q --ff-only 2>/dev/null || echo "$repo: kept the existing checkout"
    else
        git clone -q --depth 1 "https://github.com/Stealthx3/$repo" "$deps/src/$repo"
    fi
    # tick-tock-controls with its host layer: the host binds the pie's
    # animation speed to its AnimationSpeed (org.ticktock.controls.desktop).
    host=OFF
    [ "$repo" = tick-tock-controls ] && host=ON
    cmake -S "$deps/src/$repo" -B "$deps/$image/$repo" -G Ninja -DBUILD_TESTING=OFF -DTICKTOCK_BUILD_HOST=$host >/dev/null
    cmake --build "$deps/$image/$repo" >/dev/null
    # The pie engine's core, installed, so the core tests validate every
    # document with the engine's reader: configure with
    # -DCMAKE_PREFIX_PATH=<this project>/build-lab/deps/<image>/prefix.
    if [ "$repo" = tick-tock-pie-engine ]; then
        cmake --install "$deps/$image/$repo" --prefix "$PWD/$deps/$image/prefix" >/dev/null
    fi
    echo "built $repo $(git -C "$deps/src/$repo" rev-parse --short HEAD) for $image"
done
# themes and home-search build their own pinned copies of the pie engine's
# and themes' modules; left on the import path they would shadow main.
rm -rf "$deps/$image/tick-tock-themes/bin/org/ticktock/pieengine" "$deps/$image/tick-tock-home-search/bin/org/ticktock/pieengine" "$deps/$image/tick-tock-home-search/bin/org/ticktock/themes"
