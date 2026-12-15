// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcsignin.cpp - feature 457: the questions Git asks through the Git window, the Sign-In dialog of
// a repository and the Options Passwords page (contracts/ui.md). Every secret typed here goes into
// a buffer that is wiped (GcWipe); none is logged, and none reaches a command line.

#include "precomp.h"
#include "gcframe.h"
#include "gcform.h"
#include "gcprogress.h"
#include "gcsignin.h"
#include "gcconfig.h"

// ---------------------------------------------------------------------------
// names

std::wstring GcStorageName(const CSalGitCredHelper& h)
{
    switch (h.Kind)
    {
    case gchManager:
        return GcStr(IDS_SI_ST_MANAGER);
    case gchWincred:
        return GcStr(IDS_SI_ST_WINCRED);
    case gchStore:
        return GcFormatStr(IDS_SI_ST_STORE, (h.File.empty() ? std::wstring(L"~/.git-credentials") : GcW(h.File)).c_str());
    case gchCache:
        return GcStr(IDS_SI_ST_CACHE);
    case gchTandem:
        return GcStr(IDS_SI_ST_TANDEM);
    default:
        // 458 (R6-6): a command written into the configuration ("!f() { echo password=...; }; f") may
        // carry a secret - never shown, a fixed text instead
        if (!h.Value.empty() && h.Value[0] == '!')
            return GcStr(IDS_SI_ST_INLINE);
        // (a value is shown cleaned: it comes from a configuration file)
        return GcFormatStr(IDS_SI_ST_OTHER, GcW(SalGitDisplayText(h.Value, 300, false)).c_str());
    }
}

static std::wstring GcScopeName(const std::string& scope)
{
    if (scope == "system")
        return GcStr(IDS_SI_SCOPE_SYSTEM);
    if (scope == "global")
        return GcStr(IDS_SI_SCOPE_GLOBAL);
    if (scope == "local")
        return GcStr(IDS_SI_SCOPE_LOCAL);
    if (scope == "worktree")
        return GcStr(IDS_SI_SCOPE_WORKTREE);
    return GcStr(IDS_SI_SCOPE_COMMAND);
}

static std::wstring GcHelperLine(const CSalGitCredHelper& h)
{
    return GcFormatStr(IDS_SI_HELPERLINE, GcStorageName(h).c_str(), GcScopeName(h.Scope).c_str(),
                       GcW(SalGitDisplayText(h.Origin, 600, false)).c_str());
}

// a password typed by the user: no line break, no NUL (Git's credential protocol is line based)
static bool GcSecretOk(const std::string& s)
{
    for (char c : s)
        if (c == '\n' || c == '\r' || c == 0)
            return false;
    return true;
}

// ---------------------------------------------------------------------------
// the questions of Git runs

// The questions waiting in a Git window's thread. A pointer, created at the first question and
// deleted when the window goes (459, finding F2): a thread_local object with a constructor is built
// by the DLL's TLS callback in every thread that starts while the plug-in is loaded, and the debug
// CRT's container proxy of each one leaked when such a thread ended without the DLL's detach (the
// program's exit after a new plugins.ver: two blocks of 16 bytes, "Detected memory leaks!").
static thread_local std::deque<CGcSignInRequest*>* GcSiQueue = nullptr;
static thread_local bool GcSiShowing = false;

static bool GcSiEmpty() { return GcSiQueue == nullptr || GcSiQueue->empty(); }

static void GcSiFinish(CGcSignInRequest* req, bool ok)
{
    if (!ok || req->Abandoned)
    {
        req->Ok = false;
        GcWipe(req->Answer);
        GcWipe(req->Password2);
        req->HasPassword2 = false;
    }
    else
        req->Ok = true;
    SetEvent(req->Done);
    req->Release(); // (the message's reference)
}

void GcSignInFreeMessage(LPARAM lParam)
{
    CGcSignInRequest* req = (CGcSignInRequest*)lParam;
    if (req != nullptr)
    {
        req->Abandoned = true;
        GcSiFinish(req, false);
    }
}

void GcSignInWindowDestroyed(HWND frame)
{
    GcCredWindowClosing(frame);
    while (!GcSiEmpty())
    {
        CGcSignInRequest* r = GcSiQueue->front();
        GcSiQueue->pop_front();
        r->Abandoned = true;
        GcSiFinish(r, false);
    }
    delete GcSiQueue;
    GcSiQueue = nullptr;
}

// the window a question goes to: the Git window (461 FR-011: owned by the progress window, the
// question was activated with it and the window came above the question when it went - the
// investigation of 2026-12-10); the question marks its run: its result stays shown (FR-007)
static HWND GcSiOwner(CGcFrame* f, const CGcSignInRequest* req)
{
    std::shared_ptr<CGcOpRun> run;
    if (req->TabId != 0)
    {
        CGcTabRepo* t = f->TabById(req->TabId);
        if (t != nullptr)
            run = t->Run;
    }
    else
        run = f->CloneRun;
    if (run && !SalGitRunEnded(run->State))
        run->Asked = true;
    return f->HWindow;
}

// a timer of the question's dialog: the run ended, the window closed, the plug-in unloads
static void CALLBACK GcSiWatch(HWND hwnd, UINT, UINT_PTR, DWORD)
{
    CGcSignInRequest* req = (CGcSignInRequest*)GetPropW(hwnd, L"TcGit.SignIn");
    if (req != nullptr && req->Abandoned)
    {
        KillTimer(hwnd, 1);
        PostMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), 0);
    }
}

static void GcSiShow(CGcFrame* f, CGcSignInRequest* req)
{
    if (req->Abandoned)
    {
        GcSiFinish(req, false);
        return;
    }
    std::wstring host = GcW(SalGitDisplayText(req->Host, 300, false));
    std::wstring server = req->Protocol.empty() ? host : GcW(SalGitDisplayText(req->Protocol + "://" + req->Host, 320, false));
    std::wstring user = GcW(SalGitDisplayText(req->User, 300, false));
    std::wstring tab = GcW(SalGitDisplayText(GcU8(req->TabTitle), 300, false));
    // 458 review round 6: a sentence names the server only when the question names one (a notice or a
    // keyboard-interactive question of ssh names none: "Sign In to The server" / "The server The server
    // asks:" were shown) - the wording is SalGitQuestionWording's
    CSalGitQuestionWording words = SalGitQuestionWording(req->Kind, GcU8(host), GcU8(user), SalGitDisplayText(req->KeyFile, 600, false),
                                                         req->HostIsRemote, req->StoredRefused, req->PlainHttp);
    CGcForm form;
    form.WidthDip = 480;
    int field = -1, field2 = -1, remember = -1;
    bool secret = true;
    auto title = [&]()
    {
        switch (words.Title)
        {
        case sgqtSignInTo:
            return GcFormatStr(IDS_SI_D_TITLE, host.c_str());
        case sgqtPassphrase:
            return GcStr(IDS_SI_D_SSHPASS_TITLE);
        case sgqtHostKey:
            return GcStr(IDS_SI_D_HOSTKEY_TITLE);
        default:
            return GcStr(IDS_SI_D_TITLE_NOHOST);
        }
    };
    auto notRemote = [&]()
    {
        if (words.NotRemote)
            form.AddText(GcFormatStr(IDS_SI_D_NOTREMOTE, host.c_str()), GcPal().Warning);
    };
    // the lead line of the question; for a question that misses what its sentence needs, the asker's own
    // text under "The server [<host>] asks:"
    auto lead = [&]()
    {
        switch (words.Lead)
        {
        case sgqlUserName:
            form.AddText(GcFormatStr(IDS_SI_D_USERNAME, server.c_str(), tab.c_str()));
            break;
        case sgqlPassword:
            form.AddText(GcFormatStr(IDS_SI_D_PASSWORD, user.c_str(), server.c_str(), tab.c_str()));
            break;
        case sgqlPasswordNoUser:
            form.AddText(GcFormatStr(IDS_SI_D_PASSWORDNOUSER, server.c_str(), tab.c_str()));
            break;
        case sgqlSshPassword:
            form.AddText(GcFormatStr(IDS_SI_D_SSHPW, user.c_str(), host.c_str()));
            break;
        case sgqlPassphrase:
            form.AddText(GcFormatStr(IDS_SI_D_SSHPASS, GcW(SalGitDisplayText(req->KeyFile, 600, false)).c_str()));
            break;
        case sgqlTextOnly:
            // ssh's own text: the host, the key type and the fingerprint (cleaned, line breaks kept)
            form.AddText(GcW(SalGitDisplayText(req->PromptText, 2000, true)));
            break;
        default:
            form.AddText(words.Lead == sgqlAsksHost ? GcFormatStr(IDS_SI_D_OTHER, host.c_str()) : GcStr(IDS_SI_D_OTHER_NOHOST));
            form.AddText(GcW(SalGitDisplayText(req->PromptText, 2000, true)), GcPal().Text2);
            break;
        }
    };
    auto warnings = [&]()
    {
        if (words.RefusedUser || words.RefusedHost)
            form.AddText(GcFormatStr(IDS_SI_D_REFUSED, (words.RefusedUser ? user : host).c_str()), GcPal().Warning);
        notRemote();
        if (words.PlainHttp)
            form.AddText(GcFormatStr(IDS_SI_D_PLAINHTTP, host.c_str()), GcPal().Warning);
        if (req->ManagerGaveNone)
            form.AddText(GcStr(IDS_SI_D_GCMNONE), GcPal().Text2);
    };
    auto storage = [&]()
    {
        if (req->PlainHttp)
            return;
        if (req->OtherStorage)
            form.AddText(GcFormatStr(IDS_SI_D_KEEPS, req->StorageName.c_str()), GcPal().Text2);
        else if (!req->HostIsRemote) // 458 (R3-8): the Git Client keeps nothing for a server that is no remote's
            return;
        else if (!req->StoreError.empty()) // 458 (R2-5): the store cannot take it now - no Remember box
            form.AddText(GcFormatStr(IDS_SI_NOTREMEMBERED, req->StoreError.c_str()), GcPal().Warning);
        else if (req->StoreMode)
            form.AddText(GcStr(IDS_SI_D_STOREMODE), GcPal().Text2);
        else
            remember = form.AddCheck(GcStr(IDS_SI_D_REMEMBER), false);
    };
    form.Title = title();
    form.IconKind = req->Kind == gapSshHostKey ? 2 : 3;
    switch (req->Kind)
    {
    case gapUsername:
        warnings();
        lead();
        field = form.AddEdit(GcStr(IDS_SI_D_USERFIELD), std::wstring());
        field2 = form.AddSecret(GcStr(IDS_SI_D_PASSFIELD)); // (Git asks for it next: one dialog)
        storage();
        form.Required = {field, field2};
        secret = false;
        form.AddButton(IDOK, GcStr(IDS_SI_D_BTN_SIGNIN));
        form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
        break;
    case gapPassword:
        warnings();
        lead();
        field = form.AddSecret(GcStr(IDS_SI_D_PASSFIELD));
        storage();
        form.Required = {field};
        form.AddButton(IDOK, GcStr(IDS_SI_D_BTN_SIGNIN));
        form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
        break;
    case gapSshPassphrase:
        lead();
        field = form.AddSecret(GcStr(IDS_SI_D_PASSPHRASEFIELD));
        form.Required = {field};
        form.OkCancel();
        break;
    case gapSshPassword:
        notRemote();
        lead();
        field = form.AddSecret(GcStr(IDS_SI_D_SSHPWFIELD));
        form.Required = {field};
        form.OkCancel();
        break;
    case gapSshHostKey:
        notRemote();
        lead();
        form.AddButton(IDOK, GcStr(IDS_SI_D_BTN_TRUST));
        form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
        form.DefaultIndex = 1; // (trusting a key is never the default)
        secret = false;
        break;
    default:
        notRemote();
        lead();
        field = form.AddSecret(GcStr(IDS_SI_D_ANSWERFIELD));
        form.OkCancel();
        break;
    }
    form.Validate = [&](CGcForm& fm, int b)
    {
        if (b != IDOK)
            return true;
        if (req->Kind == gapUsername)
        {
            std::string u = fm.GetU8(field);
            if (u.empty())
            {
                fm.Error(GcStr(IDS_SI_E_EMPTYUSER));
                return false;
            }
            if (!SalGitCredValueOk(u))
            {
                fm.Error(GcStr(IDS_SI_E_USERCHARS));
                return false;
            }
        }
        int sf = req->Kind == gapUsername ? field2 : field;
        if (sf >= 0 && fm.Fields[sf].Secret)
        {
            const std::string& s = fm.Secret(sf);
            if (s.empty() && req->Kind != gapOther)
            {
                fm.Error(GcStr(IDS_SI_E_EMPTY));
                return false;
            }
            if (!GcSecretOk(s))
            {
                fm.Error(GcStr(IDS_SI_E_LINEBREAK));
                return false;
            }
        }
        return true;
    };
    // 458 (R7-2): the question is modal to the whole thread - DialogBox disables only its owner (the
    // progress window): the Git window, or a dialog open over it (Options), took input meanwhile and a
    // nested modal loop could hold the answer. Every visible enabled top-level window of the thread is
    // disabled while it shows; those that still exist are enabled again before it ends
    std::vector<HWND> disabled;
    form.OnEnd = [&](CGcForm&)
    {
        for (HWND w : disabled)
            if (IsWindow(w))
                EnableWindow(w, TRUE);
        disabled.clear();
    };
    form.OnInit = [&](CGcForm& fm)
    {
        struct CDisable
        {
            HWND Self;
            std::vector<HWND>* List;
        } d{fm.Hwnd, &disabled};
        EnumThreadWindows(
            GetCurrentThreadId(), [](HWND w, LPARAM l) -> BOOL
            {
                CDisable* d = (CDisable*)l;
                if (w != d->Self && IsWindowVisible(w) && IsWindowEnabled(w))
                {
                    EnableWindow(w, FALSE);
                    d->List->push_back(w);
                }
                return TRUE; },
            (LPARAM)&d);
        SetPropW(fm.Hwnd, L"TcGit.SignIn", (HANDLE)req);
        SetTimer(fm.Hwnd, 1, 250, GcSiWatch);
        // Git waits: the person must see the question (a window behind others flashes)
        FLASHWINFO fi = {sizeof(fi), fm.Hwnd, FLASHW_ALL | FLASHW_TIMERNOFG, 0, 0};
        FlashWindowEx(&fi);
    };
    HWND owner = GcSiOwner(f, req);
    int r = form.Show(owner);
    bool ok = r == IDOK && !req->Abandoned;
    if (ok)
    {
        if (req->Kind == gapSshHostKey)
            req->Answer = "yes";
        else if (req->Kind == gapUsername)
        {
            req->Answer = form.GetU8(field);
            req->Password2 = form.Secret(field2);
            req->HasPassword2 = true;
        }
        else if (secret && field >= 0)
            req->Answer = form.Secret(field);
        req->Remember = remember >= 0 && form.Checked(remember);
    }
    GcSiFinish(req, ok);
}

