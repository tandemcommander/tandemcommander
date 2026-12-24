// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// plural549_tests.inc - feature 549: saltests of src/common/salplural.h
// (contract specs/549-chinese-russian-ukrainian-on/contracts/plural-rule.md). Included by saltests.cpp.

#include "salplural.h"

static void TestPlural549()
{
    // number, the number compared with the limits in Russian and Ukrainian
    const unsigned __int64 t[][2] = {{0, 0}, {1, 1}, {2, 2}, {4, 4}, {5, 5}, {10, 10}, {11, 11}, {14, 14}, {20, 20}, {21, 1}, {22, 2}, {24, 4}, {25, 5}, {29, 9}, {30, 5}, {31, 1}, {100, 5}, {101, 1}, {104, 4}, {105, 5}, {110, 5}, {111, 5}, {112, 5}, {114, 5}, {115, 5}, {120, 5}, {121, 1}, {1000, 5}, {1001, 1}, {1011, 5}, {18446744073709551615ui64, 5}, {18446744073709551611ui64, 5}, {18446744073709551601ui64, 1}};
    for (int i = 0; i < _countof(t); i++)
    {
        CHECK(SalPluralValue(t[i][0], TRUE) == t[i][1]);
        CHECK(SalPluralValue(t[i][0], FALSE) == t[i][0]);
    }
    const char* ru = "{!}%d {\xD1\x84|1|\xD1\x8F}"; // UTF-8
    CHECK(SalPluralByLastDigits(0x0419, ru) && SalPluralByLastDigits(0x0422, ru)); // Russian, Ukrainian
    CHECK(SalPluralByLastDigits(0x0819, ru));                                      // Russian (Moldova)
    CHECK(!SalPluralByLastDigits(0x0405, ru) && !SalPluralByLastDigits(0x0409, ru) && !SalPluralByLastDigits(0, ru));
    CHECK(!SalPluralByLastDigits(0x0415, ru) && !SalPluralByLastDigits(0x0804, ru)); // Polish, Chinese
    CHECK(!SalPluralByLastDigits(0x0419, "{!}%d file{s|0||1|s}")); // English text of a plug-in without the language
    CHECK(!SalPluralByLastDigits(0x0419, "") && !SalPluralByLastDigits(0x0419, NULL));
}
