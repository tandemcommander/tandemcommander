// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcconfig.cpp - load / save of the Git Client's settings (contracts/gitclient-storage.md).
// Text values (paths, patterns) are stored as UTF-8 bytes in REG_BINARY values: the registry
// interface's REG_SZ is code-page text and would best-fit a name outside the code page.

#include "precomp.h"
#include "gcconfig.h"
#include "gcprocess.h" // GcExact

CGcConfig GcConfig;
SRWLOCK GcConfigLock = SRWLOCK_INIT;

CGcConfig GcConfigGet()
{
    AcquireSRWLockShared(&GcConfigLock);
    CGcConfig c = GcConfig;
    ReleaseSRWLockShared(&GcConfigLock);
    return c;
}

void GcConfigChange(const std::function<void(CGcConfig&)>& change)
{
    AcquireSRWLockExclusive(&GcConfigLock);
    change(GcConfig);
    ReleaseSRWLockExclusive(&GcConfigLock);
}

static bool GcSameRepo(const CGcRepoSettings& r, const std::string& identity, const std::wstring& path)
{
    if (!identity.empty() && !r.Identity.empty())
        return identity == r.Identity;
    return _wcsicmp(r.Path.c_str(), path.c_str()) == 0;
}

CGcRepoSettings GcRepoSettingsGet(const std::string& identity, const std::wstring& path)
{
    CGcRepoSettings s;
    s.Path = path;
    s.Identity = identity;
    AcquireSRWLockShared(&GcConfigLock);
    for (auto& r : GcConfig.Recent)
        if (GcSameRepo(r, identity, path))
        {
            s = r;
            s.Path = path;
            if (!identity.empty())
                s.Identity = identity;
            break;
        }
    ReleaseSRWLockShared(&GcConfigLock);
    return s;
}

