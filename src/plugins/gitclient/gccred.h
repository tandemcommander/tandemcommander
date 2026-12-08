// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gccred.h - feature 457: how a Git run asks the Git Client for a password and uses its store.
//  - the channel: a local pipe the askpass program (tcgitaskpass.exe) connects to; only processes
//    of a running Git run's own job, of this user, carrying the run's token are answered
//    (contracts/askpass-channel.md);
//  - a sign-in session per Git run that may reach a remote (GcRun starts and ends it);
//  - the Git Client's store: credentials.dat in the user-data folder, encrypted with DPAPI for the
//    Windows account (contracts/credential-store.md).
// The pure decisions are in src/common/salgitcred.h.

#pragma once

#include "../../common/salgitcred.h"
#include "gcprocess.h"

// ---------------------------------------------------------------------------
// secrets

// overwrites and clears a string that held a secret
void GcWipe(std::string& s);
void GcWipe(std::wstring& s);
void GcWipeRecords(std::vector<CSalGitCredRecord>& recs);

// ---------------------------------------------------------------------------
// one question of a Git run, for the Git window's thread (posted as WM_GC_SIGNIN)

#define WM_GC_SIGNIN (WM_APP + 4497) // lParam = CGcSignInRequest* (a reference the handler releases)

struct CGcSignInRequest
{
    // what Git asks (the prompt's kind, security round 1 F6: the facts from the run, not the text)
    CSalGitPromptKind Kind = gapOther;
    std::string PromptText;       // cleaned for display (SalGitPromptDisplayText)
    std::string Protocol;         // http(s) questions: the request Git sent to the Git Client's helper
    std::string Host;             // with a port that is not the default; SSH: the run's host
    std::string User;             // the user name Git already has ("" = Git asks for it)
    std::string KeyFile;          // SSH passphrase
    bool HostIsRemote = true;     // the host is one of the run's remotes (else a warning line, F6)
    bool PlainHttp = false;       // "http" to another computer (a warning, no remember, F9)
    bool StoredRefused = false;   // the Git Client's store has this user's entry marked refused
    bool StoreMode = false;       // the user chose the Git Client's store
    bool OtherStorage = false;    // a helper of Git's setup keeps passwords (no remember box)
    bool ManagerGaveNone = false; // Git Credential Manager is among them and gave nothing (a note)
    std::wstring StorageName;     // its name (contracts/ui.md, storage names)
    std::wstring StoreError;      // 458 (R2-5): the Git Client's store cannot be read now (no Remember box)
    std::wstring TabTitle;
    int TabId = 0;
    // the answer (the window's thread)
    bool Ok = false;
    std::string Answer; // the secret or the user name; wiped by the owner
    bool Remember = false;
    // a user-name question asks for the password too (one dialog): Git's next password question
    // of the same run for this server and user gets it without a dialog
    std::string Password2;
    bool HasPassword2 = false;
    // the run ended, its window closed or the plug-in unloads: the dialog closes (any thread)
    std::atomic<bool> Abandoned{false};
    // set once the answer is in (the window's thread)
    HANDLE Done = NULL;
    std::atomic<long> Refs{1};
#ifdef _DEBUG
    // 458 (R7-3): the requests alive (checked at the plug-in's unload: a leaked reference stays counted)
    static inline std::atomic<long> Live{0};
#endif
    CGcSignInRequest()
    {
        Done = CreateEventW(NULL, TRUE, FALSE, NULL);
#ifdef _DEBUG
        Live++;
#endif
    }
    ~CGcSignInRequest()
    {
#ifdef _DEBUG
        Live--;
#endif
        GcWipe(Answer);
        GcWipe(Password2);
        if (Done != NULL)
            CloseHandle(Done);
    }
    void AddRef() { Refs++; }
    void Release()
    {
        if (--Refs == 0)
            delete this;
    }
};

// ---------------------------------------------------------------------------
// the session of one Git run (gcprocess.cpp)

struct CGcRun;
struct CGcResult;

class CGcCredSession;

// TRUE when 'run' may reach a remote and so gets a session (askpass, the Git Client's helper): every
// run of Git that is not a read (458, R5-1 / R8-3) but the merge tool's (R5-6) and "git credential"
bool GcCredWants(const CGcRun& run);
// starts a session (before the process is created): the token, the environment, the helper
// options; NULL when the channel cannot be used (no askpass program, the server did not start) -
// then the run gets the old behaviour (no prompts)
std::shared_ptr<CGcCredSession> GcCredBegin(const CGcRun& run);
// the variables and "-c" options of a session
void GcCredEnvironment(const std::shared_ptr<CGcCredSession>& s, std::vector<std::wstring>* vars, bool userGitAskPass,
                       bool userSshAskPass);
void GcCredArgs(const std::shared_ptr<CGcCredSession>& s, std::vector<std::wstring>* args);
// the job the process runs in is known: the session is admitted from now on (before the thread resumes);
// 'gitPid': the run's top-level Git (never ended by a refused question of a write step, 458 Q5); FALSE
// when it cannot be admitted (the run must not start)
bool GcCredAttach(const std::shared_ptr<CGcCredSession>& s, HANDLE job, DWORD gitPid);
// the process ended: the session is removed, its open dialogs close; the outcome
CGcSignInOutcome GcCredEnd(const std::shared_ptr<CGcCredSession>& s);

// the askpass program next to the plug-in ("" when it is missing)
std::wstring GcAskpassExe();
// the credential.helper value of the Git Client's own helper ("" when the program is missing)
std::string GcOwnHelperValue();
// TRUE when a foreground run can get a sign-in session (the program and the channel are there)
bool GcCredCanAsk();
// stops the channel (plug-in unload): waiting dialogs close, clients get ok=0
void GcCredServerStop();
// the Git window 'owner' closes: its requests are abandoned
void GcCredWindowClosing(HWND owner);

// ---------------------------------------------------------------------------
// the Git Client's store (contracts/credential-store.md)

enum CGcStoreState
{
    gcsMissing,    // no file yet: an empty store
    gcsOk,         // read and decrypted
    gcsUnreadable, // the file exists but cannot be read or decrypted: it is never overwritten
};

// the file's full path ("" when the user-data folder is not available)
std::wstring GcCredStorePath();
// reads the store; '*error' gets the reason for gcsUnreadable
CGcStoreState GcCredStoreRead(std::vector<CSalGitCredRecord>* recs, std::wstring* error);
// read - change - write under the store's lock (this process and others of this copy); 'change'
// returns FALSE when nothing changed (no write); FALSE when the store is unreadable or the write failed
bool GcCredStoreUpdate(const std::function<bool(std::vector<CSalGitCredRecord>& recs)>& change, std::wstring* error);
// an unreadable file is renamed aside ("credentials.dat.unreadable-<time>") and an empty store starts
bool GcCredStoreStartNew(std::wstring* error);
// the current time as a FILETIME number
unsigned long long GcCredNow();
// the user chose the Git Client's store (Options, Passwords)
bool GcCredStoreMode();
