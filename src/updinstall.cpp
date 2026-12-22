// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <winhttp.h>
#include <wintrust.h>
#include <softpub.h>
#include <bcrypt.h>
#include <tlhelp32.h>
#include <netlistmgr.h>

#include "mainwnd.h"
#include "updinstall.h"
#include "updhttp.h"

// feature 420: wintrust.dll and bcrypt.dll are delay-loaded (sal_base.props); they are loaded
// only when a downloaded installer is verified
#pragma comment(lib, "wintrust.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "version.lib")

// stored values (contracts/stored-state.md), in the key of feature 123
static const WCHAR* const UPDINST_VAL_LEVEL = L"Update Level";
static const WCHAR* const UPDINST_VAL_VERSION = L"Install Version";
static const WCHAR* const UPDINST_VAL_DIGEST = L"Install Digest";
static const WCHAR* const UPDINST_VAL_SOURCE = L"Install Source";
static const WCHAR* const UPDINST_VAL_TEST = L"Install Test";
static const WCHAR* const UPDINST_VAL_LAUNCHES = L"Install Launches";
static const WCHAR* const UPDINST_VAL_CONFIRMED = L"Install Confirmed"; // round 6: Launches at the last confirmation
static const WCHAR* const UPDINST_VAL_REFUSED = L"Download Refused"; // a version whose installer was not ours

// the uninstall entry of the installer (setup/tandemcommander.iss, AppId)
static const WCHAR* const UPDINST_UNINSTALL_KEY =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{35C0B0DC-DB73-429C-AAA8-FBC41C937F66}_is1";

// the download (contracts/download-and-verification.md D2)
#define UPDDL_STEP_MS 30000        // no progress of one step for this long fails the download
#define UPDDL_TOTAL_MS (15 * 60000) // the whole download
#define UPDDL_BUFFER (64 * 1024)

#define UPDINST_MAX_FOLDER 1024 // characters of the updates folder (a longer one is refused)

//
// ****************************************************************************
// registry
//

static BOOL UpdiReadDword(HKEY key, const WCHAR* name, DWORD* value)
{
    DWORD type = 0, data = 0, size = sizeof(data);
    if (NOHANDLES(RegQueryValueExW(key, name, NULL, &type, (BYTE*)&data, &size)) != ERROR_SUCCESS ||
        type != REG_DWORD || size != sizeof(data))
        return FALSE;
    *value = data;
    return TRUE;
}

// a short printable ASCII text value; anything else is "absent"
static BOOL UpdiReadText(HKEY key, const WCHAR* name, char* text, int textSize)
{
    WCHAR data[80];
    DWORD type = 0;
    DWORD size = sizeof(data) - sizeof(WCHAR);
    if (NOHANDLES(RegQueryValueExW(key, name, NULL, &type, (BYTE*)data, &size)) != ERROR_SUCCESS ||
        type != REG_SZ || (size % sizeof(WCHAR)) != 0)
        return FALSE;
    int len = (int)(size / sizeof(WCHAR));
    data[len] = 0;
    len = (int)wcslen(data);
    if (len >= textSize)
        return FALSE;
    for (int i = 0; i < len; i++)
    {
        if (data[i] < 0x20 || data[i] >= 0x7F)
            return FALSE;
        text[i] = (char)data[i];
    }
    text[len] = 0;
    return TRUE;
}

static void UpdiWriteText(HKEY key, const WCHAR* name, const char* text)
{
    WCHAR data[80];
    int len = (int)strlen(text);
    if (len >= _countof(data))
        return;
    for (int i = 0; i <= len; i++)
        data[i] = (WCHAR)(unsigned char)text[i];
    NOHANDLES(RegSetValueExW(key, name, 0, REG_SZ, (const BYTE*)data, (DWORD)((len + 1) * sizeof(WCHAR))));
}

static void UpdiWriteDword(HKEY key, const WCHAR* name, DWORD value)
{
    NOHANDLES(RegSetValueExW(key, name, 0, REG_DWORD, (const BYTE*)&value, sizeof(value)));
}

CSalUpdLevel UpdInstall_GetLevel()
{
    HKEY key;
    DWORD value = 0;
    BOOL present = FALSE;
    if (UpdateCheck_OpenStateKey(FALSE, &key))
    {
        present = UpdiReadDword(key, UPDINST_VAL_LEVEL, &value);
        NOHANDLES(RegCloseKey(key));
    }
    return SalUpdLevelFromStored(present, value);
}

void UpdInstall_SetLevel(CSalUpdLevel level)
{
    HKEY key;
    if (UpdateCheck_OpenStateKey(TRUE, &key))
    {
        UpdiWriteDword(key, UPDINST_VAL_LEVEL, (DWORD)level);
        NOHANDLES(RegCloseKey(key));
    }
}

BOOL UpdInstall_LoadArm(CSalUpdArm* arm)
{
    memset(arm, 0, sizeof(*arm));
    HKEY key;
    if (!UpdateCheck_OpenStateKey(FALSE, &key))
        return FALSE;
    char text[80];
    DWORD source = 0, test = 0, launches = 0;
    BOOL ok = UpdiReadText(key, UPDINST_VAL_VERSION, text, sizeof(text)) &&
              SalUpdParseVersion(text, -1, FALSE, &arm->Version) &&
              UpdiReadText(key, UPDINST_VAL_DIGEST, text, sizeof(text)) && SalUpdParseDigestHex(text, arm->Digest) &&
              UpdiReadDword(key, UPDINST_VAL_SOURCE, &source) &&
              (source == SALUPD_ARM_USER || source == SALUPD_ARM_AUTOMATIC || source == SALUPD_ARM_OFFERED) &&
              UpdiReadDword(key, UPDINST_VAL_TEST, &test) && test <= 1 &&
              UpdiReadDword(key, UPDINST_VAL_LAUNCHES, &launches);
    NOHANDLES(RegCloseKey(key));
    if (!ok)
    {
        memset(arm, 0, sizeof(*arm)); // a partial or invalid arm is no arm
        return FALSE;
    }
    arm->Present = TRUE;
    arm->Source = source;
    arm->Test = test != 0;
    arm->Launches = launches;
    DWORD confirmed = 0; // round 6: optional (missing: never confirmed after a launch)
    HKEY key2;
    if (UpdateCheck_OpenStateKey(FALSE, &key2))
    {
        if (!UpdiReadDword(key2, UPDINST_VAL_CONFIRMED, &confirmed))
            confirmed = 0;
        NOHANDLES(RegCloseKey(key2));
    }
    arm->ConfirmedAt = confirmed <= launches ? confirmed : launches;
    return TRUE;
}

static void UpdiSaveArm(const CSalUpdArm& arm)
{
    char version[SALUPD_VERSION_TEXT_MAX];
    char digest[2 * SALUPD_DIGEST_BYTES + 1];
    HKEY key;
    if (!SalUpdFormatVersion(arm.Version, version, sizeof(version)) ||
        !SalUpdFormatDigestHex(arm.Digest, digest, sizeof(digest)) || !UpdateCheck_OpenStateKey(TRUE, &key))
        return;
    UpdiWriteText(key, UPDINST_VAL_VERSION, version);
    UpdiWriteText(key, UPDINST_VAL_DIGEST, digest);
    UpdiWriteDword(key, UPDINST_VAL_SOURCE, arm.Source);
    UpdiWriteDword(key, UPDINST_VAL_TEST, arm.Test ? 1 : 0);
    UpdiWriteDword(key, UPDINST_VAL_LAUNCHES, arm.Launches);
    UpdiWriteDword(key, UPDINST_VAL_CONFIRMED, arm.ConfirmedAt);
    NOHANDLES(RegCloseKey(key));
}

void UpdInstall_DropArm()
{
    HKEY key;
    if (!UpdateCheck_OpenStateKey(TRUE, &key))
        return;
    NOHANDLES(RegDeleteValueW(key, UPDINST_VAL_VERSION)); // first: without it the rest is no arm
    NOHANDLES(RegDeleteValueW(key, UPDINST_VAL_DIGEST));
    NOHANDLES(RegDeleteValueW(key, UPDINST_VAL_SOURCE));
    NOHANDLES(RegDeleteValueW(key, UPDINST_VAL_TEST));
    NOHANDLES(RegDeleteValueW(key, UPDINST_VAL_LAUNCHES));
    NOHANDLES(RegDeleteValueW(key, UPDINST_VAL_CONFIRMED));
    NOHANDLES(RegCloseKey(key));
}

// review NOTE: the version whose downloaded installer failed the signer / signature / version check
static void UpdiSetRefused(const CSalUpdVersion& version)
{
    char text[SALUPD_VERSION_TEXT_MAX];
    HKEY key;
    if (SalUpdFormatVersion(version, text, sizeof(text)) && UpdateCheck_OpenStateKey(TRUE, &key))
    {
        UpdiWriteText(key, UPDINST_VAL_REFUSED, text);
        NOHANDLES(RegCloseKey(key));
    }
}

static BOOL UpdiIsRefused(const CSalUpdVersion& version)
{
    HKEY key;
    if (!UpdateCheck_OpenStateKey(FALSE, &key))
        return FALSE;
    char text[80];
    CSalUpdVersion v;
    BOOL refused = UpdiReadText(key, UPDINST_VAL_REFUSED, text, sizeof(text)) && SalUpdParseVersion(text, -1, FALSE, &v) &&
                   SalUpdVersionCompare(v, version) == 0;
    NOHANDLES(RegCloseKey(key));
    return refused;
}

BOOL UpdInstall_ArmHonoured(const CSalUpdArm& arm)
{
    CUpdateState state;
    UpdateCheck_LoadState(&state);
    return SalUpdArmHonoured(arm, state.CheckAtStartup, UpdInstall_GetLevel(), UpdateTestMode);
}

void UpdInstall_OnSettingsChanged()
{
    CSalUpdArm arm;
    if (UpdInstall_LoadArm(&arm) && arm.Source == SALUPD_ARM_AUTOMATIC && !UpdInstall_ArmHonoured(arm))
    {
        TRACE_I("UpdInstall: the settings no longer allow the automatic arm - dropped");
        UpdInstall_DropArm();
    }
}

//
// ****************************************************************************
// the installation and the connection
//

static BOOL UpdiEligibleKnown = FALSE;
static BOOL UpdiInstalled = FALSE; // installed by the installer (its uninstall entry names the program's folder)
static BOOL UpdiNotifyOnly = FALSE; // feature 534: ... but its updates are the administrator's
static BOOL UpdiEligible = FALSE;  // installed and not notify only
static BOOL UpdiAllUsers = FALSE;

