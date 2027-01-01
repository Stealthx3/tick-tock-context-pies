// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A touch on the pie while another window's finger still goes through it
// (src/host/secondfinger.h): it ends that stroke, and the pie gets nothing of
// it, not even as a mouse click; the next touch is the pie's again, and so is
// every touch of the next pie.

#include <secondfinger.h>

#include <QTest>

class PieWindow : public QWindow
{
public:
    int touches = 0, clicks = 0;

protected:
    void touchEvent(QTouchEvent *event) override
    {
        ++touches;
        event->ignore(); // Qt makes a mouse click of it
    }
    void mousePressEvent(QMouseEvent *) override
    {
        ++clicks;
    }
};

class SecondFingerTest : public QObject
{
    Q_OBJECT
    QPointingDevice *m_screen = QTest::createTouchDevice();

    void tap(QWindow &w, int id = 0)
    {
        QTest::touchEvent(&w, m_screen).press(id, QPoint(50, 50));
        QTest::touchEvent(&w, m_screen).move(id, QPoint(60, 60));
        QTest::touchEvent(&w, m_screen).release(id, QPoint(60, 60));
    }

private Q_SLOTS:
    void endsTheStroke()
    {
        PieWindow pie;
        pie.resize(200, 200);
        pie.show();
        QVERIFY(QTest::qWaitForWindowExposed(&pie));
        bool going = true;
        int ended = 0;
        new SecondFinger(&pie, [&] {
            ended += going;
            return std::exchange(going, false);
        });
        tap(pie);
        QCOMPARE(ended, 1);
        QCOMPARE(pie.touches, 0);
        QCOMPARE(pie.clicks, 0);
        tap(pie);
        QCOMPARE(ended, 1);
        QCOMPARE(pie.touches, 3);
        QCOMPARE(pie.clicks, 1);
    }
    void leavesTheNextPieAlone()
    {
        bool going = true;
        const auto end = [&] {
            return std::exchange(going, false);
        };
        {
            PieWindow first;
            first.resize(200, 200);
            first.show();
            QVERIFY(QTest::qWaitForWindowExposed(&first));
            new SecondFinger(&first, end);
            QTest::touchEvent(&first, m_screen).press(0, QPoint(50, 50));
            QVERIFY(!going);
        } // closed with that finger still down
        PieWindow next;
        next.resize(200, 200);
        next.show();
        QVERIFY(QTest::qWaitForWindowExposed(&next));
        new SecondFinger(&next, end);
        tap(next, 1);
        QCOMPARE(next.touches, 3);
    }
};

QTEST_MAIN(SecondFingerTest)
#include "secondfinger_test.moc"
