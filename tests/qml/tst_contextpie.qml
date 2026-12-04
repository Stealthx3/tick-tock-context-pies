// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// ContextPie.openMenu's zoom key (tick-tock-pie-engine docs/zoom.md): a key
// that is left out, undefined or null means "", so the controller's own
// zoomKey applies; a given key wins over it.

import QtQuick
import QtTest
import org.ticktock.contextpies

Item {
    id: top
    width: 800
    height: 600

    ContextPie {
        id: pie
        anchors.fill: parent
    }

    TestCase {
        name: "ContextPieZoomKey"
        when: windowShown

        readonly property string menu: JSON.stringify({
            format: "org.ticktock.menu", version: 2,
            menu: {id: "file:/tmp/a.txt", label: "a.txt", items: [
                {id: "a", label: "A", action: {type: "t.a"}},
                {id: "b", label: "B", action: {type: "t.b"}}]}
        })

        function init() {
            pie.controller.zoomKey = "mine"
        }
        function cleanup() {
            pie.dismiss()
            tryCompare(pie, "open", false)
        }

        function test_threeArguments() {
            verify(pie.openMenu(menu, 400, 300))
            compare(pie.controller.activeZoomKey, "mine")
        }
        function test_undefinedAndNull() {
            verify(pie.openMenu(menu, 400, 300, undefined))
            compare(pie.controller.activeZoomKey, "mine")
            pie.dismiss()
            verify(pie.openMenu(menu, 400, 300, null))
            compare(pie.controller.activeZoomKey, "mine")
        }
        function test_givenKeyWins() {
            verify(pie.openMenu(menu, 400, 300, "file"))
            compare(pie.controller.activeZoomKey, "file")
        }
        // The themed classic list (rule 2.41), with the same zoom keys.
        function test_closing_forwarded() {
        verify(pie.closing !== undefined)
        verify(pie.closeFinished !== undefined)
    }

    function test_list() {
            if (pie.controller.listForm === undefined)
                skip("this pie engine has no List form (tick-tock-pie-engine#19)")
            verify(pie.openList(menu, 400, 300, "file", true))
            verify(pie.controller.listForm)
            compare(pie.controller.activeZoomKey, "file")
            pie.dismiss()
            tryCompare(pie, "open", false)
            verify(pie.openList(menu, 400, 300, undefined, false))
            compare(pie.controller.activeZoomKey, "mine")
            pie.dismiss()
            tryCompare(pie, "open", false)
            verify(pie.openMenu(menu, 400, 300, "file"))
            verify(!pie.controller.listForm)
        }
    }
}