static void GcSiPump(CGcFrame* f)
{
    if (GcSiShowing)
        return;
    if (GcModalDepth > 0 || f->ClosingAll)
    {
        // another box or a menu is open (rule 143: never inside it) - shown once it closes; a
        // closing window answers "no"
        if (f->ClosingAll)
        {
            GcSignInWindowDestroyed(f->HWindow);
            return;
        }
        SetTimer(f->HWindow, GC_TIMER_SIGNIN, 200, NULL);
        return;
    }
    KillTimer(f->HWindow, GC_TIMER_SIGNIN);
    GcSiShowing = true;
    while (!GcSiEmpty() && !f->ClosingAll)
    {
        CGcSignInRequest* r = GcSiQueue->front();
        GcSiQueue->pop_front();
        GcSiShow(f, r);
    }
    GcSiShowing = false;
}

void GcSignInPosted(CGcFrame* f, CGcSignInRequest* req)
{
    if (req == nullptr)
        return;
    if (GcSiQueue == nullptr)
        GcSiQueue = new std::deque<CGcSignInRequest*>;
    GcSiQueue->push_back(req);
    GcSiPump(f);
}

void GcSignInTimer(CGcFrame* f)
{
    if (GcSiEmpty())
    {
        KillTimer(f->HWindow, GC_TIMER_SIGNIN);
        return;
    }
    // (questions abandoned meanwhile are answered at once)
    for (size_t i = 0; i < GcSiQueue->size();)
        if ((*GcSiQueue)[i]->Abandoned)
        {
            CGcSignInRequest* r = (*GcSiQueue)[i];
            GcSiQueue->erase(GcSiQueue->begin() + i);
            GcSiFinish(r, false);
        }
        else
            i++;
    GcSiPump(f);
}

// ---------------------------------------------------------------------------
// why a run failed to sign in

std::wstring GcSignInNotRemembered(const CGcSignInOutcome& o)
{
    return o.NotRemembered.empty() ? std::wstring() : GcFormatStr(IDS_SI_NOTREMEMBERED, o.NotRemembered.c_str());
}

// 458 (R7-1): a Git call that never waits for the user (a configuration read, --version, the dialog's
// "credential fill") ends after 30 s - Git or a helper that does not answer never holds a window
static DWORD GcSiLimitMs()
{
#ifdef _DEBUG
    WCHAR v[16];
    if (GetEnvironmentVariableW(L"GC458_LIMITMS", v, 16) > 0 && _wtoi(v) > 0) // (the Debug seam's tests)
        return (DWORD)_wtoi(v);
#endif
    return 30000;
}

// a call of the dialog that ended at its limit (the dialog says so once)
static thread_local bool GcSiNoAnswer = false;

// 458 G5: one Git call of the Sign In dialog or of the failure texts; 'dlg' = the dialog it serves
// (NULL: a worker or the Debug seam - no window waits). 458 (R7-1): the dialog's thread keeps answering
// its messages while Git runs (GcRunWaitBox, as 455's GcRunPumped): after a moment a box says it waits,
// with Cancel - the one way to end approve / reject, which have no limit (a helper may ask the user)
// (458 review round 1, V1-1: the caller's run itself, never a copy - its Stdin may hold the password the
// caller wipes; GcRunWaitBox keeps one copy and wipes it)
static CGcResult GcSiRun(HWND dlg, CGcRun& run, bool limited)
{
    if (limited)
        run.LimitMs = GcSiLimitMs();
    CGcResult r = dlg == NULL ? GcRun(run) : GcRunWaitBox(dlg, run, GcStr(IDS_PLUGINNAME));
    if (r.TimedOut)
        GcSiNoAnswer = true;
    return r;
}

static CGcResult GcSiRun(HWND dlg, CGcRun&& run, bool limited)
{
    return GcSiRun(dlg, run, limited); // (a run made for the call: no secret in it)
}

// the helper records of the user's and the system's configuration (not a repository's)
static std::vector<CSalGitScopedConfig> GcSiUserConfig()
{
    std::vector<CSalGitScopedConfig> all;
    for (const WCHAR* level : {L"--system", L"--global"})
    {
        CGcRun run;
        run.Args = {L"config", level, L"--show-scope", L"--show-origin", L"-z", L"--get-regexp", L"^credential\\."};
        CGcResult r = GcSiRun(NULL, run, true);
        for (const CSalGitScopedConfig& e : SalGitParseScopedConfigZ(r.Out))
            all.push_back(e);
        GcWipe(r.Out); // (an inline helper's text: 458 review round 1, V1-1)
    }
    return all;
}

static std::vector<CSalGitScopedConfig> GcSiReadConfig(HWND dlg, const CGcRepoCtx& ctx, bool untrusted);

CGcSignInFailure GcSignInFailure(const CGcRepoCtx* ctx, const CGcResult& r)
{
    CGcSignInFailure f;
    // (only a run that reached a remote: a local command's text never names a sign-in, review 457 #4)
    if (r.Ok() || r.Cancelled || !r.Started || !r.Remote)
        return f;
    if (r.SignIn.Cancelled)
    {
        f.Is = true;
        f.Text = GcStr(IDS_SI_F_CANCELLED);
        return f;
    }
    CSalGitAuthFailure a = SalGitAuthFailure(SalGitDropInternalLines(r.Err));
    if (a.Kind == gafNone)
        return f;
    f.Is = true;
    f.Url = a.Url;
    std::wstring host = a.Host.empty() ? GcStr(IDS_SI_F_THESERVER) : GcW(SalGitDisplayText(a.Host, 300, false));
    // 458 round 7: a message without an address names "the server" inside a sentence in lower case
    // (the capital "The server" only where the host starts the sentence)
    std::wstring hostMid = a.Host.empty() ? GcStr(IDS_SI_F_THESERVERMID) : host;
    switch (a.Kind)
    {
    case gafSshHostKey:
        f.Text = GcFormatStr(IDS_SI_F_SSHHOST, host.c_str()) + L" " + GcStr(IDS_SI_F_SSHHOST2);
        return f;
    case gafSshHostChanged:
        f.Text = GcFormatStr(IDS_SI_F_SSHCHANGED, hostMid.c_str()) + L" " + GcStr(IDS_SI_F_SSHCHANGED2);
        return f;
    case gafSshKeyRefused:
        f.Text = GcFormatStr(IDS_SI_F_SSHKEY, host.c_str()) + L" " + GcStr(IDS_SI_F_SSHKEY2);
        return f;
    case gafSshPassphrase:
        f.Text = GcStr(IDS_SI_F_SSHPASS) + L" " + GcStr(IDS_SI_F_SSHPASS2);
        return f;
    case gafSshPassword:
        f.Text = GcFormatStr(IDS_SI_F_SSHPWD, host.c_str()) + L" " + GcStr(IDS_SI_F_SSHPWD2);
        return f;
    default:
        break;
    }
    bool untrusted = r.SignIn.Untrusted || (ctx != nullptr && ctx->IsUntrusted());
    if (untrusted)
    {
        f.Text = GcFormatStr(IDS_SI_F_UNTRUSTED, hostMid.c_str()) + L" " + GcStr(IDS_SI_F_UNTRUSTED2);
        return f;
    }
    if (r.SignIn.Background && a.Kind == gafMissing)
    {
        f.Text = GcFormatStr(IDS_SI_F_BG, hostMid.c_str()) + L" " + GcStr(IDS_SI_F_BG2);
        f.NamesBackground = true;
        f.Button = !a.Url.empty();
        return f;
    }
    // the helpers Git used for this server (the Git Client's own is not one of them)
    std::vector<CSalGitCredHelper> helpers;
    bool storeMode = GcCredStoreMode();
    if (!a.Url.empty() && !storeMode)
    {
        std::vector<CSalGitScopedConfig> recs = ctx != nullptr ? GcSiReadConfig(NULL, *ctx, false) : GcSiUserConfig();
        for (const CSalGitCredHelper& h : SalGitCredHelpersFor(recs, a.Url, GcOwnHelperValue()))
            if (h.Kind != gchTandem)
                helpers.push_back(h);
    }
    // a clone (no repository yet) has no Sign In button: its text says to clone again (UX review M3)
    bool clone = ctx == nullptr;
    f.Button = !a.Url.empty() && !clone;
    CSalGitCredHelper ours;
    ours.Kind = gchTandem;
    if (a.Kind == gafMissing)
    {
        if (helpers.empty())
            f.Text = GcFormatStr(IDS_SI_F_NOHELPER, hostMid.c_str()) + L" " + GcStr(clone ? IDS_SI_F_CLONEAGAIN : IDS_SI_F_NOHELPER2);
        else
            f.Text = GcFormatStr(IDS_SI_F_INSTORAGE, hostMid.c_str(), GcStorageName(helpers[0]).c_str()) + L" " +
                     GcStr(clone ? IDS_SI_F_CLONEAGAIN : IDS_SI_F_SIGNINHINT);
    }
    else // refused
    {
        if (r.SignIn.Refused)
            f.Text = GcFormatStr(IDS_SI_F_REFUSED, host.c_str(), GcStorageName(ours).c_str());
        else if (r.SignIn.Asked)
            f.Text = GcFormatStr(IDS_SI_F_REFUSEDTYPED, host.c_str());
        else if (helpers.empty()) // (nothing was typed: the address's user name, an environment's helper)
            f.Text = GcFormatStr(IDS_SI_F_REFUSEDSENT, host.c_str());
        else
            f.Text = GcFormatStr(IDS_SI_F_REFUSED, host.c_str(), GcStorageName(helpers[0]).c_str());
        f.Text += L" " + GcStr(clone ? IDS_SI_F_REFUSEDCLONE : IDS_SI_F_REFUSED2);
    }
    return f;
}

