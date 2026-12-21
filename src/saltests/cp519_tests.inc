// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 519: the wrappers that replaced the core's code-page calls on UTF-8 paths -
// SalGetCompressedFileSize, SalGetVolumeNameForVolumeMountPointU8, SalGetModuleFileNameU8 - on real
// files under %TEMP% (Czech, Chinese and long names; a junction named with an accented letter to the
// volume's root, i.e. a mount folder).

#include "../common/salfileio.h"

#include <winioctl.h>

#include <string>
#include <vector>

// the reparse buffer of a junction (ntifs.h is not available to user mode)
struct CJunctionBuffer519
{
    DWORD ReparseTag;
    WORD ReparseDataLength;
    WORD Reserved;
    WORD SubstituteNameOffset;
    WORD SubstituteNameLength;
    WORD PrintNameOffset;
    WORD PrintNameLength;
    WCHAR PathBuffer[1024];
};

// 'link' (an empty folder, \\?\ form) becomes a junction to 'target' ("\??\Volume{...}\")
static BOOL MakeJunction519(const std::wstring& link, const std::wstring& target)
{
    if (!CreateDirectoryW(link.c_str(), NULL))
        return FALSE;
    HANDLE h = CreateFileW(link.c_str(), GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        RemoveDirectoryW(link.c_str());
        return FALSE;
    }
    CJunctionBuffer519 b;
    ZeroMemory(&b, sizeof(b));
    WORD tl = (WORD)(target.size() * sizeof(WCHAR));
    b.ReparseTag = IO_REPARSE_TAG_MOUNT_POINT;
    b.SubstituteNameOffset = 0;
    b.SubstituteNameLength = tl;
    b.PrintNameOffset = (WORD)(tl + sizeof(WCHAR));
    b.PrintNameLength = 0;
    memcpy(b.PathBuffer, target.c_str(), tl);
    b.ReparseDataLength = (WORD)(4 * sizeof(WORD) + tl + 2 * sizeof(WCHAR));
    DWORD got = 0;
    BOOL ok = DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, &b, b.ReparseDataLength + 8, NULL, 0, &got, NULL);
    CloseHandle(h);
    if (!ok)
        RemoveDirectoryW(link.c_str());
    return ok;
}

// a file of 100,000 bytes, compressed by NTFS when it can be; TRUE when written
static BOOL MakeCompressedFile519(const std::wstring& path)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return FALSE;
    USHORT fmt = COMPRESSION_FORMAT_DEFAULT;
    DWORD got = 0;
    DeviceIoControl(h, FSCTL_SET_COMPRESSION, &fmt, sizeof(fmt), NULL, 0, &got, NULL); // best effort
    std::vector<char> data(100000, 'x');
    DWORD written = 0;
    BOOL ok = WriteFile(h, data.data(), (DWORD)data.size(), &written, NULL) && written == data.size();
    CloseHandle(h);
    return ok;
}

static std::string U8Of519(const std::wstring& w)
{
    char buf[4 * 2048];
    if (SalWToU8(w.c_str(), -1, buf, sizeof(buf)) == 0)
        return std::string();
    return buf;
}

