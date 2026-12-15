// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcdialogs.h - the Git window's dialogs (contracts/ui-layout.md): opening a repository (no Git,
// ownership, not a repository, trust), Clone, Initialize, the operation dialogs (branch, tag,
// stash, reset, push, pull, fetch, checkout, rename, ignore, identity, Git LFS patterns), the
// repository settings and the plug-in's Options. Built with CGcForm (gcform.h); every text from
// the string table.

#pragma once

#include "gcgit.h"

class CGcFrame;
struct CGcFileItem;
struct CGcTabRepo;

// --- opening ---

// "Git was not found / too old": TRUE when the user detected Git again and it works now
bool GcNoGitDialog(CGcFrame* f, const CGcGitInfo& g);
// Git refuses the folder (another owner): 0 cancel, 1 trusted (safe.directory written), 2 open
// this time only ('safeDir' = the value for -c safe.directory)
int GcOwnershipDialog(CGcFrame* f, const std::wstring& folder, std::wstring* safeDir, std::wstring* topOut);
// opens 'folder' with -c safe.directory=<safeDir> (this time only); 'pageSerial' as in OpenPath
void GcOpenWithSafeDir(CGcFrame* f, const std::wstring& folder, const std::wstring& safeDir, unsigned pageSerial);
// (452: "not inside a repository" shows the "New Tab" page for the folder - no box)
// adds (or activates) the tab of a discovered repository; asks about the trust findings of a
// repository opened for the first time (interactive); 'pageSerial' (452): the serial of the "New
// Tab" page the request was made on (0 = another route) - the repository takes that page's place
std::wstring GcFindingText(const CSalGitTrustFinding& fd); // a trust finding as one line
// ('watch', 493: what the scan of 'findings' read, stamped; nullptr = the first run scans again)
void GcAddRepoTab(CGcFrame* f, const CGcRepoPaths& paths, const std::wstring& safeDir, const std::vector<CSalGitTrustFinding>& findings,
                  bool interactive, unsigned pageSerial, const CGcTrustWatch* watch);

// --- File menu --- ('pageSerial' as in GcAddRepoTab: the clone's / the new repository's tab
// replaces that page when it ends)

void GcCloneDialog(CGcFrame* f, unsigned pageSerial);
// a clone that did not finish: the folder it created is removed (TRUE = removed; 458 R8-1)
bool GcCloneRemoveLeft(const CGcResult& res, bool created, const std::wstring& target);
void GcInitDialog(CGcFrame* f, const std::wstring& folder, unsigned pageSerial);

// --- operations (UI thread; the dialogs only ask, gccommands.cpp runs Git) ---

struct CGcBranchReq
{
    std::string Name;
    std::string Start; // commit / ref ("" = HEAD)
    bool Checkout = true;
};
bool GcBranchDialog(CGcFrame* f, const std::string& startOid, const std::wstring& startText, CGcBranchReq* r);

struct CGcTagReq
{
    std::string Name, Message;
    bool Push = false;
};
bool GcTagDialog(CGcFrame* f, const std::wstring& targetText, CGcTagReq* r);

struct CGcStashReq
{
    std::string Message;
    bool KeepIndex = false, Untracked = false;
};
bool GcStashDialog(CGcFrame* f, CGcStashReq* r);

// 0 soft, 1 mixed, 2 keep, 3 hard; -1 cancelled
int GcResetDialog(CGcFrame* f, const std::wstring& branch, const std::wstring& target);

struct CGcPushReq
{
    std::string Remote;
    std::string Branch;       // local branch ("" = none: tags only)
    std::string RemoteBranch; // the name on the remote
    bool SetUpstream = false, Tags = false, Force = false;
};
bool GcPushDialog(CGcFrame* f, const std::string& branch, CGcPushReq* r);
// 455 G4: the push's default remote and remote branch for 'branch'; FALSE = none known
bool GcPushDefaults(CGcTabRepo* repo, const std::string& branch, std::string* remote, std::string* remoteBranch);

struct CGcPullReq
{
    std::string Remote, Branch; // Branch "" = the upstream
    int Mode = sgpmUnset;       // CSalGitPullMode; sgpmUnset = fast-forward, else ask (Q049)
    bool Stash = false;
};
bool GcPullDialog(CGcFrame* f, CGcPullReq* r);

struct CGcFetchReq
{
    std::string Remote; // "" = all
    bool Prune = false, Tags = false;
};
bool GcFetchDialog(CGcFrame* f, CGcFetchReq* r);

// a branch / tag / ref from a list (Checkout..., Merge..., Rebase...): 'kinds' 1 local, 2 remote, 4 tags
// okId: the default button's text (0 = OK)
bool GcPickRefDialog(CGcFrame* f, int titleId, int promptId, int kinds, std::string* ref, int okId = 0);
// a new name for 'old' (branch rename) / a local name for a remote branch
bool GcNameDialog(CGcFrame* f, int titleId, int labelId, const std::string& initial, std::string* name, bool* checkbox = nullptr,
                  int checkLabelId = 0);

struct CGcIgnoreReq
{
    std::string Pattern;
    bool Exclude = false; // .git/info/exclude instead of .gitignore
};
bool GcIgnoreDialog(CGcFrame* f, const std::vector<CGcFileItem>& files, CGcIgnoreReq* r);

// sets user.name / user.email (this repository or all); TRUE when changed
bool GcIdentityDialog(CGcFrame* f);
// a Git LFS pattern ("*.psd")
bool GcLfsPatternDialog(CGcFrame* f, bool untrack, std::string* pattern);
// Repository Settings: remotes, identity, pull mode, protected branches
void GcRepoSettingsDialog(CGcFrame* f);
// Options of the plug-in (also from Plugins > Git Client > Configuration)
void GcOptionsDialog(HWND parent);
// Help > About
void GcAboutDialog(HWND parent);

// pure: is 'name' a valid branch / tag name (git check-ref-format rules)?
bool GcValidRefName(const std::string& name);
