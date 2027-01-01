// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A finger on a title bar (src/kwinplugin/touchhold.h): tap, drag, hold and
// the stroke after a hold, by the events' own times. What KWin and the pie
// then do is the end-to-end case titlebartouch.

#include <touchhold.h>

#include "check.h"

using ticktock::titlebar::TouchHold;
using Step = TouchHold::Step;

namespace
{
constexpr TouchHold::Time ms(int n)
{
    return std::chrono::milliseconds(n);
}
constexpr TouchHold::Time down = ms(10000);

/// Pressed at (100, 50) by finger 3, the matrix's 500 ms and 12 px known.
TouchHold pressed()
{
    TouchHold t;
    t.press(3, {100, 50}, down, 10);
    t.answer(500, 12);
    return t;
}
TouchHold held()
{
    TouchHold t = pressed();
    CHECK(t.expired());
    CHECK(t.taken());
    return t;
}
bool is(const TouchHold::Result &r, bool take, Step step, bool hold = false)
{
    return r.take == take && r.step == step && r.hold == hold;
}

void tapsAndDrags()
{
    TouchHold t = pressed();
    CHECK(is(t.release(3, down + ms(120)), false, Step::None));
    CHECK(!t.expired()); // the timer comes too late to matter

    // A shake within the hold distance is kept from KWin, which would drag
    // from 10 px along both axes; past it the press is KWin's to its end.
    t = pressed();
    CHECK(is(t.motion(3, {107, 57}, down + ms(100)), true, Step::None));
    CHECK(is(t.motion(3, {113, 50}, down + ms(200)), false, Step::None));
    CHECK(!t.expired());
    CHECK(is(t.motion(3, {100, 50}, down + ms(900)), false, Step::None));
    CHECK(is(t.release(3, down + ms(1000)), false, Step::None));

    // Back in place after a shake, it still holds.
    t = pressed();
    t.motion(3, {107, 57}, down + ms(100));
    t.motion(3, {101, 50}, down + ms(200));
    CHECK(t.expired());
}

void oneStroke()
{
    TouchHold t = held();
    CHECK(is(t.motion(3, {160, 50}, down + ms(700)), true, Step::Move));
    // KWin sees the lift, to end its own press on the title bar.
    CHECK(is(t.release(3, down + ms(900)), false, Step::Release));
    CHECK(t.taken()); // until every finger is up
    t.drop();
    CHECK(!t.taken());
    CHECK(is(t.motion(3, {160, 50}, down + ms(1000)), false, Step::None));
}

/// The gesture vocabulary's rule 5: a busy computer turns no tap into a hold
/// and no hold into a drag.
void judgedByTheEventsTimes()
{
    // The timer is late: the events say it was a hold.
    TouchHold t = pressed();
    CHECK(is(t.motion(3, {180, 50}, down + ms(510)), true, Step::Move, true));
    t = pressed();
    CHECK(is(t.release(3, down + ms(500)), false, Step::Release, true));
    CHECK(!t.expired());
    t = pressed();
    CHECK(is(t.release(3, down + ms(499)), false, Step::None));

    // The timer ran, then comes a lift or a move from before: undone.
    t = held();
    CHECK(is(t.release(3, down + ms(90)), false, Step::Undo));
    t = held();
    CHECK(is(t.motion(3, {180, 50}, down + ms(300)), true, Step::Undo));
    CHECK(is(t.motion(3, {190, 50}, down + ms(600)), true, Step::None));
    CHECK(is(t.release(3, down + ms(700)), false, Step::None));
    // A shake from before does not undo it.
    t = held();
    CHECK(is(t.motion(3, {105, 50}, down + ms(300)), true, Step::Move));
}

void secondFingerAndLostTouch()
{
    TouchHold t = pressed();
    CHECK(is(t.another(), false, Step::None));
    CHECK(!t.expired());

    t = held();
    t.motion(3, {160, 50}, down + ms(700));
    CHECK(is(t.another(), true, Step::Cancel));
    CHECK(is(t.motion(4, {10, 10}, down + ms(750)), true, Step::None));
    CHECK(is(t.motion(3, {170, 50}, down + ms(750)), true, Step::None));
    CHECK(is(t.release(3, down + ms(800)), false, Step::None)); // nothing chosen
    CHECK(is(t.another(), true, Step::None));
    CHECK(is(t.release(4, down + ms(900)), true, Step::None));

    t = pressed();
    CHECK(is(t.cancel(), false, Step::None));
    CHECK(!t.expired());
    t = held();
    CHECK(is(t.cancel(), false, Step::Cancel));
    CHECK(!t.taken());
    CHECK(is(t.release(3, down + ms(900)), false, Step::None));
}

void theMatrixDecides()
{
    // No hold in the row, or no host that answers.
    TouchHold t;
    t.press(3, {100, 50}, down, 10);
    t.answer(-1, 12);
    CHECK(!t.expired());
    CHECK(is(t.release(3, down + ms(900)), false, Step::None));

    // Not answered yet: KWin has the press, and a drag it starts stays one.
    t = {};
    t.press(3, {100, 50}, down, 10);
    CHECK(!t.expired());
    CHECK(is(t.motion(3, {103, 52}, down + ms(50)), false, Step::None));
    CHECK(is(t.motion(3, {105, 55}, down + ms(60)), false, Step::None));
    t.answer(500, 12);
    CHECK(!t.expired());
    t = {};
    t.press(3, {100, 50}, down, 10);
    t.motion(3, {103, 52}, down + ms(50));
    t.answer(500, 12);
    CHECK(t.expired());
    // An answer after the press is over changes nothing.
    t = {};
    t.press(3, {100, 50}, down, 10);
    t.release(3, down + ms(80));
    t.answer(500, 12);
    CHECK(!t.expired());
}
} // namespace

int main()
{
    tapsAndDrags();
    oneStroke();
    judgedByTheEventsTimes();
    secondFingerAndLostTouch();
    theMatrixDecides();
    return failures == 0 ? 0 : 1;
}
