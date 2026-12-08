// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcprocess.cpp - starting git.exe (contracts/git-invocation.md).

#include "precomp.h"
#include "gcprocess.h"
#include "gccred.h"
#include "../../common/salgitparse.h"
#include "../../common/salgitrules.h"
#include "../../common/salgitprogress.h"

#include <thread>

static SRWLOCK GcGitExeLock = SRWLOCK_INIT;
static std::wstring GcGitExePath;

void GcSetGitExe(const std::wstring& path)
{
    AcquireSRWLockExclusive(&GcGitExeLock);
    GcGitExePath = path;
    ReleaseSRWLockExclusive(&GcGitExeLock);
}

std::wstring GcGetGitExe()
{
    AcquireSRWLockShared(&GcGitExeLock);
    std::wstring p = GcGitExePath;
    ReleaseSRWLockShared(&GcGitExeLock);
    return p;
}

// ---------------------------------------------------------------------------
// every running Git job of the process (455 P3): a forced unload of the plug-in ends them

static SRWLOCK GcJobsLock = SRWLOCK_INIT;
static std::vector<HANDLE> GcJobs; // duplicates, owned here

static HANDLE GcJobRegister(HANDLE job)
{
    HANDLE dup = NULL;
    if (job == NULL || !DuplicateHandle(GetCurrentProcess(), job, GetCurrentProcess(), &dup, 0, FALSE, DUPLICATE_SAME_ACCESS))
        return NULL;
    AcquireSRWLockExclusive(&GcJobsLock);
    GcJobs.push_back(dup);
    ReleaseSRWLockExclusive(&GcJobsLock);
    return dup;
}

static void GcJobUnregister(HANDLE dup)
{
    if (dup == NULL)
        return;
    AcquireSRWLockExclusive(&GcJobsLock);
    for (size_t i = 0; i < GcJobs.size(); i++)
        if (GcJobs[i] == dup)
        {
            GcJobs.erase(GcJobs.begin() + i);
            break;
        }
    ReleaseSRWLockExclusive(&GcJobsLock);
    CloseHandle(dup);
}

int GcTerminateAllRuns()
{
    AcquireSRWLockShared(&GcJobsLock);
    int n = 0;
    for (HANDLE j : GcJobs)
        if (TerminateJobObject(j, 1))
            n++;
    ReleaseSRWLockShared(&GcJobsLock);
    return n;
}

int GcRunningRuns()
{
    AcquireSRWLockShared(&GcJobsLock);
    int n = (int)GcJobs.size();
    ReleaseSRWLockShared(&GcJobsLock);
    return n;
}

// ---------------------------------------------------------------------------
// the running step's job (451 D8)

void CGcRunWatch::Set(HANDLE job)
{
    AcquireSRWLockExclusive(&Lock);
    if (Job != NULL)
        CloseHandle(Job);
    Job = NULL;
    if (job != NULL && !DuplicateHandle(GetCurrentProcess(), job, GetCurrentProcess(), &Job, JOB_OBJECT_QUERY, FALSE, 0))
        Job = NULL;
    ReleaseSRWLockExclusive(&Lock);
}

std::vector<DWORD> CGcRunWatch::Processes()
{
    std::vector<DWORD> r;
    AcquireSRWLockShared(&Lock);
    if (Job != NULL)
    {
        // room for 64 processes: Git with a remote helper, a credential helper and a hook's
        // programs stays far below; the list is only searched for a window
        struct
        {
            JOBOBJECT_BASIC_PROCESS_ID_LIST L;
            ULONG_PTR More[63];
        } buf;
        memset(&buf, 0, sizeof(buf));
        if (QueryInformationJobObject(Job, JobObjectBasicProcessIdList, &buf, sizeof(buf), NULL) ||
            GetLastError() == ERROR_MORE_DATA)
            for (DWORD i = 0; i < buf.L.NumberOfProcessIdsInList && i < 64; i++)
                r.push_back((DWORD)buf.L.ProcessIdList[i]);
    }
    ReleaseSRWLockShared(&Lock);
    return r;
}

// ---------------------------------------------------------------------------
// command log

std::atomic<int> GcStalledReads{0};

void CGcCommandLog::Add(const CGcLogEntry& e)
{
    EnterCriticalSection(&CS);
    Entries.push_back(e);
    while (Entries.size() > 300)
        Entries.pop_front();
    LeaveCriticalSection(&CS);
    Gen++;
}

std::vector<CGcLogEntry> CGcCommandLog::Get()
{
    EnterCriticalSection(&CS);
    std::vector<CGcLogEntry> v(Entries.begin(), Entries.end());
    LeaveCriticalSection(&CS);
    return v;
}