// ---------------------------------------------------------------------------
// the Sign-In dialog of a repository

struct CGcSiRemote
{
    std::string Name, Url; // Url without a password
};

// (458 review round 1, N4: the host as the remote writes it - Git's own fetch asks its helpers for that
// host, and Git's store helper and partial credential patterns compare hosts byte for byte; the dialog's
// request with the host lowercased stored a password Git's fetch never found. The Git Client's own store
// compares hosts case-blind)
static bool GcSiIsHttp(const std::string& url, CSalGitCredUrl* u)
{
    *u = SalGitParseCredUrl(url, true);
    return u->Ok && (u->Scheme == "https" || u->Scheme == "http");
}

// an http(s) address that is no URL Git signs in to (458, R4-10: a decoded control character)
static bool GcSiIsBadHttp(const std::string& url)
{
    std::string l = SalGitLower(url.substr(0, 8));
    return l.compare(0, 7, "http://") == 0 || l.compare(0, 8, "https://") == 0;
}

// is a password stored for 'protocol://host' (the helpers that keep them on this computer)?
// "" = no, else the user name; *known = FALSE when it cannot be told without asking
struct CGcSiStored
{
    bool Known = false, Yes = false, Manager = false;
    bool TimedOut = false; // 458 (R7-1): Git or its helper did not answer within the limit
    std::string User, Program;
};

// the request of "git credential fill / approve / reject" for the remote 'u': its server, the user
// named, and always the remote's path (458 R4-1: SalGitParseCredUrl decoded it once) - Git matches its
// configuration with the whole address (a helper of [credential "https://host/org"]) and then drops
// the path itself unless credential.useHttpPath says otherwise; without it such a helper never ran
// (Enter stored nothing, Remove removed nothing). GcSiHttpPath is only the Git Client's own record's
static CSalGitCredFields GcSiRequest(const CSalGitCredUrl& u, const std::string& user)
{
    CSalGitCredFields q;
    q.Protocol = u.Scheme;
    q.Host = SalGitCredHostOf(u);
    q.Path = u.Path;
    q.User = user;
    return q;
}

// "git credential approve": Git hands the password to the helpers it uses; c.Password is wiped
static CGcResult GcSiApprove(HWND dlg, const CGcRepoCtx& ctx, CSalGitCredFields& c)
{
    CGcRun run = ctx.Make({L"credential", L"approve"}, gccWrite);
    run.Secret = true;
    run.HasStdin = true;
    run.Stdin = SalGitCredBuildFields(c, true);
    GcWipe(c.Password);
    CGcResult r = GcSiRun(dlg, run, false);
    GcWipe(run.Stdin);
    GcWipe(r.Out);
    return r;
}

// "git credential reject": Git sends the erase to every helper it uses
static CGcResult GcSiReject(HWND dlg, const CGcRepoCtx& ctx, const CSalGitCredFields& c)
{
    CGcRun run = ctx.Make({L"credential", L"reject"}, gccWrite);
    run.Secret = true;
    run.HasStdin = true;
    run.Stdin = SalGitCredBuildFields(c, false);
    CGcResult r = GcSiRun(dlg, run, false);
    GcWipe(r.Out);
    return r;
}

static CGcSiStored GcSiStoredInGit(HWND dlg, const CGcRepoCtx& ctx, const std::vector<CSalGitCredHelper>& helpers, const CSalGitCredUrl& u)
{
    CGcSiStored st;
    for (const CSalGitCredHelper& h : helpers)
    {
        if (h.Kind == gchManager)
        {
            st.Manager = true; // GCM decides (it may ask or reach the network)
            return st;
        }
        if (h.Kind == gchOther)
        {
            st.Program = GcU8(GcStorageName(h)); // (458 R6-6: an inline helper's text is never shown)
            return st;
        }
    }
    if (helpers.empty())
        return st;
    // a run that never asks: Git's own question fails at once (background: no askpass of the
    // user, GCM_INTERACTIVE=never, GIT_TERMINAL_PROMPT=0); stdout carries the secret (Secret)
    CSalGitCredFields q = GcSiRequest(u, u.User);
    if (!SalGitCredFieldsOk(q, false)) // (security round 2, S2-1: never a request that reads two ways)
        return st;
    CGcRun run = ctx.Make({L"credential", L"fill"});
    run.Background = true;
    run.Secret = true;
    // (review 457 #12: the user's own core.askPass never pops up while the dialog describes a remote;
    // in a trusted repository too - security round 3, R3-6)
    run.Config.push_back(L"core.askPass=");
    run.HasStdin = true;
    run.Stdin = SalGitCredBuildFields(q, false) + "\n";
    CGcResult r = GcSiRun(dlg, run, true);
    GcWipe(run.Stdin);
    st.TimedOut = r.TimedOut;
    st.Known = true;
    if (r.Ok())
    {
        CSalGitCredFields a;
        if (SalGitCredParseFields(r.Out, &a) && a.HasPassword && !a.Password.empty())
        {
            st.Yes = true;
            st.User = a.User;
        }
        GcWipe(a.Password);
    }
    GcWipe(r.Out);
    return st;
}

static std::vector<CSalGitScopedConfig> GcSiReadConfig(HWND dlg, const CGcRepoCtx& ctx, bool untrusted)
{
    CGcRun run = ctx.Make({L"config", L"--show-scope", L"--show-origin", L"-z", L"--get-regexp", L"^credential\\."});
    run.Secret = true; // (458 R6-6: an inline helper's text is no log's - the log shows a placeholder)
    CGcResult r = GcSiRun(dlg, run, true);
    std::vector<CSalGitScopedConfig> recs = SalGitParseScopedConfigZ(r.Out), kept;
    GcWipe(r.Out); // (458 review round 1, V1-1: a Secret run's output is wiped by its reader)
    // an untrusted repository's runs reset the helpers on the command line (455): what the
    // configuration says is shown, the reset is not a helper of the user
    for (const CSalGitScopedConfig& e : recs)
        if (!(untrusted && e.Scope == "command"))
            kept.push_back(e);
    return kept;
}

// the path Git names for a remote: with credential.useHttpPath (Git's rule for that URL: every
// matching entry in reading order, the last wins - SalGitCredUseHttpPath, 458 R4-6) the URL's path,
// which SalGitParseCredUrl decoded once and trimmed as Git does (458 R4-10: never decoded twice);
// else none
static std::string GcSiHttpPath(const std::vector<CSalGitScopedConfig>& recs, const CSalGitCredUrl& u)
{
    if (!SalGitCredUseHttpPath(recs, SalGitCredUrlOf(u.Scheme, SalGitCredHostOf(u), u.Path, u.User)))
        return std::string();
    return u.Path;
}

static bool GcSiStoreHas(const std::string& protocol, const std::string& host, const std::string& path, std::string* user)
{
    std::vector<CSalGitCredRecord> recs;
    std::wstring err;
    bool yes = false;
    if (GcCredStoreRead(&recs, &err) == gcsOk)
        for (const CSalGitCredRecord& e : recs)
            if (SalGitLower(e.Protocol) == SalGitLower(protocol) && SalGitCredHostEqual(protocol, e.Host, host) && e.Path == path)
            {
                yes = true;
                *user = e.User;
                break;
            }
    GcWipeRecords(recs);
    return yes;
}

// the remotes of the repository and their addresses (without a password). 458 (R4-9): the addresses
// Git uses - "git remote get-url" (local, no network) applies url.<base>.insteadOf and names the push
// address (remote.<name>.pushurl, pushInsteadOf) too; a push address that differs is listed as well
static std::vector<CGcSiRemote> GcSiReadRemotes(HWND dlg, const CGcRepoCtx& ctx)
{
    std::vector<CGcSiRemote> list;
    auto lines = [](const std::string& out)
    {
        std::vector<std::string> v;
        for (std::string l : SalGitSplit(out, '\n'))
        {
            while (!l.empty() && l.back() == '\r')
                l.pop_back();
            if (!l.empty())
                v.push_back(l);
        }
        return v;
    };
    CGcResult names = GcSiRun(dlg, ctx.Make({L"remote"}), true);
    for (const std::string& name : lines(names.Out))
    {
        std::vector<std::string> fetch;
        for (bool push : {false, true})
        {
            CGcRun run = push ? ctx.Make({L"remote", L"get-url", L"--push", L"--all", L"--", GcW(name)})
                              : ctx.Make({L"remote", L"get-url", L"--all", L"--", GcW(name)});
            for (const std::string& u : lines(GcSiRun(dlg, run, true).Out))
            {
                std::string url = SalGitUrlWithoutPassword(u);
                if (!push)
                    fetch.push_back(url);
                else if (std::find(fetch.begin(), fetch.end(), url) != fetch.end())
                    continue;
                bool dup = false;
                for (const CGcSiRemote& r : list)
                    dup = dup || (r.Name == name && r.Url == url);
                if (!dup)
                    list.push_back({name, url});
            }
        }
    }
    return list;
}

// a remote as the dialog's list shows it (458 R6-7: an address's whole user-info is redacted - a token
// written as the user name is a secret; the dialog's "Stored for" line still names the user)
static std::wstring GcSiRemoteItem(const CGcSiRemote& r)
{
    return GcW(r.Name) + L"    " + GcW(SalGitDisplayText(SalGitRedact(r.Url), 600, false));
}

// "Use Git Credential Manager": what the confirmation says and what is changed
struct CGcSiGcmPlan
{
    std::wstring File;                      // the file Git writes the new line to
    std::wstring Lines;                     // the lines replaced (shown)
    std::wstring StoreFiles;                // plain-text files of Git's store helper among them
    std::wstring Earlier;                   // the helpers Git still asks before Git Credential Manager ("" = none)
    std::vector<std::string> EarlierValues; // (their configured values: the Debug seam)
    std::vector<std::string> Origins;       // the files whose credential.helper lines are removed (not File)
    ~CGcSiGcmPlan()
    {
        for (std::string& v : EarlierValues)
            GcWipe(v); // (458 review round 3, H: an inline helper's text may hold a password)
    }
};

// the same file? (Windows' rule for a name; '/' and '\' alike)
static bool GcSiSameFile(std::wstring a, std::wstring b)
{
    std::replace(a.begin(), a.end(), L'/', L'\\');
    std::replace(b.begin(), b.end(), L'/', L'\\');
    return CompareStringOrdinal(a.c_str(), (int)a.size(), b.c_str(), (int)b.size(), TRUE) == CSTR_EQUAL;
}

// 458 (R4-7): the file "git config --global" writes - Git's own answer (git var GIT_CONFIG_GLOBAL, Git
// 2.42 and later: the XDG file, then ~/.gitconfig; Git writes ~/.gitconfig when it exists, else the XDG
// file when that exists, else ~/.gitconfig); an older Git: GIT_CONFIG_GLOBAL, else Git for Windows' home
// (HOME, else HOMEDRIVE + HOMEPATH when that folder exists, else USERPROFILE) and the same choice
static std::wstring GcSiGlobalFile(HWND dlg)
{
    CGcRun v;
    v.Args = {L"var", L"GIT_CONFIG_GLOBAL"};
    v.WorkDir = GcExpandEnv(L"%SystemRoot%\\System32"); // (no repository is read)
    CGcResult r = GcSiRun(dlg, v, true);
    std::vector<std::wstring> files;
    if (r.Ok())
        for (const std::string& l : SalGitSplit(r.Out, '\n'))
        {
            std::string t = l;
            while (!t.empty() && (t.back() == '\r' || t.back() == ' '))
                t.pop_back();
            if (!t.empty())
                files.push_back(GcW(SalGitToWindowsPath(t)));
        }
    auto exists = [](const std::wstring& p)
    { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; };
    if (files.size() == 1)
        return files[0];
    if (files.size() >= 2) // (the XDG file, then ~/.gitconfig)
        return exists(files.back()) || !exists(files[0]) ? files.back() : files[0];
    std::wstring env = GcExpandEnv(L"%GIT_CONFIG_GLOBAL%");
    if (!env.empty() && env != L"%GIT_CONFIG_GLOBAL%")
        return env; // (Git's own variable names the file - security round 3, note)
    std::wstring home = GcExpandEnv(L"%HOME%");
    if (home.empty() || home == L"%HOME%")
    {
        std::wstring hd = GcExpandEnv(L"%HOMEDRIVE%"), hp = GcExpandEnv(L"%HOMEPATH%");
        DWORD a = GetFileAttributesW((hd + hp).c_str());
        if (hd != L"%HOMEDRIVE%" && hp != L"%HOMEPATH%" && !hd.empty() && !hp.empty() && a != INVALID_FILE_ATTRIBUTES &&
            (a & FILE_ATTRIBUTE_DIRECTORY) != 0)
            home = hd + hp;
        else
            home = GcExpandEnv(L"%USERPROFILE%");
    }
    std::wstring user = home + L"\\.gitconfig";
    if (exists(user))
        return user;
    std::wstring xdg = GcExpandEnv(L"%XDG_CONFIG_HOME%");
    if (xdg.empty() || xdg == L"%XDG_CONFIG_HOME%")
        xdg = home + L"\\.config";
    xdg += L"\\git\\config";
    return exists(xdg) ? xdg : user;
}

