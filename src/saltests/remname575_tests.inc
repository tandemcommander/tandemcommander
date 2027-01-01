// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 575: src/common/salremotename.h - a name of a server on the screen and on the disk. Included by saltests.cpp.

static BOOL Shown575(const char* in, const char* expected, BOOL keepLines = FALSE)
{
    char* s = SalRemoteTextAlloc(in, keepLines);
    BOOL ok = s != NULL && strcmp(s, expected) == 0;
    free(s);
    return ok;
}

static BOOL Local575(const char* in, const char* expected)
{
    char out[300];
    return SalRemoteNameToLocal(in, out, sizeof(out)) && strcmp(out, expected) == 0;
}

#define FFFD575 "\xEF\xBF\xBD"

// A local path of any length, without the setting of Windows for long paths: this program does not ask for them in its manifest,
// so a plain path ends at 260 characters here whatever the computer is set to.
static void TestLongPath575()
{
    WCHAR plain[400];
    wcscpy(plain, L"C:\\");
    while (wcslen(plain) < SAL_OPEN_FORM_FROM - 1)
        wcscat(plain, L"a");
    WCHAR* form = SalOpenFormWAlloc(plain);
    CHECK(form != NULL && wcscmp(form, plain) == 0);
    free(form);
    wcscat(plain, L"a");
    form = SalOpenFormWAlloc(plain);
    CHECK(form != NULL && wcsncmp(form, L"\\\\?\\C:\\aaa", 9) == 0 && wcscmp(form + 4, plain) == 0);
    free(form);
    form = SalOpenFormWAlloc(L"C:\\x\\twin.");
    CHECK(form != NULL && wcscmp(form, L"\\\\?\\C:\\x\\twin.") == 0);
    free(form);
    CHECK(SalOpenFormWAlloc(NULL) == NULL);

    WCHAR dir[MAX_PATH + 40];
    DWORD len = GetTempPathW(MAX_PATH, dir);
    if (len == 0 || len > 120)
        return;
    swprintf_s(dir + len, _countof(dir) - len, L"tc575lp%lu", GetCurrentProcessId());
    WCHAR path[700];
    swprintf_s(path, L"%s\\", dir);
    WCHAR* made[4] = {SalOpenFormWAlloc(dir), NULL, NULL, NULL};
    CHECK(made[0] != NULL && CreateDirectoryW(made[0], NULL));
    for (int i = 1; i < 4; i++) // each name is allowed, the whole has more than 260 from the second or third on
    {
        for (int k = 0; k < 90; k++)
            wcscat_s(path, i == 2 ? L"b" : L"a");
        made[i] = SalOpenFormWAlloc(path);
        CHECK(made[i] != NULL && CreateDirectoryW(made[i], NULL));
        wcscat_s(path, L"\\");
    }
    wcscat_s(path, L"file.txt");
    WCHAR* file = SalOpenFormWAlloc(path);
    HANDLE h = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    CHECK(h != INVALID_HANDLE_VALUE);
    DWORD written = 0;
    CHECK(WriteFile(h, "old", 3, &written, NULL) && written == 3);
    CloseHandle(h);
    // what the download did: no temporary file beside it, so the old file was emptied and written in place
    WCHAR* temp = NULL;
    HANDLE t = INVALID_HANDLE_VALUE;
    DWORD err = 0;
    CHECK(!SalCreateTempNextToW(path, L"tct", &temp, &t, &err));
    if (t != INVALID_HANDLE_VALUE)
        CloseHandle(t);
    free(temp);
    // ... and what it does
    temp = NULL;
    CHECK(SalCreateTempNextToW(file, L"tct", &temp, &t, &err) && temp != NULL);
    if (t != INVALID_HANDLE_VALUE)
    {
        CHECK(WriteFile(t, "new!", 4, &written, NULL));
        CloseHandle(t);
        CHECK(SalReplaceWithTempW(file, temp, TRUE, FALSE, &err) == srrDone);
    }
    free(temp);
    WIN32_FILE_ATTRIBUTE_DATA data;
    CHECK(GetFileAttributesExW(file, GetFileExInfoStandard, &data) && data.nFileSizeLow == 4);
    CHECK(DeleteFileW(file));
    free(file);
    for (int i = 3; i >= 0; i--)
    {
        CHECK(RemoveDirectoryW(made[i]));
        free(made[i]);
    }
}