static void TestWrappers519()
{
    // the program's own path: the wide answer, as UTF-8; a too small buffer is refused, never cut
    {
        WCHAR w[MAX_PATH * 2];
        DWORD n = GetModuleFileNameW(NULL, w, _countof(w));
        char u8[3 * MAX_PATH * 2];
        CHECK(n > 0 && SalGetModuleFileNameU8(NULL, u8, sizeof(u8)) && U8Of519(w) == u8);
        char small[5] = "abcd";
        CHECK(!SalGetModuleFileNameU8(NULL, small, sizeof(small)) && small[0] == 0);
        CHECK(!SalGetModuleFileNameU8(NULL, NULL, 10));
    }

    WCHAR tmp[MAX_PATH];
    DWORD tl = GetTempPathW(_countof(tmp), tmp);
    CHECK(tl > 3 && tl < _countof(tmp));
    if (tl <= 3 || tl >= _countof(tmp))
        return;
    std::wstring base = std::wstring(L"\\\\?\\") + tmp + L"tc519_saltests_" + std::to_wstring(GetCurrentProcessId());
    std::wstring baseDisp = std::wstring(tmp) + L"tc519_saltests_" + std::to_wstring(GetCurrentProcessId());
    CHECK(CreateDirectoryW(base.c_str(), NULL));

    // compressed sizes: Czech, Chinese, a path longer than MAX_PATH - each equal to the W answer
    std::wstring cz = L"\x017Dlu\x0165ou\x010Dk\x00FD k\x016F\x0148.txt";
    std::wstring zh = L"\x4E2D\x6587\x6587\x4EF6.txt";
    std::wstring deep1 = std::wstring(120, L'L'), deep2 = std::wstring(120, L'M');
    std::vector<std::wstring> files;
    files.push_back(L"\\" + cz);
    files.push_back(L"\\" + zh);
    CHECK(CreateDirectoryW((base + L"\\" + deep1).c_str(), NULL));
    CHECK(CreateDirectoryW((base + L"\\" + deep1 + L"\\" + deep2).c_str(), NULL));
    files.push_back(L"\\" + deep1 + L"\\" + deep2 + L"\\" + cz);
    for (const std::wstring& f : files)
    {
        BOOL made = MakeCompressedFile519(base + f);
        CHECK(made);
        if (!made)
            continue;
        DWORD hiW = 0, hiU = 0;
        DWORD loW = GetCompressedFileSizeW((base + f).c_str(), &hiW);
        std::string u8 = U8Of519(baseDisp + f);
        SetLastError(0);
        DWORD loU = SalGetCompressedFileSize(u8.c_str(), &hiU);
        CHECK(loW != INVALID_FILE_SIZE && loU == loW && hiU == hiW);
        // the code-page call fails on these names (the defect): the measurement of the feature
        if (GetACP() != CP_UTF8)
            CHECK(GetCompressedFileSizeA(u8.c_str(), &hiU) == INVALID_FILE_SIZE);
    }
    CHECK(baseDisp.size() + files[2].size() > MAX_PATH);
    {
        DWORD hi = 0;
        SetLastError(0);
        CHECK(SalGetCompressedFileSize("C:\\\xFF\xFE.txt", &hi) == INVALID_FILE_SIZE && GetLastError() == ERROR_INVALID_NAME);
        std::string missing = U8Of519(baseDisp + L"\\none.txt");
        SetLastError(0);
        CHECK(SalGetCompressedFileSize(missing.c_str(), &hi) == INVALID_FILE_SIZE && GetLastError() == ERROR_FILE_NOT_FOUND);
    }

    // volume names: the root of the temp drive, its \\?\ form, a junction named with an accented
    // letter to that volume's root, the same deep below MAX_PATH... and above it
    WCHAR rootW[4] = {tmp[0], L':', L'\\', 0};
    WCHAR volW[MAX_PATH];
    BOOL haveVol = GetVolumeNameForVolumeMountPointW(rootW, volW, _countof(volW));
    CHECK(haveVol);
    if (haveVol)
    {
        std::string volU8 = U8Of519(volW);
        char got[100];
        std::string root = U8Of519(rootW);
        CHECK(SalGetVolumeNameForVolumeMountPointU8(root.c_str(), got, sizeof(got)) && volU8 == got);
        std::string rootExt = "\\\\?\\" + root;
        CHECK(SalGetVolumeNameForVolumeMountPointU8(rootExt.c_str(), got, sizeof(got)) && volU8 == got);
        // too small for the name: refused, ""
        char small[20] = "x";
        SetLastError(0);
        CHECK(!SalGetVolumeNameForVolumeMountPointU8(root.c_str(), small, sizeof(small)) && small[0] == 0 &&
              GetLastError() == ERROR_INSUFFICIENT_BUFFER);
        SetLastError(0);
        CHECK(!SalGetVolumeNameForVolumeMountPointU8("C:\\\xFF\\", got, sizeof(got)) && got[0] == 0 && GetLastError() == ERROR_INVALID_NAME);
        CHECK(!SalGetVolumeNameForVolumeMountPointU8(NULL, got, sizeof(got)) && got[0] == 0);
        // a plain folder is not a mount point
        std::string plain = U8Of519(baseDisp + L"\\" + deep1 + L"\\");
        CHECK(!SalGetVolumeNameForVolumeMountPointU8(plain.c_str(), got, sizeof(got)) && got[0] == 0);

        std::wstring target = std::wstring(L"\\??\\") + (volW + 4); // "\\?\Volume{...}\" -> "\??\Volume{...}\"
        std::wstring jName = L"Z\x00E1lohy";
        std::wstring j1 = base + L"\\" + jName;
        std::wstring j2 = base + L"\\" + deep1 + L"\\" + deep2 + L"\\" + jName;
        BOOL made1 = MakeJunction519(j1, target);
        BOOL made2 = MakeJunction519(j2, target);
        CHECK(made1 && made2);
        if (made1)
        {
            std::string mp = U8Of519(baseDisp + L"\\" + jName + L"\\");
            CHECK(mp.size() < MAX_PATH);
            CHECK(SalGetVolumeNameForVolumeMountPointU8(mp.c_str(), got, sizeof(got)) && volU8 == got);
            char viaA[100];
            if (GetACP() != CP_UTF8)
                CHECK(!GetVolumeNameForVolumeMountPointA(mp.c_str(), viaA, sizeof(viaA))); // the defect
            // the link only - never a recursive delete through it
            RemoveDirectoryW(j1.c_str());
        }
        if (made2)
        {
            std::wstring mpW = baseDisp + L"\\" + deep1 + L"\\" + deep2 + L"\\" + jName + L"\\";
            CHECK(mpW.size() >= MAX_PATH);
            std::string mp = U8Of519(mpW);
            CHECK(SalGetVolumeNameForVolumeMountPointU8(mp.c_str(), got, sizeof(got)) && volU8 == got);
            RemoveDirectoryW(j2.c_str());
        }
        CHECK(GetFileAttributesW(j1.c_str()) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW(j2.c_str()) == INVALID_FILE_ATTRIBUTES);
    }

    // clean up: the files, then the folders (no junction is left - checked above)
    for (const std::wstring& f : files)
        DeleteFileW((base + f).c_str());
    RemoveDirectoryW((base + L"\\" + deep1 + L"\\" + deep2).c_str());
    RemoveDirectoryW((base + L"\\" + deep1).c_str());
    CHECK(RemoveDirectoryW(base.c_str()));
}