static CGcSiGcmPlan GcSiGcmPlan(HWND dlg, const CGcRepoCtx& ctx, const std::wstring& gitDir, const std::wstring& commonDir, bool global,
                                bool untrusted)
{
    CGcSiGcmPlan p;
    // the file Git writes the new line to (458 R4-7): --local the configuration of the repository's
    // common folder (a linked worktree's own folder holds none), --global Git's answer
    p.File = global ? GcSiGlobalFile(dlg) : (commonDir.empty() ? gitDir : commonDir) + L"\\config";
    // the lines it replaces: credential.helper of that level's own files (for --global both
    // ~/.gitconfig and the XDG file - review 457 #11), never a line of an included file or a URL's
    // section (458 R4-3: those stay, and are named below when Git still asks them first)
    CGcRun lrun = ctx.Make({L"config", global ? L"--global" : L"--local", L"--show-origin", L"-z", L"--get-all", L"credential.helper"});
    lrun.Secret = true; // (458 R6-6: an inline helper's text is no log's)
    CGcResult lr = GcSiRun(dlg, lrun, true);
    std::vector<std::string> parts = SalGitSplit(lr.Out, '\0');
    GcWipe(lr.Out); // (458 review round 1, V1-1: a Secret run's output is wiped by its reader)
    std::vector<std::string> files;
    for (size_t i = 0; i + 1 < parts.size(); i += 2)
    {
        std::string origin = parts[i].compare(0, 5, "file:") == 0 ? parts[i].substr(5) : parts[i];
        if (std::find(files.begin(), files.end(), origin) == files.end())
            files.push_back(origin);
        if (!GcSiSameFile(GcW(origin), p.File) && std::find(p.Origins.begin(), p.Origins.end(), origin) == p.Origins.end())
            p.Origins.push_back(origin);
    }
    for (size_t i = 0; i + 1 < parts.size(); i += 2)
    {
        // (the lines of more than one file name theirs: each line is removed where it is)
        std::string origin = parts[i].compare(0, 5, "file:") == 0 ? parts[i].substr(5) : parts[i];
        CSalGitCredHelper h;
        h.Value = parts[i + 1];
        h.Kind = SalGitCredHelperKind(h.Value, &h.File, GcOwnHelperValue());
        std::wstring shown = h.Kind == gchOther && !h.Value.empty() && h.Value[0] == '!' ? GcStorageName(h) // (R6-6)
                                                                                         : GcW(SalGitDisplayText(h.Value, 300, false));
        p.Lines += L"  credential.helper = " + shown +
                   (files.size() > 1 ? L"   (" + GcW(SalGitDisplayText(origin, 600, false)) + L")" : std::wstring()) + L"\n";
        std::string sf;
        if (SalGitCredHelperKind(parts[i + 1], &sf) == gchStore)
            p.StoreFiles += (p.StoreFiles.empty() ? L"" : L", ") + (sf.empty() ? std::wstring(L"~/.git-credentials") : GcW(sf));
    }
    for (std::string& x : parts)
        GcWipe(x);
    if (p.Lines.empty())
        p.Lines = L"  " + GcStr(IDS_SI_G_NONE) + L"\n";
    while (!p.Lines.empty() && p.Lines.back() == L'\n')
        p.Lines.pop_back();

    // 458 (R4-3): the helpers Git still asks before Git Credential Manager - every credential key in
    // Git's reading order with the included files (where they are included) and the URL sections. Git
    // puts the new line where the last line it replaces stood; with none, at the end of the file's last
    // [credential] section, else in a new one at the file's end (measured with Git 2.51). An empty
    // value resets the helpers read so far (a URL's own empty value: those of that URL)
    CGcRun arun = ctx.Make({L"config", L"--includes", L"--show-scope", L"--show-origin", L"-z", L"--get-regexp", L"^credential\\."});
    arun.Secret = true;
    std::vector<CSalGitScopedConfig> all;
    CGcResult ar = GcSiRun(dlg, arun, true);
    for (const CSalGitScopedConfig& e : SalGitParseScopedConfigZ(ar.Out))
        if (!(untrusted && e.Scope == "command")) // (an untrusted repository's reset is no helper of the user)
            all.push_back(e);
    GcWipe(ar.Out);
    auto lower = [](const CSalGitScopedConfig& e)
    { return SalGitLower(e.Key); };
    auto generic = [&](const CSalGitScopedConfig& e) // credential.<name> (no URL)
    {
        std::string k = lower(e);
        return k.find('.', 11) == std::string::npos;
    };
    auto inFile = [&](const CSalGitScopedConfig& e)
    { return GcSiSameFile(GcW(e.Origin), p.File); };
    int replacedLast = -1, genericLast = -1, levelEnd = (int)all.size();
    static const char* order[] = {"system", "global", "local", "worktree", "command"};
    auto rank = [&](const std::string& s)
    {
        for (int i = 0; i < 5; i++)
            if (s == order[i])
                return i;
        return 4;
    };
    int target = global ? 1 : 2;
    for (int i = 0; i < (int)all.size(); i++)
    {
        if (inFile(all[i]) && lower(all[i]) == "credential.helper")
            replacedLast = i;
        if (inFile(all[i]) && generic(all[i]))
            genericLast = i;
        if (levelEnd == (int)all.size() && rank(all[i].Scope) > target)
            levelEnd = i;
    }
    // the entries Git reads before the new line: [0, before)
    int before = replacedLast >= 0 ? replacedLast : genericLast >= 0 ? genericLast + 1
                                                                     : levelEnd;
    struct CAsked
    {
        std::string Pattern; // "" = every server
        std::wstring Name;
        std::string Value;
    };
    std::vector<CAsked> asked;
    for (int i = 0; i < before; i++)
    {
        const CSalGitScopedConfig& e = all[i];
        std::string k = lower(e);
        if (k.size() < 17 || k.compare(k.size() - 7, 7, ".helper") != 0)
            continue;
        bool removed = inFile(e); // (a line the change replaces or removes)
        for (const std::string& o : p.Origins)
            removed = removed || GcSiSameFile(GcW(e.Origin), GcW(o));
        if (removed && k == "credential.helper")
            continue;
        std::string pattern = generic(e) ? std::string() : e.Key.substr(11, e.Key.size() - 18);
        if (e.Value.empty())
        {
            for (CAsked& a : asked)
                if (pattern.empty() || a.Pattern == pattern)
                    GcWipe(a.Value); // (458 review round 3, H: the entries the reset forgets)
            asked.erase(std::remove_if(asked.begin(), asked.end(), [&](const CAsked& a)
                                       { return pattern.empty() || a.Pattern == pattern; }),
                        asked.end());
            continue;
        }
        CSalGitCredHelper h;
        h.Value = e.Value;
        h.Kind = SalGitCredHelperKind(e.Value, &h.File, GcOwnHelperValue());
        if (h.Kind == gchManager || h.Kind == gchTandem)
            continue;
        std::wstring n = GcStorageName(h);
        if (!pattern.empty())
            n += L" (" + GcW(SalGitDisplayText(pattern, 300, false)) + L")";
        bool dup = false;
        for (const CAsked& a : asked)
            dup = dup || a.Name == n;
        if (!dup)
            asked.push_back({pattern, n, e.Value});
    }
    for (CAsked& a : asked)
    {
        p.Earlier += (p.Earlier.empty() ? L"" : L", ") + a.Name;
        p.EarlierValues.push_back(a.Value);
        GcWipe(a.Value); // (458 review round 3, H)
    }
    return p;
}

// the change the confirmation named (458 R4-8): the line is written into the file Git writes first
// (--replace-all: its credential.helper lines become the one line); only once that succeeded are the
// lines of the level's other file removed - a failed write leaves every helper as it was
static CGcResult GcSiGcmApply(HWND dlg, const CGcRepoCtx& ctx, const CGcSiGcmPlan& plan, bool global)
{
    (void)global;
    std::wstring key = L"credential.helper"; // (the key written to the file Git writes)
#ifdef _DEBUG
    if (GetEnvironmentVariableW(L"GC458_FAILWRITE", NULL, 0) != 0)
        key = L"credential.1helper"; // (the Debug seam's fault: Git refuses the write to that file)
#endif
    CGcResult r = GcSiRun(dlg, ctx.Make({L"config", L"--file", plan.File, L"--replace-all", key, L"manager"}, gccWrite), false);
    if (!r.Ok())
        return r;
    for (const std::string& o : plan.Origins)
    {
        CGcResult u = GcSiRun(dlg, ctx.Make({L"config", L"--file", GcW(o), L"--unset-all", L"credential.helper"}, gccWrite), false);
        if (!u.Ok() && u.Exit != 5) // (5: nothing to unset)
            return u;
    }
    return r;
}