static void TestRemoteName575()
{
    // ---- the screen: what is ordinary stays byte by byte
    CHECK(Shown575("", ""));
    CHECK(Shown575("report.txt", "report.txt"));
    CHECK(Shown575("p\xC5\x99\xC3\xADloha \xE2\x80\x93 kopie.txt", "p\xC5\x99\xC3\xADloha \xE2\x80\x93 kopie.txt")); // Czech, a dash
    CHECK(Shown575("\xD9\x85\xDB\x8C\xE2\x80\x8C\xD8\xB1", "\xD9\x85\xDB\x8C\xE2\x80\x8C\xD8\xB1"));           // Persian with U+200C
    CHECK(Shown575("\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x92\xBB", "\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x92\xBB")); // an emoji with U+200D
    CHECK(Shown575("\xFF\xFE" "abc\xE2", "\xFF\xFE" "abc\xE2"));                                                // no UTF-8: not our matter
    CHECK(Shown575("\xC2", "\xC2"));
    CHECK(Shown575("\xE2\x80", "\xE2\x80"));
    CHECK(Shown575("\xC2\xA0", "\xC2\xA0"));
    // ---- ... and what is hidden or turns the text is seen
    CHECK(Shown575("a\x01" "b\x1F\x7F", "a" FFFD575 "b" FFFD575 FFFD575));
    CHECK(Shown575("a\r\nb\tc", "a" FFFD575 FFFD575 "b" FFFD575 "c"));
    CHECK(Shown575("a\r\nb\tc\x07", "a\r\nb\tc" FFFD575, TRUE));
    CHECK(Shown575("report\xE2\x80\xAE" "cod.exe", "report" FFFD575 "cod.exe")); // U+202E
    CHECK(Shown575("\xC2\x80\xC2\x9F", FFFD575 FFFD575));
    CHECK(Shown575("\xD8\x9C\xE2\x80\x8B\xE2\x80\x8E\xE2\x80\x8F\xE2\x80\xA8\xE2\x81\xA0\xE2\x81\xA6\xE2\x81\xA9\xEF\xBB\xBF",
                   FFFD575 FFFD575 FFFD575 FFFD575 FFFD575 FFFD575 FFFD575 FFFD575 FFFD575));
    // ---- the disk
    CHECK(Local575("report.txt", "report.txt"));
    CHECK(Local575(".bashrc", ".bashrc"));
    CHECK(Local575("a\\b/c:d*e?f\"g<h>i|j\x01k", "a_b_c_d_e_f_g_h_i_j_k"));
    CHECK(Local575(".", "_"));
    CHECK(Local575("..", "_"));
    CHECK(Local575(". . .", "_"));
    CHECK(Local575("name. .", "name"));
    CHECK(Local575("..\\..\\x", ".._.._x"));
    static const char* const devices[] = {"CON", "con", "Nul.txt", "aux.", "PRN.a.b", "COM1", "lpt9.log", "CON .txt", "NUL  .x", "CONIN$", "conout$.txt",
                                          "COM\xC2\xB9", "LPT\xC2\xB2.txt", "com\xC2\xB3 .a"};
    for (int i = 0; i < (int)(sizeof(devices) / sizeof(devices[0])); i++)
    {
        char out[300];
        CHECK(SalRemoteNameToLocal(devices[i], out, sizeof(out)) && out[0] == '_' && !SalRemoteNameIsDevice(out) &&
              _strnicmp(out + 1, devices[i], 3) == 0 && !SalComponentWin32Alters(out, out + strlen(out)));
    }
    static const char* const ordinary[] = {"CONSOLE", "COM0", "COM10", "COM", "LPT\xC2\xB4", "xCON", "C", "CON$", "COM\xC2\xB9\x61", "_CON"};
    for (int i = 0; i < (int)(sizeof(ordinary) / sizeof(ordinary[0])); i++)
        CHECK(Local575(ordinary[i], ordinary[i]));
    // ---- never cut
    char small[5];
    CHECK(SalRemoteNameToLocal("abcd", small, 5) && strcmp(small, "abcd") == 0);
    CHECK(!SalRemoteNameToLocal("abcde", small, 5) && small[0] == 0);
    CHECK(SalRemoteNameToLocal("CON", small, 5) && strcmp(small, "_CON") == 0);
    CHECK(!SalRemoteNameToLocal("COM1", small, 5) && small[0] == 0);
    TestLongPath575();
}
