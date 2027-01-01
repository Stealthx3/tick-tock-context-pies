// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// One finger on a title bar: a tap, a drag or a hold, and after a hold the
// stroke through the pie it opened (artbook rules 2.17 and 2.18; the gesture
// vocabulary, tick-tock-shell docs/design/gesture-vocabulary.md). C++ standard
// library only, so it is tested without KWin; titlebarhook.cpp feeds it KWin's
// touch events and does what it answers.
//
// The vocabulary's rules it keeps:
//   2. Movement alone never chooses: a stroke chooses by its release.
//   3. One press, one result: a press that leaves the hold distance before
//      the hold time is KWin's (it drags or tiles the window) to its end; one
//      that holds is the pie's to its end, and KWin no longer moves the window.
//   4. A second finger or a lost touch ends it, and nothing is chosen.
//   5. A hold is judged by the events' own times. The timer only says that
//      the time may be up while the finger rests.

#pragma once

#include <chrono>
#include <cmath>

namespace ticktock::titlebar
{

class TouchHold
{
public:
    using Time = std::chrono::microseconds;
    struct Point {
        double x = 0, y = 0;
    };
    /// What happens with the pie.
    enum class Step {
        None,
        Move, ///< The stroke goes on.
        Release, ///< Let go: a slice under it is chosen.
        Cancel, ///< The stroke ends and chooses nothing; the pie stays open.
        Undo, ///< It was no hold after all (the timer ran before an older event was seen): the pie goes.
    };
    struct Result {
        bool take = false; ///< KWin must not see the event.
        Step step = Step::None;
        bool hold = false; ///< First of all: the press just became a hold, the pie opens.
    };

    /// The only finger on the screen went down on a title bar. `dragFrom`:
    /// how far it goes, in px along both axes together, before KWin drags.
    void press(int id, Point at, Time time, double dragFrom)
    {
        m_state = State::Asked;
        m_id = id;
        m_at = at;
        m_time = time;
        m_dragFrom = dragFrom;
    }
    /// What the input's matrix row says: how long a hold takes and how far it
    /// may move; `ms` below 0: this input has no hold.
    void answer(int ms, double tolerance)
    {
        if (m_state != State::Asked) {
            return;
        }
        m_ms = std::chrono::milliseconds(ms);
        m_tolerance = tolerance;
        m_state = ms < 0 ? State::Idle : State::Waiting;
    }
    /// The hold time has passed with the finger down: whether it is a hold.
    bool expired()
    {
        if (m_state != State::Waiting) {
            return false;
        }
        m_state = State::Held;
        return true;
    }
    /// The press is KWin's: no hold comes of it.
    void drop()
    {
        m_state = State::Idle;
    }

    Result motion(int id, Point at, Time time)
    {
        switch (m_state) {
        case State::Idle:
            return {};
        case State::Asked:
            // Nobody has said how long a hold is yet: KWin has the press.
            if (id == m_id && std::abs(at.x - m_at.x) + std::abs(at.y - m_at.y) >= m_dragFrom) {
                drop();
            }
            return {};
        case State::Waiting:
            if (id != m_id) {
                return {};
            }
            if (time - m_time >= m_ms) {
                m_state = State::Held; // it rested until now
                return {true, Step::Move, true};
            }
            if (far(at)) {
                drop();
                return {};
            }
            return {true}; // a resting finger's shake, no start of a drag
        case State::Held:
            if (id != m_id) {
                return {true};
            }
            if (time - m_time < m_ms && far(at)) {
                m_state = State::Over;
                return {true, Step::Undo};
            }
            return {true, Step::Move};
        case State::Over:
            return {true};
        }
        return {};
    }
    /// A finger went up. The one that pressed the title bar is never taken:
    /// KWin ends its own press with it.
    Result release(int id, Time time)
    {
        switch (m_state) {
        case State::Idle:
            return {};
        case State::Asked:
        case State::Waiting:
            if (id != m_id) {
                return {};
            }
            if (m_state == State::Waiting && time - m_time >= m_ms) {
                m_state = State::Over;
                return {false, Step::Release, true};
            }
            drop();
            return {};
        case State::Held:
            if (id != m_id) {
                return {true};
            }
            m_state = State::Over;
            return {false, time - m_time < m_ms ? Step::Undo : Step::Release};
        case State::Over:
            return {id != m_id};
        }
        return {};
    }
    /// Another finger went down.
    Result another()
    {
        switch (m_state) {
        case State::Idle:
            return {};
        case State::Asked:
        case State::Waiting:
            drop();
            return {};
        case State::Held:
            m_state = State::Over;
            return {true, Step::Cancel};
        case State::Over:
            return {true};
        }
        return {};
    }
    /// The touch was lost, every finger of it.
    Result cancel()
    {
        const bool held = m_state == State::Held;
        drop();
        return {false, held ? Step::Cancel : Step::None};
    }

    int id() const
    {
        return m_id;
    }
    Point pressedAt() const
    {
        return m_at;
    }
    /// The press became a hold and not every finger is up yet: the touch is
    /// no longer KWin's.
    bool taken() const
    {
        return m_state == State::Held || m_state == State::Over;
    }

private:
    enum class State {
        Idle, ///< No press, or one that is KWin's.
        Asked, ///< Pressed; what the matrix says is still to come.
        Waiting, ///< It may become a hold.
        Held, ///< It did: the stroke.
        Over, ///< The stroke has ended; fingers may still be down.
    };
    bool far(Point at) const
    {
        return std::hypot(at.x - m_at.x, at.y - m_at.y) > m_tolerance;
    }

    State m_state = State::Idle;
    int m_id = -1;
    Point m_at;
    Time m_time{};
    Time m_ms{};
    double m_tolerance = 0;
    double m_dragFrom = 0;
};

} // namespace ticktock::titlebar