void GcSignInDialog(CGcFrame* f, int tabId, const std::string& remoteUrl)
{
    CGcTabRepo* repo = tabId != 0 ? f->TabById(tabId) : f->Repo();
    if (repo == nullptr)
        return;
    tabId = repo->Id;
    CGcRepoCtx ctx = repo->Ctx();
    bool untrusted = repo->UntrustedNow();
    // (the tab may close while a Git call of the dialog waits: its paths and title are kept here -
    // 458 review round 1, N1: before the first wait, which dispatches messages; the tab is looked up
    // again after it)
    std::wstring gitDir = repo->Paths.GitDir, commonDir = repo->Paths.CommonDir, title = repo->Title();
    std::vector<CGcSiRemote> remotes = GcSiReadRemotes(f->HWindow, ctx);
    repo = nullptr;
    if (f->TabById(tabId) == nullptr)
        return; // (the tab closed during the read: no dialog for it)
    // the remote of a failure's server: the same host, the same path if one has it
    int sel = 0, best = 0;
    CSalGitCredUrl want = SalGitParseCredUrl(remoteUrl);
    auto trimPath = [](std::string p)
    {
        while (!p.empty() && p.back() == '/')
            p.pop_back();
        if (SalGitEndsWith(p, ".git"))
            p.resize(p.size() - 4);
        return p;
    };
    for (size_t i = 0; want.Ok && i < remotes.size(); i++)
    {
        CSalGitCredUrl u = SalGitParseCredUrl(remotes[i].Url);
        if (!u.Ok || u.Scheme != want.Scheme || !SalGitCredHostEqual(u.Scheme, SalGitCredHostOf(u), SalGitCredHostOf(want)))
            continue;
        int score = trimPath(u.Path) == trimPath(want.Path) ? 2 : 1;
        if (score > best)
        {
            best = score;
            sel = (int)i;
        }
    }

    CGcForm form;
    form.Title = GcFormatStr(IDS_SI_TITLE, title.c_str());
    form.WidthDip = 600;
    std::vector<std::wstring> items;
    for (const CGcSiRemote& r : remotes)
        items.push_back(GcSiRemoteItem(r));
    int list = -1;
    if (!remotes.empty())
        list = form.AddList(GcStr(IDS_SI_REMOTES), items, (std::min)(5, (int)items.size() + 1));
    int details = form.AddMultiEdit(std::wstring(), std::wstring(), 8);
    if (untrusted)
        form.AddText(GcStr(IDS_SI_F_UNTRUSTED2), GcPal().Warning);
    form.AddButton(101, GcStr(IDS_SI_BTN_ENTER));
    form.AddButton(102, GcStr(IDS_SI_BTN_REMOVE));
    form.AddButton(103, GcStr(IDS_SI_BTN_GCM));
    form.AddButton(IDOK, GcStr(IDS_P_CLOSE));
    form.LeftButtons = {101, 102, 103};

    // what the selected remote shows (filled by 'describe')
    struct CState
    {
        bool Http = false, Ours = false, Stored = false;
        bool MayHave = false; // Git Credential Manager or another program: not known without asking
        CSalGitCredUrl Url;
        std::string Path; // credential.useHttpPath: the path Git names
        std::vector<CSalGitCredHelper> Helpers;
        std::wstring StorageName;
        std::string StoredUser;
    } st;
    auto describe = [&](CGcForm& fm)
    {
        st = CState();
        int i = list >= 0 ? fm.Sel(list) : -1;
        if (list >= 0 && i < 0)
            i = 0;
        std::wstring text;
        auto line = [&](const std::wstring& l)
        { text += (text.empty() ? L"" : L"\r\n") + l; };
        bool storeMode = GcCredStoreMode();
        if (i < 0 || i >= (int)remotes.size())
            line(GcStr(IDS_SI_NOREMOTE));
        else if (!GcSiIsHttp(remotes[i].Url, &st.Url))
            line(GcStr(GcSiIsBadHttp(remotes[i].Url) ? IDS_SI_BADURL : IDS_SI_SSH));
        else
        {
            st.Http = true;
            std::vector<CSalGitScopedConfig> recs = GcSiReadConfig(fm.Hwnd, ctx, untrusted);
            st.Path = GcSiHttpPath(recs, st.Url);
            // (with the address's user: Git matches user-scoped patterns by it - 458 R4-5)
            st.Helpers = SalGitCredHelpersFor(recs, SalGitCredUrlOf(st.Url.Scheme, SalGitCredHostOf(st.Url), st.Url.Path, st.Url.User),
                                              GcOwnHelperValue());
            std::string host = SalGitCredHostOf(st.Url);
            std::wstring who = GcW(SalGitDisplayText((st.Url.User.empty() ? std::string() : st.Url.User + "@") + host +
                                                         (st.Path.empty() ? std::string() : "/" + st.Path),
                                                     300, false));
            bool anyStores = false;
            if (!storeMode)
            {
                line(GcStr(IDS_SI_HELPERS));
                for (const CSalGitCredHelper& h : st.Helpers)
                {
                    bool local = h.Scope == "local" || h.Scope == "worktree";
                    if (untrusted && local)
                        line(L"  " + GcFormatStr(IDS_SI_HELPER_UNUSED, GcStorageName(h).c_str(),
                                                 GcW(SalGitDisplayText(h.Origin, 600, false)).c_str()));
                    else
                    {
                        line(L"  " + GcHelperLine(h));
                        anyStores = true;
                    }
                }
            }
            CSalGitCredHelper ours;
            ours.Kind = gchTandem;
            if (storeMode || !untrusted)
                line(L"  " + GcFormatStr(IDS_SI_HELPER_OURS, GcStorageName(ours).c_str()));
            bool canAsk = false;
            for (const CSalGitCredHelper& h : st.Helpers)
                canAsk = canAsk || h.CanAsk();
            if (!storeMode && st.Helpers.empty())
                line(GcStr(IDS_SI_NOHELPER));
            else
                line(GcFormatStr(IDS_SI_CANASK, GcStr(canAsk && !storeMode ? IDS_SI_YES : IDS_SI_NO).c_str()));
            // where Enter Password writes: Git's helpers that keep passwords, else the Git Client's store
            st.Ours = storeMode || !anyStores;
            st.StorageName = st.Ours ? GcStorageName(ours) : GcStorageName(st.Helpers[0]);
            if (!untrusted)
            {
                if (!st.Ours)
                {
                    CGcSiStored s = GcSiStoredInGit(fm.Hwnd, ctx, st.Helpers, st.Url);
                    // (each line names its storage: "no" here and "yes" for the Git Client's store
                    // read as a contradiction - UX review S2)
                    std::wstring v = s.Manager  ? GcStr(IDS_SI_STORED_GCM)
                                     : !s.Known ? GcFormatStr(IDS_SI_STORED_UNKNOWN, GcW(s.Program).c_str())
                                                : GcStr(s.Yes ? IDS_SI_YES : IDS_SI_NO) + L" - " + st.StorageName;
                    line(GcFormatStr(IDS_SI_STORED, who.c_str(), v.c_str()));
                    st.Stored = s.Yes;
                    st.MayHave = s.Manager || !s.Known;
                    st.StoredUser = s.User;
                }
                std::string user;
                bool inOurs = GcSiStoreHas(st.Url.Scheme, host, st.Path, &user);
                if (st.Ours || inOurs)
                    line(GcFormatStr(IDS_SI_STORED, who.c_str(),
                                     (GcStr(inOurs ? IDS_SI_YES : IDS_SI_NO) + L" - " + GcStorageName(ours)).c_str()));
                if (st.Ours)
                {
                    st.Stored = inOurs;
                    st.StoredUser = user;
                }
            }
        }
        if (storeMode) // (why Use Git Credential Manager is off - UX review NOTE)
            line(GcStr(IDS_SI_G_OFFSTORE));
        if (GcSiNoAnswer) // 458 (R7-1): a read ended at its limit - what it would have said is missing
        {
            line(GcFormatStr(IDS_SI_E_NOANSWER, (int)(GcSiLimitMs() / 1000)));
            GcSiNoAnswer = false;
        }
        fm.SetValue(details, text);
        // the buttons: http(s) only, never for an untrusted repository (its runs use no password)
        // (the Git Client keeps no password of an unencrypted connection: nothing to enter into its store;
        // the same rule as the sign-in question - loopback http is not "unencrypted" there either)
        bool plain = st.Http && SalGitCredPlainHttp(st.Url.Scheme, SalGitCredHostOf(st.Url));
        bool can = st.Http && !untrusted && !(st.Ours && plain);
        HWND b1 = GetDlgItem(fm.Hwnd, 101), b2 = GetDlgItem(fm.Hwnd, 102), b3 = GetDlgItem(fm.Hwnd, 103);
        SetWindowTextW(b1, GcStr(st.Stored ? IDS_SI_BTN_REPLACE : IDS_SI_BTN_ENTER).c_str());
        EnableWindow(b1, can);
        EnableWindow(b2, can && (st.Stored || st.MayHave));
        EnableWindow(b3, !storeMode);
    };
    form.OnInit = [&](CGcForm& fm)
    {
        SendMessageW(fm.Fields[details].Ctl, EM_SETREADONLY, TRUE, 0);
        if (list >= 0)
            SendMessageW(fm.Fields[list].Ctl, LB_SETCURSEL, sel, 0);
        describe(fm);
    };
    form.OnChange = [&](CGcForm& fm, int field)
    {
        if (field == list)
            describe(fm);
    };
    auto enter = [&](CGcForm& fm)
    {
        std::string host = SalGitCredHostOf(st.Url);
        std::wstring hostW = GcW(SalGitDisplayText(host, 300, false));
        CGcForm e;
        e.Title = GcFormatStr(IDS_SI_ENTER_TITLE, hostW.c_str());
        e.WidthDip = 480;
        if (st.Ours)
            e.AddText(GcFormatStr(IDS_SI_ENTER_OURS, hostW.c_str()));
        else
            e.AddText(GcFormatStr(IDS_SI_ENTER_TEXT, hostW.c_str(), st.StorageName.c_str()));
        bool plain = SalGitCredPlainHttp(st.Url.Scheme, host);
        if (plain)
            e.AddText(GcFormatStr(IDS_SI_D_PLAINHTTP, hostW.c_str()), GcPal().Warning);
        std::string user0 = !st.Url.User.empty() ? st.Url.User : st.StoredUser;
        int u = e.AddEdit(GcStr(IDS_SI_D_USERFIELD), GcW(user0));
        int p = e.AddSecret(GcStr(IDS_SI_D_PASSFIELD));
        e.Required = {u, p};
        e.OkCancel(GcStr(IDS_SI_BTN_STORE)); // (the button says what it does - UX review NOTE)
        e.Validate = [&](CGcForm& fm2, int b)
        {
            if (b != IDOK)
                return true;
            if (!SalGitCredValueOk(fm2.GetU8(u)) || fm2.GetU8(u).empty())
            {
                fm2.Error(GcStr(fm2.GetU8(u).empty() ? IDS_SI_E_EMPTYUSER : IDS_SI_E_USERCHARS));
                return false;
            }
            if (!GcSecretOk(fm2.Secret(p)))
            {
                fm2.Error(GcStr(IDS_SI_E_LINEBREAK));
                return false;
            }
            return true;
        };
        if (e.Show(fm.Hwnd) != IDOK)
            return;
        std::string user = e.GetU8(u), secret = e.Secret(p);
        if (st.Ours)
        {
            if (plain) // (never reached: the button is disabled - a plain-http password is never kept, F9)
            {
                GcWipe(secret);
                return;
            }
            std::wstring err;
            std::string proto = st.Url.Scheme, path = st.Path;
            bool ok = GcCredStoreUpdate(
                [&](std::vector<CSalGitCredRecord>& recs)
                {
                    int i = SalGitCredFind(recs, proto, host, path, user);
                    if (i < 0)
                    {
                        CSalGitCredRecord n;
                        n.Protocol = proto;
                        n.Host = host;
                        n.Path = path; // (the key Git asks with - refute-first S2)
                        n.User = user;
                        n.Created = GcCredNow();
                        SalGitCredPush(recs, n);
                        i = (int)recs.size() - 1;
                    }
                    GcWipe(recs[i].Secret);
                    recs[i].Secret = secret;
                    recs[i].Refused = false;
                    return true;
                },
                &err);
            GcWipe(secret);
            if (ok)
                GcBgLiftNote(proto, host); // (458 R3-4: a paused background fetch tries again)
            else
                fm.Error(GcFormatStr(IDS_SI_O_SAVEFAILED, err.c_str()));
        }
        else
        {
            CSalGitCredFields c = GcSiRequest(st.Url, user);
            c.Password = secret;
            c.HasPassword = true;
            GcWipe(secret);
            if (!SalGitCredFieldsOk(c, true)) // (S2-1; the form checked the user and the password)
            {
                GcWipe(c.Password);
                fm.Error(GcStr(IDS_SI_E_USERCHARS));
                return;
            }
            CGcResult r = GcSiApprove(fm.Hwnd, ctx, c);
            if (r.Ok())
                GcBgLiftNote(st.Url.Scheme, host); // (458 R3-4: a paused background fetch tries again)
            else if (!r.Cancelled)                 // (cancelled in the waiting box: nothing to say)
                fm.Error(GcFormatStr(IDS_SI_STOREFAILED, r.Message().c_str()));
        }
        describe(fm);
    };
    auto remove = [&](CGcForm& fm)
    {
        std::string host = SalGitCredHostOf(st.Url);
        std::string user = !st.Url.User.empty() ? st.Url.User : st.StoredUser;
        std::wstring storages = st.StorageName;
        if (!st.Ours)
        {
            // Git sends the erase to every helper it uses, and one without a user name removes the
            // passwords of every user of the server (Git's store and wincred match that way): the
            // user name is asked when not known, and every helper is named (review 457 #2)
            if (user.empty())
            {
                std::wstring hostW = GcW(SalGitDisplayText(host, 300, false));
                CGcForm w;
                w.Title = GcNoMnemonic(GcStr(IDS_SI_BTN_REMOVE));
                w.WidthDip = 420;
                int uf = w.AddEdit(GcFormatStr(IDS_SI_REMOVE_WHO, hostW.c_str()), std::wstring());
                w.Required = {uf};
                w.OkCancel();
                w.Validate = [&](CGcForm& fm2, int b)
                {
                    if (b != IDOK)
                        return true;
                    std::string v = fm2.GetU8(uf);
                    if (v.empty() || !SalGitCredValueOk(v))
                    {
                        fm2.Error(GcStr(v.empty() ? IDS_SI_E_EMPTYUSER : IDS_SI_E_USERCHARS));
                        return false;
                    }
                    return true;
                };
                if (w.Show(fm.Hwnd) != IDOK)
                    return;
                user = w.GetU8(uf);
            }
            storages.clear();
            for (const CSalGitCredHelper& h : st.Helpers)
            {
                std::wstring n = GcStorageName(h);
                if (storages.find(n) == std::wstring::npos)
                    storages += (storages.empty() ? L"" : L", ") + n;
            }
            if (storages.empty())
                storages = st.StorageName;
        }
        std::wstring who = GcW(SalGitDisplayText((user.empty() ? std::string() : user + "@") + host +
                                                     (st.Path.empty() ? std::string() : "/" + st.Path),
                                                 300, false));
        if (!GcAskAction(fm.Hwnd, GcFormatStr(IDS_SI_REMOVE_ASK, who.c_str(), storages.c_str()),
                         GcNoMnemonic(GcStr(IDS_SI_BTN_REMOVE)), 2, true))
            return;
        if (st.Ours)
        {
            std::wstring err;
            std::string proto = st.Url.Scheme;
            bool ok = GcCredStoreUpdate(
                [&](std::vector<CSalGitCredRecord>& recs)
                {
                    bool any = false;
                    for (size_t i = 0; i < recs.size();)
                        if (SalGitLower(recs[i].Protocol) == proto && SalGitCredHostEqual(proto, recs[i].Host, host) &&
                            recs[i].Path == st.Path && (user.empty() || recs[i].User == user))
                        {
                            SalGitCredEraseWiped(recs, i); // (458 R6-3: no secret left in a vacated slot)
                            any = true;
                        }
                        else
                            i++;
                    return any;
                },
                &err);
            if (!ok && !err.empty())
                fm.Error(GcFormatStr(IDS_SI_O_SAVEFAILED, err.c_str()));
        }
        else
        {
            // (without the path every repository's entry of the server went - R3-3)
            CSalGitCredFields c = GcSiRequest(st.Url, user);
            if (user.empty() || !SalGitCredFieldsOk(c, false))
                return; // (never an erase of every user, never a request that reads two ways)
            CGcResult r = GcSiReject(fm.Hwnd, ctx, c);
            if (!r.Ok() && !r.Cancelled)
                fm.Error(GcFormatStr(IDS_SI_REMOVEFAILED, r.Message().c_str()));
        }
        describe(fm);
    };
    auto useGcm = [&](CGcForm& fm)
    {
        // (no repository: an alias of the repository could answer for a missing program - security
        // round 2, S2-8; the system folder as the current one)
        CGcRun v;
        v.Args = {L"credential-manager", L"--version"};
        v.Background = true;
        {
            WCHAR sys[MAX_PATH + 1];
            UINT n = GetSystemDirectoryW(sys, _countof(sys));
            if (n > 0 && n < _countof(sys))
                v.WorkDir.assign(sys, n);
        }
        CGcResult vr = GcSiRun(fm.Hwnd, v, true);
        if (!vr.Ok())
        {
            GcSiNoAnswer = false;
            if (vr.TimedOut)
                fm.Error(GcFormatStr(IDS_SI_E_NOANSWER, (int)(GcSiLimitMs() / 1000)));
            else if (!vr.Cancelled)
                fm.Error(GcStr(IDS_SI_G_NOTINSTALLED));
            return;
        }
        CGcForm g;
        g.Title = GcStr(IDS_SI_G_TITLE);
        g.WidthDip = 480;
        int all = g.AddRadio(GcStr(IDS_SI_G_ALL), true);
        int one = g.AddRadio(GcStr(IDS_SI_G_THIS), false);
        if (untrusted)
        {
            g.Fields[one].Enabled = false;
            g.AddText(GcStr(IDS_SI_UNTRUSTEDNOTE), GcPal().Text2);
        }
        g.OkCancel();
        if (g.Show(fm.Hwnd) != IDOK)
            return;
        bool global = g.Checked(all) || untrusted;
        (void)one;
        GcSiNoAnswer = false;
        CGcSiGcmPlan plan = GcSiGcmPlan(fm.Hwnd, ctx, gitDir, commonDir, global, untrusted);
        if (GcSiNoAnswer) // (458 R7-1: the confirmation would not name every line - nothing is changed)
        {
            GcSiNoAnswer = false;
            fm.Error(GcFormatStr(IDS_SI_E_NOANSWER, (int)(GcSiLimitMs() / 1000)));
            return;
        }
        std::wstring text = GcFormatStr(IDS_SI_G_CONFIRM, plan.File.c_str(), plan.Lines.c_str());
        if (!plan.StoreFiles.empty())
            text += L"\n\n" + GcFormatStr(IDS_SI_G_STOREFILE, plan.StoreFiles.c_str());
        if (!plan.Earlier.empty())
            text += L"\n\n" + GcFormatStr(IDS_SI_G_EARLIER, plan.Earlier.c_str());
        if (SalamanderGeneral->IsPortableEdition())
            text += L"\n\n" + GcStr(IDS_SI_G_PORTABLE);
        if (!GcAskAction(fm.Hwnd, text, GcNoMnemonic(GcStr(IDS_SI_G_TITLE)), 3, false))
            return;
        // 493 (review 1, S2): "credential.helper = manager" written into the repository's own file is a
        // finding - a trusted tab stays trusted with exactly it (SalGitTrustOwnWrite), its value stored
        CSalGitTrustState before;
        before.Untrusted = true; // (no trust state: nothing is adopted)
        if (ctx.Live)
            before = ctx.Live->Get(nullptr);
        CGcResult r = GcSiGcmApply(fm.Hwnd, ctx, plan, global);
        if (r.Ok() && !global && ctx.Live)
        {
            bool adopted = false;
            uint32_t value = 0;
            GcPumped([&]()
                     { adopted = GcTrustAdoptOwnWrite(ctx, before, {{"credential.helper", "manager"}}, &value); });
            CGcTabRepo* t = f->TabById(tabId);
            if (adopted && t != nullptr)
                f->AdoptTrustValue(t, value);
        }
        if (!r.Ok() && !r.Cancelled)
            fm.Error(GcFormatStr(IDS_SI_G_FAILED, r.Message().c_str()));
        describe(fm);
    };
    form.Validate = [&](CGcForm& fm, int b)
    {
        if (b == 101)
            enter(fm);
        else if (b == 102)
            remove(fm);
        else if (b == 103)
            useGcm(fm);
        else
            return true;
        return false;
    };
    form.Show(f->HWindow);
}