// reads InstallLocation of the uninstall entry under 'root'\'subkey'; TRUE when it names 'folderU8'
static BOOL UpdiEntryNamesFolder(HKEY root, const WCHAR* subkey, REGSAM view, const char* folderU8)
{
    HKEY key;
    if (NOHANDLES(RegOpenKeyExW(root, subkey, 0, KEY_READ | view, &key)) != ERROR_SUCCESS)
        return FALSE;
    WCHAR location[1100];
    DWORD type = 0;
    DWORD size = sizeof(location) - sizeof(WCHAR);
    LONG res = NOHANDLES(RegQueryValueExW(key, L"InstallLocation", NULL, &type, (BYTE*)location, &size));
    NOHANDLES(RegCloseKey(key));
    if (res != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ) || (size % sizeof(WCHAR)) != 0)
        return FALSE; // also a value too long for the buffer: refused, never cut
    location[size / sizeof(WCHAR)] = 0;
    int len = (int)wcslen(location);
    while (len > 3 && location[len - 1] == L'\\') // Inno writes the folder with a trailing backslash
        location[--len] = 0;
    char locationU8[4 * _countof(location)];
    if (len == 0 || SalWToU8(location, -1, locationU8, sizeof(locationU8)) <= 0)
        return FALSE;
    return SalPathEqualOrdinalCI(locationU8, folderU8);
}

// the folder of the running program, without a trailing backslash, as UTF-8
static BOOL UpdiProgramFolderU8(char* buf, int bufSize, WCHAR* exeW, int exeWSize)
{
    DWORD n = GetModuleFileNameW(NULL, exeW, exeWSize);
    if (n == 0 || n >= (DWORD)exeWSize - 1)
        return FALSE; // a path that does not fit is refused
    WCHAR folder[2048];
    lstrcpynW(folder, exeW, _countof(folder));
    WCHAR* slash = wcsrchr(folder, L'\\');
    if (slash == NULL)
        return FALSE;
    *slash = 0;
    return SalWToU8(folder, -1, buf, bufSize) > 0;
}

// Feature 534: is the user an administrator - also one whose program is not elevated? The filtered token
// of such a user keeps the Administrators group (for deny only), a standard user's token has none.
// FALSE when it cannot be told (the installation then only notifies).
static BOOL UpdiUserIsAdministrator()
{
    BOOL admin = FALSE;
    HANDLE token = NULL;
    BYTE sid[SECURITY_MAX_SID_SIZE];
    DWORD sidSize = sizeof(sid);
    if (!CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, sid, &sidSize) ||
        !NOHANDLES(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)))
        return FALSE;
    DWORD size = 0;
    GetTokenInformation(token, TokenGroups, NULL, 0, &size);
    TOKEN_GROUPS* groups = size > 0 ? (TOKEN_GROUPS*)malloc(size) : NULL;
    if (groups != NULL && GetTokenInformation(token, TokenGroups, groups, size, &size))
    {
        for (DWORD i = 0; i < groups->GroupCount && !admin; i++)
            admin = EqualSid(groups->Groups[i].Sid, sid);
    }
    free(groups);
    NOHANDLES(CloseHandle(token));
    return admin;
}

// feature 534: Windows that lets several users work at once (SalUpdMultiSessionHost)
static BOOL UpdiMultiSessionHost()
{
    typedef LONG(WINAPI * FRtlGetVersion)(OSVERSIONINFOEXW*);
    OSVERSIONINFOEXW info;
    memset(&info, 0, sizeof(info));
    info.dwOSVersionInfoSize = sizeof(info);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    FRtlGetVersion getVersion = ntdll != NULL ? (FRtlGetVersion)GetProcAddress(ntdll, "RtlGetVersion") : NULL;
    if (getVersion == NULL || getVersion(&info) != 0)
        info.wSuiteMask = 0;
    DWORD product = 0;
    if (!GetProductInfo(10, 0, 0, 0, &product))
        product = 0;
    return SalUpdMultiSessionHost(info.wSuiteMask, product);
}

// Feature 534: the one place that decides whether an installation only notifies.
// - A policy (backlog item policy-update-check-and-install) replaces the default here, in both
//   directions; the user's stored level never does.
// - An installation from an MSI never updates itself, whoever uses it: the MSI work must recognise it
//   here BEFORE the uninstall entry of the installer counts (an old entry can name the same folder).
//   Until then such a copy has no entry, so it is not eligible.
static BOOL UpdiDecideNotifyOnly(BOOL installed, BOOL allUsers)
{
    BOOL administrator = UpdiUserIsAdministrator();
    BOOL multiSession = UpdiMultiSessionHost();
#ifdef _DEBUG
    // test seam, Debug builds only: "<administrator><multi-session host>", e.g. "00", "11"
    WCHAR seam[8];
    if (GetEnvironmentVariableW(L"TC_UPDATE_PROBE_HOST", seam, _countof(seam)) == 2)
    {
        administrator = seam[0] == L'1';
        multiSession = seam[1] == L'1';
    }
#endif // _DEBUG
    BOOL notifyOnly = SalUpdNotifyOnlyDefault(installed, allUsers, administrator, multiSession);
    TRACE_I("UpdInstall: administrator " << administrator << ", multi-session host " << multiSession
                                         << ", notify only " << notifyOnly);
    return notifyOnly;
}

BOOL UpdInstall_IsNotifyOnly()
{
    UpdInstall_IsEligible(NULL); // reads the facts
    return UpdiNotifyOnly;
}

// the uninstall entry of the installer that names the program's folder
static void UpdiReadInstallation(BOOL* installed, BOOL* allUsers)
{
    *installed = FALSE;
    *allUsers = FALSE;
    char folderU8[8200];
    WCHAR exeW[2048];
    if (!UpdiProgramFolderU8(folderU8, sizeof(folderU8), exeW, _countof(exeW)))
        return;
#ifdef _DEBUG
    // test seam, Debug builds only: "ALLUSERS:<key under HKCU>" or "CURRENTUSER:<key under HKCU>"
    // stands for the uninstall entry, so that a probe can make a build tree "installed"
    WCHAR seam[600];
    DWORD seamLen = GetEnvironmentVariableW(L"TC_UPDATE_PROBE_UNINSTALL", seam, _countof(seam));
    if (seamLen > 0 && seamLen < _countof(seam))
    {
        BOOL all = wcsncmp(seam, L"ALLUSERS:", 9) == 0;
        BOOL cur = wcsncmp(seam, L"CURRENTUSER:", 12) == 0;
        if ((all || cur) &&
            UpdiEntryNamesFolder(HKEY_CURRENT_USER, seam + (all ? 9 : 12), 0, folderU8)) // portable: system read (compiled out: UpdInstall_IsEligible is FALSE in TC_PORTABLE)
        {
            *installed = TRUE;
            *allUsers = all;
        }
        TRACE_I("UpdInstall: probe seam for the installation, installed " << *installed);
        return;
    }
#endif // _DEBUG
    if (UpdiEntryNamesFolder(HKEY_LOCAL_MACHINE, UPDINST_UNINSTALL_KEY, KEY_WOW64_64KEY, folderU8))
    {
        *installed = TRUE;
        *allUsers = TRUE;
    }
    else if (UpdiEntryNamesFolder(HKEY_CURRENT_USER, UPDINST_UNINSTALL_KEY, 0, folderU8)) // portable: system read (compiled out: UpdInstall_IsEligible is FALSE in TC_PORTABLE)
        *installed = TRUE;
}

BOOL UpdInstall_IsEligible(BOOL* allUsers)
{
#ifdef TC_PORTABLE
    // feature 428 (FR-017): the portable edition never downloads or runs an installer - not even when
    // its folder happens to be an installation's folder; no uninstall entry is read
    if (allUsers != NULL)
        *allUsers = FALSE;
    return FALSE;
#endif
    if (!UpdiEligibleKnown)
    {
        UpdiEligibleKnown = TRUE;
        UpdiReadInstallation(&UpdiInstalled, &UpdiAllUsers);
        UpdiNotifyOnly = UpdiDecideNotifyOnly(UpdiInstalled, UpdiAllUsers);
        UpdiEligible = UpdiInstalled && !UpdiNotifyOnly;
        TRACE_I("UpdInstall: installed by the installer: " << UpdiInstalled << ", all users: " << UpdiAllUsers
                                                           << ", may update itself: " << UpdiEligible);
    }
    if (allUsers != NULL)
        *allUsers = UpdiAllUsers;
    return UpdiEligible;
}

BOOL UpdInstall_IsMetered()
{
#ifdef _DEBUG
    // test seam, Debug builds only
    WCHAR seam[8];
    if (GetEnvironmentVariableW(L"TC_UPDATE_PROBE_METERED", seam, _countof(seam)) > 0)
        return seam[0] == L'1';
#endif // _DEBUG
    BOOL metered = FALSE;
    INetworkCostManager* cost = NULL;
    if (SUCCEEDED(CoCreateInstance(CLSID_NetworkListManager, NULL, CLSCTX_ALL, IID_INetworkCostManager,
                                   (void**)&cost)) &&
        cost != NULL)
    {
        DWORD value = 0;
        if (SUCCEEDED(cost->GetCost(&value, NULL)))
        {
            metered = (value & (NLM_CONNECTION_COST_FIXED | NLM_CONNECTION_COST_VARIABLE |
                                NLM_CONNECTION_COST_OVERDATALIMIT | NLM_CONNECTION_COST_ROAMING)) != 0;
        }
        cost->Release();
    }
    TRACE_I("UpdInstall: metered connection: " << metered);
    return metered;
}

//
// ****************************************************************************
// the updates folder
//

// %LOCALAPPDATA%\Tandem Commander\Updates; 'create' makes it when missing
static BOOL UpdiFolder(WCHAR* buf, int bufSize, BOOL create)
{
    WCHAR base[MAX_PATH];
    if (SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, SHGFP_TYPE_CURRENT, base) != S_OK)
        return FALSE;
    if (_snwprintf_s(buf, bufSize, _TRUNCATE, L"%s\\Tandem Commander\\Updates", base) < 0)
        return FALSE; // never cut
    if (create)
    {
        WCHAR parent[MAX_PATH + 40];
        if (_snwprintf_s(parent, _countof(parent), _TRUNCATE, L"%s\\Tandem Commander", base) < 0)
            return FALSE;
        CreateDirectoryW(parent, NULL);
        CreateDirectoryW(buf, NULL);
    }
    return TRUE;
}

// <folder>\<name> for the ASCII 'name' made by salupdinstall.h
static BOOL UpdiFilePath(const char* name, WCHAR* buf, int bufSize, BOOL create)
{
    WCHAR folder[UPDINST_MAX_FOLDER];
    if (!UpdiFolder(folder, _countof(folder), create))
        return FALSE;
    WCHAR nameW[100];
    int i = 0;
    for (; name[i] != 0 && i < _countof(nameW) - 1; i++)
        nameW[i] = (WCHAR)(unsigned char)name[i];
    if (name[i] != 0)
        return FALSE;
    nameW[i] = 0;
    return _snwprintf_s(buf, bufSize, _TRUNCATE, L"%s\\%s", folder, nameW) >= 0;
}

static BOOL UpdiInstallerPath(const CSalUpdVersion& v, WCHAR* buf, int bufSize, BOOL create = FALSE)
{
    char name[SALUPD_URL_MAX];
    return SalUpdInstallerName(v, name, sizeof(name)) && UpdiFilePath(name, buf, bufSize, create);
}

static BOOL UpdiLogPath(const CSalUpdVersion& v, WCHAR* buf, int bufSize)
{
    char name[SALUPD_URL_MAX];
    return SalUpdLogName(v, name, sizeof(name)) && UpdiFilePath(name, buf, bufSize, FALSE);
}

