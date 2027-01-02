// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 579: src/common/salkeepawake.h - no automatic sleep while an operation works. Included by saltests.cpp.

#include "salkeepawake.h"

static void TestKeepAwake579()
{
    for (int bits = 0; bits < 16; bits++)
    {
        const bool worker = (bits & 1) != 0, suspended = (bits & 2) != 0, asks = (bits & 4) != 0, cancelled = (bits & 8) != 0;
        CHECK(SalOperationKeepsAwake(worker, suspended, asks, cancelled) == (bits == 1));
    }

    CSalKeepAwake one, two;
    one.Off(); // nothing to take back
    CHECK(!one.IsOn());
    CHECK(one.On(L"saltests") && one.IsOn() && !two.IsOn());
    CHECK(two.On(L"saltests") && one.On(L"saltests")); // a second time: nothing is asked
    one.Off();
    CHECK(!one.IsOn() && two.IsOn());
    CHECK(one.On(L"saltests") && one.IsOn());
}
