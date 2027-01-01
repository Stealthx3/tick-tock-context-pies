// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Runs the QML tests in tests/qml (ContextPie). `testEnvironment.handheld`:
// run with a PC handheld's rows of the input matrix (TICKTOCK_HANDHELD=1).

#include <QQmlContext>
#include <QQmlEngine>
#include <QVariantMap>
#include <QtQuickTest>

class Setup : public QObject
{
    Q_OBJECT

public Q_SLOTS:
    void qmlEngineAvailable(QQmlEngine *engine)
    {
        engine->rootContext()->setContextProperty(QStringLiteral("testEnvironment"),
                                                  QVariantMap{{QStringLiteral("handheld"), qgetenv("TICKTOCK_HANDHELD") == "1"}});
    }
};

QUICK_TEST_MAIN_WITH_SETUP(contextpie, Setup)

#include "contextpie_qmltest.moc"