// deletes the installer, its '.part' and its log of version 'v'
static void UpdiDeleteFiles(const CSalUpdVersion& v)
{
    WCHAR path[UPDINST_MAX_FOLDER + 100];
    if (UpdiInstallerPath(v, path, _countof(path)))
    {
        DeleteFileW(path);
        if (wcslen(path) + 5 < _countof(path))
        {
            wcscat_s(path, L".part");
            DeleteFileW(path);
        }
    }
    if (UpdiLogPath(v, path, _countof(path)))
        DeleteFileW(path);
}

//
// ****************************************************************************
// verification (contracts/download-and-verification.md D4)
//

enum CUpdVerifyResult
{
    suvOk,
    suvIo,       // missing, unreadable
    suvSize,     // larger than SALUPD_MAX_INSTALLER_BYTES
    suvHash,     // SHA-256 differs from the release record's digest
    suvUnsigned, // no valid Authenticode signature
    suvSigner,   // signed, but not with the project's certificate
    suvVersion   // the version resource names another product or version
};

static const char* UpdiVerifyName(CUpdVerifyResult r)
{
    switch (r)
    {
    case suvOk:
        return "ok";
    case suvIo:
        return "io";
    case suvSize:
        return "size";
    case suvHash:
        return "hash";
    case suvUnsigned:
        return "unsigned";
    case suvSigner:
        return "signer";
    case suvVersion:
        return "version";
    }
    return "?";
}

// SHA-256 of the whole file behind 'file' (read from its start)
static BOOL UpdiHashFile(HANDLE file, unsigned char* digest)
{
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    BOOL ok = FALSE;
    BYTE* buffer = (BYTE*)malloc(UPDDL_BUFFER);
    LARGE_INTEGER zero;
    zero.QuadPart = 0;
    if (buffer != NULL && SetFilePointerEx(file, zero, NULL, FILE_BEGIN) &&
        BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0)) &&
        BCRYPT_SUCCESS(BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0)))
    {
        ok = TRUE;
        for (;;)
        {
            DWORD read = 0;
            if (!ReadFile(file, buffer, UPDDL_BUFFER, &read, NULL))
            {
                ok = FALSE;
                break;
            }
            if (read == 0)
                break;
            if (!BCRYPT_SUCCESS(BCryptHashData(hash, buffer, read, 0)))
            {
                ok = FALSE;
                break;
            }
        }
        if (ok)
            ok = BCRYPT_SUCCESS(BCryptFinishHash(hash, digest, SALUPD_DIGEST_BYTES, 0));
    }
    if (hash != NULL)
        BCryptDestroyHash(hash);
    if (alg != NULL)
        BCryptCloseAlgorithmProvider(alg, 0);
    if (buffer != NULL)
        free(buffer);
    return ok;
}

// Authenticode: a valid signature (no network: no revocation lookup, only cached addresses) whose
// signer certificate is one of the project's (SalUpdSignerThumbprints)
static CUpdVerifyResult UpdiVerifySignature(const WCHAR* path, HANDLE file)
{
    LARGE_INTEGER zero;
    zero.QuadPart = 0;
    SetFilePointerEx(file, zero, NULL, FILE_BEGIN);
    WINTRUST_FILE_INFO fileInfo;
    memset(&fileInfo, 0, sizeof(fileInfo));
    fileInfo.cbStruct = sizeof(fileInfo);
    fileInfo.pcwszFilePath = path;
    fileInfo.hFile = file;
    WINTRUST_DATA data;
    memset(&data, 0, sizeof(data));
    data.cbStruct = sizeof(data);
    data.dwUIChoice = WTD_UI_NONE;
    data.fdwRevocationChecks = WTD_REVOKE_NONE;
    data.dwUnionChoice = WTD_CHOICE_FILE;
    data.pFile = &fileInfo;
    data.dwStateAction = WTD_STATEACTION_VERIFY;
    data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL | WTD_REVOCATION_CHECK_NONE;
    GUID action = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    LONG status = WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &action, &data);
    CUpdVerifyResult result = suvUnsigned;
    if (status == ERROR_SUCCESS)
    {
        result = suvSigner;
        CRYPT_PROVIDER_DATA* prov = WTHelperProvDataFromStateData(data.hWVTStateData);
        CRYPT_PROVIDER_SGNR* signer = prov != NULL ? WTHelperGetProvSignerFromChain(prov, 0, FALSE, 0) : NULL;
        CRYPT_PROVIDER_CERT* cert = signer != NULL ? WTHelperGetProvCertFromChain(signer, 0) : NULL;
        if (cert != NULL && cert->pCert != NULL)
        {
            BYTE thumb[32];
            DWORD thumbSize = sizeof(thumb);
            if (CertGetCertificateContextProperty(cert->pCert, CERT_SHA1_HASH_PROP_ID, thumb, &thumbSize) &&
                SalUpdSignerPinned(thumb, thumbSize))
                result = suvOk;
        }
    }
    else
        TRACE_I("UpdInstall: WinVerifyTrust failed, 0x" << std::hex << status << std::dec);
    data.dwStateAction = WTD_STATEACTION_CLOSE;
    WinVerifyTrust((HWND)INVALID_HANDLE_VALUE, &action, &data);
    return result;
}

// ProductName / ProductVersion of the first translation of the version resource
static BOOL UpdiVersionResourceOk(const WCHAR* path, const CSalUpdVersion& version)
{
    DWORD dummy = 0;
    DWORD size = GetFileVersionInfoSizeW(path, &dummy);
    if (size == 0 || size > 1024 * 1024)
        return FALSE;
    BYTE* info = (BYTE*)malloc(size);
    if (info == NULL)
        return FALSE;
    BOOL ok = FALSE;
    struct CLangCp
    {
        WORD Lang, CodePage;
    }* trans = NULL;
    UINT transLen = 0;
    if (GetFileVersionInfoW(path, 0, size, info) &&
        VerQueryValueW(info, L"\\VarFileInfo\\Translation", (LPVOID*)&trans, &transLen) && trans != NULL &&
        transLen >= sizeof(CLangCp))
    {
        WCHAR query[80];
        WCHAR* name = NULL;
        WCHAR* ver = NULL;
        UINT len = 0;
        swprintf_s(query, L"\\StringFileInfo\\%04x%04x\\ProductName", trans[0].Lang, trans[0].CodePage);
        BOOL hasName = VerQueryValueW(info, query, (LPVOID*)&name, &len) && name != NULL;
        swprintf_s(query, L"\\StringFileInfo\\%04x%04x\\ProductVersion", trans[0].Lang, trans[0].CodePage);
        BOOL hasVer = VerQueryValueW(info, query, (LPVOID*)&ver, &len) && ver != NULL;
        ok = hasName && hasVer && SalUpdInstallerVersionOk(name, ver, version);
    }
    free(info);
    return ok;
}

// Verifies the installer at 'path'. 'keepOpen' (may be NULL) receives the handle that keeps the
// file from being changed or deleted (no write / delete sharing) until the caller closes it - for
// a launch. A failure deletes the file.
static CUpdVerifyResult UpdiVerify(const WCHAR* path, const CSalUpdVersion& version, const unsigned char* digest,
                                   HANDLE* keepOpen)
{
    if (keepOpen != NULL)
        *keepOpen = NULL;
    HANDLE file = NOHANDLES(CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                                        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL));
    if (file == INVALID_HANDLE_VALUE)
        return suvIo; // nothing to delete, or somebody holds it (then it is not touched)
    CUpdVerifyResult result = suvOk;
    LARGE_INTEGER size;
    unsigned char hash[SALUPD_DIGEST_BYTES];
    if (!GetFileSizeEx(file, &size))
        result = suvIo;
    else if ((ULONGLONG)size.QuadPart > SALUPD_MAX_INSTALLER_BYTES)
        result = suvSize;
    else if (!UpdiHashFile(file, hash))
        result = suvIo;
    else if (memcmp(hash, digest, SALUPD_DIGEST_BYTES) != 0)
        result = suvHash;
    else if ((result = UpdiVerifySignature(path, file)) == suvOk && !UpdiVersionResourceOk(path, version))
        result = suvVersion;
    TRACE_I("UpdInstall: verification of the installer: " << UpdiVerifyName(result));
    if (result == suvOk && keepOpen != NULL)
        *keepOpen = file;
    else
        NOHANDLES(CloseHandle(file));
    if (result != suvOk && result != suvIo)
        DeleteFileW(path); // never run, never offered again
    return result;
}

// is a verified installer of 'release' in the updates folder?
static BOOL UpdiHasVerified(const CSalUpdRelease& release)
{
    WCHAR path[UPDINST_MAX_FOLDER + 100];
    if (!release.HasDigest || !UpdiInstallerPath(release.Version, path, _countof(path)))
        return FALSE;
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
        return FALSE;
    return UpdiVerify(path, release.Version, release.Digest, NULL) == suvOk;
}

//
// ****************************************************************************
// starting the installer (contracts/installer-launch.md)
//

static HWND UpdiWatchNotify = NULL;
static BOOL UpdiNowPreArmed = FALSE;         // Install Now: an arm of that version existed before the click
static CSalUpdVersion UpdiNowVersion = {0, 0, 0}; // Install Now: the version being installed
static unsigned char UpdiNowDigest[SALUPD_DIGEST_BYTES]; // ... and its installer's digest
static CSalUpdArm UpdiNowBefore;                          // Install Now: that arm, as it was before the click

// Review M1: TRUE while an installer of the product runs in this session (started by Install Now, the
// automatic install, the start-up completion, or by the user) - no second one is started then. A
// process of that name that cannot be examined counts as running.
static BOOL UpdiInstallerRunning()
{
    DWORD session = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &session))
        return FALSE;
    HANDLE snap = NOHANDLES(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (snap == INVALID_HANDLE_VALUE)
        return FALSE;
    BOOL running = FALSE;
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    for (BOOL more = Process32FirstW(snap, &pe); more && !running; more = Process32NextW(snap, &pe))
    {
        DWORD other = 0;
        if (SalUpdIsInstallerProcessName(pe.szExeFile) &&
            (!ProcessIdToSessionId(pe.th32ProcessID, &other) || other == session))
            running = TRUE;
    }
    NOHANDLES(CloseHandle(snap));
    if (running)
        TRACE_I("UpdInstall: an installer of the product is running");
    return running;
}

static DWORD WINAPI UpdiWatcherThread(void* param)
{
    HANDLE process = (HANDLE)param;
    WaitForSingleObject(process, INFINITE);
    DWORD code = 0;
    if (!GetExitCodeProcess(process, &code))
        code = (DWORD)-1;
    NOHANDLES(CloseHandle(process));
    TRACE_I("UpdInstall: the installer ended with " << code);
    if (code != 0 && UpdiWatchNotify != NULL)
        PostMessage(UpdiWatchNotify, WM_USER_UPDATEINSTALL_DONE, (WPARAM)code, 0);
    return 0;
}

