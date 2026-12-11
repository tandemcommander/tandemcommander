// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// str464_tests.inc - feature 464 (menu labels and the program's text under the UTF-8 code page):
// saltests of the display decoding (src/common/salunicode.h, contract
// specs/464-shell-menu-utf8-labels/contracts/display-decoding.md) and of the LoadStr reload rule
// (src/common/salloadstr.h). Included by saltests.cpp. The checks hold in a normal run (ACP 1250)
// and in a copy of saltests.exe with the activeCodePage UTF-8 manifest (ACP 65001).

#include "salloadstr.h"
#include "salu8extents.h"
#include "salmenutext.h"

static bool Wide464(const char* src, int srcLen, UINT acp, UINT legacy, const wchar_t* expect, int expectUnits)
{
    WCHAR buf[64];
    int need = SalAcpToWDisplayCp(src, srcLen, acp, legacy, NULL, 0);
    int got = SalAcpToWDisplayCp(src, srcLen, acp, legacy, buf, _countof(buf));
    if (need != expectUnits || got != expectUnits)
    {
        printf("  Wide464: need %d got %d expect %d\n", need, got, expectUnits);
        return false;
    }
    return memcmp(buf, expect, expectUnits * sizeof(WCHAR)) == 0;
}

static void TestAcpDisplay464()
{
    // a code page other than 65001: exactly MultiByteToWideChar
    CHECK(Wide464("P\xF8\xEDkazy", -1, 1250, 0, L"P\u0159\u00EDkazy", 8)); // "Prikazy" with r-caron, i-acute; NUL counted
    CHECK(Wide464("P\xF8\xEDkazy", 7, 1250, 0, L"P\u0159\u00EDkazy", 7));  // explicit length: no terminator
    CHECK(Wide464("\xA9", 1, 1252, 0, L"\u00A9", 1));
    // 65001: valid UTF-8 decodes as UTF-8
    CHECK(Wide464("P\xC5\x99\xC3\xADkazy", -1, CP_UTF8, 1250, L"P\u0159\u00EDkazy", 8));
    CHECK(Wide464("\xF0\x9F\x93\x81", 4, CP_UTF8, 1250, L"\U0001F4C1", 2)); // emoji: a surrogate pair
    // 65001: bytes that are not UTF-8 are legacy text (the reporter's "©" and the switched config)
    CHECK(Wide464("Copyright \xA9 2026", -1, CP_UTF8, 1250, L"Copyright \u00A9 2026", 17));
    CHECK(Wide464("P\xF8\xEDkazy", -1, CP_UTF8, 1250, L"P\u0159\u00EDkazy", 8));
    CHECK(Wide464("\xC4\x8D\xE8", 3, CP_UTF8, 1250, L"\u010D\u010D", 2)); // UTF-8 c-caron + cp1250 c-caron
    CHECK(Wide464("\xA9", 1, CP_UTF8, 1252, L"\u00A9", 1));
    // overlong, surrogate, cut and out-of-range sequences are legacy bytes, never U+FFFD
    CHECK(Wide464("\xC0\x80", 2, CP_UTF8, 1250, L"\u0154\u20AC", 2));
    CHECK(Wide464("\xED\xA0\x80", 3, CP_UTF8, 1252, L"\u00ED\u00A0\u20AC", 3));
    CHECK(Wide464("a\xE2\x82", 3, CP_UTF8, 1252, L"a\u00E2\u201A", 3));
    CHECK(Wide464("\xF5\x80\x80\x80", 4, CP_UTF8, 1252, L"\u00F5\u20AC\u20AC\u20AC", 4));
    CHECK(Wide464("\xF4\x90\x80\x80", 4, CP_UTF8, 1252, L"\u00F4\u0090\u20AC\u20AC", 4)); // above U+10FFFF
    CHECK(Wide464("\xE0\x80\x80", 3, CP_UTF8, 1252, L"\u00E0\u20AC\u20AC", 3));         // overlong 3-byte
    // a legacy code page that cannot convert: U+FFFD per byte, the rest stays
    CHECK(Wide464("x\xA9y", 3, CP_UTF8, 12345, L"x\uFFFDy", 3));
    // a DBCS legacy code page keeps a lead byte with its ASCII-range trail byte
    if (IsValidCodePage(932))
    {
        CHECK(Wide464("\x82\xA0", 2, CP_UTF8, 932, L"\u3042", 1)); // hiragana a
        CHECK(Wide464("\x83\x5C", 2, CP_UTF8, 932, L"\u30BD", 1)); // katakana so: trail is '\'
    }
    // NULL input, too tiny buffer
    WCHAR tiny[3];
    CHECK(SalAcpToWDisplayCp(NULL, -1, CP_UTF8, 1250, tiny, 3) == 0);
    CHECK(SalAcpToWDisplayCp("abcdef", 6, CP_UTF8, 1250, tiny, 3) == 0);
    CHECK(SalAcpToWDisplayCp("abcdef", 6, 1250, 0, tiny, 3) == 0);
    CHECK(SalAcpToWDisplayCp("ab\xA9\xA9\xA9", 5, CP_UTF8, 1250, tiny, 3) == 0);
    CHECK(SalAcpToWDisplayCp("", -1, CP_UTF8, 1250, tiny, 3) == 1 && tiny[0] == 0);

    // the legacy code page of this machine: installed, never 65001
    UINT legacy = SalLegacyAnsiCodePage();
    CHECK(legacy != 0 && legacy != CP_UTF8 && IsValidCodePage(legacy));

    // the process forms follow GetACP(): the same result as the pure rule with this machine's values
    UINT acp = GetACP();
    {
        int len = -1;
        WCHAR* w = SalAcpToWDisplayAlloc("Copyright \xA9 2026", -1, &len);
        WCHAR ref[64];
        int refLen = SalAcpToWDisplayCp("Copyright \xA9 2026", 16, acp, acp == CP_UTF8 ? legacy : 0, ref, 64);
        CHECK(w != NULL && len == refLen && memcmp(w, ref, refLen * sizeof(WCHAR)) == 0 && w[len] == 0);
        // on a machine whose legacy code page has the sign at 0xA9 it is the sign in both runs
        if (legacy == 1250 || legacy == 1252)
            CHECK(w != NULL && w[10] == 0x00A9);
        free(w);
    }
    {
        int len = -1;
        WCHAR* w = SalAcpToWDisplayAlloc("", -1, &len);
        CHECK(w != NULL && len == 0 && w[0] == 0);
        free(w);
        CHECK(SalAcpToWDisplayAlloc(NULL) == NULL);
    }
    {
        int len = -1;
        WCHAR* w = SalTextToWDisplayAlloc("P\xC5\x99\xC3\xADkazy\tCtrl", 14, &len); // UTF-8 wins
        CHECK(w != NULL && len == 12 && wcscmp(w, L"P\u0159\u00EDkazy\tCtrl") == 0);
        free(w);
        w = SalTextToWDisplayAlloc("\xF8", 1, &len); // not UTF-8: the code page
        WCHAR ref[4];
        int refLen = SalAcpToWDisplayCp("\xF8", 1, acp, acp == CP_UTF8 ? legacy : 0, ref, 4);
        CHECK(w != NULL && len == refLen && refLen == 1 && w[0] == ref[0]);
        free(w);
    }
    {
        // the Plugins Manager's intake: the sign of a plug-in compiled on a cp1250 machine
        char* u8 = SalLegacyToU8Alloc("Copyright \xA9 2026");
        if (legacy == 1250 || legacy == 1252)
            CHECK(u8 != NULL && strcmp(u8, "Copyright \xC2\xA9 2026") == 0);
        else
            CHECK(u8 != NULL);
        free(u8);
        u8 = SalLegacyToU8Alloc("P\xC5\x99\xC3\xADkazy"); // valid UTF-8: byte-identical
        CHECK(u8 != NULL && strcmp(u8, "P\xC5\x99\xC3\xADkazy") == 0);
        free(u8);
    }
}