void CGcCommandLog::Clear()
{
    EnterCriticalSection(&CS);
    Entries.clear();
    LeaveCriticalSection(&CS);
    Gen++;
}

// ---------------------------------------------------------------------------
// command line and environment

// global options of every command (contracts/git-invocation.md; "-c diff.external=" is left out:
// an empty value would make Git run an empty external diff - diffs pass --no-ext-diff instead);
// the "-c" values come from SalGitGlobalConfigArgs (455 O3, O6: UTF-8 commit / log encoding,
// the a/ b/ prefixes the patch rules expect)
static const WCHAR* GcGlobalOptions[] = {
    L"--no-pager",
    L"--literal-pathspecs",
};

static std::vector<std::wstring> GcFullArgs(const CGcRun& run, const std::shared_ptr<CGcCredSession>& cred)
{
    std::vector<std::wstring> a;
    for (const WCHAR* o : GcGlobalOptions)
        a.push_back(o);
    for (const std::string& v : SalGitGlobalConfigArgs())
    {
        a.push_back(L"-c");
        a.push_back(GcW(v));
    }
    if (run.Untrusted)
    {
        a.push_back(L"-c");
        a.push_back(L"core.fsmonitor=false");
        a.push_back(L"-c");
        a.push_back(L"core.hooksPath=NUL"); // no hook of an untrusted repository runs
        a.push_back(L"-c");
        a.push_back(L"protocol.ext.allow=never"); // 455 S2: no "ext::" transport of its addresses
        for (const std::wstring& v : run.Neutralize)
        {
            a.push_back(L"-c");
            a.push_back(v); // its filters, textconv, helpers ... set to nothing (review:449)
        }
    }
    // (security round 3, R3-6: a value the run needs whatever the trust - Neutralize applies only to
    // an untrusted repository)
    for (const std::wstring& v : run.Config)
    {
        a.push_back(L"-c");
        a.push_back(v);
    }
    if (run.Class == gccRead)
    {
        // a read never goes to the network: no lazy fetch of a partial clone through a transport
        // the repository names (review:449); 455 S3: every transport by name too - a specific
        // "protocol.<x>.allow" of the repository wins over the generic key
        for (const std::string& v : SalGitReadGuardArgs({}))
        {
            a.push_back(L"-c");
            a.push_back(GcW(v));
        }
    }
    if (!run.SafeDirectory.empty())
    {
        a.push_back(L"-c");
        a.push_back(L"safe.directory=" + run.SafeDirectory);
    }
    if (GcCredWants(run))
    {
        // 457 (security round 2, S2-2): the protections Git >= 2.45.3 / 2.47.2 have by default stay on
        // whatever the repository sets (a CR in a URL, control characters in a prompt); an untrusted
        // repository's runs get no credential helper at all (trust it to sign in)
        for (const WCHAR* v : {L"credential.protectProtocol=true", L"credential.sanitizePrompt=true"})
        {
            a.push_back(L"-c");
            a.push_back(v);
        }
        if (run.Untrusted)
        {
            a.push_back(L"-c");
            a.push_back(L"credential.helper=");
        }
    }
    if (cred)
        GcCredArgs(cred, &a); // 457: the Git Client's credential helper (read last: after Git's own)
    if (!run.Dir.empty())
    {
        a.push_back(L"-C");
        a.push_back(run.Dir);
    }
    for (auto& x : run.Args)
        a.push_back(x);
    return a;
}

std::string GcCommandText(const CGcRun& run)
{
    std::wstring s = L"git";
    for (auto& x : run.Args)
        s += L" " + SalGitQuoteArg(x);
    std::string u8 = GcU8(s);
    if (!run.Dir.empty())
        u8 = "[" + GcU8(run.Dir) + "] " + u8;
    return SalGitRedact(u8);
}

