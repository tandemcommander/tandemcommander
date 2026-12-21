// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 518: one path length rule (UTF-16 units, as Windows counts) and the pure rules of the
// Recycle Bin delete that never lets the shell destroy an item it cannot recycle.

#include "../common/salpathfits.h"
#include "../common/salshdelete.h"

#include <string>

// a path of 'units' UTF-16 units: "C:\" + 'letter' repeated (letter = one UTF-8 character)
static std::string Path518(int units, const char* letter)
{
    std::string s = "C:\\";
    while ((int)SalUtf16UnitsU8(s.c_str()) < units)
        s += letter;
    return s;
}

static void TestPathFits518()
{
    // units, not bytes
    CHECK(SalUtf16UnitsU8(NULL) == 0);
    CHECK(SalUtf16UnitsU8("") == 0);
    CHECK(SalUtf16UnitsU8("abc") == 3);
    CHECK(SalUtf16UnitsU8("\xD0\x96") == 1);                // Cyrillic Zhe: 2 bytes, 1 unit
    CHECK(SalUtf16UnitsU8("\xE4\xB8\xAD") == 1);            // a CJK letter: 3 bytes, 1 unit
    CHECK(SalUtf16UnitsU8("\xF0\x9F\x98\x80") == 2);        // an emoji: 4 bytes, a surrogate pair
    CHECK(SalUtf16UnitsU8("\xED\xA0\x80") == 1);            // WTF-8 lone surrogate: 1 unit
    CHECK(SalUtf16UnitsU8("\xD0") == 1);                    // a sequence cut by the end: 1
    CHECK(SalUtf16UnitsU8("\xF0\x9F" "a") == 3);            // a cut 4-byte sequence: its bytes 1 each
    CHECK(SalUtf16UnitsU8("\xFF" "a") == 2);                // a stray byte: 1

    // CLASSIC: 259 units fit, 260 do not - whatever the bytes
    std::string cyr259 = Path518(259, "\xD0\x96"); // 3 + 256 letters = 515 bytes
    CHECK(cyr259.size() > 259);
    CHECK(SalPathFitsU8(cyr259.c_str(), SAL_PATHFIT_CLASSIC));
    CHECK(!SalPathFitsU8(Path518(260, "\xD0\x96").c_str(), SAL_PATHFIT_CLASSIC));
    CHECK(SalPathFitsU8(Path518(259, "a").c_str(), SAL_PATHFIT_CLASSIC));
    CHECK(!SalPathFitsU8(Path518(260, "a").c_str(), SAL_PATHFIT_CLASSIC));
    // the item's case: a folder of 184 units / 324 bytes is a classic path
    std::string cyr184 = Path518(184, "\xD0\x96");
    CHECK(cyr184.size() > 300 && SalPathFitsU8(cyr184.c_str(), SAL_PATHFIT_CLASSIC));
    // an emoji counts 2: 257 + 2 = 259 fits, 258 + 2 = 260 does not
    CHECK(SalPathFitsU8((Path518(257, "a") + "\xF0\x9F\x98\x80").c_str(), SAL_PATHFIT_CLASSIC));
    CHECK(!SalPathFitsU8((Path518(258, "a") + "\xF0\x9F\x98\x80").c_str(), SAL_PATHFIT_CLASSIC));

    // EXTENDED: \\?\ = 4 units of 32,766
    CHECK(SalPathFitsU8(Path518(32762, "a").c_str(), SAL_PATHFIT_EXTENDED));
    CHECK(!SalPathFitsU8(Path518(32763, "a").c_str(), SAL_PATHFIT_EXTENDED));
    CHECK(SalPathFitsU8(Path518(32762, "\xD0\x96").c_str(), SAL_PATHFIT_EXTENDED)); // 65 KB of UTF-8
    // a UNC path: \\?\UNC\ replaces \\ = +6
    std::string unc = "\\\\s\\x\\";
    while ((int)SalUtf16UnitsU8(unc.c_str()) < 32760)
        unc += "a";
    CHECK(SalPathFitsU8(unc.c_str(), SAL_PATHFIT_EXTENDED));
    unc += "a";
    CHECK(!SalPathFitsU8(unc.c_str(), SAL_PATHFIT_EXTENDED));
    // already prefixed: nothing added
    std::string pre = "\\\\?\\C:\\";
    while ((int)SalUtf16UnitsU8(pre.c_str()) < 32766)
        pre += "a";
    CHECK(SalPathFitsU8(pre.c_str(), SAL_PATHFIT_EXTENDED));
    pre += "a";
    CHECK(!SalPathFitsU8(pre.c_str(), SAL_PATHFIT_EXTENDED));

    // SHELLITEM: the measured parse limit
    CHECK(SAL_SHELLITEM_MAX_UNITS == 32746);
    CHECK(SalPathFitsU8(Path518(32746, "a").c_str(), SAL_PATHFIT_SHELLITEM));
    CHECK(!SalPathFitsU8(Path518(32747, "a").c_str(), SAL_PATHFIT_SHELLITEM));
    CHECK(SalPathFitsU8(Path518(32746, "\xE4\xB8\xAD").c_str(), SAL_PATHFIT_SHELLITEM)); // 98 KB of UTF-8

    // NAME: 255 units
    std::string name(255, 'a');
    CHECK(SalPathFitsU8(name.c_str(), SAL_PATHFIT_NAME));
    CHECK(!SalPathFitsU8((name + "a").c_str(), SAL_PATHFIT_NAME));
    std::string cyrName;
    for (int i = 0; i < 255; i++)
        cyrName += "\xD0\x96";
    CHECK(SalPathFitsU8(cyrName.c_str(), SAL_PATHFIT_NAME)); // 510 bytes
    CHECK(!SalPathFitsU8((cyrName + "\xD0\x96").c_str(), SAL_PATHFIT_NAME));

    // NULL and an unknown target never fit
    CHECK(!SalPathFitsU8(NULL, SAL_PATHFIT_CLASSIC));
    CHECK(!SalPathFitsU8("C:\\a", 99));
}