static void TestLoadStrCut464()
{
    // the old rule: the string filled the rest exactly
    CHECK(SalLoadStrMayBeCut(100, 99, true));
    // UTF-8 / DBCS: a 2-, 3- or 4-byte character that did not fit leaves 1 to 3 bytes unused
    CHECK(SalLoadStrMayBeCut(100, 98, true));
    CHECK(SalLoadStrMayBeCut(100, 97, true));
    CHECK(SalLoadStrMayBeCut(100, 96, true));
    // 4 or more bytes unused: the whole string was there
    CHECK(!SalLoadStrMayBeCut(100, 95, true));
    CHECK(!SalLoadStrMayBeCut(100, 10, true));
    // at the start of the ring buffer a reload cannot help (no endless reload)
    CHECK(!SalLoadStrMayBeCut(100, 99, false));
    CHECK(!SalLoadStrMayBeCut(100, 0, true));
    // measured: LoadStringA under 65001 into a too tiny rest stops before a whole character
    if (GetACP() == CP_UTF8)
    {
        // nothing to load here without a resource; the rule above is the decision
    }
}

// SalTextToWDisplay (SalU8ToW's counting) and the per-byte extents of fileswn4.cpp's cut helpers
static void TestTextAndExtents464()
{
    WCHAR buf[32];
    // valid UTF-8: as SalU8ToW (terminator written and counted, also with an explicit length)
    CHECK(SalTextToWDisplay("P\xC5\x99\xC3\xADkazy", 9, buf, _countof(buf)) == 8 && wcscmp(buf, L"P\u0159\u00EDkazy") == 0);
    CHECK(SalTextToWDisplay("abc", -1, buf, _countof(buf)) == 4 && wcscmp(buf, L"abc") == 0);
    CHECK(SalTextToWDisplay("abc", 3, NULL, 0) == 4);
    // not UTF-8: the display decoding, counted the same way - with the byte 0xA9 a single character
    // only where the decoding code page is a single-byte one (932/936/... decode it otherwise)
    UINT cp464 = GetACP() == CP_UTF8 ? SalLegacyAnsiCodePage() : GetACP();
    CPINFO ci464;
    WCHAR a9 = 0;
    if (GetCPInfo(cp464, &ci464) && ci464.MaxCharSize == 1 && MultiByteToWideChar(cp464, 0, "\xA9", 1, &a9, 1) == 1)
    {
        int n = SalTextToWDisplay("Copyright \xA9 2026", 16, buf, _countof(buf));
        CHECK(n == 17 && buf[16] == 0 && buf[10] == a9);
        CHECK(SalTextToWDisplay("Copyright \xA9 2026", 16, NULL, 0) == 17);
        CHECK(SalTextToWDisplay("Copyright \xA9 2026", -1, NULL, 0) == 17);
        CHECK(SalTextToWDisplay("Copyright \xA9 2026", -1, buf, _countof(buf)) == 17 && buf[16] == 0);
        // too tiny: 0 and an empty buffer, never a cut text
        buf[0] = L'x';
        CHECK(SalTextToWDisplay("Copyright \xA9 2026", 16, buf, 16) == 0 && buf[0] == 0);
        // the grouping of the measuring helper: one byte per character here
        CHECK(SalAcpDisplayCharLen("a\xA9" "b", 3, 1) == 1);
    }
    // a buffer with no room at all: 0, nothing written (the counting form is buf == NULL)
    buf[0] = L'x';
    CHECK(SalTextToWDisplay("\xC3\xA9", 2, buf, 0) == 0 && buf[0] == L'x');
    CHECK(SalTextToWDisplay("abc", 3, buf, -1) == 0);
    // SalAcpDisplayCharLen: out of range 0; ASCII 1; under 65001 a valid sequence whole
    CHECK(SalAcpDisplayCharLen("abc", 3, 3) == 0 && SalAcpDisplayCharLen(NULL, 3, 0) == 0);
    CHECK(SalAcpDisplayCharLen("abc", 3, 0) == 1);
    if (GetACP() == CP_UTF8)
        CHECK(SalAcpDisplayCharLen("a\xE2\x82\xAC", 4, 1) == 3);
    buf[0] = L'x';
    CHECK(SalTextToWDisplay("abcdef", 6, buf, 6) == 0 && buf[0] == 0);
    CHECK(SalTextToWDisplay("abc", 3, buf, 4) == 4);
    // empty or NULL: 0 as SalU8ToW
    CHECK(SalTextToWDisplay("", 0, buf, _countof(buf)) == 0);
    CHECK(SalTextToWDisplay(NULL, -1, buf, _countof(buf)) == 0);

    // per-byte extents: every byte of a character gets the extent at its end
    int unitDx[8] = {10, 20, 30, 40, 50, 60, 70, 80};
    int byteDx[16];
    // "a" + c-caron (2 bytes) + euro (3 bytes) + emoji (4 bytes, 2 units) + "b"
    const char* t = "a\xC4\x8D\xE2\x82\xAC\xF0\x9F\x93\x81" "b";
    CHECK(SalU8UnitExtentsToBytes(t, 11, unitDx, 6, byteDx));
    int expect[11] = {10, 20, 20, 30, 30, 30, 50, 50, 50, 50, 60};
    CHECK(memcmp(byteDx, expect, sizeof(expect)) == 0);
    // the fit count always ends at a character boundary
    CHECK(SalByteExtentsFit(byteDx, 11, 0) == 0);
    CHECK(SalByteExtentsFit(byteDx, 11, 10) == 1);
    CHECK(SalByteExtentsFit(byteDx, 11, 25) == 3);
    CHECK(SalByteExtentsFit(byteDx, 11, 45) == 6); // the emoji's 2nd unit (50) does not fit
    CHECK(SalByteExtentsFit(byteDx, 11, 1000) == 11);
    // a WTF-8 lone surrogate (3 bytes) is one unit
    CHECK(SalU8UnitExtentsToBytes("\xED\xA0\x80x", 4, unitDx, 2, byteDx) && byteDx[2] == 10 && byteDx[3] == 20);
    // a mismatch is refused: too few / too many units, a lone continuation byte, a cut sequence
    CHECK(!SalU8UnitExtentsToBytes(t, 11, unitDx, 5, byteDx));
    CHECK(!SalU8UnitExtentsToBytes(t, 11, unitDx, 7, byteDx));
    CHECK(!SalU8UnitExtentsToBytes("\x80", 1, unitDx, 1, byteDx));
    CHECK(!SalU8UnitExtentsToBytes("\xC4", 1, unitDx, 1, byteDx));
    CHECK(!SalU8UnitExtentsToBytes("\xC4x", 2, unitDx, 1, byteDx));
    CHECK(!SalU8UnitExtentsToBytes("\xF8\x80\x80\x80\x80", 5, unitDx, 2, byteDx));
    CHECK(SalU8UnitExtentsToBytes("", 0, unitDx, 0, byteDx));
    CHECK(!SalU8UnitExtentsToBytes(NULL, 0, unitDx, 0, byteDx));
}