static bool GcEnvDropped(const std::wstring& nameIn)
{
    std::wstring n = nameIn;
    for (auto& c : n)
        c = (WCHAR)towupper(c);
    static const WCHAR* exact[] = {L"GIT_DIR", L"GIT_WORK_TREE", L"GIT_INDEX_FILE", L"GIT_OBJECT_DIRECTORY",
                                   L"GIT_ALTERNATE_OBJECT_DIRECTORIES", L"GIT_NAMESPACE", L"GIT_COMMON_DIR",
                                   L"GIT_CEILING_DIRECTORIES", L"GIT_DISCOVERY_ACROSS_FILESYSTEM", L"GIT_PREFIX",
                                   L"GIT_CONFIG", L"GIT_CONFIG_PARAMETERS", L"GIT_CONFIG_COUNT", L"GIT_PAGER",
                                   L"PAGER", L"GIT_EDITOR", L"GIT_SEQUENCE_EDITOR", L"GIT_EXTERNAL_DIFF",
                                   L"GIT_DIFF_OPTS", L"GIT_FLUSH", L"GIT_LITERAL_PATHSPECS", L"GIT_GLOB_PATHSPECS",
                                   L"GIT_NOGLOB_PATHSPECS", L"GIT_ICASE_PATHSPECS", L"GIT_OPTIONAL_LOCKS",
                                   L"GIT_TERMINAL_PROMPT", L"LC_ALL", L"LANGUAGE", L"GCM_INTERACTIVE",
                                   L"GIT_REDIRECT_STDOUT", L"GIT_REDIRECT_STDERR", L"GIT_REDIRECT_STDIN",
                                   // review round 4 (D-F7): they win over every "-c protocol.*.allow=never"
                                   L"GIT_ALLOW_PROTOCOL", L"GIT_PROTOCOL_FROM_USER"};
    for (const WCHAR* e : exact)
        if (n == e)
            return true;
    if (n.compare(0, 15, L"GIT_CONFIG_KEY_") == 0 || n.compare(0, 17, L"GIT_CONFIG_VALUE_") == 0)
        return true;
    if (n.compare(0, 9, L"GIT_TRACE") == 0)
        return true;
    return false;
}

// is this GIT_SSH_COMMAND OpenSSH's ssh (its first word "ssh" / "ssh.exe", a path allowed)?
static bool GcIsOpenSsh(const std::wstring& cmd)
{
    size_t b = cmd.find_first_not_of(L" \t");
    if (b == std::wstring::npos)
        return false;
    std::wstring first;
    if (cmd[b] == L'"' || cmd[b] == L'\'')
    {
        size_t e = cmd.find(cmd[b], b + 1);
        if (e == std::wstring::npos)
            return false;
        first = cmd.substr(b + 1, e - b - 1);
    }
    else
    {
        size_t e = cmd.find_first_of(L" \t", b);
        first = cmd.substr(b, e == std::wstring::npos ? std::wstring::npos : e - b);
    }
    size_t slash = first.find_last_of(L"\\/");
    if (slash != std::wstring::npos)
        first = first.substr(slash + 1);
    return _wcsicmp(first.c_str(), L"ssh") == 0 || _wcsicmp(first.c_str(), L"ssh.exe") == 0;
}

