// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 520: the UTF-8 services that replaced the core's code-page Windows calls - each gives the
// wide call's answer for a UTF-8 path (a Czech and a Chinese folder under %TEMP%), refuses text that
// is not UTF-8 with ERROR_INVALID_NAME, and never cuts what does not fit.

#include "../common/salfileio.h"
#include "../common/salfileurl.h"

#include <shlobj.h>
#include <shlwapi.h>
#pragma comment(lib, "shlwapi.lib")

#include <string>
#include <vector>

static std::string U8Of520(const std::wstring& w)
{
    char buf[4 * 2048];
    if (SalWToU8(w.c_str(), -1, buf, sizeof(buf)) == 0)
        return std::string();
    return buf;
}

struct CNetDisk520
{
    std::string Local, Remote;
};

static BOOL CollectNetDisk520(const char* local, const char* remote, const char*, void* ctx)
{
    CNetDisk520 d;
    d.Local = local != NULL ? local : "";
    d.Remote = remote != NULL ? remote : "";
    ((std::vector<CNetDisk520>*)ctx)->push_back(d);
    return TRUE;
}

static BOOL StopAtFirst520(const char*, const char*, const char*, void* ctx)
{
    (*(int*)ctx)++;
    return FALSE;
}

// the path a file:// address gives in the core (fileswn9.cpp PostProcessPathFromUser): the UTF-8
// escapes decoded, then PathCreateFromUrlW; "" when it fails
static std::wstring PathOfFileUrl520(const char* url)
{
    char* dec = SalDecodeUtf8EscapesAlloc(url);
    WCHAR* urlW = dec != NULL ? SalU8ToWAlloc(dec) : NULL;
    free(dec);
    WCHAR path[2048];
    DWORD len = _countof(path);
    std::wstring res;
    if (urlW != NULL && PathCreateFromUrlW(urlW, path, &len, 0) == S_OK)
        res = path;
    free(urlW);
    return res;
}

static std::string Decoded520(const char* url)
{
    char* d = SalDecodeUtf8EscapesAlloc(url);
    std::string s = d != NULL ? d : "<null>";
    free(d);
    return s;
}

static void TestFileUrl520()
{
    // review 1 of feature 520: a browser's %-escaped UTF-8 (RFC 8089) names the letters, as the
    // code-page call (which passed the bytes through) did; File Explorer's single-byte escape
    // (UrlCreateFromPathW writes %E1 for U+00E1) and the ASCII escapes keep their meaning
    CHECK(Decoded520("file:///C:/Temp/%E4%B8%AD") == "file:///C:/Temp/\xE4\xB8\xAD");
    CHECK(Decoded520("file:///C:/%c3%a1b%C4%8D") == "file:///C:/\xC3\xA1" "b" "\xC4\x8D");
    CHECK(Decoded520("file:///C:/a%20b%25c%23d") == "file:///C:/a%20b%25c%23d");
    CHECK(Decoded520("file:///C:/%E1") == "file:///C:/%E1");                // not UTF-8: kept
    CHECK(Decoded520("file:///C:/%E1%B8") == "file:///C:/%E1%B8");          // a cut sequence: kept
    CHECK(Decoded520("file:///C:/%C0%AF") == "file:///C:/%C0%AF");          // overlong '/': kept
    CHECK(Decoded520("file:///C:/%ED%A0%80") == "file:///C:/%ED%A0%80");    // a surrogate: kept
    CHECK(Decoded520("file:///C:/%F0%9F%98%80") == "file:///C:/\xF0\x9F\x98\x80");
    CHECK(Decoded520("file:///C:/%E4%B8%AD%E1") == "file:///C:/\xE4\xB8\xAD%E1");
    CHECK(Decoded520("%E4%B8") == "%E4%B8" && Decoded520("%") == "%" && Decoded520("%E") == "%E" && Decoded520("") == "");
    CHECK(SalDecodeUtf8EscapesAlloc(NULL) == NULL);
    // the whole conversion
    CHECK(PathOfFileUrl520("file:///C:/Temp/%E4%B8%AD") == L"C:\\Temp\\\x4E2D");
    CHECK(PathOfFileUrl520("file:///C:/%C3%A1b%C4%8D") == L"C:\\\x00E1" L"b\x010D");
    CHECK(PathOfFileUrl520("file:///C:/%E1") == L"C:\\\x00E1");
    CHECK(PathOfFileUrl520("file:///C:/a%20b") == L"C:\\a b");
    CHECK(PathOfFileUrl520("file:///C:/Zlu\xC5\xA5ou\xC4\x8Dk\xC3\xBD") == L"C:\\Zlu\x0165ou\x010Dk\x00FD");
    CHECK(PathOfFileUrl520("file://server/share/%E4%B8%AD") == L"\\\\server\\share\\\x4E2D");
}