// ---------------------------------------------------------------------------
// the Options Passwords page

CGcPasswordsPage::~CGcPasswordsPage()
{
    for (CEntry& e : Entries)
        GcWipe(e.Secret);
}

void CGcPasswordsPage::Read()
{
    for (CEntry& e : Entries)
        GcWipe(e.Secret);
    Entries.clear();
    std::vector<CSalGitCredRecord> recs;
    State = GcCredStoreRead(&recs, &Error);
    for (const CSalGitCredRecord& r : recs)
    {
        // (the page holds no stored secret: an edit that keeps one takes it at OK)
        CEntry e;
        e.Protocol = e.OProtocol = r.Protocol;
        e.Host = e.OHost = r.Host;
        e.Path = e.OPath = r.Path; // (credential.useHttpPath: Git names the path - review 457 #3)
        e.User = e.OUser = r.User;
        e.LastUsed = r.LastUsed;
        e.Refused = r.Refused;
        e.Original = true;
        Entries.push_back(e);
    }
    GcWipeRecords(recs);
}

std::vector<int> CGcPasswordsPage::Visible()
{
    std::vector<int> v;
    for (int i = 0; i < (int)Entries.size(); i++)
        if (!Entries[i].Deleted)
            v.push_back(i);
    return v;
}

static std::wstring GcPwDate(unsigned long long ft)
{
    if (ft == 0)
        return L"-";
    FILETIME f, lf;
    f.dwLowDateTime = (DWORD)(ft & 0xFFFFFFFFULL); // masked: /RTCc of the debug build
    f.dwHighDateTime = (DWORD)(ft >> 32);
    SYSTEMTIME st;
    if (!FileTimeToLocalFileTime(&f, &lf) || !FileTimeToSystemTime(&lf, &st))
        return L"-";
    WCHAR b[100];
    if (GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, b, 100, NULL) == 0)
        return L"-";
    return b;
}

void CGcPasswordsPage::Fill(CGcForm& form)
{
    if (form.Hwnd == NULL)
        return;
    HWND lb = form.Fields[List].Ctl;
    int cur = (int)SendMessageW(lb, LB_GETCURSEL, 0, 0);
    SendMessageW(lb, LB_RESETCONTENT, 0, 0);
    std::vector<int> v = Visible();
    if (State == gcsUnreadable && !StartNew)
        form.SetValue(Status, GcFormatStr(IDS_SI_O_UNREADABLE, Error.c_str()));
    else
        form.SetValue(Status, v.empty() ? GcStr(IDS_SI_O_EMPTY) : std::wstring());
    for (int i : v)
    {
        const CEntry& e = Entries[i];
        std::wstring server = GcW(SalGitDisplayText(e.Protocol + "://" + e.Host + (e.Path.empty() ? "" : "/" + e.Path), 300, false));
        std::wstring user = e.User.empty() ? GcStr(IDS_SI_O_NOUSER) : GcW(SalGitDisplayText(e.User, 300, false));
        std::wstring line = GcFormatStr(IDS_SI_O_ENTRY, server.c_str(), user.c_str(), GcPwDate(e.LastUsed).c_str());
        if (e.Refused)
            line += L"    " + GcStr(IDS_SI_O_REFUSEDMARK);
        SendMessageW(lb, LB_ADDSTRING, 0, (LPARAM)line.c_str());
    }
    if (cur >= (int)v.size())
        cur = (int)v.size() - 1;
    SendMessageW(lb, LB_SETCURSEL, cur, 0);
    bool readable = State != gcsUnreadable || StartNew;
    EnableWindow(GetDlgItem(form.Hwnd, First), readable);
    EnableWindow(GetDlgItem(form.Hwnd, First + 1), readable && !v.empty());
    EnableWindow(GetDlgItem(form.Hwnd, First + 2), readable && !v.empty());
    EnableWindow(GetDlgItem(form.Hwnd, First + 3), readable && !v.empty());
    HWND sn = GetDlgItem(form.Hwnd, First + 4);
    EnableWindow(sn, State == gcsUnreadable && !StartNew);
}

