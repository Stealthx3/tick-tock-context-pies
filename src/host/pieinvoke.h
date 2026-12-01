// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// How the host calls ContextPie (src/renderer/ContextPie.qml) from C++:
// openMenu, or openRing for a hollow ring. One place for the argument types,
// which must match the QML signatures exactly or invokeMethod finds no method
// and no pie opens (#20, fixed in #21). Untyped QML parameters are QVariants
// here; typed ones (`json: string`, `x: real`) are QString and qreal. The
// test tests/pieinvoke_test.cpp calls these against the real ContextPie.

#pragma once

#include <QMetaObject>
#include <QObject>
#include <QRect>
#include <QString>
#include <QVariant>

#include <optional>

namespace ticktock::contextpies
{

/// What a call to ContextPie gave back.
struct PieOpenResult {
    bool called = false; ///< invokeMethod found the method (the signatures match).
    bool opened = false; ///< The pie took the document (its return value).
};

/// Opens `document` on `pie` (a ContextPie) at (x, y), or as a hollow ring
/// around `ring` when given, at the remembered zoom of `zoomKey`.
inline PieOpenResult openContextPie(QObject *pie, const QString &document, qreal x, qreal y, const QString &zoomKey,
                                    std::optional<QRect> ring = std::nullopt)
{
    PieOpenResult r;
    if (!pie) {
        return r;
    }
    if (ring) {
        // openRing(json: string, x, y, width, height, zoomKey)
        r.called = QMetaObject::invokeMethod(pie, "openRing", Q_RETURN_ARG(bool, r.opened), Q_ARG(QString, document), Q_ARG(QVariant, ring->x()),
                                             Q_ARG(QVariant, ring->y()), Q_ARG(QVariant, ring->width()), Q_ARG(QVariant, ring->height()),
                                             Q_ARG(QVariant, QVariant(zoomKey)));
    } else {
        // openMenu(json: string, x: real, y: real, zoomKey)
        r.called = QMetaObject::invokeMethod(pie, "openMenu", Q_RETURN_ARG(bool, r.opened), Q_ARG(QString, document), Q_ARG(qreal, x), Q_ARG(qreal, y),
                                             Q_ARG(QVariant, QVariant(zoomKey)));
    }
    return r;
}

} // namespace ticktock::contextpies
