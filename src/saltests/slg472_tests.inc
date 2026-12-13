// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// slg472_tests.inc - feature 472 (first start without a matching language module): saltests of
// src/common/salslgpick.h (contract specs/472-first-start-language/contracts/start-language-choice.md).
// Included by saltests.cpp.

#include "salslgpick.h"

static void TestSlg472()
{
    // the shipped modules in folder order: czech, dutch, english, french, german, hungarian,
    // romanian, slovak, spanish
    const WORD ids[] = {0x0405, 0x0413, 0x0409, 0x040C, 0x0407, 0x040E, 0x0418, 0x041B, 0x0C0A};
    const int n = (int)(sizeof(ids) / sizeof(ids[0]));
    const int en = 2;

    // exact matches win, in both modes
    CHECK(SalSlgPickIndex(ids, n, en, 0x0405, TRUE) == 0);
    CHECK(SalSlgPickIndex(ids, n, en, 0x0405, FALSE) == 0);
    CHECK(SalSlgPickIndex(ids, n, en, 0x0C0A, FALSE) == 8);
    // the same primary language: German (Austria) -> german, Spanish (Mexico) -> spanish,
    // English (United Kingdom) -> english, French (Canada) -> french
    CHECK(SalSlgPickIndex(ids, n, en, 0x0C07, TRUE) == 4);
    CHECK(SalSlgPickIndex(ids, n, en, 0x080A, FALSE) == 8);
    CHECK(SalSlgPickIndex(ids, n, en, 0x0809, FALSE) == 2);
    CHECK(SalSlgPickIndex(ids, n, en, 0x0C0C, FALSE) == 3);
    // an exact match later in the list beats an earlier primary match
    const WORD esFirst[] = {0x0C0A, 0x080A};
    CHECK(SalSlgPickIndex(esFirst, 2, -1, 0x080A, FALSE) == 1);
    // no module of the language (Polish, Portuguese - Brazil, Japanese, Ukrainian): exact-only
    // refuses (-1, the old start-up then opened the selector), the start-up takes English
    CHECK(SalSlgPickIndex(ids, n, en, 0x0415, TRUE) == -1);
    CHECK(SalSlgPickIndex(ids, n, en, 0x0415, FALSE) == en);
    CHECK(SalSlgPickIndex(ids, n, en, 0x0416, FALSE) == en);
    CHECK(SalSlgPickIndex(ids, n, en, 0x0411, FALSE) == en);
    CHECK(SalSlgPickIndex(ids, n, en, 0x0422, FALSE) == en);
    // without English: the first module; an English index out of range counts as none
    CHECK(SalSlgPickIndex(ids, n, -1, 0x0415, FALSE) == 0);
    CHECK(SalSlgPickIndex(ids, n, n, 0x0415, FALSE) == 0);
    CHECK(SalSlgPickIndex(ids + 3, 2, -1, 0x0415, FALSE) == 0); // french, german
    // one module only: always it
    CHECK(SalSlgPickIndex(ids + 2, 1, 0, 0x0415, FALSE) == 0);
    // nothing installed
    CHECK(SalSlgPickIndex(ids, 0, -1, 0x0409, FALSE) == -1);
    CHECK(SalSlgPickIndex(NULL, 3, 0, 0x0409, FALSE) == -1);

    // the probe seam's value
    WORD v = 0x1234;
    CHECK(SalSlgParseProbeLangId("0415", &v) && v == 0x0415);
    CHECK(SalSlgParseProbeLangId("c07", &v) && v == 0x0C07);
    CHECK(SalSlgParseProbeLangId("0C07", &v) && v == 0x0C07);
    CHECK(SalSlgParseProbeLangId("9", &v) && v == 0x0009);
    CHECK(SalSlgParseProbeLangId("FFFF", &v) && v == 0xFFFF);
    v = 0x1234;
    CHECK(!SalSlgParseProbeLangId("", &v) && v == 0x1234);
    CHECK(!SalSlgParseProbeLangId("0", &v) && v == 0x1234);
    CHECK(!SalSlgParseProbeLangId("0000", &v) && v == 0x1234);
    CHECK(!SalSlgParseProbeLangId("10415", &v) && v == 0x1234); // 5 digits
    CHECK(!SalSlgParseProbeLangId("0x415", &v) && v == 0x1234);
    CHECK(!SalSlgParseProbeLangId("041G", &v) && v == 0x1234);
    CHECK(!SalSlgParseProbeLangId(" 415", &v) && v == 0x1234);
    CHECK(!SalSlgParseProbeLangId("-415", &v) && v == 0x1234);
    CHECK(!SalSlgParseProbeLangId(NULL, &v) && v == 0x1234);
    CHECK(!SalSlgParseProbeLangId("0415", NULL));
}