// Starts the installer of 'version' (verified, held open by 'held', which this closes). Records the
// launch in the arm first. 'watch': a thread waits for the process and reports a failure.
static BOOL UpdiLaunch(CSalUpdLaunchKind kind, const CSalUpdVersion& version, HANDLE held, BOOL watch,
                       DWORD* error)
{
    *error = 0;
    BOOL allUsers = FALSE;
    WCHAR exe[UPDINST_MAX_FOLDER + 100];
    WCHAR log[UPDINST_MAX_FOLDER + 100];
    WCHAR folder[UPDINST_MAX_FOLDER];
    WCHAR args[SALUPD_ARGS_MAX];
    BOOL noRestart = FALSE;
#ifdef _DEBUG
    // test seam, Debug builds only: a restart after a probe's installation would appear on the
    // visible desktop
    WCHAR seam[8];
    noRestart = GetEnvironmentVariableW(L"TC_UPDATE_PROBE_NORESTART", seam, _countof(seam)) > 0;
#endif // _DEBUG
    if (!UpdInstall_IsEligible(&allUsers) || !UpdiInstallerPath(version, exe, _countof(exe)) ||
        !UpdiLogPath(version, log, _countof(log)) || !UpdiFolder(folder, _countof(folder), FALSE) ||
        !SalUpdBuildInstallerArgs(kind, allUsers, noRestart, log, args, _countof(args)) ||
        wcschr(exe, L'"') != NULL)
    {
        if (held != NULL)
            NOHANDLES(CloseHandle(held));
        *error = ERROR_INVALID_PARAMETER;
        return FALSE;
    }

    // the launch is counted BEFORE the installer starts - that stored count is what keeps an installer
    // that closed the program and was cancelled from being started again on its own (feature 422, the
    // maintainer's lock-out trap): when it cannot be stored and read back, the installer is not started
    CSalUpdArm arm;
    BOOL counted = FALSE;
    if (UpdInstall_LoadArm(&arm) && SalUpdVersionCompare(arm.Version, version) == 0)
    {
        DWORD want = arm.Launches + 1;
        arm.Launches = want;
        UpdiSaveArm(arm);
        CSalUpdArm check;
        counted = UpdInstall_LoadArm(&check) && SalUpdVersionCompare(check.Version, version) == 0 && check.Launches == want;
    }
    if (!counted)
    {
        TRACE_E("UpdInstall: the launch could not be counted - the installer is not started");
        if (held != NULL)
            NOHANDLES(CloseHandle(held));
        *error = ERROR_WRITE_FAULT;
        return FALSE;
    }

    size_t cmdSize = wcslen(exe) + wcslen(args) + 4;
    WCHAR* cmd = (WCHAR*)malloc(cmdSize * sizeof(WCHAR));
    if (cmd == NULL)
    {
        if (held != NULL)
            NOHANDLES(CloseHandle(held));
        *error = ERROR_NOT_ENOUGH_MEMORY;
        return FALSE;
    }
    swprintf_s(cmd, cmdSize, L"\"%s\" %s", exe, args);

    BOOL ok = FALSE;
#ifdef _DEBUG
    // test seams, Debug builds only: round 4 - the start fails (as when an antivirus blocks the
    // file); the probe reads what would be started
    WCHAR failSeam[8];
    WCHAR runLog[MAX_PATH];
    DWORD len = GetEnvironmentVariableW(L"TC_UPDATE_PROBE_RUNLOG", runLog, _countof(runLog));
    if (GetEnvironmentVariableW(L"TC_UPDATE_PROBE_LAUNCHFAIL", failSeam, _countof(failSeam)) > 0)
    {
        *error = ERROR_ACCESS_DENIED;
        TRACE_I("UpdInstall: probe seam - the start of the installer fails");
    }
    else if (len > 0 && len < _countof(runLog))
    {
        HANDLE f = NOHANDLES(CreateFileW(runLog, FILE_APPEND_DATA, FILE_SHARE_READ, NULL, OPEN_ALWAYS,
                                         FILE_ATTRIBUTE_NORMAL, NULL));
        if (f != INVALID_HANDLE_VALUE)
        {
            char line[4 * 2600];
            char cmdU8[4 * 2400];
            if (SalWToU8(cmd, -1, cmdU8, sizeof(cmdU8)) > 0)
            {
                _snprintf_s(line, _TRUNCATE, "%s|%s\r\n", SalUpdLaunchKindName(kind), cmdU8);
                DWORD written;
                WriteFile(f, line, (DWORD)strlen(line), &written, NULL);
            }
            NOHANDLES(CloseHandle(f));
        }
        ok = TRUE;
        TRACE_I("UpdInstall: probe seam - the installer was logged, not started");
    }
    else
#endif // _DEBUG
    {
        // Review NOTE: the installer inherits the handle that keeps its file from being written or
        // deleted (and nothing else: PROC_THREAD_ATTRIBUTE_HANDLE_LIST), so the file stays exactly the
        // verified one while the installer runs - also after this process ended (the exit) or while
        // the installer elevates itself and reads it again.
        STARTUPINFOEXW si;
        memset(&si, 0, sizeof(si));
        si.StartupInfo.cb = sizeof(si);
        PROCESS_INFORMATION pi;
        memset(&pi, 0, sizeof(pi));
        BYTE attrBuf[128];
        SIZE_T attrSize = 0;
        BOOL inherit = FALSE;
        InitializeProcThreadAttributeList(NULL, 1, 0, &attrSize);
        if (held != NULL && attrSize <= sizeof(attrBuf) &&
            SetHandleInformation(held, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT) &&
            InitializeProcThreadAttributeList((LPPROC_THREAD_ATTRIBUTE_LIST)attrBuf, 1, 0, &attrSize))
        {
            si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)attrBuf;
            inherit = UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &held,
                                                sizeof(HANDLE), NULL, NULL);
        }
        ok = CreateProcessW(exe, cmd, NULL, NULL, inherit, inherit ? EXTENDED_STARTUPINFO_PRESENT : 0, NULL, folder,
                            inherit ? &si.StartupInfo : (STARTUPINFOW*)&si.StartupInfo, &pi);
        DWORD createError = ok ? 0 : GetLastError(); // before the calls below overwrite it
        if (held != NULL) // review 2 / round 3: inheritable only for this one CreateProcessW, whatever failed
            SetHandleInformation(held, HANDLE_FLAG_INHERIT, 0);
        if (si.lpAttributeList != NULL)
            DeleteProcThreadAttributeList(si.lpAttributeList);
        if (!ok)
            *error = createError;
        else
        {
            TRACE_I("UpdInstall: the installer was started (" << SalUpdLaunchKindName(kind) << ")");
            NOHANDLES(CloseHandle(pi.hThread));
            HANDLE thread = NULL;
            if (watch)
            {
                DWORD id;
                thread = HANDLES(CreateThread(NULL, 0, UpdiWatcherThread, pi.hProcess, 0, &id));
            }
            if (thread != NULL)
                AddAuxThread(thread); // it may wait until the program is closed by the installer
            else
                NOHANDLES(CloseHandle(pi.hProcess));
        }
    }
    free(cmd);
    if (held != NULL)
        NOHANDLES(CloseHandle(held)); // only now: the file could not change until the process existed
    return ok;
}

void UpdInstall_Arm(const CSalUpdRelease& release, DWORD source)
{
    CSalUpdArm arm;
    CSalUpdArm old;
    memset(&arm, 0, sizeof(arm));
    arm.Present = TRUE;
    arm.Version = release.Version;
    memcpy(arm.Digest, release.Digest, sizeof(arm.Digest));
    arm.Source = source;
    arm.Test = UpdateTestMode;
    if (UpdInstall_LoadArm(&old) && SalUpdVersionCompare(old.Version, release.Version) == 0 &&
        old.Test == arm.Test)
    {
        arm.Launches = old.Launches; // review S1: the count is never restarted for the same version
        arm.ConfirmedAt = old.ConfirmedAt; // round 6: only a click or a Yes confirms (UpdiConfirmArm)
        if (old.Source == SALUPD_ARM_USER)
            arm.Source = SALUPD_ARM_USER; // a click is not weakened by the automatic level
        else if (old.Source == SALUPD_ARM_OFFERED && source == SALUPD_ARM_AUTOMATIC)
            arm.Source = SALUPD_ARM_OFFERED; // round 3 M1: only a click arms an offered update again
    }
    UpdiSaveArm(arm);
    TRACE_I("UpdInstall: planned, source " << arm.Source << ", test " << arm.Test);
}

static void UpdiReportRunError(HWND parent, const CSalUpdVersion& version, DWORD error)
{
    char ver[SALUPD_VERSION_TEXT_MAX];
    SalUpdFormatVersion(version, ver, sizeof(ver));
    char reason[1000];
    if (SalWToU8(GetErrorTextW(error), -1, reason, sizeof(reason)) <= 0)
        reason[0] = 0;
    char text[1500];
    _snprintf_s(text, _TRUNCATE, LoadStrU8(IDS_UPDATE_ERR_RUN), ver, reason);
    char title[200];
    lstrcpyn(title, LoadStrU8(IDS_UPDATE_INSTALL_TITLE), _countof(title));
    SalMessageBox(parent, text, title, MB_OK | MB_ICONEXCLAMATION);
}

// UX test 5: the downloaded installer is missing or is not the verified file any more (it was deleted)
static void UpdiReportDamaged(HWND parent, const CSalUpdVersion& version)
{
    char ver[SALUPD_VERSION_TEXT_MAX];
    SalUpdFormatVersion(version, ver, sizeof(ver));
    char text[1500];
    _snprintf_s(text, _TRUNCATE, LoadStrU8(IDS_UPDATE_ERR_DAMAGED), ver);
    char title[200];
    lstrcpyn(title, LoadStrU8(IDS_UPDATE_INSTALL_TITLE), _countof(title));
    SalMessageBox(parent, text, title, MB_OK | MB_ICONEXCLAMATION);
}

// Round 4 MUST: the launch of Install Now failed (it could not be started, or the installer ended
// without installing while the program runs) - the arm that existed before the click comes back with
// the new launch count (an offered update stays only offered), a click on nothing armed leaves nothing
static void UpdiRestoreArmAfterFailedNow(BOOL started)
{
    CSalUpdArm now;
    BOOL hasNow = UpdInstall_LoadArm(&now);
    if (!hasNow || SalUpdVersionCompare(now.Version, UpdiNowVersion) != 0)
        return; // another version was armed since (a newer check) - not ours to change
    BOOL keep = FALSE;
    CSalUpdArm restored = SalUpdArmAfterFailedNow(UpdiNowPreArmed, UpdiNowBefore, now, started, &keep);
    if (keep)
        UpdiSaveArm(restored);
    else
        UpdInstall_DropArm();
    TRACE_I("UpdInstall: Install Now failed - the arm " << (keep ? "is restored, source " : "is dropped")
                                                         << (keep ? restored.Source : 0));
}

