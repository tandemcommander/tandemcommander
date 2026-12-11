// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcconfig.h - the Git Client's settings, recent repositories and per-repository answers
// (contracts/gitclient-storage.md). The core loads and saves them on the main thread through the
// registry interface; the Git windows (other threads) work on copies taken under GcConfigLock.

#pragma once

#include "../../common/salgitrules.h"

#define GC_CONFIG_VERSION 1
#define GC_RECENT_MAX 20

struct CGcRepoSettings
{
    std::wstring Path;              // top level (Windows form)
    std::string Identity;           // hex volume serial + file id ("" = unknown)
    unsigned long long LastUse = 0; // FILETIME as 64 bits
    DWORD Trust = 0;                // hash of the trust findings the user accepted (0 = none)
    int View = 1;                   // 0 File Status, 1 History
    int BranchScope = 0;            // 0 all branches, 1 current branch
    BOOL ShowRemotes = TRUE;
    int Order = 0; // 0 date order, 1 ancestor (topo) order
    BOOL FirstParent = FALSE;
    BOOL ShowTags = TRUE;
    int PullMode = 0; // when Git's configuration says nothing (Q049): 0 ask, 1 rebase, 2 fast-forward only, 3 merge
    BOOL StashBeforePull = FALSE;
    BOOL SignOff = FALSE;
    BOOL PushAfterCommit = FALSE;
    std::string Protected = SALGIT_DEFAULT_PROTECTED;
    std::string NoLargeWarn; // ";"-separated extensions not warned about
    std::string Sidebar;     // 460: the sidebar's collapsed groups (SalGitSidebarEncode); "" = never stored (defaults)
};

struct CGcOptions
{
    // General
    BOOL AutoRefresh = TRUE;
    BOOL RestoreTabs = TRUE;
    BOOL ConfirmHarmless = FALSE; // stage / unstage / checkout of a clean tree without a question
    int RecentSize = GC_RECENT_MAX;
    // 461: a clean success closes its progress window at once (FR-012; 451's ShowProgressWindow is no
    // longer read: every operation shows its window, FR-010)
    BOOL AutoCloseProgress = TRUE;
    // History
    int HistoryCap = 10000; // commits loaded before "Load more"; 0 = all
    BOOL CommitDate = TRUE; // dates: commit date (TRUE) or author date
    BOOL RelativeDates = FALSE;
    // Diff
    int DiffContext = 3;
    BOOL DiffIgnoreWhitespace = FALSE;
    BOOL DiffShowWhitespace = FALSE;
    int DiffTabWidth = 4;
    BOOL DiffSideBySide = FALSE;
    // Commit
    BOOL CommitRuler = TRUE;
    // Remotes
    BOOL AllowForcePush = TRUE; // FR-079, Q046: on by default (the lease kind only, never for protected branches)
    BOOL BackgroundFetch = FALSE;
    int BackgroundFetchMinutes = 10;
    BOOL QuickSync = FALSE; // Pull / Push / Fetch run without their dialog
    BOOL FetchPrune = TRUE;
    // Passwords (457): 0 = Git's own setup (the Git Client's store only for what the user asks it
    // to remember), 1 = the Git Client's own store only
    int CredentialMode = 0;
    // Advanced
    unsigned long long LargeFileMB = 50;
    int SnapshotDays = 30;
    int SnapshotKeep = 50;
    DWORD ToolbarHidden = 0;      // bit per toolbar button
    std::wstring GitPathOverride; // empty = find git.exe on PATH (Q001: Git must be installed)
};

struct CGcWindowState
{
    WINDOWPLACEMENT Place = {0};
    int SidebarWidth = 240;    // DIP (Rec4)
    int LowerRatio = 380;      // permille of the main area for the lower panes (History)
    int FilesRatio = 400;      // permille of the lower area for the changed files
    int StatusSplit = 500;     // permille: staged above unstaged (File Status)
    int CommitBoxHeight = 150; // DIP
    std::string Columns;       // History columns "id:width:visible;..."
    WINDOWPLACEMENT DiffPlace = {0};
    BOOL SidebarVisible = TRUE;
    BOOL ToolbarLabels = TRUE;
};

struct CGcConfig
{
    CGcOptions Options;
    CGcWindowState Window;
    std::vector<CGcRepoSettings> Recent; // newest first
    std::vector<std::wstring> OpenTabs;  // top levels to restore (462: in the strip's order)
    int OpenTabsActive = -1;             // 462: the index in OpenTabs of the tab active when saved, -1 none
    std::string WarnedGitVersions;       // ";"-separated
    DWORD StoredVersion = 0;
};

extern CGcConfig GcConfig; // guarded by GcConfigLock
extern SRWLOCK GcConfigLock;

// copies the whole configuration (any thread)
CGcConfig GcConfigGet();
// changes the configuration (any thread): 'change' runs under the lock
void GcConfigChange(const std::function<void(CGcConfig&)>& change);

// the recent entry for 'identity' / 'path' (a copy; default settings when unknown)
CGcRepoSettings GcRepoSettingsGet(const std::string& identity, const std::wstring& path);
// stores per-repository settings and moves the repository to the top of the recent list; the
// sidebar's fold state of an existing entry stays (it changes only through GcRepoSetSidebar, 460)
void GcRepoTouch(const CGcRepoSettings& s);
// 460: stores the sidebar's fold state of a repository in its recent entry (no new entry, the
// order and the last use stay); FALSE when there is no such entry
bool GcRepoSetSidebar(const std::string& identity, const std::wstring& path, const std::string& state);
// 452: forgets a repository's saved settings (its recent entry, the trust answer included);
// FALSE when there is no such entry
bool GcRepoForget(const std::string& identity, const std::wstring& path);

// main thread: the core's configuration load / save
void GcConfigLoad(HKEY regKey, CSalamanderRegistryAbstract* registry);
void GcConfigSave(HKEY regKey, CSalamanderRegistryAbstract* registry);
// main thread: Tandem Commander's Save history (SALCFG_SAVEHISTORY)
BOOL GcSaveHistoryAllowed();

// the user-data folder of one repository (created): ...\Git Client\repos\<identity>; "" if none
std::wstring GcRepoDataFolder(const std::string& identity);
