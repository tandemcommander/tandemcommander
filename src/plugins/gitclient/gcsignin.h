// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcsignin.h - feature 457: what the user sees of signing in (contracts/ui.md): the questions Git
// asks through the Git window, the Sign-In dialog of a repository and the Options Passwords page.

#pragma once

#include "gccred.h"

class CGcFrame;
class CGcForm;
struct CGcRepoCtx;

// the name of where a helper keeps passwords (contracts/ui.md, storage names)
std::wstring GcStorageName(const CSalGitCredHelper& h);

// --- the questions of Git runs (the Git window's thread) ---

// WM_GC_SIGNIN: a question arrived (it is queued and shown when no other box is open)
void GcSignInPosted(CGcFrame* f, CGcSignInRequest* req);
// the frame's timer GC_TIMER_SIGNIN: a question waits for a box to close
void GcSignInTimer(CGcFrame* f);
// the window is destroyed: queued questions are answered "no"
void GcSignInWindowDestroyed(HWND frame);
// a WM_GC_SIGNIN posted to a window that no longer exists: its request is released
void GcSignInFreeMessage(LPARAM lParam);

#define GC_TIMER_SIGNIN 13

// --- why a run failed to sign in (contracts/ui.md, failure texts) ---

struct CGcSignInFailure
{
    bool Is = false;              // a sign-in failure (the text comes before Git's own message)
    std::wstring Text;            // its sentences
    std::string Url;              // the server's URL Git named ("" = none)
    bool Button = false;          // the failure view offers Sign In... (http(s), a repository that is trusted)
    bool NamesBackground = false; // the text itself says it was the background fetch (no prefix needed)
};

// a worker's thread (it may run "git config"): 'ctx' NULL = no repository yet (a clone)
CGcSignInFailure GcSignInFailure(const CGcRepoCtx* ctx, const CGcResult& r);
// 458 (R2-5): "Not remembered: <reason>" when a password to remember or a refused mark could not be
// stored in the Git Client's store during the run ("" = nothing was lost)
std::wstring GcSignInNotRemembered(const CGcSignInOutcome& o);

// --- the Sign-In dialog of a repository (Repository Settings, the menu, a failure's button) ---

// 'tabId' 0 = the active tab; 'remoteUrl' preselects the remote with this URL (UTF-8, "" = the first)
void GcSignInDialog(CGcFrame* f, int tabId, const std::string& remoteUrl);

// --- the Options Passwords page ---

class CGcPasswordsPage
{
public:
    ~CGcPasswordsPage();
    // adds the page's fields to 'form' (after AddPage); 'firstButton' .. +4 are its button ids
    void Add(CGcForm& form, int page, int firstButton);
    // a button of the page; returns TRUE when it was one of the page's (the dialog stays open)
    bool Button(CGcForm& form, int button);
    // the page's radio choice after the dialog ended with OK
    int Mode(CGcForm& form);
    // OK: writes the held changes into the store (freshly read); FALSE = not saved (the reason was shown)
    bool Apply(HWND parent);

private:
    // Original: in the store when the page opened, O*: its key then; Path: Git's path=
    // (credential.useHttpPath), kept; Secret: a new secret (NewSecret, wiped) - SalGitCredApplyEdits
    struct CEntry : CSalGitCredEdit
    {
        unsigned long long LastUsed = 0;
        bool Refused = false;
    };
    std::vector<CEntry> Entries;
    CGcStoreState State = gcsMissing;
    std::wstring Error;
    bool Changed = false;
    bool StartNew = false; // the unreadable file is set aside at OK
    int ModeGit = -1, ModeStore = -1, List = -1, Status = -1, First = 0;
    void Read();
    void Fill(CGcForm& form);
    std::vector<int> Visible(); // indexes of the entries shown
    bool EditEntry(CGcForm& form, CEntry* e);
};