static std::vector<WCHAR> GcEnvironment(const CGcRun& run, const std::shared_ptr<CGcCredSession>& cred)
{
    std::vector<std::wstring> vars;
    // the run sets its own GIT_SSH_COMMAND (SshAsk, or a variable of the run): the user's inherited
    // one is not passed as well - with two in the block, which one Git reads depended on their
    // order (security round 3, R3-7); the user's OpenSSH command keeps its options and gets the
    // run's added, another program (plink) is kept as it is
    bool runSsh = run.SshAsk;
    for (auto& kv : run.Env)
        runSsh = runSsh || _wcsicmp(kv.first.c_str(), L"GIT_SSH_COMMAND") == 0;
    std::wstring userSsh;
    bool hasUserSsh = false;
    auto sshCommand = [&](const std::wstring& ours) -> std::wstring
    {
        // 'ours' is "ssh <options>"
        if (!hasUserSsh)
            return ours;
        if (!GcIsOpenSsh(userSsh))
            return userSsh;
        return userSsh + ours.substr(3);
    };
    bool userAskPass = false;    // the user's own SSH_ASKPASS program (kept in the foreground)
    bool userGitAskPass = false; // the user's own GIT_ASKPASS program (kept in the foreground)
    WCHAR* env = GetEnvironmentStringsW();
    if (env != NULL)
    {
        for (WCHAR* p = env; *p; p += wcslen(p) + 1)
        {
            const WCHAR* eq = wcschr(p + (*p == L'=' ? 1 : 0), L'=');
            if (eq == NULL)
                continue;
            std::wstring name(p, eq - p);
            if (GcEnvDropped(name))
                continue;
            if (runSsh && _wcsicmp(name.c_str(), L"GIT_SSH_COMMAND") == 0)
            {
                userSsh = eq + 1;
                hasUserSsh = !userSsh.empty();
                continue;
            }
            if (_wcsicmp(name.c_str(), L"SSH_ASKPASS") == 0 || _wcsicmp(name.c_str(), L"SSH_ASKPASS_REQUIRE") == 0)
            {
                if (_wcsicmp(name.c_str(), L"SSH_ASKPASS") == 0 && eq[1] != 0 && !run.Background)
                {
                    userAskPass = true;
                    vars.push_back(p);
                }
                continue; // (SSH_ASKPASS_REQUIRE is set below)
            }
            // 457: a user's GIT_ASKPASS asks in the foreground; a background run never shows one
            // (security round 1, F13: it gets the Git Client's, which answers nothing there)
            if (_wcsicmp(name.c_str(), L"GIT_ASKPASS") == 0)
            {
                if (eq[1] != 0 && !run.Background)
                {
                    userGitAskPass = true;
                    vars.push_back(p);
                }
                continue;
            }
            // (never inherited: a run gets its own or none)
            if (_wcsicmp(name.c_str(), L"TC_GITCLIENT_ASKPASS") == 0)
                continue;
            vars.push_back(p);
        }
        FreeEnvironmentStringsW(env);
    }
    // review round 4 (F-F2): ssh asks (an unknown host key, a key's passphrase without an agent) on
    // the console - Git's is hidden (CREATE_NO_WINDOW), so the run waited for ever. ssh asks through
    // SSH_ASKPASS only. 457: that is the Git Client's askpass program - in a run with a sign-in
    // session it asks through the Git window (a background run: it answers nothing, ssh fails at
    // once); without a session it has no channel and answers nothing either. The user's own
    // programs keep priority in the foreground.
    vars.push_back(L"SSH_ASKPASS_REQUIRE=force");
    if (cred)
        GcCredEnvironment(cred, &vars, userGitAskPass || run.UserAskPassConfig, userAskPass);
    else if (!userAskPass)
    {
        std::wstring exe = GcAskpassExe();
        if (exe.empty())
        {
            // (the program is missing - a damaged installation: an askpass that does not exist
            // fails as before; its line never reaches the user, SalGitDropInternalLines)
            WCHAR sys[MAX_PATH];
            UINT n = GetSystemDirectoryW(sys, MAX_PATH);
            exe = (n > 0 && n < MAX_PATH ? std::wstring(sys, n) : std::wstring(L"C:\\Windows\\System32")) +
                  L"\\TandemGitClient-no-ssh-prompts.exe";
        }
        vars.push_back(L"SSH_ASKPASS=" + exe);
    }
    // a variable of the run (GIT_EDITOR=true for "continue") replaces the default
    auto def = [&](const WCHAR* name, const WCHAR* value)
    {
        for (auto& kv : run.Env)
            if (_wcsicmp(kv.first.c_str(), name) == 0)
                return;
        vars.push_back(std::wstring(name) + L"=" + value);
    };
    def(L"LC_ALL", L"C");
    def(L"LANGUAGE", L"C");
    def(L"GIT_TERMINAL_PROMPT", L"0");
    def(L"GIT_EDITOR", L"false");
    def(L"GIT_SEQUENCE_EDITOR", L"false");
    def(L"GIT_PAGER", L"cat");
    def(L"PAGER", L"cat");
    if (run.Class == gccRead)
    {
        def(L"GIT_OPTIONAL_LOCKS", L"0");
        def(L"GIT_NO_LAZY_FETCH", L"1");
    }
    if (run.Background)
        vars.push_back(L"GCM_INTERACTIVE=never");
    for (auto& kv : run.Env)
        vars.push_back(kv.first + L"=" + (_wcsicmp(kv.first.c_str(), L"GIT_SSH_COMMAND") == 0 && kv.second.compare(0, 4, L"ssh ") == 0 ? sshCommand(kv.second) : kv.second));
    // 457: ssh asks through the Git window only when the run has its session; otherwise it never asks
    // (an askpass with no channel answers nothing: ssh would send empty passwords, review 457 #1)
    if (run.SshAsk)
        vars.push_back(L"GIT_SSH_COMMAND=" + sshCommand(cred ? L"ssh -o KbdInteractiveAuthentication=no" : L"ssh -o BatchMode=yes"));
    std::sort(vars.begin(), vars.end(), [](const std::wstring& a, const std::wstring& b)
              { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
    std::vector<WCHAR> block;
    for (auto& v : vars)
    {
        block.insert(block.end(), v.begin(), v.end());
        block.push_back(0);
    }
    block.push_back(0);
    return block;
}

std::wstring CGcResult::Message() const
{
    if (!Started)
    {
        WCHAR* buf = NULL;
        FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                       StartError, 0, (LPWSTR)&buf, 0, NULL);
        std::wstring m = buf != NULL ? buf : L"";
        if (buf != NULL)
            LocalFree(buf);
        return m;
    }
    // 455 O1: every line Git printed but progress (449 dropped any line with ": " - "fatal: ...");
    // 457 (security round 1, F8): a run that carries credentials never shows its stdout
    std::string err = SalGitDropInternalLines(Err), out = Secret ? std::string() : SalGitDropInternalLines(Out);
    std::string clean = SalGitErrorMessage(!err.empty() ? err : out);
    if (clean.empty() && !err.empty())
        clean = SalGitErrorMessage(out);
    // 457 (FR-001): the lines naming the plug-in's internal programs say nothing to the user
    clean = SalGitDropInternalLines(clean);
    while (!clean.empty() && (clean.back() == '\n' || clean.back() == '\r'))
        clean.pop_back();
    return GcW(SalGitRedact(clean));
}

// ---------------------------------------------------------------------------
// run

static void GcCloseH(HANDLE& h)
{
    if (h != NULL && h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    h = NULL;
}

static CGcResult GcRunRaw(const CGcRun& run);
static CGcResult GcRunAsk(const CGcRun& run);

// review round 4 (verification F2): ssh never asks - with no askpass program it would send an empty
// password (up to three times per run, every background fetch: an account lock-out, a ban of the
// address). A command that may reach a remote runs ssh in batch mode (no password, passphrase or
// host-key question at all) unless the user chose the ssh command (GIT_SSH, GIT_SSH_COMMAND,
// core.sshCommand) - then the forced, missing askpass of GcEnvironment still ends a host-key question
static bool GcMayRunSsh(const CGcRun& run)
{
    if (run.Class == gccRead || !run.Exe.empty() || run.Args.empty())
        return false;
    static const WCHAR* cmds[] = {L"fetch", L"pull", L"push", L"clone", L"ls-remote", L"lfs", L"submodule", L"remote"};
    bool net = false;
    for (const WCHAR* c : cmds)
        if (run.Args[0] == c)
            net = true;
    if (!net)
        return false;
    for (const auto& kv : run.Env)
        if (_wcsicmp(kv.first.c_str(), L"GIT_SSH") == 0 || _wcsicmp(kv.first.c_str(), L"GIT_SSH_COMMAND") == 0)
            return false;
    // (the user's own askpass program asks in a run in the foreground - GcEnvironment keeps it; batch
    // mode would shut it out: verification 2 F4)
    WCHAR probe[2];
    if (!run.Background && GetEnvironmentVariableW(L"SSH_ASKPASS", probe, 2) > 0)
        return false;
    return GetEnvironmentVariableW(L"GIT_SSH", NULL, 0) == 0 && GetEnvironmentVariableW(L"GIT_SSH_COMMAND", NULL, 0) == 0;
}

CGcResult GcRun(const CGcRun& run)
{
    if (GcMayRunSsh(run))
    {
        // a clone reads no repository's configuration: only the user's and the system's count
        // (verification 2 F6: -C <parent> read a repository around the target folder)
        bool clone = run.Args[0] == L"clone";
        std::vector<std::vector<std::wstring>> queries;
        if (clone) // (a named file reads no includes by default: --includes; a conditional include
                   // cannot be judged before the clone exists - any includeIf counts as a choice,
                   // verification 3 F1)
            queries = {{L"config", L"--global", L"--includes", L"--get", L"core.sshCommand"},
                       {L"config", L"--system", L"--includes", L"--get", L"core.sshCommand"},
                       {L"config", L"--global", L"--includes", L"--name-only", L"--get-regexp", L"^includeif\\."},
                       {L"config", L"--system", L"--includes", L"--name-only", L"--get-regexp", L"^includeif\\."}};
        else
            queries = {{L"config", L"--get", L"core.sshCommand"}};
        bool chosen = false, cancelled = false;
        for (const auto& args : queries)
        {
            CGcRun q;
            q.Args = args;
            q.Dir = clone ? std::wstring() : run.Dir;
            q.Untrusted = run.Untrusted;
            q.Neutralize = run.Neutralize; // (untrusted: the repository's own value is emptied - unset)
            q.SafeDirectory = run.SafeDirectory;
            q.Env = run.Env; // (GIT_CEILING_DIRECTORIES of the tab)
            q.Cancel = run.Cancel;
            CGcResult c = GcRunRaw(q);
            cancelled = cancelled || c.Cancelled;
            if (c.Started && c.Exit == 0 && !SalGitTrimEol(c.Out).empty())
                chosen = true;
        }
        // (a query that failed otherwise - not a repository, ownership - counts as not chosen)
        if (!chosen && !cancelled)
        {
            CGcRun batch = run;
            // 457: a run in the foreground asks through the Git window (the Git Client's askpass):
            // ssh's own prompts only - a server's keyboard-interactive text never reaches the
            // dialog (security round 1, F5); a background run, or one that cannot ask, never asks
            bool canAsk = !run.Background && !run.Untrusted && run.SignInOwner != NULL && GcCredCanAsk();
            if (canAsk)
                batch.SshAsk = true; // (GcEnvironment: the command once the session exists)
            else
                batch.Env.push_back({L"GIT_SSH_COMMAND", L"ssh -o BatchMode=yes"});
            return GcRunAsk(batch);
        }
    }
    return GcRunAsk(run);
}

// 457: the user's core.askPass keeps priority in the foreground (GIT_ASKPASS would win over it)
static CGcResult GcRunAsk(const CGcRun& runIn)
{
    if (!GcCredWants(runIn) || runIn.Background || runIn.Untrusted || runIn.SignInOwner == NULL)
        return GcRunRaw(runIn);
    CGcRun run = runIn;
    bool clone = run.Args[0] == L"clone";
    std::vector<std::vector<std::wstring>> queries;
    if (clone)
        queries = {{L"config", L"--global", L"--get", L"core.askPass"}, {L"config", L"--system", L"--get", L"core.askPass"}};
    else
        queries = {{L"config", L"--get", L"core.askPass"}};
    for (const auto& args : queries)
    {
        CGcRun q;
        q.Args = args;
        q.Dir = clone ? std::wstring() : run.Dir;
        q.SafeDirectory = run.SafeDirectory;
        q.Env = run.Env;
        q.Cancel = run.Cancel;
        CGcResult c = GcRunRaw(q);
        if (c.Started && c.Exit == 0 && !SalGitTrimEol(c.Out).empty())
            run.UserAskPassConfig = true;
    }
    return GcRunRaw(run);
}

static CGcResult GcRunRaw(const CGcRun& run)
{
    CGcResult r;
    std::wstring exe = !run.Exe.empty() ? run.Exe : GcGetGitExe(); // 455 P9: a candidate runs as itself
    DWORD start = GetTickCount();
    if (exe.empty())
    {
        r.StartError = ERROR_FILE_NOT_FOUND;
        return r;
    }
    if (run.Cancel != nullptr && run.Cancel->IsCancelled())
    {
        r.Cancelled = true;
        return r;
    }
    // 457: a run that may reach a remote gets a sign-in session (askpass, the Git Client's helper);
    // it is admitted only once the process is in its job (GcCredAttach), and always ended
    std::shared_ptr<CGcCredSession> cred = GcCredBegin(run);
    struct CEndCred
    {
        std::shared_ptr<CGcCredSession>& S;
        CGcResult& R;
        ~CEndCred()
        {
            if (S)
                R.SignIn = GcCredEnd(S);
        }
    } endCred{cred, r};
    r.Secret = run.Secret;
    r.Remote = GcCredWants(run);
    std::wstring cmd = SalGitQuoteArg(exe);
    for (auto& a : GcFullArgs(run, cred))
        cmd += L" " + SalGitQuoteArg(a);
    std::vector<WCHAR> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(0);
    std::vector<WCHAR> env = GcEnvironment(run, cred);

    // 455 S6: the pipes are created non-inheritable; the child's three ends become inheritable
    // only around CreateProcessW, which passes exactly them (PROC_THREAD_ATTRIBUTE_HANDLE_LIST) -
    // a process another thread starts meanwhile never gets a run's pipe, and without the list
    // nothing is started (it would inherit every inheritable handle of the program)
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, FALSE};
    HANDLE outRead = NULL, outWrite = NULL, errRead = NULL, errWrite = NULL, inRead = NULL, inWrite = NULL;
    if (!CreatePipe(&outRead, &outWrite, &sa, 64 * 1024) || !CreatePipe(&errRead, &errWrite, &sa, 16 * 1024) ||
        !CreatePipe(&inRead, &inWrite, &sa, 64 * 1024))
    {
        r.StartError = GetLastError();
        GcCloseH(outRead), GcCloseH(outWrite), GcCloseH(errRead), GcCloseH(errWrite), GcCloseH(inRead), GcCloseH(inWrite);
        return r;
    }

    HANDLE inherit[3] = {inRead, outWrite, errWrite};
    SIZE_T attrSize = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &attrSize);
    std::vector<BYTE> attrBuf(attrSize);
    LPPROC_THREAD_ATTRIBUTE_LIST attrs = (LPPROC_THREAD_ATTRIBUTE_LIST)attrBuf.data();
    BOOL attrsInit = attrSize > 0 && InitializeProcThreadAttributeList(attrs, 1, 0, &attrSize);
    BOOL attrsOk = attrsInit &&
                   UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof(inherit), NULL, NULL);
    if (!attrsOk)
    {
        r.StartError = GetLastError() != 0 ? GetLastError() : ERROR_NOT_SUPPORTED;
        if (attrsInit)
            DeleteProcThreadAttributeList(attrs);
        GcCloseH(outRead), GcCloseH(outWrite), GcCloseH(errRead), GcCloseH(errWrite), GcCloseH(inRead), GcCloseH(inWrite);
        return r;
    }

    STARTUPINFOEXW si;
    memset(&si, 0, sizeof(si));
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.StartupInfo.wShowWindow = SW_HIDE;
    si.StartupInfo.hStdInput = inRead;
    si.StartupInfo.hStdOutput = outWrite;
    si.StartupInfo.hStdError = errWrite;
    si.lpAttributeList = attrs;

    HANDLE job = CreateJobObjectW(NULL, NULL);
    if (job != NULL)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li;
        memset(&li, 0, sizeof(li));
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));
    }

    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    DWORD flags = CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT;
    for (HANDLE h : inherit)
        SetHandleInformation(h, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    BOOL started = CreateProcessW(exe.c_str(), cmdBuf.data(), NULL, NULL, TRUE, flags, env.data(),
                                  run.WorkDir.empty() ? NULL : run.WorkDir.c_str(), (STARTUPINFOW*)&si, &pi);
    if (!started)
        r.StartError = GetLastError();
    DeleteProcThreadAttributeList(attrs);
    GcCloseH(inRead);
    GcCloseH(outWrite);
    GcCloseH(errWrite);
    if (!started)
    {
        GcCloseH(outRead), GcCloseH(errRead), GcCloseH(inWrite);
        if (job != NULL)
            CloseHandle(job);
        return r;
    }
    HANDLE jobReg = NULL;
    if (job != NULL)
    {
        // 457: the session is admitted only for processes of this job (fail closed: no job, no
        // assignment - no admission)
        if (AssignProcessToJobObject(job, pi.hProcess))
            GcCredAttach(cred, job);
        jobReg = GcJobRegister(job);
        if (run.Watch)
            run.Watch->Set(job);
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    r.Started = true;

    // the readers and the writer end when their pipe closes; a process the run started and left
    // behind (a hook's background program) may hold the pipe open: 455 P2 - see the end
    std::atomic<bool> inDone{false}, errDone{false}, outDone{false};
    // stdin
    std::thread inThread([&]()
                         {
        if (run.HasStdin && !run.Stdin.empty())
        {
            const char* p = run.Stdin.data();
            size_t left = run.Stdin.size();
            while (left > 0)
            {
                DWORD w = 0;
                if (!WriteFile(inWrite, p, (DWORD)(left > 65536 ? 65536 : left), &w, NULL) || w == 0)
                    break;
                p += w;
                left -= w;
            }
        }
        GcCloseH(inWrite);
        inDone = true; });
    // the time of the last output (the read watchdog)
    std::atomic<DWORD> lastOut{GetTickCount()};
    // stderr
    std::string errAll;
    std::thread errThread([&]()
                          {
        char buf[4096];
        CSalGitLineBuffer lines(64 * 1024); // 455 P9: a line without an end never grows past 64 KiB
        auto onLine = [&](const std::string& line, bool cr)
        {
            if (run.OnOutput)
                run.OnOutput(line, cr, true);
            if (run.OnProgress && !line.empty())
                run.OnProgress(line);
        };
        for (;;)
        {
            DWORD n = 0;
            if (!ReadFile(errRead, buf, sizeof(buf), &n, NULL) || n == 0)
                break;
            lastOut = GetTickCount();
            if (errAll.size() < 1024 * 1024)
                errAll.append(buf, (std::min)((size_t)n, 1024 * 1024 - errAll.size()));
            if (run.OnProgress || run.OnOutput)
                lines.Feed(buf, n, onLine);
        }
        if (!lines.Rest().empty())
        {
            if (run.OnOutput)
                run.OnOutput(lines.Rest(), false, true);
            if (run.OnProgress)
                run.OnProgress(lines.Rest());
        }
        errDone = true; });
    // cancel watcher
    HANDLE doneEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    std::atomic<bool> cancelled{false};
    std::thread cancelThread([&]()
                             {
        HANDLE h[3];
        int n = 0;
        h[n++] = doneEvent;
        h[n++] = pi.hProcess;
        if (run.Cancel != nullptr && run.Cancel->GetEvent() != NULL && run.Class != gccWrite)
            h[n++] = run.Cancel->GetEvent();
        bool stalled = false;
        DWORD w;
        for (;;)
        {
            w = WaitForMultipleObjects(n, h, FALSE, run.Class == gccRead ? 1000 : INFINITE);
            if (w != WAIT_TIMEOUT)
                break;
            bool quiet = GetTickCount() - lastOut.load() >= 30000;
            if (quiet != stalled)
            {
                stalled = quiet;
                GcStalledReads += quiet ? 1 : -1;
            }
        }
        if (stalled)
            GcStalledReads--;
        if (w == WAIT_OBJECT_0 + 2)
        {
            cancelled = true;
            if (job != NULL)
                TerminateJobObject(job, 1);
            else
                TerminateProcess(pi.hProcess, 1);
        } });
    // stdout (455 P2: on its own thread - the end of the process decides, not the end of the pipe)
    std::thread outThread([&]()
                          {
        char* buf = (char*)malloc(65536);
        std::string pending; // OnOutput: the part after the last line end
        for (; buf != NULL;)
        {
            DWORD n = 0;
            if (!ReadFile(outRead, buf, 65536, &n, NULL) || n == 0)
                break;
            lastOut = GetTickCount();
            if (run.OnOutput)
            {
                pending.append(buf, n);
                size_t p;
                while ((p = pending.find_first_of("\r\n")) != std::string::npos)
                {
                    std::string line = pending.substr(0, p);
                    bool cr = pending[p] == '\r';
                    pending.erase(0, p + 1);
                    run.OnOutput(line, cr, false);
                }
                if (pending.size() > 64 * 1024) // a line without an end (binary output): passed on in parts
                {
                    run.OnOutput(pending, false, false);
                    pending.clear();
                }
            }
            if (run.OnStdout)
                run.OnStdout(buf, n);
            else
            {
                size_t room = r.Out.size() < run.OutLimit ? run.OutLimit - r.Out.size() : 0;
                if (n > room)
                    r.OutCut = true;
                r.Out.append(buf, (std::min)((size_t)n, room));
            }
        }
        free(buf);
        if (run.OnOutput && !pending.empty())
            run.OnOutput(pending, false, false);
        outDone = true; });
    WaitForSingleObject(pi.hProcess, INFINITE);
    if (cred) // 457: Git ended - its dialogs close, the session is no longer admitted
    {
        r.SignIn = GcCredEnd(cred);
        cred.reset();
    }
    // 455 P2: Git has ended; what it wrote is in the pipes and read within moments. A reader still
    // blocked after 2 s waits for a program Git left behind (a hook's background process holding
    // the handles) - its read is cancelled, the run ends
    {
        DWORD t0 = GetTickCount();
        while (!(outDone && errDone && inDone) && GetTickCount() - t0 < 2000)
            Sleep(10);
        std::thread* ts[3] = {&outThread, &errThread, &inThread};
        std::atomic<bool>* ds[3] = {&outDone, &errDone, &inDone};
        for (int i = 0; i < 3; i++)
            while (!*ds[i])
            {
                CancelSynchronousIo((HANDLE)ts[i]->native_handle());
                Sleep(10); // (the thread may not be inside ReadFile / WriteFile yet)
            }
    }
    SetEvent(doneEvent);
    cancelThread.join();
    outThread.join();
    errThread.join();
    inThread.join();
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    r.Exit = code;
    r.Cancelled = cancelled;
    r.Err = errAll;
    CloseHandle(pi.hProcess);
    CloseHandle(doneEvent);
    GcCloseH(outRead);
    GcCloseH(errRead);
    GcCloseH(inWrite);
    if (run.Watch)
        run.Watch->Set(NULL);
    GcJobUnregister(jobReg);
    if (job != NULL)
    {
        if (!cancelled)
        {
            // 455 P5: Git ended by itself - a program it started on purpose to outlive it (a
            // hook's detached process, Git's own maintenance) is not killed with the job handle;
            // a cancelled run took its processes along above
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION li;
            memset(&li, 0, sizeof(li));
            SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));
        }
        CloseHandle(job);
    }
    r.Ms = GetTickCount() - start;

    if (run.Log != nullptr)
    {
        CGcLogEntry e;
        GetLocalTime(&e.Time);
        e.Command = GcCommandText(run);
        e.Exit = r.Exit;
        e.Ms = r.Ms;
        e.Cancelled = r.Cancelled;
        // the log keeps the start of what Git printed (500 entries per tab stay small); 457: never
        // a credential run's output, never the lines of the plug-in's internal programs
        if (run.Secret)
        {
            e.Out = GcU8(GcStr(IDS_LOG_SECRET));
            e.Err = SalGitRedact(SalGitDropInternalLines(r.Err.substr(0, 64 * 1024)));
        }
        else
        {
            e.Out = SalGitRedact(SalGitDropInternalLines(r.Out.substr(0, 16 * 1024)));
            e.Err = SalGitRedact(SalGitDropInternalLines(r.Err.substr(0, 64 * 1024)));
        }
        run.Log->Add(e);
    }
    return r;
}
