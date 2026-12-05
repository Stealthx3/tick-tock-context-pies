// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A stored [Layouts] <id>@fan reorders a category pie when it opens as a fan.

#include "check.h"

#include <formlayouts.h>
#include <menuformat.h>
#include <textpie.h>

#include <QFile>
#include <QTemporaryDir>

using namespace ticktock;

int main()
{
    QTemporaryDir dir; // never the real ticktockrc or descriptors
    qputenv("XDG_CONFIG_HOME", dir.path().toUtf8());
    qputenv("XDG_CONFIG_DIRS", dir.path().toUtf8());
    qputenv("XDG_DATA_HOME", dir.path().toUtf8());
    qputenv("XDG_DATA_DIRS", dir.path().toUtf8());

    contextpies::TextTarget target;
    target.title = "Notes";
    const QString document = QString::fromStdString(contextpies::textPieDocument(target));

    // Nothing stored: no per-form order.
    const auto plain = pieengine::readMenu(contextpies::withFormLayouts(document, "text").toStdString());
    CHECK(plain.menu && !pieengine::slotOrder(plain.menu->root, false));
    CHECK(contextpies::withFormLayouts(document, "text") == document);

    QFile config(dir.filePath(QStringLiteral("ticktockrc")));
    CHECK(config.open(QIODevice::WriteOnly));
    config.write("[Layouts]\ntext@fan=item:copy,item:paste\n");
    config.close();

    const auto arranged = pieengine::readMenu(contextpies::withFormLayouts(document, "text").toStdString());
    CHECK(arranged.menu);
    if (arranged.menu) {
        const pieengine::MenuItem &root = arranged.menu->root;
        const auto slots = pieengine::slotOrder(root, false);
        CHECK(slots && slots->size() == 2);
        if (slots && slots->size() == 2) {
            CHECK((*slots)[0] && root.items[*(*slots)[0]].id == "copy");
            CHECK((*slots)[1] && root.items[*(*slots)[1]].id == "paste");
        }
        CHECK(root.items.size() == 8 && root.items[0].id == "look-up"); // the full pie keeps its order
    }

    return failures ? 1 : 0;
}