static void TestShellDelete518()
{
    // cancel codes
    CHECK(SalShDelIsCancelCode(SALSHDEL_E_USER_CANCELLED));
    CHECK(SalShDelIsCancelCode(HRESULT_FROM_WIN32(ERROR_CANCELLED)));
    CHECK(!SalShDelIsCancelCode(SALSHDEL_VETO_HR));
    CHECK(!SalShDelIsCancelCode(S_OK));
    CHECK(SalShDelOperationCancelled(SALSHDEL_E_USER_CANCELLED));
    CHECK(SalShDelOperationCancelled(HRESULT_FROM_WIN32(ERROR_CANCELLED)));
    CHECK(!SalShDelOperationCancelled(SALSHDEL_VETO_HR)); // the program's veto is no cancel
    CHECK(!SalShDelOperationCancelled(S_OK));             // also when the user skipped an item
    CHECK(!SalShDelOperationCancelled(HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION)));

    // [short, folder with a deep item, short]: the sink stopped at item 1
    {
        int st[3] = {SALSHDEL_PENDING, SALSHDEL_PENDING, SALSHDEL_PENDING};
        HRESULT err[3] = {E_FAIL, E_FAIL, E_FAIL};
        CSalShDelSeen seen[3] = {{TRUE, FALSE, S_OK, FALSE}, {TRUE, TRUE, S_OK, TRUE}, {TRUE, FALSE, S_OK, TRUE}};
        CHECK(SalShDelAfterOperation(st, err, seen, 3, 1, FALSE)); // another operation follows
        CHECK(st[0] == SALSHDEL_DONE && st[1] == SALSHDEL_SETASIDE && st[2] == SALSHDEL_PENDING);
        CHECK(err[0] == S_OK && err[1] == S_OK && err[2] == S_OK);
        // the next operation: only item 2, it is recycled
        CSalShDelSeen seen2[3] = {{FALSE, FALSE, S_OK, FALSE}, {FALSE, FALSE, S_OK, TRUE}, {TRUE, FALSE, S_OK, FALSE}};
        CHECK(!SalShDelAfterOperation(st, err, seen2, 3, -1, FALSE));
        CHECK(st[0] == SALSHDEL_DONE && st[1] == SALSHDEL_SETASIDE && st[2] == SALSHDEL_DONE);
    }
    // the last item set aside: no further operation
    {
        int st[2] = {SALSHDEL_PENDING, SALSHDEL_PENDING};
        CSalShDelSeen seen[2] = {{TRUE, FALSE, S_OK, FALSE}, {TRUE, TRUE, S_OK, TRUE}};
        CHECK(!SalShDelAfterOperation(st, NULL, seen, 2, 1, FALSE));
        CHECK(st[0] == SALSHDEL_DONE && st[1] == SALSHDEL_SETASIDE);
    }
    // a locked file skipped: failed with the shell's reason; others done
    {
        int st[3] = {SALSHDEL_PENDING, SALSHDEL_PENDING, SALSHDEL_PENDING};
        HRESULT err[3];
        HRESULT inUse = HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION);
        CSalShDelSeen seen[3] = {{TRUE, FALSE, S_OK, FALSE}, {TRUE, FALSE, inUse, TRUE}, {TRUE, FALSE, S_OK, FALSE}};
        CHECK(!SalShDelAfterOperation(st, err, seen, 3, -1, FALSE));
        CHECK(st[0] == SALSHDEL_DONE && st[1] == SALSHDEL_FAILED && st[2] == SALSHDEL_DONE);
        CHECK(err[1] == inUse);
    }
    // the shell said done but the item is still there: failed without a known reason
    {
        int st[1] = {SALSHDEL_PENDING};
        HRESULT err[1];
        CSalShDelSeen seen[1] = {{TRUE, FALSE, S_OK, TRUE}};
        CHECK(!SalShDelAfterOperation(st, err, seen, 1, -1, FALSE));
        CHECK(st[0] == SALSHDEL_FAILED && err[0] == S_OK);
    }
    // the user cancelled at the locked file: it and the untouched rest are cancelled, an earlier
    // skipped failure stays failed
    {
        int st[4] = {SALSHDEL_PENDING, SALSHDEL_PENDING, SALSHDEL_PENDING, SALSHDEL_PENDING};
        HRESULT denied = HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
        CSalShDelSeen seen[4] = {{TRUE, FALSE, S_OK, FALSE}, {TRUE, FALSE, denied, TRUE},
                                 {TRUE, FALSE, S_OK, TRUE}, {TRUE, FALSE, S_OK, TRUE}};
        CHECK(!SalShDelAfterOperation(st, NULL, seen, 4, -1, TRUE));
        CHECK(st[0] == SALSHDEL_DONE && st[1] == SALSHDEL_FAILED && st[2] == SALSHDEL_CANCELLED &&
              st[3] == SALSHDEL_CANCELLED);
    }
    // items not in the operation keep their state
    {
        int st[2] = {SALSHDEL_TOOLONG, SALSHDEL_PENDING};
        CSalShDelSeen seen[2] = {{FALSE, FALSE, S_OK, TRUE}, {TRUE, FALSE, S_OK, FALSE}};
        CHECK(!SalShDelAfterOperation(st, NULL, seen, 2, -1, FALSE));
        CHECK(st[0] == SALSHDEL_TOOLONG && st[1] == SALSHDEL_DONE);
    }
    // a vetoed item that is gone anyway (removed by someone else) is done, not set aside
    {
        int st[1] = {SALSHDEL_PENDING};
        CSalShDelSeen seen[1] = {{TRUE, TRUE, S_OK, FALSE}};
        CHECK(!SalShDelAfterOperation(st, NULL, seen, 1, 0, FALSE));
        CHECK(st[0] == SALSHDEL_DONE);
    }

    // what is reported
    CHECK(SalShDelIsReported(SALSHDEL_TOOLONG));
    CHECK(SalShDelIsReported(SALSHDEL_FAILED));
    CHECK(!SalShDelIsReported(SALSHDEL_DONE));
    CHECK(!SalShDelIsReported(SALSHDEL_DECLINED));
    CHECK(!SalShDelIsReported(SALSHDEL_CANCELLED));
    CHECK(!SalShDelIsReported(SALSHDEL_SETASIDE));
    CHECK(!SalShDelIsReported(SALSHDEL_PENDING));

    // how many names are listed
    CHECK(SalShDelListedCount(0) == 0);
    CHECK(SalShDelListedCount(1) == 1);
    CHECK(SalShDelListedCount(20) == 20);
    CHECK(SalShDelListedCount(21) == 20);
    CHECK(SalShDelListedCount(5000) == 20);
    CHECK(SalShDelListedCount(-1) == 0);
}