void CGcPasswordsPage::Add(CGcForm& form, int page, int firstButton)
{
    (void)page;
    First = firstButton;
    Read();
    bool storeMode = GcCredStoreMode();
    form.AddSection(GcStr(IDS_SI_O_WHERE));
    ModeGit = form.AddRadio(GcStr(IDS_SI_O_GITSETUP), !storeMode);
    ModeStore = form.AddRadio(GcStr(IDS_SI_O_OWNSTORE), storeMode);
    // Git's setup: the helpers of the user's and the system's configuration (not a repository's)
    form.AddSection(GcStr(IDS_SI_O_GITHELPERS));
    std::wstring helpers;
    // 458 (R7-1): both levels are read on workers, each ended after 10 s; this thread - Tandem Commander's
    // main thread when Options is opened from its menu - waits without dispatching anything (rules 143
    // and 421: no message of the program runs inside the page's construction)
    std::vector<CSalGitScopedConfig> levelRecs[2];
    bool levelNoAnswer[2] = {false, false};
    std::wstring levelNotRead[2]; // 458 review round 3 (C): why a level was not read ("" = it was)
    auto readLevel = [&](int i)
    {
        CGcRun run;
        run.Args = {L"config", i == 0 ? L"--system" : L"--global", L"--show-scope", L"--show-origin", L"-z", L"--get-regexp",
                    L"^credential\\..*helper$"};
        run.LimitMs = 10000;
        CGcResult r = GcRun(run);
        levelRecs[i] = SalGitParseScopedConfigZ(r.Out);
        GcWipe(r.Out); // (an inline helper's text)
        levelNoAnswer[i] = r.TimedOut;
        // Git did not start (no Git known) or failed otherwise than "no such key" (exit 1): the page
        // never says "Git keeps no passwords" for a setup it did not read
        if (!r.TimedOut && (!r.Started || (r.Exit != 0 && r.Exit != 1)))
            levelNotRead[i] = r.Message();
    };
    {
        std::thread workers[2];
        for (int i = 0; i < 2; i++)
        {
            try
            {
                workers[i] = std::thread(readLevel, i);
            }
            catch (...)
            {
                readLevel(i); // (no thread: read here, the limit still holds)
            }
        }
        for (std::thread& t : workers)
            if (t.joinable())
                t.join();
    }
    for (int level = 0; level < 2; level++)
    {
        // 458 review round 3 (F): said once when both levels did not answer (each read has its own 10 s)
        if (levelNoAnswer[level] && !(level == 1 && levelNoAnswer[0]))
            helpers += (helpers.empty() ? L"" : L"\n") + GcFormatStr(IDS_SI_E_NOANSWER, 10);
        if (!levelNotRead[level].empty() && !(level == 1 && !levelNotRead[0].empty() && levelNotRead[0] == levelNotRead[1]))
            helpers += (helpers.empty() ? L"" : L"\n") + GcFormatStr(IDS_SI_O_NOTREAD, levelNotRead[level].c_str());
        for (const CSalGitScopedConfig& e : levelRecs[level])
        {
            if (e.Value.empty())
                continue;
            CSalGitCredHelper h;
            h.Value = e.Value;
            h.Kind = SalGitCredHelperKind(e.Value, &h.File, GcOwnHelperValue());
            h.Scope = e.Scope;
            h.Origin = e.Origin;
            std::wstring l = GcHelperLine(h);
            std::string key = SalGitLower(e.Key);
            if (key != "credential.helper")
                l += L"  [" + GcW(SalGitDisplayText(e.Key.substr(11, e.Key.size() > 18 ? e.Key.size() - 18 : 0), 300, false)) + L"]";
            helpers += (helpers.empty() ? L"" : L"\n") + l;
        }
    }
    form.AddText(helpers.empty() ? GcStr(IDS_SI_NOHELPER) : helpers, GcPal().Text2);
    form.AddSection(GcStr(IDS_SI_O_STORE));
    std::wstring path = GcCredStorePath();
    form.AddText(GcFormatStr(IDS_SI_O_FILE, path.empty() ? GcStr(IDS_CS_ERR_NOFOLDER).c_str() : path.c_str()), GcPal().Text2);
    form.AddText(GcStr(IDS_SI_O_PROTECT), GcPal().Text2);
    if (SalamanderGeneral->IsPortableEdition())
        form.AddText(GcStr(IDS_SI_O_PORTABLE), GcPal().Warning);
    List = form.AddList(std::wstring(), std::vector<std::wstring>(), 5);
    // (its height is laid out once: the longest text it can show)
    Status = form.AddText(State == gcsUnreadable ? GcFormatStr(IDS_SI_O_UNREADABLE, Error.c_str()) : GcStr(IDS_SI_O_EMPTY), GcPal().Text2);
    // the page's own buttons in a row under the list (UX review M1: in the bottom row they ran out
    // of the dialog); Start a New Store only for an unreadable store (contracts/ui.md)
    form.AddButton(First, GcStr(IDS_SI_O_ADD));
    form.AddButton(First + 1, GcStr(IDS_SI_O_EDIT));
    form.AddButton(First + 2, GcStr(IDS_SI_O_DELETE));
    form.AddButton(First + 3, GcStr(IDS_SI_O_DELALL));
    int count = 4;
    if (State == gcsUnreadable)
    {
        form.AddButton(First + 4, GcStr(IDS_SI_O_STARTNEW));
        count = 5;
    }
    for (int i = 0; i < count; i++)
    {
        form.ButtonRow[First + i] = Status;
        form.ButtonPage[First + i] = page;
    }
    auto prevInit = form.OnInit;
    form.OnInit = [this, prevInit](CGcForm& fm)
    {
        if (prevInit)
            prevInit(fm);
        Fill(fm);
    };
}

bool CGcPasswordsPage::EditEntry(CGcForm& form, CEntry* e)
{
    CGcForm d;
    d.Title = GcStr(IDS_SI_O_ENTRY_TITLE);
    d.WidthDip = 460;
    // (the host written so that reading it back gives the same host - 458 R3-2: the field is decoded)
    // 458 (R2-6): an entry of one repository's path (credential.useHttpPath) shows its whole address,
    // read-only - its server is never changed: the path belongs to that server, and carried to
    // another one silently it would name a repository there nobody chose (add a new entry instead)
    bool pathEntry = e != nullptr && !e->Path.empty();
    std::string server0 = e != nullptr ? SalGitCredUrlOf(e->Protocol, e->Host, pathEntry ? e->Path : std::string()) : std::string("https://");
    int s = d.AddEdit(GcStr(IDS_SI_O_SERVERFIELD), GcW(server0));
    if (pathEntry)
        d.OnInit = [s](CGcForm& fm)
        { SendMessageW(fm.Fields[s].Ctl, EM_SETREADONLY, TRUE, 0); };
    int u = d.AddEdit(GcStr(IDS_SI_D_USERFIELD), e != nullptr ? GcW(e->User) : std::wstring());
    int p = d.AddSecret(GcStr(IDS_SI_D_PASSFIELD));
    if (e != nullptr)
        d.AddText(GcStr(IDS_SI_O_KEEPSECRET), GcPal().Text2);
    else
        d.Required = {p};
    d.OkCancel();
    std::string protocol, host;
    d.Validate = [&](CGcForm& fm, int b)
    {
        if (b != IDOK)
            return true;
        CSalGitCredUrl url;
        if (pathEntry)
            url.Ok = true, url.Scheme = SalGitLower(e->Protocol); // (the server is the entry's own: read-only)
        else
        {
            std::string sv = fm.GetU8(s);
            url = SalGitParseCredUrl(sv);
            // https, or http to this computer: the Git Client never keeps a password that would travel
            // readable (F9 - the rule of the sign-in question; refute-first N2: a stored loopback entry
            // could not be edited)
            bool schemeOk = url.Scheme == "https" || (url.Scheme == "http" && !SalGitCredPlainHttp(url.Scheme, SalGitCredHostOf(url)));
            if (!url.Ok || !schemeOk || !url.User.empty() || !url.Path.empty() || !SalGitCredValueOk(sv) ||
                sv.find('@') != std::string::npos)
            {
                fm.Error(GcStr(IDS_SI_O_BADSERVER));
                return false;
            }
        }
        if (!SalGitCredValueOk(fm.GetU8(u)))
        {
            fm.Error(GcStr(IDS_SI_E_USERCHARS));
            return false;
        }
        const std::string& sec = fm.Secret(p);
        if (!GcSecretOk(sec))
        {
            fm.Error(GcStr(IDS_SI_E_LINEBREAK));
            return false;
        }
        if (e == nullptr && sec.empty())
        {
            fm.Error(GcStr(IDS_SI_E_EMPTY));
            return false;
        }
        protocol = url.Scheme;
        host = pathEntry ? e->Host : SalGitCredHostOf(url);
        return true;
    };
    if (d.Show(form.Hwnd) != IDOK)
        return false;
    std::string user = d.GetU8(u);
    const std::string& sec = d.Secret(p);
    // one entry per server, path and user: an existing one (not this) is replaced (an edited entry
    // keeps its path; a new one has none)
    std::string path = e != nullptr ? e->Path : std::string();
    for (CEntry& o : Entries)
        if (&o != e && !o.Deleted && SalGitLower(o.Protocol) == protocol && SalGitCredHostEqual(protocol, o.Host, host) &&
            o.Path == path && o.User == user)
            o.Deleted = true;
    CEntry n;
    CEntry* t = e;
    if (t == nullptr)
    {
        SalGitPushWiped(Entries, n, [](CEntry& x)
                        { GcWipe(x.Secret); }); // (R3-4)
        t = &Entries.back();
    }
    t->Protocol = protocol;
    t->Host = host;
    t->User = user;
    if (!sec.empty())
    {
        GcWipe(t->Secret);
        t->Secret = sec;
        t->NewSecret = true;
        t->Refused = false;
    }
    Changed = true;
    return true;
}

bool CGcPasswordsPage::Button(CGcForm& form, int button)
{
    if (button < First || button > First + 4)
        return false;
    std::vector<int> v = Visible();
    int sel = (int)SendMessageW(form.Fields[List].Ctl, LB_GETCURSEL, 0, 0);
    CEntry* cur = sel >= 0 && sel < (int)v.size() ? &Entries[v[sel]] : nullptr;
    switch (button - First)
    {
    case 0:
        EditEntry(form, nullptr);
        break;
    case 1:
        if (cur != nullptr)
            EditEntry(form, cur);
        break;
    case 2:
        if (cur != nullptr)
        {
            cur->Deleted = true;
            GcWipe(cur->Secret);
            Changed = true;
        }
        break;
    case 3:
        if (!v.empty() && GcAskAction(form.Hwnd, GcFormatStr(IDS_SI_O_DELALL_ASK, (int)v.size()), GcNoMnemonic(GcStr(IDS_SI_O_DELALL)), 2, true))
        {
            for (int i : v)
            {
                Entries[i].Deleted = true;
                GcWipe(Entries[i].Secret);
            }
            Changed = true;
        }
        break;
    case 4:
        if (State == gcsUnreadable && GcAskAction(form.Hwnd, GcStr(IDS_SI_O_STARTNEW_ASK), GcNoMnemonic(GcStr(IDS_SI_O_STARTNEW)), 2, true))
        {
            // (done at OK: Cancel leaves the file as it is)
            StartNew = true;
            for (CEntry& e : Entries)
                GcWipe(e.Secret); // (458 R6-5: a secret typed before is not freed unwiped)
            Entries.clear();
            Changed = true;
        }
        break;
    }
    Fill(form);
    return true;
}

int CGcPasswordsPage::Mode(CGcForm& form)
{
    return form.Checked(ModeStore) ? 1 : 0;
}

bool CGcPasswordsPage::Apply(HWND parent)
{
    if (!Changed)
        return true;
    std::wstring err;
    if (StartNew && !GcCredStoreStartNew(&err))
    {
        CGcForm b;
        b.Title = GcStr(IDS_G_O_PASSWORDS);
        b.IconKind = 4;
        b.AddText(GcFormatStr(IDS_SI_O_NOTSAVED, err.c_str()));
        b.AddButton(IDOK, GcStr(IDS_BTN_OK));
        b.Show(parent);
        return false;
    }
    // applied as operations onto the store as it is now (another copy may have changed it); an edited
    // entry is changed in place - its Created, last use and later versions' lines stay, its refused
    // mark goes only with a new password (458, R2-6; erases wipe, R6-3)
    bool ok = GcCredStoreUpdate([&](std::vector<CSalGitCredRecord>& recs)
                                { return SalGitCredApplyEdits(recs, Entries, GcCredNow()); },
                                &err);
    if (ok) // 458 (R3-4): a background fetch paused for a changed entry's server tries again
        for (const CEntry& e : Entries)
            if (!e.Original || e.Deleted || e.NewSecret || e.Protocol != e.OProtocol || e.Host != e.OHost || e.User != e.OUser ||
                e.Path != e.OPath)
            {
                GcBgLiftNote(e.Protocol, e.Host);
                if (e.Original)
                    GcBgLiftNote(e.OProtocol, e.OHost);
            }
    for (CEntry& e : Entries)
        GcWipe(e.Secret);
    if (!ok)
    {
        CGcForm b;
        b.Title = GcStr(IDS_G_O_PASSWORDS);
        b.IconKind = 4;
        b.AddText(GcFormatStr(IDS_SI_O_NOTSAVED, err.c_str()));
        b.AddButton(IDOK, GcStr(IDS_BTN_OK));
        b.Show(parent);
    }
    return ok;
}

#ifdef _DEBUG
// ---------------------------------------------------------------------------
// 458 G5: a Debug-only test seam, never in a release build (specs/458-git-credential-security-audit/
// probe/g5). A test program loads gitclient.spl on its own (no Tandem Commander) and runs the Sign In
// dialog's Git calls as the dialog does, without the window (no pumping, no waiting box): 'op' -
// remotes (the list's items), fill / approve / reject <remote URL> (the request's fields and Git's
// exit; approve sends the password "p" for the address's user or "u"), gcm <global|local>[,apply] (the
// confirmation's file, lines, helpers asked first; apply: the change), storage <helper value> (the
// helper's name in the texts), readconfig (the command log's output of the helper read). 'lang': the
// language module (.slg) for the texts ("" = none). GC458_LIMITMS overrides the 30 s limit.
// Review round 1: wbapprove / wbfill <remote URL> (V1-1, the waiting path's freed copies of a secret)
void GcTestFreedScanBegin(const unsigned char* masked, size_t n, unsigned char key); // gcprocess.cpp
int GcTestFreedScanEnd(std::string* sizes);
void GcTestEnsureDebug(); // gcframe.cpp

