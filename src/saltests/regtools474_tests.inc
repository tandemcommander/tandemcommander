// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// regtools474_tests.inc - feature 474 (the Registry Editor honours DisableRegistryTools):
// saltests of src/common/salregtoolspolicy.h (contract specs/474-regedt-registry-policy/
// contracts/regtools-policy.md). Included by saltests.cpp.

#include "salregtoolspolicy.h"

// negative control: the behaviour before 474 - the policy was never consulted
static bool RegToolsPolicyIgnored474(bool, DWORD, bool, DWORD)
{
    return false;
}

static void TestRegToolsPolicy474()
{
    // value forms
    const BYTE one[4] = {1, 0, 0, 0};
    const BYTE two[4] = {2, 0, 0, 0};
    const BYTE zero[4] = {0, 0, 0, 0};
    const BYTE all[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    const BYTE high[4] = {0, 0, 0, 1}; // little-endian: 0x01000000
    const BYTE eight[8] = {1, 0, 0, 0, 0, 0, 0, 0};
    DWORD v = 77;
    CHECK(SalRegToolsPolicyValue(REG_DWORD, one, 4, &v) && v == 1);
    CHECK(SalRegToolsPolicyValue(REG_DWORD, two, 4, &v) && v == 2);
    CHECK(SalRegToolsPolicyValue(REG_DWORD, zero, 4, &v) && v == 0);
    CHECK(SalRegToolsPolicyValue(REG_DWORD, all, 4, &v) && v == 0xFFFFFFFF);
    CHECK(SalRegToolsPolicyValue(REG_DWORD, high, 4, &v) && v == 0x01000000);
    CHECK(SalRegToolsPolicyValue(REG_BINARY, one, 4, &v) && v == 1);
    // ignored forms: the value counts as absent (and 'value' is 0)
    v = 77;
    CHECK(!SalRegToolsPolicyValue(REG_SZ, (const BYTE*)"1\0\0", 4, &v) && v == 0);
    v = 77;
    CHECK(!SalRegToolsPolicyValue(REG_QWORD, eight, 8, &v) && v == 0);
    CHECK(!SalRegToolsPolicyValue(REG_BINARY, eight, 8, &v));
    CHECK(!SalRegToolsPolicyValue(REG_BINARY, one, 2, &v));
    CHECK(!SalRegToolsPolicyValue(REG_DWORD, one, 2, &v));
    CHECK(!SalRegToolsPolicyValue(REG_DWORD, one, 0, &v));
    CHECK(!SalRegToolsPolicyValue(REG_DWORD_BIG_ENDIAN, one, 4, &v));
    CHECK(!SalRegToolsPolicyValue(REG_DWORD, NULL, 4, &v) && v == 0);
    CHECK(!SalRegToolsPolicyValue(REG_DWORD, one, 4, NULL));

    // the two hives
    CHECK(!SalRegToolsPolicyBlocks(false, 0, false, 0)); // no policy: allowed (as before)
    CHECK(!SalRegToolsPolicyBlocks(true, 0, false, 0));
    CHECK(!SalRegToolsPolicyBlocks(false, 0, true, 0));
    CHECK(!SalRegToolsPolicyBlocks(true, 0, true, 0));
    CHECK(SalRegToolsPolicyBlocks(true, 1, false, 0));
    CHECK(SalRegToolsPolicyBlocks(true, 2, false, 0));
    CHECK(SalRegToolsPolicyBlocks(true, 0xFFFFFFFF, false, 0));
    CHECK(SalRegToolsPolicyBlocks(false, 0, true, 1));
    CHECK(SalRegToolsPolicyBlocks(true, 0, true, 1)); // the user's 0 does not lift the machine's block
    CHECK(SalRegToolsPolicyBlocks(true, 1, true, 0)); // nor the machine's 0 the user's
    CHECK(!SalRegToolsPolicyBlocks(false, 1, false, 2)); // absent values are not read

    // one action, one message: the retry right after a box is silent, nothing else is
    CHECK(!SalRegToolsRetryOfTold(0, 0));
    CHECK(!SalRegToolsRetryOfTold(0, 1000)); // never told
    CHECK(SalRegToolsRetryOfTold(5000, 5000));
    CHECK(SalRegToolsRetryOfTold(5000, 5000 + SAL_REGTOOLS_RETRY_MS));
    CHECK(!SalRegToolsRetryOfTold(5000, 5001 + SAL_REGTOOLS_RETRY_MS)); // a later action is told again
    CHECK(!SalRegToolsRetryOfTold(5000, 4999));                         // a tick before (never wraps)
    CHECK(SalRegToolsRetryOfTold(0xFFFFFFFFull + 10, 0xFFFFFFFFull + 20)); // 64-bit ticks past 49.7 days

    // negative control: the rule before 474 fails the blocking rows
    int controlMisses = 0;
    const struct
    {
        bool uh;
        DWORD u;
        bool mh;
        DWORD m;
    } blocking[] = {{true, 1, false, 0}, {true, 2, false, 0}, {false, 0, true, 1}, {true, 0, true, 1}};
    for (const auto& r : blocking)
        if (SalRegToolsPolicyBlocks(r.uh, r.u, r.mh, r.m) != RegToolsPolicyIgnored474(r.uh, r.u, r.mh, r.m))
            controlMisses++;
    CHECK(controlMisses == 4);
}
