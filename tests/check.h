// SPDX-FileCopyrightText: Tick-Tock contributors
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A minimal check macro for the core tests (C++ standard library only).

#pragma once

#include <cstdio>
#include <string>

inline int failures = 0;

#define CHECK(cond)                                                                                                                                            \
    do {                                                                                                                                                       \
        if (!(cond)) {                                                                                                                                         \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond);                                                                    \
            ++failures;                                                                                                                                        \
        }                                                                                                                                                      \
    } while (false)

#ifdef TICKTOCK_WITH_PIEENGINE
#include <menuformat.h>

/// The engine reads the document without errors or warnings.
inline bool engineAccepts(const std::string &doc)
{
    const auto read = ticktock::pieengine::readMenu(doc);
    for (const auto &e : read.errors) {
        std::fprintf(stderr, "engine refused: %s\n", e.c_str());
    }
    for (const auto &w : read.warnings) {
        std::fprintf(stderr, "engine warned: %s\n", w.c_str());
    }
    return read.menu.has_value() && read.warnings.empty() && ticktock::pieengine::validate(*read.menu).empty();
}
#else
inline bool engineAccepts(const std::string &)
{
    return true;
}
#endif