extern "C" __declspec(dllexport) int GcTest458SignIn(const wchar_t* op, const wchar_t* gitExe, const wchar_t* lang, const wchar_t* repoDir,
                                                     const wchar_t* arg, char* report, int reportSize)
{
    if (lang != nullptr && *lang != 0 && HLanguage == NULL)
        HLanguage = LoadLibraryExW(lang, NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    GcSetGitExe(gitExe);
    CGcRepoCtx ctx;
    ctx.Top = repoDir != nullptr ? repoDir : L"";
    CGcCommandLog log;
    ctx.Log = &log;
    if (!ctx.Top.empty())
    {
        // 493 (review 1, M1): as a tab's context - with the tab's trust state, so the runs take the
        // checked path of GcRun (a copy of the run) as they do in the program
        CGcRepoPaths p;
        std::wstring msg;
        if (GcDiscover(ctx.Top, std::wstring(), &p, &msg, &log) == gdrOk)
        {
            ctx.Live = std::make_shared<CGcTrustLive>();
            ctx.Live->Paths = p;
            ctx.Live->Top = p.TopLevel;
            ctx.Live->Ceiling = SalGitCeilingOf(p.TopLevel);
            CGcRepoCtx sc = ctx;
            std::vector<CSalGitTrustFinding> f = GcTrustScan(sc, p, &ctx.Live->Watch);
            ctx.Live->State.Findings = f;
            ctx.Live->State.Rescan = SalGitFindingsInclude(f);
        }
    }
    std::string o = GcU8(op != nullptr ? op : L""), a = GcU8(arg != nullptr ? arg : L"");
    std::string rep;
    int ret = 0;
    DWORD t0 = GetTickCount();
    if (o == "remotes")
    {
        for (const CGcSiRemote& r : GcSiReadRemotes(NULL, ctx))
            rep += "item: " + GcU8(GcSiRemoteItem(r)) + "\n";
    }
    else if (o == "wbapprove" || o == "wbfill")
    {
        // 458 review 1 (V1-1): approve / fill through the dialog's waiting path (GcSiRun -> GcRunWaitBox:
        // 'dlg' a window of this thread), the debug heap's freed blocks scanned for the secret named by
        // GC458_SECRET (hex of its bytes XOR 0x5A): approve sends it as the password, fill reads it from a
        // helper that keeps it (the fixture's store file). The worker thread is waited for before the scan
        // ends (its objects are freed when it ends)
        GcTestEnsureDebug(); // (the waiting path's worker is a CThread)
        unsigned char masked[128];
        size_t n = 0;
        char hex[260];
        DWORD hn = GetEnvironmentVariableA("GC458_SECRET", hex, sizeof(hex));
        for (DWORD i = 0; hn < sizeof(hex) && i + 1 < hn && n < sizeof(masked); i += 2)
        {
            char two[3] = {hex[i], hex[i + 1], 0};
            masked[n++] = (unsigned char)strtoul(two, NULL, 16);
        }
        HWND dlg = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, NULL, NULL, DLLInstance, NULL);
        CSalGitCredUrl u;
        GcSiIsHttp(a, &u);
        std::vector<CSalGitScopedConfig> recs = GcSiReadConfig(NULL, ctx, false);
        std::vector<CSalGitCredHelper> helpers =
            SalGitCredHelpersFor(recs, SalGitCredUrlOf(u.Scheme, SalGitCredHostOf(u), u.Path, u.User), GcOwnHelperValue());
        CSalGitCredFields c = GcSiRequest(u, u.User.empty() ? std::string("u") : u.User);
        std::string pw;
        pw.reserve(n + 1);
        for (size_t i = 0; i < n; i++)
            pw += (char)(masked[i] ^ 0x5A);
        GcTestFreedScanBegin(masked, n, 0x5A);
        if (o == "wbapprove")
        {
            c.Password.swap(pw);
            c.HasPassword = true;
            CGcResult r = GcSiApprove(dlg, ctx, c);
            rep += "wbapprove: exit=" + std::to_string((int)r.Exit) + "\n";
        }
        else
        {
            CGcSiStored s = GcSiStoredInGit(dlg, ctx, helpers, u);
            rep += "wbfill: known=" + std::to_string((int)s.Known) + " yes=" + std::to_string((int)s.Yes) + "\n";
        }
        for (int i = 0; i < 500 && GcWorkersRunning() > 0; i++)
            Sleep(10);
        Sleep(100);
        std::string sizes;
        int hits = GcTestFreedScanEnd(&sizes);
        GcWipe(pw);
        rep += "secret-bytes=" + std::to_string(n) + " freed-with-secret=" + std::to_string(hits) + " sizes=" + sizes + "\n";
        if (dlg != NULL)
            DestroyWindow(dlg);
    }
    else if (o == "cfgscan")
    {
        // 458 review round 3 (H): the dialog's reads of the configuration (GcSiReadConfig, the user's
        // levels, the helpers for the remote 'arg', the Git Credential Manager plan's 'all') with an
        // inline helper that holds the secret named by GC458_SECRET: the freed heap blocks that held it
        unsigned char masked[128];
        size_t n = 0;
        char hex[260];
        DWORD hn = GetEnvironmentVariableA("GC458_SECRET", hex, sizeof(hex));
        for (DWORD i = 0; hn < sizeof(hex) && i + 1 < hn && n < sizeof(masked); i += 2)
        {
            char two[3] = {hex[i], hex[i + 1], 0};
            masked[n++] = (unsigned char)strtoul(two, NULL, 16);
        }
        CGcResult gd = GcRun(ctx.Make({L"rev-parse", L"--path-format=absolute", L"--git-dir", L"--git-common-dir"}));
        std::vector<std::string> dirs = SalGitSplit(gd.Out, '\n');
        std::wstring gitDir = dirs.size() > 0 ? GcW(SalGitToWindowsPath(dirs[0])) : std::wstring();
        std::wstring commonDir = dirs.size() > 1 ? GcW(SalGitToWindowsPath(dirs[1])) : gitDir;
        CSalGitCredUrl u;
        GcSiIsHttp(a, &u);
        size_t nRecs = 0, nHelpers = 0, nUser = 0;
        GcTestFreedScanBegin(masked, n, 0x5A);
        {
            std::vector<CSalGitScopedConfig> recs = GcSiReadConfig(NULL, ctx, false);
            std::vector<CSalGitCredHelper> helpers =
                SalGitCredHelpersFor(recs, SalGitCredUrlOf(u.Scheme, SalGitCredHostOf(u), u.Path, u.User), GcOwnHelperValue());
            std::vector<CSalGitScopedConfig> user = GcSiUserConfig();
            CGcSiGcmPlan p = GcSiGcmPlan(NULL, ctx, gitDir, commonDir, false, false);
            nRecs = recs.size(), nHelpers = helpers.size(), nUser = user.size();
        }
        std::string sizes;
        int hits = GcTestFreedScanEnd(&sizes);
        rep += "cfgscan: records=" + std::to_string(nRecs) + " helpers=" + std::to_string(nHelpers) + " user-records=" +
               std::to_string(nUser) + " secret-bytes=" + std::to_string(n) + " freed-with-secret=" + std::to_string(hits) +
               " sizes=" + sizes + "\n";
        ret = hits;
    }
    else if (o == "fill" || o == "approve" || o == "reject")
    {
        CSalGitCredUrl u;
        GcSiIsHttp(a, &u); // (the dialog's own reading of a remote's address)
        std::vector<CSalGitScopedConfig> recs = GcSiReadConfig(NULL, ctx, false);
        std::string path = GcSiHttpPath(recs, u);
        std::string user = u.User.empty() ? std::string("u") : u.User;
        CSalGitCredFields c = GcSiRequest(u, o == "fill" ? u.User : user);
        (void)path;
        rep += "request: protocol=" + c.Protocol + " host=" + c.Host + " path=" + c.Path + " user=" + c.User + "\n";
        if (o == "fill")
        {
            std::vector<CSalGitCredHelper> helpers =
                SalGitCredHelpersFor(recs, SalGitCredUrlOf(u.Scheme, SalGitCredHostOf(u), u.Path, u.User), GcOwnHelperValue());
            CGcSiStored s = GcSiStoredInGit(NULL, ctx, helpers, u);
            rep += "fill: known=" + std::to_string((int)s.Known) + " yes=" + std::to_string((int)s.Yes) + " manager=" +
                   std::to_string((int)s.Manager) + " timedout=" + std::to_string((int)s.TimedOut) + "\n";
        }
        else
        {
            CGcResult r;
            if (o == "approve")
            {
                c.Password = "p";
                c.HasPassword = true;
                r = GcSiApprove(NULL, ctx, c);
            }
            else
                r = GcSiReject(NULL, ctx, c);
            rep += o + ": exit=" + std::to_string((int)r.Exit) + " timedout=" + std::to_string((int)r.TimedOut) + "\n";
            ret = (int)r.Exit;
        }
    }
    else if (o == "gcm")
    {
        bool global = a.compare(0, 6, "global") == 0;
        CGcResult gd = GcRun(ctx.Make({L"rev-parse", L"--path-format=absolute", L"--git-dir", L"--git-common-dir"}));
        std::vector<std::string> dirs = SalGitSplit(gd.Out, '\n');
        std::wstring gitDir = dirs.size() > 0 ? GcW(SalGitToWindowsPath(dirs[0])) : std::wstring();
        std::wstring commonDir = dirs.size() > 1 ? GcW(SalGitToWindowsPath(dirs[1])) : gitDir;
        CGcSiGcmPlan p = GcSiGcmPlan(NULL, ctx, gitDir, commonDir, global, false);
        rep += "file: " + GcU8(p.File) + "\nlines:\n" + GcU8(p.Lines) + "\nstorefiles: " + GcU8(p.StoreFiles) +
               "\nearlier: " + GcU8(p.Earlier) + "\n";
        for (const std::string& v : p.EarlierValues)
            rep += "earlier-value: " + v + "\n";
        for (const std::string& f : p.Origins)
            rep += "origin: " + f + "\n";
        if (a.find(",apply") != std::string::npos)
        {
            CGcResult r = GcSiGcmApply(NULL, ctx, p, global);
            rep += "apply: exit=" + std::to_string((int)r.Exit) + " message=" + GcU8(r.Message()) + "\n";
            ret = (int)r.Exit;
        }
    }
    else if (o == "storage")
    {
        CSalGitCredHelper h;
        h.Value = a;
        h.Kind = SalGitCredHelperKind(a, &h.File, GcOwnHelperValue());
        rep += "storage: " + GcU8(GcStorageName(h)) + "\n";
    }
    else if (o == "readconfig")
        GcSiReadConfig(NULL, ctx, false);
    else if (o == "failure")
    {
        // review round 2 (V2-5): the run's outcome text for Git's error output 'arg' (a remote run that
        // failed, nothing typed): the helper it names is the one Git asked for that address
        CGcResult r;
        r.Started = true;
        r.Remote = true;
        r.Exit = 128;
        r.Err = a;
        CGcSignInFailure f = GcSignInFailure(&ctx, r);
        rep += "failure: is=" + std::to_string((int)f.Is) + " url=" + f.Url + " text=" + GcU8(f.Text) + "\n";
    }
    for (const CGcLogEntry& e : log.Get())
    {
        std::string out = e.Out;
        std::replace(out.begin(), out.end(), '\0', '|');
        rep += "log: " + e.Command + "\n  out: " + out + "\n";
    }
    rep += "ms=" + std::to_string(GetTickCount() - t0) + "\n";
    if (report != nullptr && reportSize > 0)
    {
        size_t n = (std::min)(rep.size(), (size_t)reportSize - 1);
        memcpy(report, rep.data(), n);
        report[n] = 0;
    }
    return ret;
}
#endif // _DEBUG