void GcRepoTouch(const CGcRepoSettings& sIn)
{
    CGcRepoSettings s = sIn;
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    s.LastUse = ((unsigned long long)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    AcquireSRWLockExclusive(&GcConfigLock);
    auto& list = GcConfig.Recent;
    // 460 (review MUST-1): the sidebar's fold state changes only through GcRepoSetSidebar - a copy
    // of the settings taken earlier (another window of the same repository, the trust box) keeps
    // the stored one; the caller's value counts only for a repository without an entry
    for (const CGcRepoSettings& r : list)
        if (GcSameRepo(r, s.Identity, s.Path))
        {
            s.Sidebar = r.Sidebar;
            break;
        }
    // 455 H5: every entry of the repository goes - the same identity, or the same path with
    // another identity (a folder re-cloned in place) - one entry per path
    for (size_t i = 0; i < list.size();)
        if (GcSameRepo(list[i], s.Identity, s.Path) || SalGitRecentSame(list[i].Identity, list[i].Path, s.Identity, s.Path))
            list.erase(list.begin() + i);
        else
            i++;
    list.insert(list.begin(), s);
    int max = GcConfig.Options.RecentSize;
    if (max < 1 || max > GC_RECENT_MAX)
        max = GC_RECENT_MAX;
    if ((int)list.size() > max)
        list.resize(max);
    ReleaseSRWLockExclusive(&GcConfigLock);
}

bool GcRepoSetSidebar(const std::string& identity, const std::wstring& path, const std::string& state)
{
    bool found = false;
    AcquireSRWLockExclusive(&GcConfigLock);
    for (CGcRepoSettings& r : GcConfig.Recent)
        if (GcSameRepo(r, identity, path))
        {
            r.Sidebar = state;
            found = true;
            break;
        }
    ReleaseSRWLockExclusive(&GcConfigLock);
    return found;
}

bool GcRepoForget(const std::string& identity, const std::wstring& path)
{
    bool found = false;
    AcquireSRWLockExclusive(&GcConfigLock);
    auto& list = GcConfig.Recent;
    for (size_t i = 0; i < list.size(); i++)
        if (GcSameRepo(list[i], identity, path))
        {
            list.erase(list.begin() + i);
            found = true;
            break;
        }
    ReleaseSRWLockExclusive(&GcConfigLock);
    return found;
}

// ---------------------------------------------------------------------------
// registry helpers

static void GcGetDword(CSalamanderRegistryAbstract* r, HKEY k, const char* name, DWORD* v)
{
    DWORD d;
    if (r->GetValue(k, name, REG_DWORD, &d, sizeof(d)))
        *v = d;
}

static void GcGetInt(CSalamanderRegistryAbstract* r, HKEY k, const char* name, int* v, int lo, int hi)
{
    DWORD d;
    if (r->GetValue(k, name, REG_DWORD, &d, sizeof(d)) && (int)d >= lo && (int)d <= hi)
        *v = (int)d;
}

static void GcGetBool(CSalamanderRegistryAbstract* r, HKEY k, const char* name, BOOL* v)
{
    DWORD d;
    if (r->GetValue(k, name, REG_DWORD, &d, sizeof(d)))
        *v = d != 0;
}

static void GcSetDword(CSalamanderRegistryAbstract* r, HKEY k, const char* name, DWORD v)
{
    r->SetValue(k, name, REG_DWORD, &v, sizeof(v));
}

static bool GcGetU8(CSalamanderRegistryAbstract* r, HKEY k, const char* name, std::string* v)
{
    DWORD size = 0;
    if (!r->GetSize(k, name, REG_BINARY, size) || size > 1024 * 1024)
        return false;
    std::string s(size, '\0');
    if (size > 0 && !r->GetValue(k, name, REG_BINARY, &s[0], size))
        return false;
    *v = s;
    return true;
}

static void GcSetU8(CSalamanderRegistryAbstract* r, HKEY k, const char* name, const std::string& v)
{
    r->SetValue(k, name, REG_BINARY, v.data(), (DWORD)v.size());
}

static bool GcGetW(CSalamanderRegistryAbstract* r, HKEY k, const char* name, std::wstring* v)
{
    std::string s;
    if (!GcGetU8(r, k, name, &s))
        return false;
    *v = GcW(s);
    return true;
}

static void GcSetW(CSalamanderRegistryAbstract* r, HKEY k, const char* name, const std::wstring& v)
{
    GcSetU8(r, k, name, GcU8(v));
}

BOOL GcSaveHistoryAllowed()
{
    BOOL save = TRUE;
    int type;
    if (!SalamanderGeneral->GetConfigParameter(SALCFG_SAVEHISTORY, &save, sizeof(save), &type) || type != SALCFGTYPE_BOOL)
        save = TRUE;
    return save;
}

// ---------------------------------------------------------------------------
// load

static void GcLoadRepo(CSalamanderRegistryAbstract* r, HKEY k, CGcRepoSettings* s)
{
    GcGetW(r, k, "Path", &s->Path);
    GcGetU8(r, k, "Identity", &s->Identity);
    DWORD lo = 0, hi = 0;
    GcGetDword(r, k, "LastUseLow", &lo);
    GcGetDword(r, k, "LastUseHigh", &hi);
    s->LastUse = ((unsigned long long)hi << 32) | lo;
    GcGetDword(r, k, "Trust", &s->Trust);
    GcGetInt(r, k, "View", &s->View, 0, 1);
    GcGetInt(r, k, "BranchScope", &s->BranchScope, 0, 1);
    GcGetBool(r, k, "ShowRemotes", &s->ShowRemotes);
    GcGetInt(r, k, "Order", &s->Order, 0, 1);
    GcGetBool(r, k, "FirstParent", &s->FirstParent);
    GcGetBool(r, k, "ShowTags", &s->ShowTags);
    GcGetInt(r, k, "PullMode", &s->PullMode, 0, 3);
    GcGetBool(r, k, "StashBeforePull", &s->StashBeforePull);
    GcGetBool(r, k, "SignOff", &s->SignOff);
    GcGetBool(r, k, "PushAfterCommit", &s->PushAfterCommit);
    GcGetU8(r, k, "Protected", &s->Protected);
    GcGetU8(r, k, "NoLargeWarn", &s->NoLargeWarn);
    GcGetU8(r, k, "Sidebar", &s->Sidebar); // 460 (absent: the defaults)
}

static void GcSaveRepo(CSalamanderRegistryAbstract* r, HKEY k, const CGcRepoSettings& s)
{
    GcSetW(r, k, "Path", s.Path);
    GcSetU8(r, k, "Identity", s.Identity);
    GcSetDword(r, k, "LastUseLow", (DWORD)(s.LastUse & 0xffffffff));
    GcSetDword(r, k, "LastUseHigh", (DWORD)(s.LastUse >> 32));
    GcSetDword(r, k, "Trust", s.Trust);
    GcSetDword(r, k, "View", s.View);
    GcSetDword(r, k, "BranchScope", s.BranchScope);
    GcSetDword(r, k, "ShowRemotes", s.ShowRemotes);
    GcSetDword(r, k, "Order", s.Order);
    GcSetDword(r, k, "FirstParent", s.FirstParent);
    GcSetDword(r, k, "ShowTags", s.ShowTags);
    GcSetDword(r, k, "PullMode", s.PullMode);
    GcSetDword(r, k, "StashBeforePull", s.StashBeforePull);
    GcSetDword(r, k, "SignOff", s.SignOff);
    GcSetDword(r, k, "PushAfterCommit", s.PushAfterCommit);
    GcSetU8(r, k, "Protected", s.Protected);
    GcSetU8(r, k, "NoLargeWarn", s.NoLargeWarn);
    if (!s.Sidebar.empty())
        GcSetU8(r, k, "Sidebar", s.Sidebar); // 460
}

static void GcLoadPlacement(CSalamanderRegistryAbstract* r, HKEY k, const char* name, WINDOWPLACEMENT* p)
{
    WINDOWPLACEMENT w;
    if (r->GetValue(k, name, REG_BINARY, &w, sizeof(w)) && w.length == sizeof(w))
        *p = w;
}

void GcConfigLoad(HKEY regKey, CSalamanderRegistryAbstract* r)
{
    CGcConfig c;
    if (regKey != NULL)
    {
        GcGetDword(r, regKey, "Version", &c.StoredVersion);
        HKEY k;
        if (r->OpenKey(regKey, "Options", k))
        {
            CGcOptions& o = c.Options;
            GcGetBool(r, k, "AutoRefresh", &o.AutoRefresh);
            GcGetBool(r, k, "RestoreTabs", &o.RestoreTabs);
            GcGetBool(r, k, "ConfirmHarmless", &o.ConfirmHarmless);
            GcGetInt(r, k, "RecentSize", &o.RecentSize, 1, GC_RECENT_MAX);
            GcGetBool(r, k, "AutoCloseProgress", &o.AutoCloseProgress);
            GcGetInt(r, k, "HistoryCap", &o.HistoryCap, 0, 10000000);
            GcGetBool(r, k, "CommitDate", &o.CommitDate);
            GcGetBool(r, k, "RelativeDates", &o.RelativeDates);
            GcGetInt(r, k, "DiffContext", &o.DiffContext, 0, 1000);
            GcGetBool(r, k, "DiffIgnoreWhitespace", &o.DiffIgnoreWhitespace);
            GcGetBool(r, k, "DiffShowWhitespace", &o.DiffShowWhitespace);
            GcGetInt(r, k, "DiffTabWidth", &o.DiffTabWidth, 1, 16);
            GcGetBool(r, k, "DiffSideBySide", &o.DiffSideBySide);
            GcGetBool(r, k, "CommitRuler", &o.CommitRuler);
            GcGetBool(r, k, "AllowForcePush", &o.AllowForcePush);
            GcGetBool(r, k, "BackgroundFetch", &o.BackgroundFetch);
            GcGetInt(r, k, "BackgroundFetchMinutes", &o.BackgroundFetchMinutes, 1, 24 * 60);
            GcGetBool(r, k, "QuickSync", &o.QuickSync);
            GcGetBool(r, k, "FetchPrune", &o.FetchPrune);
            GcGetInt(r, k, "CredentialMode", &o.CredentialMode, 0, 1);
            int mb = (int)o.LargeFileMB;
            GcGetInt(r, k, "LargeFileMB", &mb, 0, 1024 * 1024);
            o.LargeFileMB = (unsigned long long)mb;
            GcGetInt(r, k, "SnapshotDays", &o.SnapshotDays, 1, 3650);
            GcGetInt(r, k, "SnapshotKeep", &o.SnapshotKeep, 1, 10000);
            GcGetDword(r, k, "ToolbarHidden", &o.ToolbarHidden);
            GcGetW(r, k, "GitPath", &o.GitPathOverride);
            r->CloseKey(k);
        }
        if (r->OpenKey(regKey, "Window", k))
        {
            CGcWindowState& w = c.Window;
            GcLoadPlacement(r, k, "Place", &w.Place);
            GcLoadPlacement(r, k, "DiffPlace", &w.DiffPlace);
            GcGetInt(r, k, "SidebarWidth", &w.SidebarWidth, 120, 800);
            GcGetInt(r, k, "LowerRatio", &w.LowerRatio, 100, 900);
            GcGetInt(r, k, "FilesRatio", &w.FilesRatio, 100, 900);
            GcGetInt(r, k, "StatusSplit", &w.StatusSplit, 100, 900);
            GcGetInt(r, k, "CommitBoxHeight", &w.CommitBoxHeight, 90, 600);
            GcGetU8(r, k, "Columns", &w.Columns);
            GcGetBool(r, k, "SidebarVisible", &w.SidebarVisible);
            GcGetBool(r, k, "ToolbarLabels", &w.ToolbarLabels);
            r->CloseKey(k);
        }
        if (r->OpenKey(regKey, "Recent", k))
        {
            for (int i = 0; i < GC_RECENT_MAX; i++)
            {
                char name[16];
                sprintf_s(name, "%d", i);
                HKEY rk;
                if (!r->OpenKey(k, name, rk))
                    break;
                CGcRepoSettings s;
                GcLoadRepo(r, rk, &s);
                r->CloseKey(rk);
                if (!s.Path.empty())
                    c.Recent.push_back(s);
            }
            r->CloseKey(k);
            // 455 H5: a list stored with duplicates (before 455) keeps the most recent of each
            std::vector<std::pair<std::string, std::wstring>> keys;
            for (const CGcRepoSettings& s : c.Recent)
                keys.push_back({s.Identity, s.Path});
            std::vector<CGcRepoSettings> kept;
            for (int i : SalGitDedupeRecent(keys))
                kept.push_back(c.Recent[i]);
            c.Recent.swap(kept);
        }
        std::string tabs;
        if (GcGetU8(r, regKey, "OpenTabs", &tabs))
        {
            size_t p = 0;
            while (p < tabs.size())
            {
                size_t e = tabs.find('\n', p);
                std::string one = tabs.substr(p, e == std::string::npos ? std::string::npos : e - p);
                if (!one.empty())
                    c.OpenTabs.push_back(GcW(one));
                if (e == std::string::npos)
                    break;
                p = e + 1;
            }
        }
        DWORD act = 0xFFFFFFFF; // (absent: stays out of range)
        GcGetDword(r, regKey, "OpenTabsActive", &act);
        if (act < (DWORD)c.OpenTabs.size())
            c.OpenTabsActive = (int)act; // 462
        GcGetU8(r, regKey, "WarnedGitVersions", &c.WarnedGitVersions);
    }
    AcquireSRWLockExclusive(&GcConfigLock);
    GcConfig = c;
    ReleaseSRWLockExclusive(&GcConfigLock);
}

void GcConfigSave(HKEY regKey, CSalamanderRegistryAbstract* r)
{
    CGcConfig c = GcConfigGet();
    // FR-124: a later version's configuration is read but never rewritten with fewer values
    if (c.StoredVersion > GC_CONFIG_VERSION)
        return;
    GcSetDword(r, regKey, "Version", GC_CONFIG_VERSION);
    HKEY k;
    if (r->CreateKey(regKey, "Options", k))
    {
        const CGcOptions& o = c.Options;
        GcSetDword(r, k, "AutoRefresh", o.AutoRefresh);
        GcSetDword(r, k, "RestoreTabs", o.RestoreTabs);
        GcSetDword(r, k, "ConfirmHarmless", o.ConfirmHarmless);
        GcSetDword(r, k, "RecentSize", o.RecentSize);
        GcSetDword(r, k, "AutoCloseProgress", o.AutoCloseProgress);
        GcSetDword(r, k, "HistoryCap", o.HistoryCap);
        GcSetDword(r, k, "CommitDate", o.CommitDate);
        GcSetDword(r, k, "RelativeDates", o.RelativeDates);
        GcSetDword(r, k, "DiffContext", o.DiffContext);
        GcSetDword(r, k, "DiffIgnoreWhitespace", o.DiffIgnoreWhitespace);
        GcSetDword(r, k, "DiffShowWhitespace", o.DiffShowWhitespace);
        GcSetDword(r, k, "DiffTabWidth", o.DiffTabWidth);
        GcSetDword(r, k, "DiffSideBySide", o.DiffSideBySide);
        GcSetDword(r, k, "CommitRuler", o.CommitRuler);
        GcSetDword(r, k, "AllowForcePush", o.AllowForcePush);
        GcSetDword(r, k, "BackgroundFetch", o.BackgroundFetch);
        GcSetDword(r, k, "BackgroundFetchMinutes", o.BackgroundFetchMinutes);
        GcSetDword(r, k, "QuickSync", o.QuickSync);
        GcSetDword(r, k, "FetchPrune", o.FetchPrune);
        GcSetDword(r, k, "CredentialMode", o.CredentialMode);
        GcSetDword(r, k, "LargeFileMB", (DWORD)o.LargeFileMB);
        GcSetDword(r, k, "SnapshotDays", o.SnapshotDays);
        GcSetDword(r, k, "SnapshotKeep", o.SnapshotKeep);
        GcSetDword(r, k, "ToolbarHidden", o.ToolbarHidden);
        GcSetW(r, k, "GitPath", o.GitPathOverride);
        r->CloseKey(k);
    }
    if (r->CreateKey(regKey, "Window", k))
    {
        const CGcWindowState& w = c.Window;
        if (w.Place.length == sizeof(WINDOWPLACEMENT))
            r->SetValue(k, "Place", REG_BINARY, &w.Place, sizeof(w.Place));
        if (w.DiffPlace.length == sizeof(WINDOWPLACEMENT))
            r->SetValue(k, "DiffPlace", REG_BINARY, &w.DiffPlace, sizeof(w.DiffPlace));
        GcSetDword(r, k, "SidebarWidth", w.SidebarWidth);
        GcSetDword(r, k, "LowerRatio", w.LowerRatio);
        GcSetDword(r, k, "FilesRatio", w.FilesRatio);
        GcSetDword(r, k, "StatusSplit", w.StatusSplit);
        GcSetDword(r, k, "CommitBoxHeight", w.CommitBoxHeight);
        GcSetU8(r, k, "Columns", w.Columns);
        GcSetDword(r, k, "SidebarVisible", w.SidebarVisible);
        GcSetDword(r, k, "ToolbarLabels", w.ToolbarLabels);
        r->CloseKey(k);
    }
    // history-related data obey Tandem Commander's "Save history" (FR-119)
    r->DeleteKey(regKey, "Recent");
    r->DeleteValue(regKey, "OpenTabs");
    r->DeleteValue(regKey, "OpenTabsActive"); // 462
    if (GcSaveHistoryAllowed())
    {
        if (r->CreateKey(regKey, "Recent", k))
        {
            for (size_t i = 0; i < c.Recent.size() && i < GC_RECENT_MAX; i++)
            {
                char name[16];
                sprintf_s(name, "%d", (int)i);
                HKEY rk;
                if (r->CreateKey(k, name, rk))
                {
                    GcSaveRepo(r, rk, c.Recent[i]);
                    r->CloseKey(rk);
                }
            }
            r->CloseKey(k);
        }
        std::string tabs;
        for (auto& t : c.OpenTabs)
            tabs += GcU8(t) + "\n";
        if (!tabs.empty())
        {
            GcSetU8(r, regKey, "OpenTabs", tabs);
            if (c.OpenTabsActive >= 0 && c.OpenTabsActive < (int)c.OpenTabs.size())
                GcSetDword(r, regKey, "OpenTabsActive", (DWORD)c.OpenTabsActive); // 462
        }
    }
    GcSetU8(r, regKey, "WarnedGitVersions", c.WarnedGitVersions);
}

std::wstring GcRepoDataFolder(const std::string& identity)
{
    if (identity.empty())
        return std::wstring();
    WCHAR base[2048];
    if (!SalamanderGeneral->GetUserDataFolderW(SALUSERDATA_LOCAL, base, _countof(base)))
        return std::wstring();
    std::wstring dir = std::wstring(base) + L"\\Git Client";
    CreateDirectoryW(GcExact(dir).c_str(), NULL);
    dir += L"\\repos";
    CreateDirectoryW(GcExact(dir).c_str(), NULL);
    dir += L"\\" + GcW(identity);
    CreateDirectoryW(GcExact(dir).c_str(), NULL);
    DWORD a = GetFileAttributesW(GcExact(dir).c_str());
    if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY) == 0)
        return std::wstring();
    return dir;
}
