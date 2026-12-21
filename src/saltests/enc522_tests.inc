// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 522: the encoding defects of the shipped plug-ins the plug-in scan reported -
//   (1) SplStoredNameIsU8 (src/plugins/shared/splnameread.h): TAR's ConvertNameToU8 and UnISO's
//       EnsureU8Name keep a WTF-8 name (an unpaired surrogate as its 3-byte form) byte for byte; the strict
//       probe they used re-read it in the code page, every other letter with it;
//   (2) the HFS+ names: SplWToU8 keeps a lone surrogate (the lenient CP_UTF8 conversion made it U+FFFD),
//       and the volume name buffer holds every HFS+ name - a name that does not fit is refused, never cut;
//   (3) DbvSizeTextToW (src/plugins/dbviewer/fieldlen.h): DB Viewer's field length "1 024 bytes" with the
//       UTF-8 separator and the code-page words, made UTF-16 (it was read as code page whole: "1Â 024").

static void TestEncoding522()
{
    // ---- (1) the stored-name rule -------------------------------------------------------------------
    static const char* const kept[] = {
        "", "abc.txt", "b\xC3\xA9.txt",              // ASCII, valid UTF-8 (U+00E9)
        "a\xED\xA0\x80\xC4\x8D.txt",                 // a<U+D800><U+010D>.txt - the TAR / Joliet case
        "Lone\xED\xA0\x80.txt", "\xED\xB0\x80x",     // lone high / lone low surrogate
        "\xF0\x9F\x98\x80.txt"};                     // U+1F600 (4-byte UTF-8)
    for (int i = 0; i < _countof(kept); i++)
    {
        CHECK(SplStoredNameIsU8(kept[i]));
        WCHAR w[64];
        CHECK(SplU8ToW(kept[i], w, _countof(w)) > 0); // the name the plug-in later converts
    }
    CHECK(SplStoredNameIsU8(NULL));
    static const char* const codePage[] = {
        "cp\xE8.txt", "caf\xE9", "a\xFF.txt", "a\xC0\x80.txt", // cp1250 / cp1252 letters, invalid, overlong NUL
        "a\xED\xA0.txt", "\xE0\x80\xAF"};                       // a cut surrogate sequence, overlong 3-byte
    for (int i = 0; i < _countof(codePage); i++)
        CHECK(!SplStoredNameIsU8(codePage[i]));
    {
        // the item's name decodes to exactly the name ...
        WCHAR w[32];
        CHECK(SplU8ToW("a\xED\xA0\x80\xC4\x8D.txt", w, _countof(w)) == 8 && wcscmp(w, L"a\xD800\x010D.txt") == 0);
        // ... and the rule before the fix (negative control): the strict probe rejects it, so the code page
        // read it - with cp1250 the name the probe of the feature found on disk before the fix
        CHECK(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, "a\xED\xA0\x80\xC4\x8D.txt", -1, NULL, 0) == 0); // encoding-check: allow strict-probe-rejects-wtf8 - the old rule, the negative control (522)
        WCHAR old[32];
        if (MultiByteToWideChar(1250, 0, "a\xED\xA0\x80\xC4\x8D.txt", -1, old, _countof(old)) > 0)
            CHECK(wcscmp(old, L"a\x00ED\x00A0\x20AC\x00C4\x0164.txt") == 0 && wcscmp(old, w) != 0);
    }

    // ---- (2) the HFS+ names -------------------------------------------------------------------------
    {
        char u8[3 * 255 + 1]; // HFS_ROOT_NAME_U8 of src/plugins/uniso/hfs.h
        CHECK(SplWToU8(L"Lone\xD800.txt", u8, (int)sizeof(u8)) == 12 && strcmp(u8, "Lone\xED\xA0\x80.txt") == 0);
        // the lenient conversion used before (negative control): the lone surrogate became U+FFFD
        char lossy[32];
        CHECK(WideCharToMultiByte(CP_UTF8, 0, L"Lone\xD800.txt", -1, lossy, (int)sizeof(lossy), NULL, NULL) > 0 && // encoding-check: allow lossy-lenient-at-intake - the old rule, the negative control (522)
              strcmp(lossy, "Lone\xEF\xBF\xBD.txt") == 0);
        // the longest volume name: 255 units of 3 bytes each fit the new buffer exactly
        WCHAR name[256];
        for (int i = 0; i < 255; i++)
            name[i] = 0x4E2D;
        name[255] = 0;
        CHECK(SplWToU8(name, u8, (int)sizeof(u8)) == (int)sizeof(u8) && (int)strlen(u8) == 3 * 255);
        // the old buffer (char rootName[128]) refuses it whole - empty, never a part (SplWToU8 clears it)
        char small[128];
        memset(small, 'x', sizeof(small));
        CHECK(SplWToU8(name, small, (int)sizeof(small)) == 0 && small[0] == 0);
        // a label is used only when the folder part stays within the listing's limit (udfiso.cpp)
        CHECK(strlen("\\HFS (") + 3 * 255 + 1 > SAL_LISTING_PATH_MAX_BYTES);
        // the label keeps the budget of the old 128-byte buffer (review of 522, hfslabel.h): a name of up
        // to 127 bytes is the label, a longer one is refused whole - it would take the room of the part's
        // folders, and entries listed before would be left out
        const size_t lbl = strlen("\\HFS (") + 1; // the label folder around the name
        CHECK(HfsLabelAccepted(0, 127, 127 + lbl));
        CHECK(!HfsLabelAccepted(0, 128, 128 + lbl));
        CHECK(!HfsLabelAccepted(0, 3 * 85, 3 * 85 + lbl));
        CHECK(HfsLabelAccepted(0, 12, 12 + lbl));
        // within the budget, the folder part it makes must still fit the listing's limit
        CHECK(HfsLabelAccepted(SAL_LISTING_PATH_MAX_BYTES - (12 + lbl), 12, 12 + lbl));
        CHECK(!HfsLabelAccepted(SAL_LISTING_PATH_MAX_BYTES - (12 + lbl) + 1, 12, 12 + lbl));
        // the rule before the review (negative control): only the folder part was checked - a 200-byte
        // label was used and left 47 bytes for every folder of the part
        CHECK(0 + 200 + lbl <= SAL_LISTING_PATH_MAX_BYTES && !HfsLabelAccepted(0, 200, 200 + lbl));
    }

    // ---- (3) DB Viewer's field length ---------------------------------------------------------------
    {
        WCHAR w[64];
        // Czech: no-break space as UTF-8, the word in cp1250 ("bajt" + U+016F = F9)
        CHECK(DbvSizeTextToW("1\xC2\xA0" "024 bajt\xF9", "1\xC2\xA0" "024", 1250, w, _countof(w)));
        CHECK(wcscmp(w, L"1\x00A0" L"024 bajt\x016F") == 0);
        CHECK(DbvSizeTextToW("1\xC2\xA0" "024 bytes", "1\xC2\xA0" "024", 1252, w, _countof(w)));
        CHECK(wcscmp(w, L"1\x00A0" L"024 bytes") == 0);
        // a template with words before the number
        CHECK(DbvSizeTextToW("Size \xE8: 1\xC2\xA0" "024", "1\xC2\xA0" "024", 1250, w, _countof(w)));
        CHECK(wcscmp(w, L"Size \x010D: 1\x00A0" L"024") == 0);
        // an ASCII separator and a short number: unchanged texts
        CHECK(DbvSizeTextToW("1,024 bytes", "1,024", 1252, w, _countof(w)) && wcscmp(w, L"1,024 bytes") == 0);
        CHECK(DbvSizeTextToW("10 bytes", "10", 1252, w, _countof(w)) && wcscmp(w, L"10 bytes") == 0);
        // the number not found: the whole text as display text
        CHECK(DbvSizeTextToW("abc", "999", 1252, w, _countof(w)) && wcscmp(w, L"abc") == 0);
        // too long for the buffer: refused, empty - never a part
        WCHAR tiny[6];
        CHECK(!DbvSizeTextToW("1\xC2\xA0" "024 bytes", "1\xC2\xA0" "024", 1252, tiny, _countof(tiny)) && tiny[0] == 0);
        CHECK(!DbvSizeTextToW(NULL, "1", 1252, w, _countof(w)) && w[0] == 0);
        // the conversion before the fix (negative control): the whole text in the code page - "1Â 024"
        WCHAR old[64];
        CHECK(MultiByteToWideChar(1250, 0, "1\xC2\xA0" "024 bytes", -1, old, _countof(old)) > 0);
        CHECK(wcscmp(old, L"1\x00C2\x00A0" L"024 bytes") == 0);
    }
}
