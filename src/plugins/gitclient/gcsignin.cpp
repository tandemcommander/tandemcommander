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

static thread_local std::deque<CGcSignInRequest*> GcSiQueue;
static thread_local bool GcSiShowing = false;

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
    while (!GcSiQueue.empty())
    {
        CGcSignInRequest* r = GcSiQueue.front();
        GcSiQueue.pop_front();
        r->Abandoned = true;
        GcSiFinish(r, false);
    }
}

// the window a question goes to: the run's progress window when it is shown, else the Git window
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
    if (run && run->Wnd != nullptr && run->Wnd->IsVisible())
        return run->Wnd->Hwnd;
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
    if (host.empty())
        host = GcStr(IDS_SI_F_THESERVER);
    CGcForm form;
    form.WidthDip = 480;
    int field = -1, field2 = -1, remember = -1;
    bool secret = true;
    auto warnings = [&]()
    {
        if (req->StoredRefused)
            form.AddText(GcFormatStr(IDS_SI_D_REFUSED, (user.empty() ? host : user).c_str()), GcPal().Warning);
        if (!req->HostIsRemote)
            form.AddText(GcFormatStr(IDS_SI_D_NOTREMOTE, host.c_str()), GcPal().Warning);
        if (req->PlainHttp)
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
        else if (req->StoreMode)
            form.AddText(GcStr(IDS_SI_D_STOREMODE), GcPal().Text2);
        else
            remember = form.AddCheck(GcStr(IDS_SI_D_REMEMBER), false);
    };
    switch (req->Kind)
    {
    case gapUsername:
        form.Title = GcFormatStr(IDS_SI_D_TITLE, host.c_str());
        form.IconKind = 3;
        warnings();
        form.AddText(GcFormatStr(IDS_SI_D_USERNAME, server.c_str(), tab.c_str()));
        field = form.AddEdit(GcStr(IDS_SI_D_USERFIELD), std::wstring());
        field2 = form.AddSecret(GcStr(IDS_SI_D_PASSFIELD)); // (Git asks for it next: one dialog)
        storage();
        form.Required = {field, field2};
        secret = false;
        form.AddButton(IDOK, GcStr(IDS_SI_D_BTN_SIGNIN));
        form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
        break;
    case gapPassword:
        form.Title = GcFormatStr(IDS_SI_D_TITLE, host.c_str());
        form.IconKind = 3;
        warnings();
        if (!user.empty())
            form.AddText(GcFormatStr(IDS_SI_D_PASSWORD, user.c_str(), server.c_str(), tab.c_str()));
        else
            form.AddText(GcFormatStr(IDS_SI_D_PASSWORDNOUSER, server.c_str(), tab.c_str()));
        field = form.AddSecret(GcStr(IDS_SI_D_PASSFIELD));
        storage();
        form.Required = {field};
        form.AddButton(IDOK, GcStr(IDS_SI_D_BTN_SIGNIN));
        form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
        break;
    case gapSshPassphrase:
        form.Title = GcStr(IDS_SI_D_SSHPASS_TITLE);
        form.IconKind = 3;
        form.AddText(GcFormatStr(IDS_SI_D_SSHPASS, GcW(SalGitDisplayText(req->KeyFile, 600, false)).c_str()));
        field = form.AddSecret(GcStr(IDS_SI_D_PASSPHRASEFIELD));
        form.Required = {field};
        form.OkCancel();
        break;
    case gapSshPassword:
        form.Title = GcFormatStr(IDS_SI_D_TITLE, host.c_str());
        form.IconKind = 3;
        if (!req->HostIsRemote)
            form.AddText(GcFormatStr(IDS_SI_D_NOTREMOTE, host.c_str()), GcPal().Warning);
        form.AddText(GcFormatStr(IDS_SI_D_SSHPW, user.c_str(), host.c_str()));
        field = form.AddSecret(GcStr(IDS_SI_D_SSHPWFIELD));
        form.Required = {field};
        form.OkCancel();
        break;
    case gapSshHostKey:
        // ssh's own text: the host, the key type and the fingerprint (cleaned, line breaks kept)
        form.Title = GcStr(IDS_SI_D_HOSTKEY_TITLE);
        form.IconKind = 2;
        if (!req->HostIsRemote)
            form.AddText(GcFormatStr(IDS_SI_D_NOTREMOTE, host.c_str()), GcPal().Warning);
        form.AddText(GcW(SalGitDisplayText(req->PromptText, 2000, true)));
        form.AddButton(IDOK, GcStr(IDS_SI_D_BTN_TRUST));
        form.AddButton(IDCANCEL, GcStr(IDS_BTN_CANCEL));
        form.DefaultIndex = 1; // (trusting a key is never the default)
        secret = false;
        break;
    default:
        form.Title = GcFormatStr(IDS_SI_D_TITLE, host.c_str());
        form.IconKind = 3;
        if (!req->HostIsRemote)
            form.AddText(GcFormatStr(IDS_SI_D_NOTREMOTE, host.c_str()), GcPal().Warning);
        form.AddText(GcFormatStr(IDS_SI_D_OTHER, host.c_str()));
        form.AddText(GcW(SalGitDisplayText(req->PromptText, 2000, true)), GcPal().Text2);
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
    form.OnInit = [&](CGcForm& fm)
    {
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
    while (!GcSiQueue.empty() && !f->ClosingAll)
    {
        CGcSignInRequest* r = GcSiQueue.front();
        GcSiQueue.pop_front();
        GcSiShow(f, r);
    }
    GcSiShowing = false;
}

void GcSignInPosted(CGcFrame* f, CGcSignInRequest* req)
{
    if (req == nullptr)
        return;
    GcSiQueue.push_back(req);
    GcSiPump(f);
}

void GcSignInTimer(CGcFrame* f)
{
    if (GcSiQueue.empty())
    {
        KillTimer(f->HWindow, GC_TIMER_SIGNIN);
        return;
    }
    // (questions abandoned meanwhile are answered at once)
    for (size_t i = 0; i < GcSiQueue.size();)
        if (GcSiQueue[i]->Abandoned)
        {
            CGcSignInRequest* r = GcSiQueue[i];
            GcSiQueue.erase(GcSiQueue.begin() + i);
            GcSiFinish(r, false);
        }
        else
            i++;
    GcSiPump(f);
}

// ---------------------------------------------------------------------------
// why a run failed to sign in

// the helper records of the user's and the system's configuration (not a repository's)
static std::vector<CSalGitScopedConfig> GcSiUserConfig()
{
    std::vector<CSalGitScopedConfig> all;
    for (const WCHAR* level : {L"--system", L"--global"})
    {
        CGcRun run;
        run.Args = {L"config", level, L"--show-scope", L"--show-origin", L"-z", L"--get-regexp", L"^credential\\."};
        CGcResult r = GcRun(run);
        for (const CSalGitScopedConfig& e : SalGitParseScopedConfigZ(r.Out))
            all.push_back(e);
    }
    return all;
}

static std::vector<CSalGitScopedConfig> GcSiReadConfig(const CGcRepoCtx& ctx, bool untrusted);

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
    switch (a.Kind)
    {
    case gafSshHostKey:
        f.Text = GcFormatStr(IDS_SI_F_SSHHOST, host.c_str()) + L" " + GcStr(IDS_SI_F_SSHHOST2);
        return f;
    case gafSshHostChanged:
        f.Text = GcFormatStr(IDS_SI_F_SSHCHANGED, host.c_str()) + L" " + GcStr(IDS_SI_F_SSHCHANGED2);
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
    bool untrusted = r.SignIn.Untrusted || (ctx != nullptr && ctx->Untrusted);
    if (untrusted)
    {
        f.Text = GcFormatStr(IDS_SI_F_UNTRUSTED, host.c_str()) + L" " + GcStr(IDS_SI_F_UNTRUSTED2);
        return f;
    }
    if (r.SignIn.Background && a.Kind == gafMissing)
    {
        f.Text = GcFormatStr(IDS_SI_F_BG, host.c_str()) + L" " + GcStr(IDS_SI_F_BG2);
        f.NamesBackground = true;
        f.Button = !a.Url.empty();
        return f;
    }
    // the helpers Git used for this server (the Git Client's own is not one of them)
    std::vector<CSalGitCredHelper> helpers;
    bool storeMode = GcCredStoreMode();
    if (!a.Url.empty() && !storeMode)
    {
        std::vector<CSalGitScopedConfig> recs = ctx != nullptr ? GcSiReadConfig(*ctx, false) : GcSiUserConfig();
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
            f.Text = GcFormatStr(IDS_SI_F_NOHELPER, host.c_str()) + L" " + GcStr(clone ? IDS_SI_F_CLONEAGAIN : IDS_SI_F_NOHELPER2);
        else
            f.Text = GcFormatStr(IDS_SI_F_INSTORAGE, host.c_str(), GcStorageName(helpers[0]).c_str()) + L" " +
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

static bool GcSiIsHttp(const std::string& url, CSalGitCredUrl* u)
{
    *u = SalGitParseCredUrl(url);
    return u->Ok && (u->Scheme == "https" || u->Scheme == "http");
}

// is a password stored for 'protocol://host' (the helpers that keep them on this computer)?
// "" = no, else the user name; *known = FALSE when it cannot be told without asking
struct CGcSiStored
{
    bool Known = false, Yes = false, Manager = false;
    std::string User, Program;
};

static CGcSiStored GcSiStoredInGit(const CGcRepoCtx& ctx, const std::vector<CSalGitCredHelper>& helpers, const CSalGitCredUrl& u,
                                   const std::string& path)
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
            st.Program = SalGitDisplayText(h.Value, 300, false);
            return st;
        }
    }
    if (helpers.empty())
        return st;
    // a run that never asks: Git's own question fails at once (background: no askpass of the
    // user, GCM_INTERACTIVE=never, GIT_TERMINAL_PROMPT=0); stdout carries the secret (Secret)
    CSalGitCredFields q;
    q.Protocol = u.Scheme;
    q.Host = SalGitCredHostOf(u);
    q.Path = path;
    q.User = u.User;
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
    CGcResult r = GcRun(run);
    GcWipe(run.Stdin);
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

static std::vector<CSalGitScopedConfig> GcSiReadConfig(const CGcRepoCtx& ctx, bool untrusted)
{
    CGcResult r = GcRun(ctx.Make({L"config", L"--show-scope", L"--show-origin", L"-z", L"--get-regexp", L"^credential\\."}));
    std::vector<CSalGitScopedConfig> recs = SalGitParseScopedConfigZ(r.Out), kept;
    // an untrusted repository's runs reset the helpers on the command line (455): what the
    // configuration says is shown, the reset is not a helper of the user
    for (const CSalGitScopedConfig& e : recs)
        if (!(untrusted && e.Scope == "command"))
            kept.push_back(e);
    return kept;
}

// the path Git names for a remote: with credential.useHttpPath (for that URL) the URL's path without
// its slashes at both ends, percent-decoded - Git's own rule; else none
static std::string GcSiHttpPath(const CGcRepoCtx& ctx, const CSalGitCredUrl& u)
{
    CGcResult r = GcRun(ctx.Make({L"config", L"--type=bool", L"--get-urlmatch", L"credential.useHttpPath",
                                  GcW(u.Scheme + "://" + SalGitCredHostOf(u) + "/" + u.Path)}));
    std::string v = r.Out;
    while (!v.empty() && (v.back() == '\n' || v.back() == '\r' || v.back() == ' '))
        v.pop_back();
    if (!r.Ok() || v != "true")
        return std::string();
    std::string p = u.Path;
    size_t b = p.find_first_not_of('/');
    p = b == std::string::npos ? std::string() : p.substr(b);
    while (!p.empty() && p.back() == '/')
        p.pop_back();
    std::string d;
    auto hex = [](char c) -> int
    { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
                                          : c >= 'A' && c <= 'F'   ? c - 'A' + 10
                                                                   : -1; };
    for (size_t i = 0; i < p.size(); i++)
        if (p[i] == '%' && i + 2 < p.size() && hex(p[i + 1]) >= 0 && hex(p[i + 2]) >= 0)
        {
            d += (char)(hex(p[i + 1]) * 16 + hex(p[i + 2]));
            i += 2;
        }
        else
            d += p[i];
    return d;
}

static bool GcSiStoreHas(const std::string& protocol, const std::string& host, const std::string& path, std::string* user)
{
    std::vector<CSalGitCredRecord> recs;
    std::wstring err;
    bool yes = false;
    if (GcCredStoreRead(&recs, &err) == gcsOk)
        for (const CSalGitCredRecord& e : recs)
            if (SalGitLower(e.Protocol) == SalGitLower(protocol) && SalGitLower(e.Host) == SalGitLower(host) && e.Path == path)
            {
                yes = true;
                *user = e.User;
                break;
            }
    GcWipeRecords(recs);
    return yes;
}

void GcSignInDialog(CGcFrame* f, int tabId, const std::string& remoteUrl)
{
    CGcTabRepo* repo = tabId != 0 ? f->TabById(tabId) : f->Repo();
    if (repo == nullptr)
        return;
    tabId = repo->Id;
    CGcRepoCtx ctx = repo->Ctx();
    bool untrusted = repo->Untrusted;
    auto readRemotes = [&]()
    {
        std::vector<CGcSiRemote> list;
        CGcResult r = GcRun(ctx.Make({L"config", L"--get-regexp", L"-z", L"^remote\\..*\\.url$"}));
        for (const std::string& rec : SalGitSplit(r.Out, '\0'))
        {
            size_t nl = rec.find('\n');
            if (nl == std::string::npos)
                continue;
            std::string key = rec.substr(0, nl);
            if (key.size() < 12)
                continue;
            list.push_back({key.substr(7, key.size() - 11), SalGitUrlWithoutPassword(rec.substr(nl + 1))});
        }
        return list;
    };
    std::vector<CGcSiRemote> remotes = readRemotes();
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
        if (!u.Ok || u.Scheme != want.Scheme || u.Host != want.Host || u.Port != want.Port)
            continue;
        int score = trimPath(u.Path) == trimPath(want.Path) ? 2 : 1;
        if (score > best)
        {
            best = score;
            sel = (int)i;
        }
    }

    CGcForm form;
    form.Title = GcFormatStr(IDS_SI_TITLE, repo->Title().c_str());
    form.WidthDip = 600;
    std::vector<std::wstring> items;
    for (const CGcSiRemote& r : remotes)
        items.push_back(GcW(r.Name) + L"    " + GcW(SalGitDisplayText(r.Url, 600, false)));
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
            line(GcStr(IDS_SI_SSH));
        else
        {
            st.Http = true;
            st.Path = GcSiHttpPath(ctx, st.Url);
            std::vector<CSalGitScopedConfig> recs = GcSiReadConfig(ctx, untrusted);
            st.Helpers = SalGitCredHelpersFor(recs, st.Url.Scheme + "://" + SalGitCredHostOf(st.Url) + "/" + st.Url.Path, GcOwnHelperValue());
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
                    CGcSiStored s = GcSiStoredInGit(ctx, st.Helpers, st.Url, st.Path);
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
            if (!ok)
                fm.Error(GcFormatStr(IDS_SI_O_SAVEFAILED, err.c_str()));
        }
        else
        {
            CSalGitCredFields c;
            c.Protocol = st.Url.Scheme;
            c.Host = host;
            c.Path = st.Path;
            c.User = user;
            c.Password = secret;
            c.HasPassword = true;
            GcWipe(secret);
            if (!SalGitCredFieldsOk(c, true)) // (S2-1; the form checked the user and the password)
            {
                GcWipe(c.Password);
                fm.Error(GcStr(IDS_SI_E_USERCHARS));
                return;
            }
            CGcRun run = ctx.Make({L"credential", L"approve"}, gccWrite);
            run.Secret = true;
            run.HasStdin = true;
            run.Stdin = SalGitCredBuildFields(c, true);
            GcWipe(c.Password);
            CGcResult r = GcRun(run);
            GcWipe(run.Stdin);
            GcWipe(r.Out);
            if (!r.Ok())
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
                        if (SalGitLower(recs[i].Protocol) == proto && SalGitLower(recs[i].Host) == SalGitLower(host) &&
                            recs[i].Path == st.Path && (user.empty() || recs[i].User == user))
                        {
                            GcWipe(recs[i].Secret);
                            recs.erase(recs.begin() + i);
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
            CSalGitCredFields c;
            c.Protocol = st.Url.Scheme;
            c.Host = host;
            c.Path = st.Path; // (without it every repository's entry of the server went - R3-3)
            c.User = user;
            if (user.empty() || !SalGitCredFieldsOk(c, false))
                return; // (never an erase of every user, never a request that reads two ways)
            CGcRun run = ctx.Make({L"credential", L"reject"}, gccWrite);
            run.Secret = true;
            run.HasStdin = true;
            run.Stdin = SalGitCredBuildFields(c, false);
            CGcResult r = GcRun(run);
            GcWipe(r.Out);
            if (!r.Ok())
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
        CGcResult vr = GcRun(v);
        if (!vr.Ok())
        {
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
        // the files and the lines it replaces (credential.helper of that level: for --global both
        // ~/.gitconfig and the XDG file - review 457 #11, every one of them is changed)
        CGcResult lr = GcRun(ctx.Make({L"config", global ? L"--global" : L"--local", L"--show-origin", L"-z", L"--get-all", L"credential.helper"}));
        std::vector<std::string> parts = SalGitSplit(lr.Out, '\0');
        std::wstring file, lines, storeFiles;
        std::vector<std::string> origins;
        for (size_t i = 0; i + 1 < parts.size(); i += 2)
        {
            std::string origin = parts[i].compare(0, 5, "file:") == 0 ? parts[i].substr(5) : parts[i];
            if (std::find(origins.begin(), origins.end(), origin) == origins.end())
                origins.push_back(origin);
        }
        for (size_t i = 0; i + 1 < parts.size(); i += 2)
        {
            // (the lines of more than one file name theirs: each line is removed where it is)
            std::string origin = parts[i].compare(0, 5, "file:") == 0 ? parts[i].substr(5) : parts[i];
            lines += L"  credential.helper = " + GcW(SalGitDisplayText(parts[i + 1], 300, false)) +
                     (origins.size() > 1 ? L"   (" + GcW(SalGitDisplayText(origin, 600, false)) + L")" : std::wstring()) + L"\n";
            std::string sf;
            if (SalGitCredHelperKind(parts[i + 1], &sf) == gchStore)
                storeFiles += (storeFiles.empty() ? L"" : L", ") + (sf.empty() ? std::wstring(L"~/.git-credentials") : GcW(sf));
        }
        // the file Git writes the new line to: --local the repository's config; --global ~/.gitconfig
        // when it exists, else the XDG file when that exists, else ~/.gitconfig (HOME when set, else
        // the user profile - Git's own rule)
        std::wstring configGlobal = GcExpandEnv(L"%GIT_CONFIG_GLOBAL%");
        if (!global)
            file = repo->Paths.GitDir + L"\\config";
        else if (!configGlobal.empty() && configGlobal != L"%GIT_CONFIG_GLOBAL%")
            file = configGlobal; // (Git's own variable names the file - security round 3, note)
        else
        {
            std::wstring home = GcExpandEnv(L"%HOME%");
            if (home.empty() || home == L"%HOME%")
                home = GcExpandEnv(L"%USERPROFILE%");
            file = home + L"\\.gitconfig";
            if (GetFileAttributesW(file.c_str()) == INVALID_FILE_ATTRIBUTES)
            {
                std::wstring xdg = GcExpandEnv(L"%XDG_CONFIG_HOME%");
                if (xdg.empty() || xdg == L"%XDG_CONFIG_HOME%")
                    xdg = home + L"\\.config";
                xdg += L"\\git\\config";
                if (GetFileAttributesW(xdg.c_str()) != INVALID_FILE_ATTRIBUTES)
                    file = xdg;
            }
        }
        if (lines.empty())
            lines = L"  " + GcStr(IDS_SI_G_NONE) + L"\n";
        while (!lines.empty() && lines.back() == L'\n')
            lines.pop_back();
        std::wstring text = GcFormatStr(IDS_SI_G_CONFIRM, file.c_str(), lines.c_str());
        if (!storeFiles.empty())
            text += L"\n\n" + GcFormatStr(IDS_SI_G_STOREFILE, storeFiles.c_str());
        // the helpers of the levels Git reads before this one still answer first (refute-first S1):
        // the system's for --global; the system's and the user's for --local. An empty value resets
        // the list read so far, as in Git
        {
            std::vector<std::wstring> earlier;
            for (const CSalGitScopedConfig& e : GcSiReadConfig(ctx, untrusted))
            {
                bool before = e.Scope == "system" || (!global && e.Scope == "global");
                if (!before || SalGitLower(e.Key) != "credential.helper")
                    continue;
                if (e.Value.empty())
                {
                    earlier.clear();
                    continue;
                }
                CSalGitCredHelper h;
                h.Value = e.Value;
                h.Kind = SalGitCredHelperKind(e.Value, &h.File, GcOwnHelperValue());
                h.Scope = e.Scope;
                h.Origin = e.Origin;
                if (h.Kind == gchManager || h.Kind == gchTandem)
                    continue;
                std::wstring n = GcStorageName(h);
                if (std::find(earlier.begin(), earlier.end(), n) == earlier.end())
                    earlier.push_back(n);
            }
            std::wstring names;
            for (const std::wstring& n : earlier)
                names += (names.empty() ? L"" : L", ") + n;
            if (!names.empty())
                text += L"\n\n" + GcFormatStr(IDS_SI_G_EARLIER, names.c_str());
        }
        if (SalamanderGeneral->IsPortableEdition())
            text += L"\n\n" + GcStr(IDS_SI_G_PORTABLE);
        if (!GcAskAction(fm.Hwnd, text, GcNoMnemonic(GcStr(IDS_SI_G_TITLE)), 3, false))
            return;
        // the lines of every file named are removed, then the one line is added where Git writes
        // that level (the same files the confirmation listed)
        CGcResult r;
        r.Started = true;
        r.Exit = 0;
        for (const std::string& o : origins)
        {
            CGcResult u = GcRun(ctx.Make({L"config", L"--file", GcW(o), L"--unset-all", L"credential.helper"}, gccWrite));
            if (!u.Ok() && u.Exit != 5) // (5: nothing to unset)
            {
                r = u;
                break;
            }
        }
        if (r.Ok())
            r = GcRun(ctx.Make({L"config", global ? L"--global" : L"--local", L"--add", L"credential.helper", L"manager"}, gccWrite));
        if (!r.Ok())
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
    for (const WCHAR* level : {L"--system", L"--global"})
    {
        CGcRun run;
        run.Args = {L"config", level, L"--show-scope", L"--show-origin", L"-z", L"--get-regexp", L"^credential\\..*helper$"};
        CGcResult r = GcRun(run);
        for (const CSalGitScopedConfig& e : SalGitParseScopedConfigZ(r.Out))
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
    std::string server0 = e != nullptr ? e->Protocol + "://" + e->Host : std::string("https://");
    int s = d.AddEdit(GcStr(IDS_SI_O_SERVERFIELD), GcW(server0));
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
        std::string sv = fm.GetU8(s);
        CSalGitCredUrl url = SalGitParseCredUrl(sv);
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
        host = SalGitCredHostOf(url);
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
        if (&o != e && !o.Deleted && SalGitLower(o.Protocol) == protocol && SalGitLower(o.Host) == SalGitLower(host) &&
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
    // applied as operations onto the store as it is now (another copy may have changed it)
    bool ok = GcCredStoreUpdate(
        [&](std::vector<CSalGitCredRecord>& recs)
        {
            std::vector<std::string> kept(Entries.size()); // the secret of a moved entry
            for (size_t k = 0; k < Entries.size(); k++)
            {
                CEntry& e = Entries[k];
                if (!e.Original)
                    continue;
                bool moved = e.Protocol != e.OProtocol || SalGitLower(e.Host) != SalGitLower(e.OHost) || e.User != e.OUser;
                if (!e.Deleted && !moved)
                    continue;
                int i = SalGitCredFind(recs, e.OProtocol, e.OHost, e.OPath, e.OUser);
                if (i >= 0)
                {
                    if (!e.Deleted)
                        kept[k] = recs[i].Secret;
                    GcWipe(recs[i].Secret);
                    recs.erase(recs.begin() + i);
                }
            }
            for (size_t k = 0; k < Entries.size(); k++)
            {
                CEntry& e = Entries[k];
                if (e.Deleted)
                    continue;
                bool moved = e.Original &&
                             (e.Protocol != e.OProtocol || SalGitLower(e.Host) != SalGitLower(e.OHost) || e.User != e.OUser);
                if (e.Original && !moved && !e.NewSecret)
                    continue;
                std::string secret = e.NewSecret ? e.Secret : kept[k];
                if (secret.empty())
                    continue; // (an entry moved meanwhile by another copy: nothing to keep)
                int i = SalGitCredFind(recs, e.Protocol, e.Host, e.Path, e.User);
                if (i < 0)
                {
                    CSalGitCredRecord n;
                    n.Protocol = e.Protocol;
                    n.Host = e.Host;
                    n.Path = e.Path;
                    n.User = e.User;
                    n.Created = GcCredNow();
                    SalGitCredPush(recs, n);
                    i = (int)recs.size() - 1;
                }
                GcWipe(recs[i].Secret);
                recs[i].Secret = secret;
                recs[i].Refused = false;
                GcWipe(secret);
            }
            for (std::string& s : kept)
                GcWipe(s);
            return true;
        },
        &err);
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