// the wide read of a menu label (salmenutext.h, used by CMenuPopup::LoadFromHandle): a non-ASCII label comes back
// whole as UTF-8 also when it is longer than the first read's buffer; the A read cut such labels under 65001
static bool MenuText464(HMENU menu, UINT pos, int bufUnits, const char* expectU8)
{
    WCHAR buff[600];
    if (bufUnits > _countof(buff))
        return false;
    MENUITEMINFOW mii;
    ZeroMemory(&mii, sizeof(mii));
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_STRING | MIIM_FTYPE;
    mii.dwTypeData = buff;
    mii.cch = bufUnits;
    if (!GetMenuItemInfoW(menu, pos, TRUE, &mii))
        return false;
    BOOL empty;
    char* u8 = SalMenuItemTextU8Alloc(menu, pos, mii.dwTypeData, (int)mii.cch, bufUnits, &empty);
    bool ok = expectU8[0] == 0 ? (empty && u8 == NULL) : (!empty && u8 != NULL && strcmp(u8, expectU8) == 0);
    if (!ok)
        printf("  MenuText464: pos %u buf %d got \"%s\"\n", pos, bufUnits, u8 != NULL ? u8 : "(null)");
    free(u8);
    return ok;
}

static void TestMenuText464()
{
    HMENU menu = CreatePopupMenu();
    CHECK(menu != NULL);
    if (menu == NULL)
        return;
    // "Otevrit v programu" with r-caron, e-acute: 18 UTF-16 units, 21 UTF-8 bytes
    const WCHAR* openW = L"Otev\u0159\u00EDt v programu";
    const char* openU8 = "Otev\xC5\x99\xC3\xADt v programu";
    // a label of 300 units (the first read's buffer below holds 64): "z-caron" x 300
    WCHAR longW[301];
    char longU8[601];
    for (int i = 0; i < 300; i++)
    {
        longW[i] = 0x017E;
        longU8[2 * i] = (char)0xC5;
        longU8[2 * i + 1] = (char)0xBE;
    }
    longW[300] = 0;
    longU8[600] = 0;
    const WCHAR* labels[] = {openW, longW, L"", L"Ctrl+\u00A9\tF9"};
    for (int i = 0; i < 4; i++)
    {
        MENUITEMINFOW mi;
        ZeroMemory(&mi, sizeof(mi));
        mi.cbSize = sizeof(mi);
        mi.fMask = MIIM_STRING | MIIM_ID;
        mi.wID = 100 + i;
        mi.dwTypeData = (LPWSTR)labels[i];
        CHECK(InsertMenuItemW(menu, i, TRUE, &mi));
    }
    CHECK(MenuText464(menu, 0, 600, openU8));
    CHECK(MenuText464(menu, 0, 19, openU8)); // exactly fits: read again by its length, still whole
    CHECK(MenuText464(menu, 0, 8, openU8));  // does not fit: read again whole
    CHECK(MenuText464(menu, 1, 64, longU8)); // 300 units through a 64-unit buffer
    CHECK(MenuText464(menu, 1, 600, longU8));
    CHECK(MenuText464(menu, 2, 64, ""));                            // an empty label
    CHECK(MenuText464(menu, 3, 64, "Ctrl+\xC2\xA9\tF9"));           // the copyright sign and a tab
    DestroyMenu(menu);
}

static void TestStr464()
{
    TestMenuText464();
    TestAcpDisplay464();
    TestLoadStrCut464();
    TestTextAndExtents464();
}
