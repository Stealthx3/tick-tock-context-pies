// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A context pie (artbook rules 2.17 to 2.31): the pie engine's pie, driven by
// tick-tock-input's PieInputArea through tick-tock-controls' ControlHost, as
// the home pie and The Timepiece do, so flip slices flip, long levels open as
// the A to Z reel and destructive slices are pulled past the rim. Give it a
// menu document from the translator (contextmenu.h) with openMenu().
//
// The QML modules org.ticktock.pieengine, org.ticktock.controls,
// org.ticktock.input and org.ticktock.themes are loaded at run time. The look
// is the active theme's (tick-tock-themes' ActiveTheme.look).

import QtQuick
import org.ticktock.pieengine
import org.ticktock.controls
import org.ticktock.input
import org.ticktock.themes

Item {
    id: root

    readonly property alias controller: pie
    readonly property alias controls: controls
    readonly property bool open: pie.open
    /// The pie has closed and its close motion is playing (PieView.closing).
    readonly property bool closing: view.closing
    /// How fast the controls animate: 1 the standard speed (the half-speed
    /// look), 0 instant, 2 twice as slow (tick-tock-controls'
    /// ControlLayer.motionScale). The host binds it to the shared animation
    /// speed setting (AnimationSpeed in org.ticktock.controls.desktop, a host
    /// module, so not imported here).
    property real motionScale: 1
    /// Typing into the open pie (rules 2.44, 2.48): the host gives the
    /// search's key test, function (text, modifiers) → bool (tick-tock-
    /// home-search's SearchController.isSearchKey). Such a key, instead of
    /// going to the pie, comes out as typed(text). Unset: keys go to the pie.
    property var isSearchKey: null
    /// The search overlay stands in the pie's place: the pie is hidden and
    /// its input waits, so it comes back with the same aim (rule 2.49).
    property bool held: false
    /// A key press (any object with text, modifiers, isAutoRepeat, accepted):
    /// a search key is taken, and typed() comes out unless it is an
    /// auto-repeat. The key that opened the search, still held, repeats after
    /// Esc; a repeat must not start the search again.
    function searchKeyPressed(event) {
        if (pie.open && root.isSearchKey && root.isSearchKey(event.text, event.modifiers)) {
            event.accepted = true
            if (!event.isAutoRepeat) {
                root.typed(event.text)
            }
        }
    }

    /// A shortcut without Ctrl, Alt or Meta, which the input layer does not
    /// offer to the pie (F2, Delete, Shift+Delete; the others are its
    /// quick-selects): the slice that has it, also further in (rule 1.11).
    function shortcutKeyPressed(event) {
        if (event.accepted || event.isAutoRepeat || !pie.open || (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))) {
            return
        }
        const name = event.key >= Qt.Key_F1 && event.key <= Qt.Key_F35 ? "F" + (event.key - Qt.Key_F1 + 1)
                   : event.key === Qt.Key_Delete ? "Del" : event.key === Qt.Key_Insert ? "Ins" : ""
        if (name.length > 0 && controls.quickSelect((event.modifiers & Qt.ShiftModifier ? "Shift+" : "") + name)) {
            event.accepted = true
        }
    }

    /// A key the search takes (isSearchKey) was typed into the open pie.
    signal typed(string text)
    /// The pie just opened from the keyboard, at the focused item: the mouse,
    /// left alone somewhere, aims nothing until it moves (tick-tock-input's
    /// PieInputArea.openedByKey, when it has it).
    function openedByKey() {
        if (input.openedByKey !== undefined) {
            input.openedByKey()
        }
    }
    /// The press that asks for the next pie is still down (a right-click not
    /// let go yet): set it before openMenu() or openRing(). Its moves and its
    /// release come through stroke(), since the app it went to gets them.
    property bool summonHeld: false
    /// The input that asks for the next pie, by the input matrix's name or the
    /// engine's ("touch"), where the host knows it; "" where it does not. Set
    /// it before openMenu(), openRing() or openList().
    property string summonInput: ""
    /// The mode of that input's row in the matrix: on a PC handheld child rings
    /// for a finger, a node chain elsewhere. Not known, from the keyboard (its
    /// keys change the mode once they are used), or with an input module that
    /// does not say: the node chain, as if clicked (rule 2.17).
    function summonMode(): int {
        const row = summonInput === "touch" ? "touch-screen" : summonInput
        const mode = row !== "" && row !== "keyboard" && typeof input.modeFor === "function" ? input.modeFor(row) : -1
        if (mode !== PieController.ChildRing) {
            return PieController.NodeChain
        }
        // A press that began elsewhere goes on through stroke(), past the input
        // layer: the pie is told here which input it is. And a mouse left alone
        // under the new surface says nothing until it moves.
        pie.input = row === "touch-screen" ? "touch" : row
        if (row === "touch-screen") {
            openedByKey()
        }
        return mode
    }
    /// What the held press does (rule 2.17, one stroke): the pointer at (x, y),
    /// and let go there when `released`: over a slice that chooses it, pulls
    /// included; in the middle, without having left it, the pie stays open.
    function stroke(x: real, y: real, released: bool) {
        if (!pie.open) {
            return
        }
        if (released) {
            controls.pointerReleased(x, y)
        } else {
            controls.pointerMoved(x, y)
        }
    }
    /// The held press was let go where it was made: an ordinary right-click.
    function strokeEnds() {
        controls.pointerCancelled()
    }
    /// Gives the keyboard back to the pie (after the search overlay had it).
    function focusInput() {
        input.forceActiveFocus()
    }

    /// A leaf was chosen, or a pull confirmed: run its action.
    signal activated(var path, string actionType, var args)
    /// A flip slice was flipped (rule 2.26).
    signal toggled(var path, bool checked, string actionType, var args)
    /// The pie closed, chosen or dismissed. `reason`: the engine's
    /// CloseReason (0 Chosen, 1 Cancelled: Esc or a right-click at the top
    /// level, 2 Dismissed, 3 Swap).
    signal closed(int reason)
    /// The look's close motion has played (tick-tock-pie-engine docs/looks.md,
    /// "Closing"): only now may the surface be hidden or destroyed.
    /// `reason`: the engine's CloseReason, as given to PieView.closeFinished.
    signal closeFinished(int reason)
    /// A deliberate click on the hub: the home pie should open at (x, y)
    /// (rules 1.4 and 1.5; the pie engine's homeRequested).
    signal homeRequested(real x, real y)

    /// Opens the menu document at (x, y), in the mode of `summonInput`.
    /// `zoomKey` names the pie whose remembered zoom it opens at and keeps
    /// (tick-tock-pie-engine docs/zoom.md): "file", "folder", "image",
    /// "context" or "window" (zoomkeys in filepie.h). Root ids are not stable
    /// keys here, so pass one. Left out, undefined or null, it is "": the
    /// controller's own zoomKey applies (not the string "undefined").
    /// Untyped, so from C++ it is a QVariant: invokeMethod with
    /// Q_ARG(QVariant, …), as the host does.
    function openMenu(json: string, x: real, y: real, zoomKey): bool {
        input.forceActiveFocus()
        const key = zoomKey === undefined || zoomKey === null ? "" : String(zoomKey)
        return pie.summonJson(json, x, y, root.summonMode(), false, root.summonHeld, key)
    }
    /// Opens the menu document as a hollow ring (rule 2.32) around content
    /// that stays in view, the rectangle (x, y, width, height): a file's
    /// icon. The hub's text goes on a plate below the ring, so the opening
    /// stays a viewport onto the content (PLACEHOLDER, docs/status.md).
    /// Untyped parameters: from C++ they are QVariants.
    function openRing(json: string, x, y, width, height, zoomKey): bool {
        input.forceActiveFocus()
        const key = zoomKey === undefined || zoomKey === null ? "" : String(zoomKey)
        return pie.summonRingJson(json, Number(x), Number(y), Number(width), Number(height), true, root.summonMode(), false, root.summonHeld, key)
    }
    /// Opens the menu document as the themed classic list (rule 2.41,
    /// tick-tock-pie-engine's List form): just right of and below (x, y),
    /// every level a list. `buttonHeld`: summoned by a press whose release
    /// is still to come (Shift held on a right-click), so releasing in place
    /// chooses nothing. With a pie engine that has no List form yet, the
    /// usual pie opens instead. From C++: QString, qreal, qreal, QVariant,
    /// bool (src/host/pieinvoke.h).
    function openList(json: string, x: real, y: real, zoomKey, buttonHeld: bool): bool {
        if (pie.listForm === undefined) {
            console.warn("ContextPie: this pie engine has no List form; opening the pie")
            return openMenu(json, x, y, zoomKey)
        }
        input.forceActiveFocus()
        const key = zoomKey === undefined || zoomKey === null ? "" : String(zoomKey)
        return pie.summonJson(json, x, y, root.summonMode(), false, buttonHeld, key, "list")
    }
    function dismiss() {
        pie.dismiss()
    }
    /// The home pie is about to take this one's place: whether it can, and
    /// how long the slices take to fold into the hub (ms); -1 when not. It
    /// can when this is one whole pie with its hub, not a chain, a ring round
    /// content or a list, whose discs are not where the home pie's will be.
    /// After the fold the empty disc stays until the surface goes
    /// (tick-tock-themes' `swapHolds`; -1 with a look without it).
    function giveWay(): int {
        const levels = pie.levels
        const look = view.lookItem
        if (!pie.open || levels.length !== 1 || levels[0].form !== PieController.Full || levels[0].hollow === true || levels[0].hubless === true
                || !look || !("swapHolds" in look)) {
            return -1
        }
        look.swapHolds = true
        return Math.max(0, look.swapMs ?? 0)
    }

    PieController {
        id: pie
        screen: Qt.rect(0, 0, root.width, root.height)
        onActivated: (path, actionType, args) => root.activated(path, actionType, args)
        onToggled: (path, checked, binding, actionType, args) => root.toggled(path, checked, actionType, args)
        onClosed: reason => root.closed(reason)
        onHomeRequested: (x, y) => root.homeRequested(x, y)
    }
    ControlHost {
        id: controls
        pie: pie
    }
    PieView {
        id: view
        anchors.fill: parent
        onCloseFinished: reason => root.closeFinished(reason)
        controller: pie
        look: ActiveTheme.look
        visible: !root.held
    }
    ControlLayer {
        anchors.fill: parent
        host: controls
        motionScale: root.motionScale
        visible: !root.held
    }
    PieInputArea {
        id: input
        objectName: "pieInput"
        anchors.fill: parent
        enabled: pie.open && !root.held
        controller: controls
        focus: true
        // Before the input layer sees the key: a letter or number typed into
        // the open pie starts the search (rule 2.44); combinations with Ctrl,
        // Alt or Meta go on to the pie as quick-selects (rule 2.35).
        Keys.onPressed: (event) => {
            event.accepted = false
            root.searchKeyPressed(event)
            root.shortcutKeyPressed(event)
        }
    }
}