// round 8 S1 / S2: the installer of 'version' did not verify - is its file still there? Then it only
// could not be read now (an antivirus or backup scan holds it; a file that is not ours was deleted by
// UpdiVerify, or will be at the next try): the arm and its count stay. Gone: the arm goes.
static BOOL UpdiInstallerStillThere(const CSalUpdVersion& version)
{
    WCHAR path[UPDINST_MAX_FOLDER + 100];
    return UpdiInstallerPath(version, path, _countof(path)) && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

int UpdInstall_InstallNow(HWND parent, const CSalUpdRelease& release)
{
    CALL_STACK_MESSAGE1("UpdInstall_InstallNow()");
    char title[200];
    lstrcpyn(title, LoadStrU8(IDS_UPDATE_INSTALL_TITLE), _countof(title));
    if (UpdiInstallerRunning()) // review M1: one installer at a time
    {
        SalMessageBox(parent, LoadStrU8(IDS_UPDATE_BUSY), title, MB_OK | MB_ICONINFORMATION);
        return UPDNOW_FAILED;
    }
    WCHAR path[UPDINST_MAX_FOLDER + 100];
    HANDLE held = NULL;
    if (!release.HasDigest || !UpdiInstallerPath(release.Version, path, _countof(path)) ||
        UpdiVerify(path, release.Version, release.Digest, &held) != suvOk)
    {
        UpdiDeleteFiles(release.Version);
        UpdiReportDamaged(parent, release.Version);
        return UPDNOW_DAMAGED;
    }
    // the arm counts the launch and lets the next start finish an installation the installer did
    // not complete after it closed the program; a failure while we still run is reported (below)
    UpdiNowPreArmed = UpdInstall_LoadArm(&UpdiNowBefore) &&
                      SalUpdVersionCompare(UpdiNowBefore.Version, release.Version) == 0;
    UpdiNowVersion = release.Version;
    memcpy(UpdiNowDigest, release.Digest, sizeof(UpdiNowDigest));
    UpdInstall_Arm(release, SALUPD_ARM_USER);
    UpdiWatchNotify = MainWindow != NULL ? MainWindow->HWindow : parent;
    DWORD error;
    if (!UpdiLaunch(sulkNow, release.Version, held, TRUE, &error))
    {
        UpdiRestoreArmAfterFailedNow(FALSE); // round 6: nothing ran
        UpdiReportRunError(parent, release.Version, error);
        return UPDNOW_FAILED;
    }
    return UPDNOW_STARTED;
}

BOOL UpdInstall_OnInstallerEnded(HWND parent, DWORD exitCode)
{
    // The installer of Install Now (or of the automatic install, or of the start-up completion) ended
    // with a failure while the program still runs - it was cancelled, the elevation was declined, or it
    // could not close the program.
    // the plan the launch made (its count raised), before it gives way to the one of before the launch
    CSalUpdArm launched;
    BOOL hasLaunched = UpdInstall_LoadArm(&launched) && SalUpdVersionCompare(launched.Version, UpdiNowVersion) == 0;
    UpdiRestoreArmAfterFailedNow(TRUE); // round 4 MUST: the click's arm gives way to the one before it
    CSalUpdArm arm;
    BOOL armed = UpdInstall_LoadArm(&arm) && SalUpdVersionCompare(arm.Version, UpdiNowVersion) == 0;
    // feature 422 (the maintainer's lock-out trap): it is never started on its own again (not now, not at a
    // start, not after a check) - an automatic plan becomes offered, and a click on nothing planned keeps
    // the launched plan offered with its count (review M1: dropped, the next check re-planned it silently)
    CSalUpdArm kept;
    if (SalUpdArmAfterInstallerFailed(armed, arm, hasLaunched, launched, &kept))
    {
        TRACE_I("UpdInstall: the installer did not install the update - planned now with source " << kept.Source);
        UpdiSaveArm(kept);
    }
    // feature 422: no question about installing at close any more - nothing installs at the exit
    char ver[SALUPD_VERSION_TEXT_MAX] = "";
    SalUpdFormatVersion(UpdiNowVersion, ver, sizeof(ver));
    char text[1500];
    _snprintf_s(text, _TRUNCATE, LoadStrU8(IDS_UPDATE_INSTALL_FAILED), ver, (unsigned)exitCode);
    char title[200];
    lstrcpyn(title, LoadStrU8(IDS_UPDATE_INSTALL_TITLE), _countof(title));
    SalMessageBox(parent, text, title, MB_OK | MB_ICONEXCLAMATION);
    // UX test 2 (item 4): the update must not just vanish - the offer comes back (Install Now / Remind Me
    // Later / Skip)
    return TRUE;
}

// round 3 NOTE: the release date of a version the program learned of (123's stored state) - the
// notification's "Released" line
static void UpdiFillPublished(CSalUpdRelease* release)
{
    CUpdateState state;
    UpdateCheck_LoadState(&state);
    if (state.HasLatest && SalUpdVersionCompare(state.Latest, release->Version) == 0)
        release->PublishedUtc = state.LatestPublished;
}

BOOL UpdInstall_GetLaunchedRelease(CSalUpdRelease* release)
{
    memset(release, 0, sizeof(*release));
    release->Version = UpdiNowVersion;
    release->HasDigest = TRUE;
    memcpy(release->Digest, UpdiNowDigest, sizeof(release->Digest));
    UpdiFillPublished(release);
    return UpdiHasVerified(*release);
}

// round 4 NOTE: Skip This Version clicked on this instance's notification while the installer of
// that version downloads - the finished download is deleted (also when the version had been skipped
// before the download started, and in a test session, which stores no skip)
static BOOL UpdiSkipClicked = FALSE;
static CSalUpdVersion UpdiSkipClickedVersion = {0, 0, 0};

void UpdInstall_NoteSkipClick(const CSalUpdVersion& version)
{
    UpdiSkipClicked = TRUE;
    UpdiSkipClickedVersion = version;
}

BOOL UpdInstall_TakeSkipClick(const CSalUpdVersion& version)
{
    BOOL clicked = UpdiSkipClicked && SalUpdVersionCompare(UpdiSkipClickedVersion, version) == 0;
    UpdiSkipClicked = FALSE;
    return clicked;
}

void UpdInstall_SkipVersion(const CSalUpdVersion& version)
{
    CSalUpdArm arm;
    if (UpdInstall_LoadArm(&arm) && SalUpdVersionCompare(arm.Version, version) == 0)
        UpdInstall_DropArm();
    UpdiDeleteFiles(version);
}

//
// ****************************************************************************
// the download worker (contracts/download-and-verification.md D2, D3)
//

struct CUpdDownloadContext
{
    HWND Notify;
    HANDLE CancelEvent; // manual-reset; signalled by a cancel, closed by the worker
    BOOL Cancelled;     // guarded by UpdiCS
    BOOL IgnoreMetered; // feature 421: Download & Install - a click downloads also on a metered connection
    CSalUpdRelease Release;
};

static CRITICAL_SECTION UpdiCS; // never deleted: a worker may outlive an exit in progress
static LONG UpdiCSInitialized = 0;
static CUpdDownloadContext* UpdiRunning = NULL; // guarded by UpdiCS
static BOOL UpdiHasDone = FALSE;                // guarded by UpdiCS
static CUpdDownloadDone UpdiDone;               // guarded by UpdiCS
static BOOL UpdiShutDown = FALSE;               // guarded by UpdiCS
static ULONGLONG UpdiReceived = 0;              // guarded by UpdiCS: bytes of the running download (421)
static HANDLE UpdiThread = NULL;                // main thread only

// feature 421: the request of Download & Install (main thread only)
static BOOL UpdiInstallRequested = FALSE;
static CSalUpdVersion UpdiInstallRequestVersion = {0, 0, 0};
static BOOL UpdiInstallRequestStarted = FALSE; // the request started the download (a cancel stops it)

static void UpdiEnsureCS()
{
    if (InterlockedCompareExchange(&UpdiCSInitialized, 1, 0) == 0)
        NOHANDLES(InitializeCriticalSection(&UpdiCS));
}

static BOOL UpdiIsCancelled(CUpdDownloadContext* ctx)
{
    NOHANDLES(EnterCriticalSection(&UpdiCS));
    BOOL c = ctx->Cancelled;
    NOHANDLES(LeaveCriticalSection(&UpdiCS));
    return c;
}

// One request of the download: opens it, sends it, waits for the headers. 'request' stays open
// for the caller. Returns the HTTP status or 0 (no answer, cancelled, timed out).
struct CUpdiHop
{
    HINTERNET Connect;
    HINTERNET Request;
    BOOL CallbackSet;
};

// FALSE when the request handle did not report its closing: a late callback may still touch
// 'async' and the read buffer, so the caller must leave them allocated (as feature 123 does)
static BOOL UpdiCloseHop(CUpdiHop* hop, CUpdAsync* async)
{
    BOOL quiet = TRUE;
    if (hop->Request != NULL)
    {
        WinHttpCloseHandle(hop->Request);
        if (hop->CallbackSet)
            quiet = WaitForSingleObject(async->Closed, 5000) == WAIT_OBJECT_0;
        ResetEvent(async->Closed);
        hop->Request = NULL;
    }
    if (hop->Connect != NULL)
    {
        WinHttpCloseHandle(hop->Connect);
        hop->Connect = NULL;
    }
    hop->CallbackSet = FALSE;
    return quiet;
}

static DWORD UpdiOpenHop(CUpdDownloadContext* ctx, HINTERNET session, CUpdAsync* async, CUpdiHop* hop,
                         const WCHAR* host, INTERNET_PORT port, BOOL secure, const WCHAR* path, BOOL first,
                         DWORD totalStart)
{
    memset(hop, 0, sizeof(*hop));
    hop->Connect = WinHttpConnect(session, host, port, 0);
    if (hop->Connect == NULL)
        return 0;
    hop->Request = WinHttpOpenRequest(hop->Connect, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                      secure ? WINHTTP_FLAG_SECURE : 0);
    if (hop->Request == NULL)
        return 0;
    // no cookie jar, no logon with the user's Windows credentials, no redirect followed by WinHTTP
    // (the program follows only the allowed ones itself)
    DWORD disable = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION | WINHTTP_DISABLE_REDIRECTS;
    DWORD_PTR context = (DWORD_PTR)async;
    if (!WinHttpSetOption(hop->Request, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof(disable)) ||
        !WinHttpSetOption(hop->Request, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context)) ||
        WinHttpSetStatusCallback(hop->Request, UpdHttpStatusCallback,
                                 WINHTTP_CALLBACK_FLAG_ALL_COMPLETIONS | WINHTTP_CALLBACK_FLAG_HANDLES,
                                 0) == WINHTTP_INVALID_STATUS_CALLBACK)
        return 0;
    hop->CallbackSet = TRUE;
    if (UpdiIsCancelled(ctx))
        return 0;
    BOOL timedOut = FALSE;
    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    DWORD stepStart = GetTickCount();
    DWORD stepMs = UPDDL_STEP_MS;
    DWORD totalLeft = UPDDL_TOTAL_MS - min(UPDDL_TOTAL_MS, GetTickCount() - totalStart);
    if (stepMs > totalLeft)
        stepMs = totalLeft;
    if (!WinHttpSendRequest(hop->Request, first ? SALUPD_DOWNLOAD_HEADERS_W : WINHTTP_NO_ADDITIONAL_HEADERS,
                            first ? (DWORD)-1L : 0, WINHTTP_NO_REQUEST_DATA, 0, 0, (DWORD_PTR)async) ||
        UpdHttpAwait(ctx->CancelEvent, async, stepStart, stepMs, &timedOut) != WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE)
        return 0;
    stepStart = GetTickCount();
    if (!WinHttpReceiveResponse(hop->Request, NULL) ||
        UpdHttpAwait(ctx->CancelEvent, async, stepStart, stepMs, &timedOut) != WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE ||
        !WinHttpQueryHeaders(hop->Request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX))
        return 0;
    return status;
}

