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

// one item's view of an operation: in it, saw Pre, vetoed, cancel point, first error, still exists
static CSalShDelSeen Seen518(BOOL in, BOOL pre, BOOL veto, BOOL cancelAt, HRESULT err, BOOL exists)
{
    CSalShDelSeen s;
    s.InOperation = in;
    s.SawPre = pre;
    s.Vetoed = veto;
    s.CancelPoint = cancelAt;
    s.FirstError = err;
    s.StillExists = exists;
    return s;
}

static void TestShellDelete518()
{
    // cancel codes; "aborted" alone stops the run but is no cancel
    CHECK(SalShDelIsCancelCode(SALSHDEL_E_USER_CANCELLED));
    CHECK(SalShDelIsCancelCode(HRESULT_FROM_WIN32(ERROR_CANCELLED)));
    CHECK(!SalShDelIsCancelCode(SALSHDEL_VETO_HR));
    CHECK(!SalShDelIsCancelCode(S_OK));
    CHECK(SalShDelOperationCancelled(SALSHDEL_E_USER_CANCELLED, FALSE));
    CHECK(SalShDelOperationCancelled(HRESULT_FROM_WIN32(ERROR_CANCELLED), FALSE));
    CHECK(!SalShDelOperationCancelled(SALSHDEL_VETO_HR, FALSE)); // the program's veto is no cancel
    CHECK(!SalShDelOperationCancelled(S_OK, FALSE));             // also when the user skipped an item
    CHECK(SalShDelOperationCancelled(S_OK, TRUE)); // success after a Cancel at an item (a skip before it)
    CHECK(SalShDelOperationStopped(S_OK, TRUE, FALSE, FALSE)); // success after an abort: nothing more is deleted
    CHECK(!SalShDelOperationStopped(S_OK, FALSE, FALSE, FALSE));
    CHECK(!SalShDelOperationStopped(SALSHDEL_VETO_HR, TRUE, TRUE, FALSE));          // the program's own veto
    CHECK(!SalShDelOperationStopped(SALSHDEL_E_USER_CANCELLED, TRUE, FALSE, FALSE)); // a cancel, not a stop
    CHECK(!SalShDelOperationStopped(S_OK, TRUE, FALSE, TRUE)); // the user skipped a file in use, the rest went on
    CHECK(!SalShDelOperationStopped(SALSHDEL_E_USER_CANCELLED, TRUE, FALSE, TRUE));

    // a volume that takes nothing into the Recycle Bin: only a refusal nothing else explains
    CHECK(SalShDelVolumeRefuses(TRUE, TRUE, TRUE, TRUE));
    CHECK(!SalShDelVolumeRefuses(FALSE, TRUE, TRUE, TRUE)); // something inside a folder was refused
    CHECK(!SalShDelVolumeRefuses(TRUE, FALSE, TRUE, TRUE)); // among other items: maybe because of them
    CHECK(!SalShDelVolumeRefuses(TRUE, TRUE, FALSE, TRUE)); // a long path: the length is the cause
    CHECK(!SalShDelVolumeRefuses(TRUE, TRUE, TRUE, FALSE)); // a large item: the bin's size may be the cause
    CHECK(SALSHDEL_SMALL_BYTES == 1048576);
    CHECK(SalShDelSizeRefused(TRUE, 2000000, 2000000));  // as large as the refused one
    CHECK(SalShDelSizeRefused(TRUE, 5000000, 2000000));
    CHECK(!SalShDelSizeRefused(TRUE, 1999999, 2000000)); // smaller: the shell decides
    CHECK(!SalShDelSizeRefused(FALSE, 5000000, 2000000)); // a folder: never by size
    CHECK(SalShDelDepthLimit(300, 259) == 300);
    CHECK(SalShDelDepthLimit(260, 259) == 260);
    CHECK(SalShDelDepthLimit(259, 259) == 0); // nothing longer than classic: not the length - not learnt
    CHECK(SalShDelDepthLimit(120, 259) == 0);
    CHECK(SalShDelDepthRefused(300, 300));
    CHECK(SalShDelDepthRefused(450, 300));
    CHECK(!SalShDelDepthRefused(299, 300));
    CHECK(!SalShDelDepthRefused(5000, 0)); // no limit learnt

    // the depth the Recycle Bin limits (review 8 of 518): separators out of process, UTF-16 units in it
    CHECK(SALSHDEL_OOP_MAX_SEPARATORS == 30);
    CHECK(SalShDelPathSeparators("C:\\a") == 1);
    CHECK(SalShDelPathSeparators("C:\\a\\b\\c.txt") == 3);
    CHECK(SalShDelPathSeparators("\\\\srv\\share\\x") == 4);
    CHECK(SalShDelPathSeparators("C:") == 0);
    {
        std::string deep = "C:";
        for (int k = 0; k < 30; k++)
            deep += "\\" + std::string(9, 'd'); // 30 separators, 302 units: recycled out of process (measured)
        CHECK(SalShDelPathDepth(deep.c_str(), TRUE) == 30);
        CHECK(SalShDelPathDepth(deep.c_str(), FALSE) == 302);
        CHECK(SalShDelPathDepth(deep.c_str(), TRUE) <= SalShDelDepthKnownMax(TRUE));
        CHECK(SalShDelPathDepth(deep.c_str(), FALSE) > SalShDelDepthKnownMax(FALSE)); // in process: too long
        std::string deeper = deep + "\\x";                                            // 31 separators: refused
        CHECK(SalShDelPathDepth(deeper.c_str(), TRUE) > SalShDelDepthKnownMax(TRUE));
        std::string wide = "C:\\" + std::string(250, 'w') + "\\" + std::string(250, 'w'); // 2 separators, 505 units
        CHECK(SalShDelPathDepth(wide.c_str(), TRUE) <= SalShDelDepthKnownMax(TRUE));
        std::string cyr = "C:\\";
        for (int k = 0; k < 10; k++)
            cyr += "\xD0\x96"; // a letter of 2 bytes is 1 unit
        CHECK(SalShDelPathDepth(cyr.c_str(), FALSE) == 13);
    }
    CHECK(SalShDelDepthKnownMax(FALSE) == SAL_CLASSIC_PATH_MAX_UNITS);
    CHECK(SalShDelChildDepth(30, 9, TRUE) == 31);
    CHECK(SalShDelChildDepth(290, 9, FALSE) == 300);
    CHECK(SalShDelDepthLimit(31, SalShDelDepthKnownMax(TRUE)) == 31);
    CHECK(SalShDelDepthLimit(30, SalShDelDepthKnownMax(TRUE)) == 0); // within 30 separators: not the depth

    // a failure's text: Win32 by its number, the shell's copy-engine codes by their Win32 error
    CHECK(SalShDelErrorCode(HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED)) == ERROR_ACCESS_DENIED);
    CHECK(SalShDelErrorCode((HRESULT)0x80270027L) == ERROR_SHARING_VIOLATION); // a file in use
    CHECK(SalShDelErrorCode((HRESULT)0x80270021L) == ERROR_ACCESS_DENIED);
    CHECK(SalShDelErrorCode((HRESULT)0x80270038L) == ERROR_FILENAME_EXCED_RANGE);
    CHECK(SalShDelErrorCode((HRESULT)0x80270033L) == ERROR_DISK_FULL);
    CHECK(SalShDelErrorCode(E_FAIL) == (DWORD)E_FAIL);                  // another HRESULT as it is
    CHECK(SalShDelErrorCode(E_OUTOFMEMORY) == ERROR_OUTOFMEMORY);       // 0x8007000E is a Win32 one
    CHECK(SalShDelErrorCode((HRESULT)0x80270099L) == 0x80270099);    // an unknown copy-engine code too

    // after a run that stopped: an item set aside only among others is "not deleted", never asked about
    CHECK(SalShDelFinalState(SALSHDEL_SETASIDE, TRUE, TRUE) == SALSHDEL_FAILED);
    CHECK(SalShDelFinalState(SALSHDEL_SETASIDE, FALSE, TRUE) == SALSHDEL_SETASIDE); // refused alone: asked
    CHECK(SalShDelFinalState(SALSHDEL_SETASIDE, TRUE, FALSE) == SALSHDEL_SETASIDE); // not stopped (cancel, end)
    CHECK(SalShDelFinalState(SALSHDEL_DONE, TRUE, TRUE) == SALSHDEL_DONE);
    CHECK(SalShDelFinalState(SALSHDEL_TOOLONG, TRUE, TRUE) == SALSHDEL_TOOLONG);

    // [short, folder with a deep item, short]: the sink stopped at item 1
    {
        int st[3] = {SALSHDEL_PENDING, SALSHDEL_PENDING, SALSHDEL_PENDING};
        HRESULT err[3] = {E_FAIL, E_FAIL, E_FAIL};
        CSalShDelSeen seen[3] = {Seen518(TRUE, TRUE, FALSE, FALSE, S_OK, FALSE), Seen518(TRUE, TRUE, TRUE, TRUE, S_OK, TRUE),
                                 Seen518(TRUE, FALSE, FALSE, FALSE, S_OK, TRUE)};
        CHECK(SalShDelAfterOperation(st, err, seen, 3, FALSE)); // another operation follows
        CHECK(st[0] == SALSHDEL_DONE && st[1] == SALSHDEL_SETASIDE && st[2] == SALSHDEL_PENDING);
        CHECK(err[0] == S_OK && err[1] == S_OK && err[2] == S_OK);
        CSalShDelSeen seen2[3] = {Seen518(FALSE, FALSE, FALSE, FALSE, S_OK, FALSE), Seen518(FALSE, FALSE, FALSE, FALSE, S_OK, TRUE),
                                  Seen518(TRUE, TRUE, FALSE, TRUE, S_OK, FALSE)};
        CHECK(!SalShDelAfterOperation(st, err, seen2, 3, FALSE));
        CHECK(st[0] == SALSHDEL_DONE && st[1] == SALSHDEL_SETASIDE && st[2] == SALSHDEL_DONE);
    }
    // the shell took the items out of order: an item BEFORE the vetoed one was never reached - it is
    // pending again, not "failed"
    {
        int st[3] = {SALSHDEL_PENDING, SALSHDEL_PENDING, SALSHDEL_PENDING};
        CSalShDelSeen seen[3] = {Seen518(TRUE, FALSE, FALSE, FALSE, S_OK, TRUE), Seen518(TRUE, TRUE, TRUE, TRUE, S_OK, TRUE),
                                 Seen518(TRUE, TRUE, FALSE, FALSE, S_OK, FALSE)};
        CHECK(SalShDelAfterOperation(st, NULL, seen, 3, FALSE));
        CHECK(st[0] == SALSHDEL_PENDING && st[1] == SALSHDEL_SETASIDE && st[2] == SALSHDEL_DONE);
    }
    // the last item set aside: no further operation
    {
        int st[2] = {SALSHDEL_PENDING, SALSHDEL_PENDING};
        CSalShDelSeen seen[2] = {Seen518(TRUE, TRUE, FALSE, FALSE, S_OK, FALSE), Seen518(TRUE, TRUE, TRUE, TRUE, S_OK, TRUE)};
        CHECK(!SalShDelAfterOperation(st, NULL, seen, 2, FALSE));
        CHECK(st[0] == SALSHDEL_DONE && st[1] == SALSHDEL_SETASIDE);
    }
    // a locked file skipped (no failing result reaches the sink): failed; others done
    {
        int st[3] = {SALSHDEL_PENDING, SALSHDEL_PENDING, SALSHDEL_PENDING};
        HRESULT err[3];
        CSalShDelSeen seen[3] = {Seen518(TRUE, TRUE, FALSE, FALSE, S_OK, FALSE), Seen518(TRUE, TRUE, FALSE, FALSE, S_OK, TRUE),
                                 Seen518(TRUE, TRUE, FALSE, TRUE, S_OK, FALSE)};
        CHECK(!SalShDelAfterOperation(st, err, seen, 3, FALSE));
        CHECK(st[0] == SALSHDEL_DONE && st[1] == SALSHDEL_FAILED && st[2] == SALSHDEL_DONE);
        CHECK(err[1] == S_OK);
    }
    // ... with the shell's reason
    {
        int st[1] = {SALSHDEL_PENDING};
        HRESULT err[1];
        HRESULT inUse = HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION);
        CSalShDelSeen seen[1] = {Seen518(TRUE, TRUE, FALSE, FALSE, inUse, TRUE)};
        CHECK(!SalShDelAfterOperation(st, err, seen, 1, FALSE));
        CHECK(st[0] == SALSHDEL_FAILED && err[0] == inUse);
    }
    // the user cancelled at the locked file: it and the untouched rest are cancelled; an earlier item
    // the shell had taken (skipped, still there, no failing result) and a failure stay failed
    {
        int st[5] = {SALSHDEL_PENDING, SALSHDEL_PENDING, SALSHDEL_PENDING, SALSHDEL_PENDING, SALSHDEL_PENDING};
        HRESULT denied = HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
        CSalShDelSeen seen[5] = {Seen518(TRUE, TRUE, FALSE, FALSE, S_OK, FALSE), Seen518(TRUE, TRUE, FALSE, FALSE, denied, TRUE),
                                 Seen518(TRUE, TRUE, FALSE, FALSE, S_OK, TRUE), Seen518(TRUE, TRUE, FALSE, TRUE, S_OK, TRUE),
                                 Seen518(TRUE, FALSE, FALSE, FALSE, S_OK, TRUE)};
        CHECK(!SalShDelAfterOperation(st, NULL, seen, 5, TRUE));
        CHECK(st[0] == SALSHDEL_DONE && st[1] == SALSHDEL_FAILED && st[2] == SALSHDEL_FAILED &&
              st[3] == SALSHDEL_CANCELLED && st[4] == SALSHDEL_CANCELLED);
    }
    // items not in the operation keep their state
    {
        int st[2] = {SALSHDEL_TOOLONG, SALSHDEL_PENDING};
        CSalShDelSeen seen[2] = {Seen518(FALSE, FALSE, FALSE, FALSE, S_OK, TRUE), Seen518(TRUE, TRUE, FALSE, TRUE, S_OK, FALSE)};
        CHECK(!SalShDelAfterOperation(st, NULL, seen, 2, FALSE));
        CHECK(st[0] == SALSHDEL_TOOLONG && st[1] == SALSHDEL_DONE);
    }
    // a vetoed item that is gone anyway (removed by someone else) is done, not set aside
    {
        int st[1] = {SALSHDEL_PENDING};
        CSalShDelSeen seen[1] = {Seen518(TRUE, TRUE, TRUE, TRUE, S_OK, FALSE)};
        CHECK(!SalShDelAfterOperation(st, NULL, seen, 1, FALSE));
        CHECK(st[0] == SALSHDEL_DONE);
    }
    // an operation that ended normally without reaching an item: failed (reported), never pending
    {
        int st[1] = {SALSHDEL_PENDING};
        CSalShDelSeen seen[1] = {Seen518(TRUE, FALSE, FALSE, FALSE, S_OK, TRUE)};
        CHECK(!SalShDelAfterOperation(st, NULL, seen, 1, FALSE));
        CHECK(st[0] == SALSHDEL_FAILED);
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

    // a very long path is shown as its beginning and its end, cut at whole characters
    {
        int head = -1, tail = -1;
        std::string shortPath = Path518(400, "a");
        CHECK(!SalShDelDisplayCut(shortPath.c_str(), 400, 120, 200, &head, &tail)); // whole
        std::string cyr = Path518(1000, "\xD0\x96");                                // 3 + 997 letters
        CHECK(SalShDelDisplayCut(cyr.c_str(), 400, 120, 200, &head, &tail));
        CHECK(SalUtf16UnitsU8(cyr.substr(0, head).c_str()) == 120);
        CHECK(SalUtf16UnitsU8(cyr.c_str() + tail) == 200);
        CHECK(((unsigned char)cyr[head] & 0xC0) != 0x80 && ((unsigned char)cyr[tail] & 0xC0) != 0x80); // whole characters
        // an emoji astride the head's end is left out whole (not half a surrogate pair)
        std::string emo = Path518(119, "a") + "\xF0\x9F\x98\x80" + std::string(500, 'b');
        CHECK(SalShDelDisplayCut(emo.c_str(), 400, 120, 200, &head, &tail));
        CHECK(head == (int)Path518(119, "a").size());
        std::string emo2 = std::string(300, 'a') + "\xF0\x9F\x98\x80" + std::string(199, 'b'); // the pair at the tail's start
        CHECK(SalShDelDisplayCut(emo2.c_str(), 400, 120, 200, &head, &tail));
        CHECK(SalUtf16UnitsU8(emo2.c_str() + tail) <= 200 && ((unsigned char)emo2[tail] & 0xC0) != 0x80);
    }
}