static void TestWrappers520()
{
    TestFileUrl520();
    const char* notUtf8 = "C:\\\xFF\xFE\\";

    // the system folders: the wide answer as UTF-8; a too small buffer is refused, never cut
    {
        WCHAR w[MAX_PATH * 2];
        char u8[3 * MAX_PATH * 2];
        CHECK(GetSystemDirectoryW(w, _countof(w)) > 0 && SalGetSystemDirectoryU8(u8, sizeof(u8)) && U8Of520(w) == u8);
        CHECK(GetWindowsDirectoryW(w, _countof(w)) > 0 && SalGetWindowsDirectoryU8(u8, sizeof(u8)) && U8Of520(w) == u8);
        char small[4] = "abc";
        CHECK(!SalGetSystemDirectoryU8(small, sizeof(small)) && small[0] == 0);
        strcpy(small, "abc");
        CHECK(!SalGetWindowsDirectoryU8(small, sizeof(small)) && small[0] == 0);
        CHECK(!SalGetSystemDirectoryU8(NULL, 10) && !SalGetWindowsDirectoryU8(u8, 0));
    }

    WCHAR tmp[MAX_PATH];
    DWORD tl = GetTempPathW(_countof(tmp), tmp);
    CHECK(tl > 3 && tl < _countof(tmp));
    if (tl <= 3 || tl >= _countof(tmp))
        return;
    std::wstring base = std::wstring(tmp) + L"tc520_saltests_" + std::to_wstring(GetCurrentProcessId());
    std::wstring cz = base + L"\\\x017Dlu\x0165ou\x010Dk\x00FD k\x016F\x0148";
    std::wstring zh = base + L"\\\x4E2D\x6587\x6587\x4EF6";
    CHECK(CreateDirectoryW(base.c_str(), NULL));
    CHECK(CreateDirectoryW(cz.c_str(), NULL));
    CHECK(CreateDirectoryW(zh.c_str(), NULL));
    std::wstring root(tmp, 3); // "C:\"
    std::string rootU8 = U8Of520(root);

    // drive type: the root and the two folders as the wide call answers; not UTF-8 = no root
    {
        CHECK(SalGetDriveTypeU8(rootU8.c_str()) == GetDriveTypeW(root.c_str()));
        CHECK(SalGetDriveTypeU8(rootU8.c_str()) == DRIVE_FIXED);
        for (const std::wstring& f : {cz, zh})
            CHECK(SalGetDriveTypeU8(U8Of520(f + L"\\").c_str()) == GetDriveTypeW((f + L"\\").c_str()));
        SetLastError(0);
        CHECK(SalGetDriveTypeU8(notUtf8) == DRIVE_NO_ROOT_DIR && GetLastError() == ERROR_INVALID_NAME);
        CHECK(SalGetDriveTypeU8(NULL) == GetDriveTypeW(NULL)); // NULL = the current drive, as for the W call (review 1)
    }

    // free space of a folder whose name is outside the code page (the code-page call failed there)
    for (const std::wstring& f : {cz, zh})
    {
        ULARGE_INTEGER aW, tW, fW, aU, tU, fU;
        std::string u8 = U8Of520(f + L"\\");
        CHECK(GetDiskFreeSpaceExW((f + L"\\").c_str(), &aW, &tW, &fW));
        CHECK(SalGetDiskFreeSpaceExU8(u8.c_str(), &aU, &tU, &fU));
        CHECK(tU.QuadPart == tW.QuadPart); // the total; the free bytes may move between the calls
        if (GetACP() != CP_UTF8 && f == zh)
            CHECK(!GetDiskFreeSpaceExA(u8.c_str(), &aU, &tU, &fU)); // the defect: the code-page call with UTF-8 bytes
    }
    {
        ULARGE_INTEGER a;
        SetLastError(0);
        CHECK(!SalGetDiskFreeSpaceExU8(notUtf8, &a, NULL, NULL) && GetLastError() == ERROR_INVALID_NAME);
        DWORD spcW, bpsW, fcW, tcW, spcU, bpsU, fcU, tcU;
        CHECK(GetDiskFreeSpaceW(root.c_str(), &spcW, &bpsW, &fcW, &tcW));
        CHECK(SalGetDiskFreeSpaceU8(rootU8.c_str(), &spcU, &bpsU, &fcU, &tcU));
        CHECK(spcU == spcW && bpsU == bpsW && tcU == tcW);
        SetLastError(0);
        CHECK(!SalGetDiskFreeSpaceU8(notUtf8, &spcU, &bpsU, &fcU, &tcU) && GetLastError() == ERROR_INVALID_NAME);
        // NULL = the current drive, as for the W calls (review 1)
        ULARGE_INTEGER tN, tNW;
        CHECK(SalGetDiskFreeSpaceExU8(NULL, NULL, &tN, NULL) == GetDiskFreeSpaceExW(NULL, NULL, &tNW, NULL));
        CHECK(SalGetDiskFreeSpaceU8(NULL, &spcU, &bpsU, &fcU, &tcU) == GetDiskFreeSpaceW(NULL, &spcW, &bpsW, &fcW, &tcW));
        DWORD serN = 0, serNW = 0;
        CHECK(SalGetVolumeInformationU8(NULL, NULL, 0, &serN, NULL, NULL, NULL, 0) ==
                  GetVolumeInformationW(NULL, NULL, 0, &serNW, NULL, NULL, NULL, 0) &&
              serN == serNW);
    }

    // volume information: label, serial and file system as the wide call gives them; a label that
    // does not fit is empty, never cut
    {
        WCHAR volW[MAX_PATH + 1], fsW[MAX_PATH + 1];
        DWORD serW = 0, maxW = 0, flW = 0, serU = 0, maxU = 0, flU = 0;
        char volU[3 * MAX_PATH + 1], fsU[3 * MAX_PATH + 1];
        CHECK(GetVolumeInformationW(root.c_str(), volW, _countof(volW), &serW, &maxW, &flW, fsW, _countof(fsW)));
        CHECK(SalGetVolumeInformationU8(rootU8.c_str(), volU, sizeof(volU), &serU, &maxU, &flU, fsU, sizeof(fsU)));
        CHECK(U8Of520(volW) == volU && U8Of520(fsW) == fsU && serU == serW && maxU == maxW && flU == flW);
        char tiny[2] = "x";
        CHECK(SalGetVolumeInformationU8(rootU8.c_str(), NULL, 0, NULL, NULL, NULL, tiny, sizeof(tiny)) && tiny[0] == 0);
        SetLastError(0);
        CHECK(!SalGetVolumeInformationU8(notUtf8, volU, sizeof(volU), NULL, NULL, NULL, NULL, 0) && GetLastError() == ERROR_INVALID_NAME);
    }

    // a mapped network letter: the same answer as the wide call for a letter nothing is mapped to
    {
        DWORD mask = GetLogicalDrives();
        char letter = 0;
        for (char c = 'Z'; c >= 'D'; c--)
            if ((mask & (1u << (c - 'A'))) == 0)
            {
                letter = c;
                break;
            }
        if (letter != 0)
        {
            char local[3] = {letter, ':', 0};
            WCHAR localW[3] = {(WCHAR)letter, L':', 0};
            WCHAR remW[MAX_PATH];
            DWORD remSize = _countof(remW);
            DWORD errW = WNetGetConnectionW(localW, remW, &remSize);
            char rem[MAX_PATH] = "x";
            CHECK(SalWNetGetConnectionU8(local, rem, sizeof(rem)) == errW && errW != NO_ERROR && rem[0] == 0);
        }
        char rem[10];
        CHECK(SalWNetGetConnectionU8("\xFF:", rem, sizeof(rem)) == ERROR_INVALID_NAME);
        CHECK(SalWNetGetConnectionU8("Q:", NULL, 10) == ERROR_INVALID_PARAMETER);
    }

    // the path of a shell item: UTF-8 of the wide answer; a buffer too small is refused
    for (const std::wstring& f : {cz, zh})
    {
        PIDLIST_ABSOLUTE pidl = ILCreateFromPathW(f.c_str());
        CHECK(pidl != NULL);
        if (pidl == NULL)
            continue;
        char path[3 * MAX_PATH];
        CHECK(SalGetPathFromIDListU8(pidl, path, sizeof(path)) && U8Of520(f) == path);
        char small[8] = "abc";
        CHECK(!SalGetPathFromIDListU8(pidl, small, sizeof(small)) && small[0] == 0);
        ILFree(pidl);
    }
    {
        char path[10] = "x";
        CHECK(!SalGetPathFromIDListU8(NULL, path, sizeof(path)) && path[0] == 0);
    }

    // the remembered network disks: the same entries as the wide enumeration, as UTF-8
    {
        std::vector<CNetDisk520> got;
        DWORD err = SalEnumNetDisksU8(RESOURCE_REMEMBERED, 0, CollectNetDisk520, &got);
        HANDLE h;
        DWORD errW = WNetOpenEnumW(RESOURCE_REMEMBERED, RESOURCETYPE_DISK, 0, NULL, &h);
        CHECK((err == NO_ERROR) == (errW == NO_ERROR));
        if (errW == NO_ERROR)
        {
            std::vector<CNetDisk520> want;
            std::vector<BYTE> buf(65536);
            for (;;)
            {
                DWORD count = 0xFFFFFFFF, size = (DWORD)buf.size();
                if (WNetEnumResourceW(h, &count, buf.data(), &size) != NO_ERROR || count == 0)
                    break;
                NETRESOURCEW* nr = (NETRESOURCEW*)buf.data();
                for (DWORD i = 0; i < count; i++)
                {
                    CNetDisk520 d;
                    d.Local = nr[i].lpLocalName != NULL ? U8Of520(nr[i].lpLocalName) : "";
                    d.Remote = nr[i].lpRemoteName != NULL ? U8Of520(nr[i].lpRemoteName) : "";
                    want.push_back(d);
                }
            }
            WNetCloseEnum(h);
            CHECK(got.size() == want.size());
            for (size_t i = 0; i < got.size() && i < want.size(); i++)
                CHECK(got[i].Local == want[i].Local && got[i].Remote == want[i].Remote);
            if (!want.empty())
            {
                int calls = 0;
                CHECK(SalEnumNetDisksU8(RESOURCE_REMEMBERED, 0, StopAtFirst520, &calls) == NO_ERROR && calls == 1);
            }
        }
    }

    CHECK(RemoveDirectoryW(cz.c_str()));
    CHECK(RemoveDirectoryW(zh.c_str()));
    CHECK(RemoveDirectoryW(base.c_str()));
}