// downloads into 'partPath', hashing; TRUE when exactly the record's bytes with its digest arrived
static BOOL UpdiDownloadBody(CUpdDownloadContext* ctx, CUpdiHop* hop, CUpdAsync* async, const WCHAR* partPath,
                             BYTE* buffer, DWORD totalStart)
{
    const CSalUpdRelease& rel = ctx->Release;
    // an announced length must be the record's size
    DWORD announced = 0;
    DWORD announcedSize = sizeof(announced);
    if (WinHttpQueryHeaders(hop->Request, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &announced, &announcedSize, WINHTTP_NO_HEADER_INDEX) &&
        (ULONGLONG)announced != rel.AssetSize)
    {
        TRACE_I("UpdInstall: the announced length is not the record's size");
        return FALSE;
    }
    HANDLE file = NOHANDLES(CreateFileW(partPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL));
    if (file == INVALID_HANDLE_VALUE)
        return FALSE;
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    BOOL ok = BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0)) &&
              BCRYPT_SUCCESS(BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0));
    ULONGLONG total = 0;
    BOOL complete = FALSE;
    while (ok)
    {
        if (GetTickCount() - totalStart >= UPDDL_TOTAL_MS)
        {
            ok = FALSE;
            break;
        }
        BOOL timedOut = FALSE;
        if (!WinHttpQueryDataAvailable(hop->Request, NULL) ||
            UpdHttpAwait(ctx->CancelEvent, async, GetTickCount(), UPDDL_STEP_MS, &timedOut) !=
                WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE)
        {
            ok = FALSE;
            break;
        }
        DWORD avail = async->Number;
        if (avail == 0)
        {
            complete = TRUE;
            break;
        }
        if (!WinHttpReadData(hop->Request, buffer, min(avail, (DWORD)UPDDL_BUFFER), NULL) ||
            UpdHttpAwait(ctx->CancelEvent, async, GetTickCount(), UPDDL_STEP_MS, &timedOut) !=
                WINHTTP_CALLBACK_STATUS_READ_COMPLETE)
        {
            ok = FALSE;
            break;
        }
        DWORD read = async->Number;
        if (read == 0)
        {
            complete = TRUE;
            break;
        }
        total += read;
        if (total > rel.AssetSize)
        {
            TRACE_I("UpdInstall: more bytes than the record's size");
            ok = FALSE;
            break;
        }
        NOHANDLES(EnterCriticalSection(&UpdiCS)); // feature 421: the notification shows the progress
        if (UpdiRunning == ctx)
            UpdiReceived = total;
        NOHANDLES(LeaveCriticalSection(&UpdiCS));
        DWORD written = 0;
        if (!WriteFile(file, buffer, read, &written, NULL) || written != read ||
            !BCRYPT_SUCCESS(BCryptHashData(hash, buffer, read, 0)))
            ok = FALSE;
    }
    unsigned char digest[SALUPD_DIGEST_BYTES];
    if (ok && complete && total == rel.AssetSize && BCRYPT_SUCCESS(BCryptFinishHash(hash, digest, sizeof(digest), 0)) &&
        memcmp(digest, rel.Digest, sizeof(digest)) == 0)
        ok = FlushFileBuffers(file);
    else
    {
        if (ok && complete)
            TRACE_I("UpdInstall: the download does not match the record (size " << total << ")");
        ok = FALSE;
    }
    if (hash != NULL)
        BCryptDestroyHash(hash);
    if (alg != NULL)
        BCryptCloseAlgorithmProvider(alg, 0);
    NOHANDLES(CloseHandle(file));
    return ok;
}

static BOOL UpdiDownload(CUpdDownloadContext* ctx)
{
    const CSalUpdRelease& rel = ctx->Release;
    WCHAR finalPath[UPDINST_MAX_FOLDER + 100];
    WCHAR partPath[UPDINST_MAX_FOLDER + 110];
    if (!UpdiInstallerPath(rel.Version, finalPath, _countof(finalPath), TRUE) ||
        _snwprintf_s(partPath, _countof(partPath), _TRUNCATE, L"%s.part", finalPath) < 0)
        return FALSE;

    // the first address: the API address of the asset (constructed from its validated number)
    WCHAR host[100] = L"api.github.com";
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    BOOL secure = TRUE;
    WCHAR* path = (WCHAR*)malloc((SALUPD_LOCATION_MAX + 2) * sizeof(WCHAR));
    WCHAR* location = (WCHAR*)malloc((SALUPD_LOCATION_MAX + 2) * sizeof(WCHAR));
    BYTE* buffer = (BYTE*)malloc(UPDDL_BUFFER);
    CUpdAsync* async = (CUpdAsync*)malloc(sizeof(CUpdAsync));
    char pathA[SALUPD_URL_MAX];
    if (path == NULL || location == NULL || buffer == NULL || async == NULL ||
        !SalUpdAssetApiPath(rel.AssetId, pathA, sizeof(pathA)))
    {
        free(path);
        free(location);
        free(buffer);
        free(async);
        return FALSE;
    }
    for (int i = 0; i <= (int)strlen(pathA); i++)
        path[i] = (WCHAR)(unsigned char)pathA[i];
#ifdef _DEBUG
    // test seam, Debug builds only: with TC_UPDATECHECK_URL (123's loopback fixture) the asset
    // comes from the same fixture server, plain HTTP; a redirect must stay on it
    WCHAR seamUrl[300];
    WCHAR seamPath[300];
    int seamPort = 0;
    BOOL seam = FALSE;
    DWORD seamLen = GetEnvironmentVariableW(L"TC_UPDATECHECK_URL", seamUrl, _countof(seamUrl));
    if (seamLen > 0 && seamLen < _countof(seamUrl) &&
        SalUpdParseLoopbackUrl(seamUrl, &seamPort, seamPath, _countof(seamPath)))
    {
        seam = TRUE;
        wcscpy_s(host, L"127.0.0.1");
        port = (INTERNET_PORT)seamPort;
        secure = FALSE;
    }
#endif // _DEBUG

    memset(async, 0, sizeof(*async));
    async->Event = NOHANDLES(CreateEventW(NULL, FALSE, FALSE, NULL));
    async->Closed = NOHANDLES(CreateEventW(NULL, TRUE, FALSE, NULL));
    HINTERNET session = NULL;
    if (async->Event != NULL && async->Closed != NULL)
    {
        session = WinHttpOpen(SALUPD_DOWNLOAD_USER_AGENT_W,
                              secure ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC);
        if (session == NULL && secure)
            session = WinHttpOpen(SALUPD_DOWNLOAD_USER_AGENT_W, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC);
    }
    BOOL ok = FALSE;
    BOOL quiet = TRUE;
    if (session != NULL)
    {
        WinHttpSetTimeouts(session, UPDDL_STEP_MS, UPDDL_STEP_MS, UPDDL_STEP_MS, UPDDL_STEP_MS);
        DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | 0x00002000 /* WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3 */;
        BOOL protocolsSet = !secure || WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));
        if (!protocolsSet)
        {
            protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
            protocolsSet = WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));
        }
        DWORD totalStart = GetTickCount();
        for (int hopNo = 0; protocolsSet && hopNo <= SALUPD_MAX_REDIRECTS && !UpdiIsCancelled(ctx); hopNo++)
        {
            CUpdiHop hop;
            DWORD status = UpdiOpenHop(ctx, session, async, &hop, host, port, secure, path, hopNo == 0, totalStart);
            TRACE_I("UpdInstall: download step " << hopNo << ", HTTP status " << status);
            if (SalUpdIsRedirectStatus(status))
            {
                DWORD size = (SALUPD_LOCATION_MAX + 1) * sizeof(WCHAR);
                BOOL hasLocation = WinHttpQueryHeaders(hop.Request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                                                       location, &size, WINHTTP_NO_HEADER_INDEX);
                if (!UpdiCloseHop(&hop, async))
                {
                    quiet = FALSE;
                    break;
                }
                if (!hasLocation)
                    break;
                BOOL allowed = FALSE;
#ifdef _DEBUG
                if (seam)
                {
                    int p = 0;
                    allowed = SalUpdParseLoopbackUrl(location, &p, path, SALUPD_LOCATION_MAX + 2) && p == seamPort;
                }
                else
#endif // _DEBUG
                {
                    allowed = SalUpdRedirectAllowed(location, host, _countof(host), path, SALUPD_LOCATION_MAX + 2);
                    port = INTERNET_DEFAULT_HTTPS_PORT;
                    secure = TRUE;
                }
                if (!allowed)
                {
                    TRACE_I("UpdInstall: a redirect to a host that is not allowed - refused");
                    break;
                }
                continue;
            }
            if (status == 200)
                ok = UpdiDownloadBody(ctx, &hop, async, partPath, buffer, totalStart);
            if (!UpdiCloseHop(&hop, async))
                quiet = FALSE;
            break;
        }
        WinHttpCloseHandle(session);
    }
    if (quiet)
    {
        if (async->Event != NULL)
            NOHANDLES(CloseHandle(async->Event));
        if (async->Closed != NULL)
            NOHANDLES(CloseHandle(async->Closed));
        free(async);
        free(buffer);
    }
    else
    {
        TRACE_E("UpdInstall: a request handle did not close; its buffers are left allocated");
        ok = FALSE;
    }
    free(path);
    free(location);
    if (ok && !UpdiIsCancelled(ctx))
        ok = MoveFileExW(partPath, finalPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    else
        ok = FALSE;
    DeleteFileW(partPath); // gone after a success too (renamed); a failure leaves nothing
    if (ok)
    {
        CUpdVerifyResult vr = UpdiVerify(finalPath, rel.Version, rel.Digest, NULL); // deletes a failure
        ok = vr == suvOk;
        // review NOTE: an installer that is not ours (another signer - e.g. after a certificate
        // rotation -, no signature, another version) is remembered, so that the daily check does
        // not download it again; a damaged download (hash, I/O) is tried again next time
        // review 2: only a signature that verified but is not the project's, or another version - a
        // failed trust check can have local causes (root certificates, the offline lookup); never in
        // test mode
        if ((vr == suvSigner || vr == suvVersion) && !UpdateTestMode)
            UpdiSetRefused(rel.Version);
    }
    return ok;
}

static unsigned UpdiDownloadBodyThread(void* param)
{
    CALL_STACK_MESSAGE1("UpdiDownloadBodyThread()");
    SetThreadNameInVCAndTrace("UpdateDownload");
    CUpdDownloadContext* ctx = (CUpdDownloadContext*)param;
    // review NOTE: the metered-connection test (a COM call) runs here, not on the main thread
    BOOL metered = FALSE;
    if (!ctx->IgnoreMetered) // feature 421: a click of Download & Install is the user's consent
    {
        HRESULT co = CoInitializeEx(NULL, COINIT_MULTITHREADED);
        metered = UpdInstall_IsMetered();
        if (SUCCEEDED(co))
            CoUninitialize();
    }
    BOOL ok = !metered && UpdiDownload(ctx);
    TRACE_I("UpdInstall: download " << (metered ? "not started (metered connection)" : ok ? "verified" : "failed"));
    NOHANDLES(EnterCriticalSection(&UpdiCS));
    HWND notify = NULL;
    if (UpdiRunning == ctx)
    {
        UpdiRunning = NULL;
        if (!UpdiShutDown && !ctx->Cancelled)
        {
            UpdiDone.Ok = ok;
            UpdiDone.Release = ctx->Release;
            UpdiHasDone = TRUE;
            notify = ctx->Notify;
        }
    }
    NOHANDLES(LeaveCriticalSection(&UpdiCS));
    if (notify != NULL)
        PostMessage(notify, WM_USER_UPDATEDOWNLOAD_DONE, 0, 0);
    NOHANDLES(CloseHandle(ctx->CancelEvent));
    free(ctx);
    return 0;
}

