// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A context pie opens in the mode of the input that asks for it, and goes on
// in the mode of the input used in it (tick-tock-input's matrix). On a PC
// handheld a finger's submenus are child rings; everywhere else, and for the
// mouse there too, each is a pie of its own. tests/CMakeLists.txt runs this
// file a second time with the handheld's rows (`handheld`, contextpie_qmltest.cpp).

import QtQuick
import QtTest
import org.ticktock.contextpies

Item {
    id: top
    width: 1280
    height: 800

    ContextPie {
        id: pie
        anchors.fill: parent
    }
    SignalSpy { id: chosen; target: pie; signalName: "activated" }

    TestCase {
        name: "ContextPieModes"
        when: windowShown

        readonly property bool rings: testEnvironment.handheld
        readonly property string menu: JSON.stringify({
            format: "org.ticktock.menu", version: 2,
            menu: {id: "context", label: "Notes", items: [
                {id: "open", label: "Open", action: {type: "t.open"}},
                {id: "share", label: "Share", items: [
                    {id: "mail", label: "Mail", action: {type: "t.mail"}},
                    {id: "more", label: "More", items: [
                        {id: "x", label: "X", action: {type: "t.x"}},
                        {id: "y", label: "Y", action: {type: "t.y"}}]},
                    {id: "print", label: "Print", action: {type: "t.print"}}]},
                {id: "copy", label: "Copy", action: {type: "t.copy"}},
                {id: "sort", label: "Sort", items: [
                    {id: "name", label: "Name", action: {type: "t.name"}},
                    {id: "date", label: "Date", action: {type: "t.date"}}]}]}
        })

        function init() {
            if (rings) {
                const input = findChild(pie, "pieInput")
                if (input.modeFor("touch-screen") !== 1)
                    skip("this tick-tock-input has no rows for a handheld")
            }
            askedBy("")
            pie.summonHeld = false
            chosen.clear()
        }
        function cleanup() {
            pie.dismiss()
            tryCompare(pie, "open", false)
        }
        // (The check is for a ContextPie from before it had summonInput: what
        // fails there is the mode.)
        function askedBy(input) {
            if ("summonInput" in pie)
                pie.summonInput = input
        }
        function point(label) {
            const l = pie.controller.levels[pie.controller.levels.length - 1]
            const s = l.slices.find(x => x.label === label)
            const r = (l.innerRadius + l.radius) / 2, a = s.center * Math.PI / 180
            return Qt.point(Math.round(l.x + r * Math.sin(a)), Math.round(l.y - r * Math.cos(a)))
        }
        function tap(label) {
            const p = point(label)
            touchEvent(top).press(0, top, p.x, p.y).commit()
            wait(20)
            touchEvent(top).release(0, top, p.x, p.y).commit()
            wait(20)
        }
        // Another pie's middle than the first level's: a chain.
        function ring(i) {
            const l = pie.controller.levels
            return Math.hypot(l[i].x - l[0].x, l[i].y - l[0].y) < 1
        }

        function test_fingerAsks_data() {
            return [{tag: "touch", input: "touch"}, {tag: "touch-screen", input: "touch-screen"}]
        }
        function test_fingerAsks(data) {
            // Twice: the second time the finger is the input in use already.
            for (let i = 0; i < 2; ++i) {
                askedBy(data.input)
                verify(pie.openMenu(menu, 640, 400))
                compare(pie.controller.mode, rings ? 1 : 0)
                tap("Share")
                tryCompare(pie.controller.levels, "length", 2)
                compare(ring(1), rings)
                tap("More")
                tryCompare(pie.controller.levels, "length", 3)
                compare(ring(2), rings)
                tap("Y")
                tryCompare(chosen, "count", i + 1)
                tryCompare(pie, "open", false)
            }
        }
        // Hold, slide, lift, where the press is the host's (a title bar).
        function test_stroke() {
            askedBy("touch-screen")
            pie.summonHeld = true
            verify(pie.openMenu(menu, 640, 400))
            const at = point("Share")
            pie.stroke((640 + at.x) / 2, (400 + at.y) / 2, false)
            pie.stroke(at.x, at.y, false)
            pie.stroke(at.x, at.y, true)
            tryCompare(pie.controller.levels, "length", 2)
            compare(ring(1), rings)
            pie.summonHeld = false
            tap("Print")
            tryCompare(chosen, "count", 1)
        }
        // By an edge every ring stays on the screen.
        function test_edges() {
            for (const at of [[4, 4], [1276, 4], [4, 796], [1276, 796], [640, 4], [640, 796], [4, 400], [1276, 400]]) {
                askedBy("touch")
                verify(pie.openMenu(menu, at[0], at[1]))
                tap("Share")
                tryCompare(pie.controller.levels, "length", 2)
                if (rings) {
                    tap("More")
                    tryCompare(pie.controller.levels, "length", 3)
                    for (const l of pie.controller.levels) {
                        if (l.form === 3)
                            continue
                        for (let a = l.spanStart; a <= l.spanStart + l.span; a += 2) {
                            const x = l.x + (l.radius + 21) * Math.sin(a * Math.PI / 180), y = l.y - (l.radius + 21) * Math.cos(a * Math.PI / 180)
                            verify(x > -1 && y > -1 && x < 1281 && y < 801, at + ": " + x + ", " + y)
                        }
                    }
                }
                pie.dismiss()
                tryCompare(pie, "open", false)
            }
        }
        // Everything else opens as it always did, a handheld's mouse too.
        function test_othersAsk_data() {
            return ["", "mouse", "pen", "keyboard", "unknown"].map(i => ({tag: i === "" ? "nothing said" : i, input: i}))
        }
        function test_othersAsk(data) {
            askedBy(data.input)
            verify(pie.openMenu(menu, 640, 400))
            compare(pie.controller.mode, 0)
            const at = point("Share")
            mouseMove(top, at.x - 3, at.y)
            mouseMove(top, at.x, at.y)
            mouseClick(top, at.x, at.y)
            tryCompare(pie.controller.levels, "length", 2)
            verify(!ring(1))
        }
        // Opened by one input and used by the other.
        function test_changeOfInput() {
            askedBy("touch")
            verify(pie.openMenu(menu, 640, 400))
            let at = point("Share")
            mouseMove(top, at.x - 9, at.y)
            mouseMove(top, at.x - 3, at.y)
            mouseMove(top, at.x, at.y)
            mouseClick(top, at.x, at.y)
            tryCompare(pie.controller.levels, "length", 2)
            verify(!ring(1))
            pie.dismiss()
            tryCompare(pie, "open", false)
            // And twice, as the finger is the input in use the second time.
            for (let i = 0; i < 2; ++i) {
                askedBy("mouse")
                verify(pie.openMenu(menu, 640, 400))
                tap("Share")
                tryCompare(pie.controller.levels, "length", 2)
                compare(ring(1), rings)
                pie.dismiss()
                tryCompare(pie, "open", false)
            }
        }
    }
}
