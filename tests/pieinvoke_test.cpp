// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The host's calls into ContextPie (src/host/pieinvoke.h) against the real
// QML component, offscreen: openMenu, openRing and openList resolve through
// QMetaObject, the pie takes the document, and the zoom key arrives. A
// signature that drifts from ContextPie.qml (as in #20) fails here instead
// of leaving the host with no pie. Arguments: the QML import paths.

#include "check.h"

#include <pieinvoke.h>

#include <QGuiApplication>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTest>

using ticktock::contextpies::openContextPie;

namespace
{
const QString menu = QStringLiteral(
    R"({"format":"org.ticktock.menu","version":2,"menu":{"id":"file:/tmp/a.txt","label":"a.txt","items":[)"
    R"({"id":"a","label":"A","action":{"type":"t.a"}},{"id":"b","label":"B","action":{"type":"t.b"}}]}})");

QObject *controllerOf(QObject *pie)
{
    return pie->property("controller").value<QObject *>();
}
bool hollow(QObject *pie)
{
    const QVariantList levels = controllerOf(pie)->property("levels").toList();
    return !levels.isEmpty() && levels.first().toMap().value(QStringLiteral("hollow")).toBool();
}
void dismiss(QObject *pie)
{
    QMetaObject::invokeMethod(pie, "dismiss");
    CHECK(QTest::qWaitFor([pie] { return !pie->property("open").toBool(); }, 3000));
}
} // namespace

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    QQmlEngine engine;
    for (int i = 1; i < argc; ++i) {
        engine.addImportPath(QString::fromLocal8Bit(argv[i]));
    }
    QQuickWindow window;
    window.resize(800, 600);
    QQmlComponent component(&engine);
    component.setData("import QtQuick\nimport org.ticktock.contextpies\nContextPie { width: 800; height: 600 }", QUrl());
    QObject *obj = component.create();
    if (!obj) {
        std::fprintf(stderr, "ContextPie did not load: %s\n", qPrintable(component.errorString()));
        return 1;
    }
    auto *pie = qobject_cast<QQuickItem *>(obj);
    CHECK(pie);
    pie->setParentItem(window.contentItem());
    window.show();
    controllerOf(pie)->setProperty("zoomKey", QStringLiteral("mine"));

    // openMenu with a zoom key: the host's file, folder, context and window pies.
    auto r = openContextPie(pie, menu, 400, 300, QStringLiteral("file"));
    CHECK(r.called);
    CHECK(r.opened);
    CHECK(pie->property("open").toBool());
    CHECK(controllerOf(pie)->property("activeZoomKey").toString() == QStringLiteral("file"));
    CHECK(!hollow(pie));
    dismiss(pie);

    // No key: the controller's own zoomKey applies, not "undefined" or "".
    r = openContextPie(pie, menu, 400, 300, QString());
    CHECK(r.called);
    CHECK(r.opened);
    CHECK(controllerOf(pie)->property("activeZoomKey").toString() == QStringLiteral("mine"));
    dismiss(pie);

    // openRing: a hollow ring around a file's icon, with the key.
    r = openContextPie(pie, menu, 0, 0, QStringLiteral("image"), QRect(300, 200, 96, 96));
    CHECK(r.called);
    CHECK(r.opened);
    CHECK(hollow(pie));
    CHECK(controllerOf(pie)->property("activeZoomKey").toString() == QStringLiteral("image"));
    dismiss(pie);

    // An icon against the top edge (decision 36, tick-tock-pie-engine#27):
    // the ring shifts down until it fits on screen, still level with the
    // icon left to right, no longer centred on it.
    r = openContextPie(pie, menu, 0, 0, QStringLiteral("file"), QRect(300, 0, 96, 96));
    CHECK(r.opened && hollow(pie));
    {
        const QVariantMap ring = controllerOf(pie)->property("levels").toList().value(0).toMap();
        const double y = ring.value(QStringLiteral("y")).toDouble();
        const double radius = ring.value(QStringLiteral("radius")).toDouble();
        CHECK(radius > 48);
        CHECK(y - radius >= -0.5); // its top on screen
        CHECK(y > 48.5); // below the icon's centre
        CHECK(qAbs(ring.value(QStringLiteral("x")).toDouble() - 348) < 0.5);
    }
    dismiss(pie);

    // openList: the themed classic list (rule 2.41). With a pie engine that
    // has no List form yet, ContextPie opens the pie instead.
    r = ticktock::contextpies::openContextList(pie, menu, 400, 300, QStringLiteral("context"), true);
    CHECK(r.called);
    CHECK(r.opened);
    CHECK(controllerOf(pie)->property("activeZoomKey").toString() == QStringLiteral("context"));
    const QVariant listForm = controllerOf(pie)->property("listForm");
    if (listForm.isValid()) {
        CHECK(listForm.toBool());
    } else {
        std::puts("pieinvoke: the pie engine has no List form; openList opened the pie");
    }
    dismiss(pie);

    // The failure this guards against (#20): a QString where ContextPie takes
    // an untyped (QVariant) zoomKey resolves to nothing.
    bool ok = false;
    CHECK(!QMetaObject::invokeMethod(pie, "openMenu", Q_RETURN_ARG(bool, ok), Q_ARG(QString, menu), Q_ARG(qreal, 400), Q_ARG(qreal, 300),
                                     Q_ARG(QString, QStringLiteral("file"))));

    delete obj;
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::puts("pieinvoke: ok");
    return 0;
}