static unsigned UpdiDownloadEH(void* param)
{
#ifndef CALLSTK_DISABLE
    __try
    {
#endif // CALLSTK_DISABLE
        return UpdiDownloadBodyThread(param);
#ifndef CALLSTK_DISABLE
    }
    __except (CCallStack::HandleException(GetExceptionInformation()))
    {
        TRACE_I("Thread UpdateDownload: calling ExitProcess(1).");
        TerminateProcess(GetCurrentProcess(), 1);
        return 1;
    }
#endif // CALLSTK_DISABLE
}

static DWORD WINAPI UpdiDownloadThreadF(void* param)
{
#ifndef CALLSTK_DISABLE
    CCallStack stack;
#endif // CALLSTK_DISABLE
    return UpdiDownloadEH(param);
}

// '*alreadyRunning' (optional): the download of that version was already running (nothing new started)
static BOOL UpdiStartDownload(HWND mainWindow, const CSalUpdRelease& release, BOOL ignoreMetered = FALSE,
                              BOOL* alreadyRunning = NULL)
{
    UpdiEnsureCS();
    BOOL started = FALSE;
    if (alreadyRunning != NULL)
        *alreadyRunning = FALSE;
    NOHANDLES(EnterCriticalSection(&UpdiCS));
    if (UpdiRunning != NULL)
    {
        started = SalUpdVersionCompare(UpdiRunning->Release.Version, release.Version) == 0; // already on it
        if (alreadyRunning != NULL)
            *alreadyRunning = started;
    }
    else if (!UpdiShutDown)
    {
        CUpdDownloadContext* ctx = (CUpdDownloadContext*)malloc(sizeof(CUpdDownloadContext));
        if (ctx != NULL)
        {
            memset(ctx, 0, sizeof(*ctx));
            ctx->Notify = mainWindow;
            ctx->Release = release;
            ctx->IgnoreMetered = ignoreMetered;
            ctx->CancelEvent = NOHANDLES(CreateEventW(NULL, TRUE, FALSE, NULL));
            if (ctx->CancelEvent != NULL)
            {
                UpdiRunning = ctx;
                UpdiHasDone = FALSE;
                UpdiReceived = 0;
                DWORD id;
                HANDLE thread = HANDLES(CreateThread(NULL, 0, UpdiDownloadThreadF, ctx, 0, &id));
                if (thread == NULL)
                {
                    UpdiRunning = NULL;
                    NOHANDLES(CloseHandle(ctx->CancelEvent));
                    free(ctx);
                }
                else
                {
                    if (UpdiThread != NULL)
                        AddAuxThread(UpdiThread); // an earlier, finished or abandoned worker
                    UpdiThread = thread;
                    started = TRUE;
                }
            }
            else
                free(ctx);
        }
    }
    NOHANDLES(LeaveCriticalSection(&UpdiCS));
    TRACE_I("UpdInstall: download started: " << started);
    return started;
}

BOOL UpdInstall_IsDownloading()
{
    if (UpdiCSInitialized == 0)
        return FALSE;
    NOHANDLES(EnterCriticalSection(&UpdiCS));
    BOOL running = UpdiRunning != NULL;
    NOHANDLES(LeaveCriticalSection(&UpdiCS));
    return running;
}

BOOL UpdInstall_TakeDownloadResult(CUpdDownloadDone* done)
{
    if (UpdiCSInitialized == 0)
        return FALSE;
    NOHANDLES(EnterCriticalSection(&UpdiCS));
    BOOL has = UpdiHasDone;
    if (has)
    {
        *done = UpdiDone;
        UpdiHasDone = FALSE;
    }
    NOHANDLES(LeaveCriticalSection(&UpdiCS));
    return has;
}

CSalUpdAfterCheck UpdInstall_AfterCheck(HWND mainWindow, const CSalUpdRelease& release, BOOL* readyNow)
{
    CALL_STACK_MESSAGE1("UpdInstall_AfterCheck()");
    *readyNow = FALSE;
    CUpdateState state;
    UpdateCheck_LoadState(&state);
    CSalUpdLevel level = UpdInstall_GetLevel();
    BOOL eligible = UpdInstall_IsEligible(NULL);
    // the metered-connection test runs on the download worker (it is a COM call); a version whose
    // installer was refused as not ours is not downloaded again
    CSalUpdAfterCheck decision = SalUpdAfterCheck(level, state.CheckAtStartup || UpdateTestMode, eligible, FALSE, release);
    if (decision == suacDownload && !UpdateTestMode && UpdiIsRefused(release.Version))
        decision = suacNotify;
    TRACE_I("UpdInstall: after the check - level " << (int)level << ", eligible " << eligible
                                                   << ", download " << (decision == suacDownload));
    if (decision != suacDownload)
        return decision;
    // a verified installer of that version from an earlier session is used again (not in test mode:
    // its start deleted every installer, so a test always downloads)
    if (UpdiHasVerified(release))
    {
        *readyNow = TRUE;
        return decision;
    }
    if (!UpdiStartDownload(mainWindow, release))
        return suacNotify;
    return decision;
}

//
// ****************************************************************************
// feature 421: Download & Install, and what the notification and the silent install ask
//

static BOOL UpdiLastInstance(); // below

BOOL UpdInstall_IsRefused(const CSalUpdVersion& version)
{
    return UpdiIsRefused(version);
}

BOOL UpdInstall_InstallerRunning()
{
    return UpdiInstallerRunning();
}

BOOL UpdInstall_IsLastInstance()
{
    return UpdiLastInstance();
}

BOOL UpdInstall_HasVerified(const CSalUpdRelease& release)
{
    return UpdiHasVerified(release);
}

BOOL UpdInstall_DownloadInstallOffered(const CSalUpdRelease& release)
{
    return SalUpdDownloadInstallOffered(UpdInstall_IsEligible(NULL), release, UpdiIsRefused(release.Version),
                                        UpdateTestMode);
}

// stops the running download of 'version' and waits for its worker a moment (its '.part' file is
// deleted by the worker; a new download of the same version must not meet the old one's file)
static void UpdiCancelDownload(const CSalUpdVersion& version)
{
    if (UpdiCSInitialized == 0)
        return;
    BOOL cancelled = FALSE;
    NOHANDLES(EnterCriticalSection(&UpdiCS));
    if (UpdiRunning != NULL && SalUpdVersionCompare(UpdiRunning->Release.Version, version) == 0)
    {
        UpdiRunning->Cancelled = TRUE;
        SetEvent(UpdiRunning->CancelEvent);
        UpdiRunning = NULL;
        UpdiHasDone = FALSE;
        cancelled = TRUE;
    }
    NOHANDLES(LeaveCriticalSection(&UpdiCS));
    if (cancelled && UpdiThread != NULL)
    {
        WaitForSingleObject(UpdiThread, 1500); // a cancelled worker abandons its request at once
        AddAuxThread(UpdiThread);
        UpdiThread = NULL;
    }
    TRACE_I("UpdInstall: download cancelled: " << cancelled);
}

void UpdInstall_ReportDownloadFailed(HWND parent, const CSalUpdVersion& version)
{
    char ver[SALUPD_VERSION_TEXT_MAX];
    SalUpdFormatVersion(version, ver, sizeof(ver));
    char text[1500];
    _snprintf_s(text, _TRUNCATE, LoadStrU8(IDS_UPDATE_DLI_FAILED), ver);
    char title[200];
    lstrcpyn(title, LoadStrU8(IDS_UPDATE_INSTALL_TITLE), _countof(title));
    SalMessageBox(parent, text, title, MB_OK | MB_ICONEXCLAMATION);
}

int UpdInstall_DownloadAndInstall(HWND parent, HWND mainWindow, const CSalUpdRelease& release)
{
    CALL_STACK_MESSAGE1("UpdInstall_DownloadAndInstall()");
    if (!UpdInstall_DownloadInstallOffered(release))
    {
        // the button is not offered then; a race (e.g. refused meanwhile by another instance)
        UpdInstall_ReportDownloadFailed(parent, release.Version);
        return UPDDLI_FAILED;
    }
    if (UpdiInstallerRunning()) // one installer at a time (420 review M1)
    {
        char title[200];
        lstrcpyn(title, LoadStrU8(IDS_UPDATE_INSTALL_TITLE), _countof(title));
        SalMessageBox(parent, LoadStrU8(IDS_UPDATE_BUSY), title, MB_OK | MB_ICONINFORMATION);
        return UPDDLI_FAILED;
    }
    if (UpdiHasVerified(release)) // the installer is here already: nothing to download
    {
        UpdiInstallRequested = FALSE;
        int res = UpdInstall_InstallNow(parent, release);
        return res == UPDNOW_STARTED ? UPDDLI_STARTED : UPDDLI_FAILED;
    }
    BOOL already = FALSE;
    if (!UpdiStartDownload(mainWindow, release, TRUE, &already))
    {
        UpdiInstallRequested = FALSE;
        UpdInstall_ReportDownloadFailed(parent, release.Version); // another version downloads, or closing
        return UPDDLI_FAILED;
    }
    UpdiInstallRequested = TRUE;
    UpdiInstallRequestVersion = release.Version;
    UpdiInstallRequestStarted = !already;
    TRACE_I("UpdInstall: Download & Install requested, download " << (already ? "already running" : "started"));
    return UPDDLI_DOWNLOADING;
}

void UpdInstall_CancelDownloadAndInstall()
{
    if (!UpdiInstallRequested)
        return;
    UpdiInstallRequested = FALSE;
    if (UpdiInstallRequestStarted)
        UpdiCancelDownload(UpdiInstallRequestVersion);
    UpdiInstallRequestStarted = FALSE;
}

BOOL UpdInstall_IsInstallRequested(const CSalUpdVersion& version)
{
    return UpdiInstallRequested && SalUpdVersionCompare(UpdiInstallRequestVersion, version) == 0;
}

BOOL UpdInstall_TakeInstallRequest(const CSalUpdVersion& version)
{
    BOOL taken = UpdInstall_IsInstallRequested(version);
    if (taken)
    {
        UpdiInstallRequested = FALSE;
        UpdiInstallRequestStarted = FALSE;
    }
    return taken;
}

BOOL UpdInstall_GetDownloadProgress(const CSalUpdVersion& version, ULONGLONG* received, ULONGLONG* total)
{
    *received = 0;
    *total = 0;
    if (UpdiCSInitialized == 0)
        return FALSE;
    NOHANDLES(EnterCriticalSection(&UpdiCS));
    BOOL running = UpdiRunning != NULL && SalUpdVersionCompare(UpdiRunning->Release.Version, version) == 0;
    if (running)
    {
        *received = UpdiReceived;
        *total = UpdiRunning->Release.AssetSize;
    }
    NOHANDLES(LeaveCriticalSection(&UpdiCS));
    return running;
}

