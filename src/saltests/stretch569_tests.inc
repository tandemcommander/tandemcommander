// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// stretch569_tests.inc - feature 569 (the Configuration window follows its width): saltests of
// src/common/salstretch.h. Included by saltests.cpp.

#include "../common/salstretch.h"

static void TestStretchRules569()
{
    CHECK(SalStretchEdge(100, 0, 333) == 100); // a fixed edge stays
    CHECK(SalStretchEdge(100, 1, 333) == 266); // half of the width
    CHECK(SalStretchEdge(100, 2, 333) == 433); // the whole width
    CHECK(SalStretchEdge(100, 2, 0) == 100 && SalStretchEdge(100, 1, 0) == 100); // the design width
    CHECK(SalStretchEdge(100, 2, -5) == 100 && SalStretchEdge(100, 1, -5) == 100); // never narrower than the design
    bool gap = true; // two lists that share the width keep their distance
    for (int delta = 0; delta < 1000; delta++)
        gap &= SalStretchEdge(182, 1, delta) - SalStretchEdge(178, 1, delta) == 4;
    CHECK(gap); // the gap between two halves
}