//
// ****************************************************************************
// start-up and exit
//


static BOOL UpdiLastInstance(); // below

void UpdInstall_OnStartupComplete(HWND mainWindow)
{
    CALL_STACK_MESSAGE1("UpdInstall_OnStartupComplete()");
    if (SALAMANDER_ROOT_REG == NULL)
        return;
    CSalUpdArm arm;
    UpdInstall_LoadArm(&arm);
    CSalUpdVersion running;
    UpdateCheck_GetInstalledVersion(&running);
    BOOL eligible = UpdInstall_IsEligible(NULL);
    BOOL notifyOnly = UpdInstall_IsNotifyOnly(); // feature 534: nothing is completed or offered, only cleaned up
    CSalUpdStartupArm decision = notifyOnly ? SalUpdStartupArmNotifyOnly(arm, UpdateTestMode, running)
                                            : SalUpdStartupArmDecision(arm, UpdInstall_ArmHonoured(arm), UpdateTestMode, running, eligible);
    // round 5: another instance runs or an installer runs (e.g. another instance's Install Now at its
    // elevation prompt) - the arm may be that one's plan
    BOOL alone = !arm.Present || (UpdiLastInstance() && !UpdiInstallerRunning());
    CUpdateState checkState; // round 4 NOTE: with the check off no offer can be shown
    UpdateCheck_LoadState(&checkState);
    if (alone) // round 5 S1: never deletes another instance's plan and installer
        decision = SalUpdStartupOfferReachable(decision, arm, checkState.CheckAtStartup, UpdateTestMode, eligible);
    TRACE_I("UpdInstall: start-up decision about the armed update: " << SalUpdStartupArmName(decision)
                                                                       << " (launches " << arm.Launches << ")");
    switch (decision)
    {
    case susaDropAll:
    case susaDone:
        UpdInstall_DropArm();
        UpdiDeleteFiles(arm.Version);
        break;
    case susaDropState:
        UpdInstall_DropArm();
        break;
    default: // susaGiveUp keeps the arm with its used-up count (review S1); susaNone, susaComplete
        break;
    }
    if (!eligible && !notifyOnly)
        return; // review: a copy not installed by the installer leaves the updates folder alone

    // leftovers of the updates folder (data-model.md, Files)
    WCHAR folder[UPDINST_MAX_FOLDER];
    WCHAR pattern[UPDINST_MAX_FOLDER + 4];
    if (UpdiFolder(folder, _countof(folder), FALSE) &&
        _snwprintf_s(pattern, _countof(pattern), _TRUNCATE, L"%s\\*", folder) >= 0)
    {
        WIN32_FIND_DATAW fd;
        HANDLE find = NOHANDLES(FindFirstFileW(pattern, &fd));
        if (find != INVALID_HANDLE_VALUE)
        {
            do
            {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
                    continue;
                char nameA[MAX_PATH];
                int i = 0;
                for (; fd.cFileName[i] != 0 && i < MAX_PATH - 1; i++)
                {
                    if (fd.cFileName[i] >= 0x80)
                        break;
                    nameA[i] = (char)fd.cFileName[i];
                }
                if (fd.cFileName[i] != 0)
                    continue; // not a name of ours
                nameA[i] = 0;
                CSalUpdVersion v;
                CSalUpdFileKind kind;
                if (SalUpdParseUpdateFileName(nameA, &v, &kind) &&
                    !SalUpdKeepUpdateFile(kind, v, running, UpdateTestMode && !notifyOnly, decision == susaComplete, arm.Version))
                {
                    WCHAR path[UPDINST_MAX_FOLDER + MAX_PATH + 2];
                    if (_snwprintf_s(path, _countof(path), _TRUNCATE, L"%s\\%s", folder, fd.cFileName) >= 0)
                        DeleteFileW(path);
                }
            } while (FindNextFileW(find, &fd));
            NOHANDLES(FindClose(find));
        }
    }

    if (decision == susaComplete)
    {
        // Only an instance alone completes: while another instance runs, the plan may be its own
        // (its automatic install waits until it is alone) and the installer would close that
        // instance's windows. And never while an installer runs (review M1). Feature 422: nothing
        // installs at the exit - a plan left waiting is completed at a later start.
        if (!UpdiLastInstance())
            TRACE_I("UpdInstall: another instance runs - the planned update waits for a start alone");
        else if (UpdiInstallerRunning())
            TRACE_I("UpdInstall: an installer runs - the armed update is not started again now");
        else
            PostMessage(mainWindow, WM_USER_UPDATEINSTALL, 0, 0); // a plan never launched: installed now
    }
    else if (decision == susaOffer)
    {
        // review 2 S1: an installer started earlier did not install it - offered, the user decides;
        // round 3 M1: and nothing installs it on its own any more (not a start, not the automatic
        // level) until the user clicks Install Now
        // round 5 MUST: it is marked offered in every case (nothing installs it silently); the offer
        // is shown only by the last instance while no installer runs - another instance's Install Now
        // that fails restores its own arm (UpdiRestoreArmAfterFailedNow)
        arm.Source = SALUPD_ARM_OFFERED;
        UpdiSaveArm(arm);
        if (!alone)
            TRACE_I("UpdInstall: an earlier installer did not install the armed update - offered, shown later");
        else
        {
            TRACE_I("UpdInstall: an earlier installer did not install the armed update - it is offered");
            PostMessage(mainWindow, WM_USER_UPDATEINSTALL, 1, 0);
        }
    }
}

void UpdInstall_CompleteArmed(HWND parent)
{
    CALL_STACK_MESSAGE1("UpdInstall_CompleteArmed()");
    CSalUpdArm arm;
    if (!UpdInstall_LoadArm(&arm) || UpdiInstallerRunning()) // review M1: checked again at this moment
        return;
    WCHAR path[UPDINST_MAX_FOLDER + 100];
    HANDLE held = NULL;
    if (!UpdiInstallerPath(arm.Version, path, _countof(path)) ||
        UpdiVerify(path, arm.Version, arm.Digest, &held) != suvOk)
    {
        if (UpdiInstallerStillThere(arm.Version)) // round 8 S2
        {
            TRACE_I("UpdInstall: the armed installer cannot be read now - the arm waits");
            return;
        }
        TRACE_I("UpdInstall: the armed installer is gone or not ours - the arm is dropped");
        UpdInstall_DropArm();
        UpdiDeleteFiles(arm.Version);
        return;
    }
    TRACE_I("UpdInstall: completing a planned update never launched");
    UpdiNowVersion = arm.Version;
    memcpy(UpdiNowDigest, arm.Digest, sizeof(UpdiNowDigest));
    UpdiNowPreArmed = TRUE; // armed before: a failure keeps it, offered (and counts its launch)
    UpdiNowBefore = arm;
    UpdiWatchNotify = MainWindow != NULL ? MainWindow->HWindow : parent;
    DWORD error;
    if (!UpdiLaunch(sulkNow, arm.Version, held, TRUE, &error))
    {
        UpdiRestoreArmAfterFailedNow(FALSE); // round 6: nothing ran - the plan stays confirmed (the next start)
        UpdiReportRunError(parent, arm.Version, error);
    }
}

// TRUE when no other process of this executable runs in this session (an inaccessible one of the
// session counts as running: the exit must not close a window the user still has)
static BOOL UpdiLastInstance()
{
    WCHAR exe[2048];
    DWORD n = GetModuleFileNameW(NULL, exe, _countof(exe));
    if (n == 0 || n >= _countof(exe) - 1)
        return FALSE;
    char exeU8[8200];
    if (SalWToU8(exe, -1, exeU8, sizeof(exeU8)) <= 0)
        return FALSE;
    const WCHAR* exeName = wcsrchr(exe, L'\\');
    exeName = exeName != NULL ? exeName + 1 : exe;
    DWORD self = GetCurrentProcessId();
    DWORD session = 0;
    if (!ProcessIdToSessionId(self, &session))
        return FALSE;
    HANDLE snap = NOHANDLES(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (snap == INVALID_HANDLE_VALUE)
        return FALSE;
    BOOL last = TRUE;
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    for (BOOL more = Process32FirstW(snap, &pe); more && last; more = Process32NextW(snap, &pe))
    {
        DWORD otherSession = 0;
        if (pe.th32ProcessID == self || CompareStringOrdinal(pe.szExeFile, -1, exeName, -1, TRUE) != CSTR_EQUAL ||
            !ProcessIdToSessionId(pe.th32ProcessID, &otherSession) || otherSession != session)
            continue;
        HANDLE process = NOHANDLES(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID));
        if (process == NULL)
        {
            last = FALSE;
            continue;
        }
        WCHAR other[2048];
        DWORD otherLen = _countof(other);
        char otherU8[8200];
        if (!QueryFullProcessImageNameW(process, 0, other, &otherLen) ||
            SalWToU8(other, -1, otherU8, sizeof(otherU8)) <= 0 || SalPathEqualOrdinalCI(otherU8, exeU8))
            last = FALSE;
        NOHANDLES(CloseHandle(process));
    }
    NOHANDLES(CloseHandle(snap));
    return last;
}

// feature 422: the exit never starts an installer (420's UpdInstall_PrepareExit / UpdInstall_RunAtExit are
// gone): an update not installed while the program ran is completed at the next start (OnStartupComplete)

BOOL UpdInstall_GetArmedRelease(CSalUpdRelease* release)
{
    CSalUpdArm arm;
    memset(release, 0, sizeof(*release));
    if (!UpdInstall_LoadArm(&arm))
        return FALSE;
    release->Version = arm.Version;
    release->HasDigest = TRUE;
    memcpy(release->Digest, arm.Digest, sizeof(release->Digest));
    UpdiFillPublished(release);
    WCHAR path[UPDINST_MAX_FOLDER + 100];
    if (!UpdiInstallerPath(arm.Version, path, _countof(path)))
        return FALSE;
    CUpdVerifyResult vr = GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES ? suvIo : UpdiVerify(path, arm.Version, arm.Digest, NULL);
    if (vr == suvOk)
        return TRUE;
    // gone, or not ours any more (UpdiVerify deleted it): the arm goes; round 3 NOTE: a file that
    // only could not be read now (e.g. held by an antivirus) keeps the arm and its count
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES)
        UpdInstall_DropArm();
    return FALSE;
}

void UpdInstall_Shutdown()
{
    // The main window is being destroyed (feature 422: nothing is installed at the exit)
    UpdiWatchNotify = NULL;
    if (UpdiCSInitialized == 0)
        return;
    NOHANDLES(EnterCriticalSection(&UpdiCS));
    UpdiShutDown = TRUE;
    UpdiHasDone = FALSE;
    if (UpdiRunning != NULL)
    {
        UpdiRunning->Cancelled = TRUE;
        SetEvent(UpdiRunning->CancelEvent);
        UpdiRunning = NULL;
    }
    NOHANDLES(LeaveCriticalSection(&UpdiCS));
    // a cancelled worker abandons its request at once; the exit never waits for the network
    if (UpdiThread != NULL)
    {
        WaitForSingleObject(UpdiThread, 1500);
        AddAuxThread(UpdiThread);
        UpdiThread = NULL;
    }
}
