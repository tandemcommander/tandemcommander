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

#include <set>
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
    std::vector<std::string> args8; // 510: `lfs checkout` / `lfs pull` without --literal-pathspecs
    for (const std::wstring& x : run.Args)
        args8.push_back(GcU8(x));
    bool literal = SalGitLiteralPathspecsFor(args8);
    for (const WCHAR* o : GcGlobalOptions)
        if (literal || wcscmp(o, L"--literal-pathspecs") != 0)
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
    // (458 review round 9, R8-S1: a "-c <key>=<value>" and a "config <key> <value>" by the configuration's
    // rules - the value of a key that holds a command or a secret is hidden)
    std::vector<std::string> args;
    for (auto& x : run.Args)
        args.push_back(GcU8(x));
    std::wstring s = L"git";
    for (auto& x : SalGitRedactConfigArgs(args))
        s += L" " + SalGitQuoteArg(GcW(x));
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

// 458 (R5-6): the merge tool's run - the user's own program runs in it and inherits its environment
bool GcIsMergeTool(const CGcRun& run)
{
    return run.Exe.empty() && !run.Args.empty() && run.Args[0] == L"mergetool";
}

// the askpass program, or a name that does not exist when it is missing (a damaged installation: an
// askpass that does not exist fails as before; its line never reaches the user, SalGitDropInternalLines)
static std::wstring GcAskpassOrMissing()
{
    std::wstring exe = GcAskpassExe();
    if (exe.empty())
    {
        WCHAR sys[MAX_PATH];
        UINT n = GetSystemDirectoryW(sys, MAX_PATH);
        exe = (n > 0 && n < MAX_PATH ? std::wstring(sys, n) : std::wstring(L"C:\\Windows\\System32")) +
              L"\\TandemGitClient-no-ssh-prompts.exe";
    }
    return exe;
}

static std::vector<WCHAR> GcEnvironment(const CGcRun& run, const std::shared_ptr<CGcCredSession>& cred)
{
    std::vector<std::wstring> vars;
    // 458 (R5-6): the merge tool gets no askpass forced on it and the user's language (Git's output of
    // this run is never read by its words)
    bool tool = GcIsMergeTool(run);
    // 458 (R4-4): an untrusted repository's run never runs the user's askpass programs either - Git LFS
    // asks for the host its .lfsconfig names; like a background run it gets the Git Client's, which
    // answers nothing there
    bool keepUserAskPass = !run.Background && !run.Untrusted;
    // the run sets its own GIT_SSH_COMMAND (SshAsk, or a variable of the run): an inherited one is
    // never passed as well - with two in the block, which one Git reads depended on their order
    // (security round 3, R3-7). (GcRun sets one only when the user chose no ssh command -
    // GIT_SSH, GIT_SSH_COMMAND, core.sshCommand -, whose command is then used as it is)
    bool runSsh = run.SshAsk;
    for (auto& kv : run.Env)
        runSsh = runSsh || _wcsicmp(kv.first.c_str(), L"GIT_SSH_COMMAND") == 0;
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
            if (GcEnvDropped(name) && !(tool && (_wcsicmp(name.c_str(), L"LC_ALL") == 0 || _wcsicmp(name.c_str(), L"LANGUAGE") == 0)))
                continue;
            if (runSsh && _wcsicmp(name.c_str(), L"GIT_SSH_COMMAND") == 0)
                continue;
            // 458 review round 8: ssh sets SSH_ASKPASS_PROMPT for its askpass itself - an inherited one made
            // every question look like ssh's notice to the askpass (SalGitEnvSshHintDropped)
            if (SalGitEnvSshHintDropped(GcU8(name), tool))
                continue;
            if (_wcsicmp(name.c_str(), L"SSH_ASKPASS") == 0 || _wcsicmp(name.c_str(), L"SSH_ASKPASS_REQUIRE") == 0)
            {
                if (tool) // (the user's own, as they are)
                    vars.push_back(p);
                else if (_wcsicmp(name.c_str(), L"SSH_ASKPASS") == 0 && eq[1] != 0 && keepUserAskPass)
                {
                    userAskPass = true;
                    vars.push_back(p);
                }
                continue; // (SSH_ASKPASS_REQUIRE is set below)
            }
            // 457: a user's GIT_ASKPASS asks in the foreground; a background run never shows one
            // (security round 1, F13: it gets the Git Client's, which answers nothing there); 458 R4-4:
            // nor an untrusted repository's run
            if (_wcsicmp(name.c_str(), L"GIT_ASKPASS") == 0)
            {
                if (eq[1] != 0 && (keepUserAskPass || tool))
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
    // programs keep priority in the foreground. 458 (R5-6): never in the merge tool's run - its ssh
    // runs in batch mode (GcRun) and the tool is the user's
    if (!tool)
    {
        vars.push_back(L"SSH_ASKPASS_REQUIRE=force");
        if (cred)
            GcCredEnvironment(cred, &vars, userGitAskPass || run.UserAskPassConfig, userAskPass);
        else
        {
            if (!userAskPass)
                vars.push_back(L"SSH_ASKPASS=" + GcAskpassOrMissing());
            // 458 (R4-4): with no session either, Git never runs the user's core.askPass for an
            // untrusted repository or in the background (GIT_ASKPASS wins over it; with no channel
            // the Git Client's answers nothing)
            if (!keepUserAskPass)
                vars.push_back(L"GIT_ASKPASS=" + GcAskpassOrMissing());
        }
    }
    // a variable of the run (GIT_EDITOR=true for "continue") replaces the default
    auto def = [&](const WCHAR* name, const WCHAR* value)
    {
        for (auto& kv : run.Env)
            if (_wcsicmp(kv.first.c_str(), name) == 0)
                return;
        vars.push_back(std::wstring(name) + L"=" + value);
    };
    if (!tool)
    {
        def(L"LC_ALL", L"C");
        def(L"LANGUAGE", L"C");
    }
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
        vars.push_back(kv.first + L"=" + kv.second);
    // 457: ssh asks through the Git window only when the run has its session; otherwise it never asks
    // (an askpass with no channel answers nothing: ssh would send empty passwords, review 457 #1;
    // 458 R8-4 / L2: a run whose job could not be made is not started - GcRunRaw)
    if (run.SshAsk)
        vars.push_back(std::wstring(L"GIT_SSH_COMMAND=") + (cred ? L"ssh -o KbdInteractiveAuthentication=no" : L"ssh -o BatchMode=yes"));
    std::sort(vars.begin(), vars.end(), [](const std::wstring& a, const std::wstring& b)
              { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
    // 458 (R1-4): one buffer reserved for the block (a grown one would leave the session's token in a
    // freed copy) and each variable wiped once copied; the caller wipes the block
    size_t total = 1;
    for (auto& v : vars)
        total += v.size() + 1;
    std::vector<WCHAR> block;
    block.reserve(total);
    for (auto& v : vars)
    {
        block.insert(block.end(), v.begin(), v.end());
        block.push_back(0);
        GcWipe(v);
    }
    block.push_back(0);
    return block;
}

std::wstring CGcResult::Message() const
{
    if (!Started)
    {
        if (!StartText.empty())
            return StartText;
        if (StartTextId != 0)
            return GcStr(StartTextId);
        WCHAR* buf = NULL;
        FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                       StartError, 0, (LPWSTR)&buf, 0, NULL);
        std::wstring m = buf != NULL ? buf : L"";
        if (buf != NULL)
            LocalFree(buf);
        return m;
    }
    // 455 O1: every line Git printed but progress (449 dropped any line with ": " - "fatal: ...");
    // 457 (security round 1, F8): a run that carries credentials never shows its stdout; 457 (FR-001):
    // the lines naming the plug-in's internal programs say nothing to the user (SalGitRunMessage)
    return GcW(SalGitRunMessage(Err, Out, Secret, ErrCut, OutCut));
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

// 545: see gcprocess.h
std::wstring GcExact(const std::wstring& path)
{
    WCHAR* w = SalExactPathWAlloc(path.c_str());
    if (w == NULL)
        throw std::bad_alloc();
    std::wstring r = w;
    free(w);
    return r;
}

bool GcCreateFolders(const std::wstring& path)
{
    std::wstring p = GcExact(path);
    size_t root = SalPathRootLenW(p.c_str());
    for (size_t s = p.find(L'\\', root);; s = p.find(L'\\', s + 1))
    {
        std::wstring part = GcExact(s == std::wstring::npos ? p : p.substr(0, s));
        DWORD a = GetFileAttributesW(part.c_str());
        if (a == INVALID_FILE_ATTRIBUTES && !CreateDirectoryW(part.c_str(), NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
            return false;
        if (s == std::wstring::npos)
            break;
    }
    DWORD a = GetFileAttributesW(GcExact(p).c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring GcAlteredText(const std::wstring& name)
{
    return GcFormatStr(IDS_E_ALTEREDNAME, name.c_str());
}

std::wstring GcRunAlteredName(const CGcRun& run)
{
    if (SalPathWin32AltersW(run.Dir.c_str()))
        return run.Dir;
    if (SalPathWin32AltersW(run.WorkDir.c_str()))
        return run.WorkDir;
    if (!run.Exe.empty()) // (not Git: a candidate of the detection, a tool of the Git Client)
        return std::wstring();
    std::vector<std::string> args;
    for (const std::wstring& a : run.Args)
        args.push_back(GcU8(a));
    return GcW(SalGitAlteredNameOf(SalGitCommandArgs(args), run.Stdin));
}

// 545: is there an item with exactly this name? One that may not be read is there
static bool GcItemThere(const std::wstring& path, DWORD* attrs)
{
    *attrs = GetFileAttributesW(GcExact(path).c_str());
    if (*attrs != INVALID_FILE_ATTRIBUTES)
        return true;
    DWORD e = GetLastError(); // (ERROR_INVALID_NAME: 'what?.' from another system cannot be here)
    return e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND && e != ERROR_INVALID_NAME;
}

// 545: is there an item in the way of this name of the repository? 'exact' = the item with exactly this name, else
// the one Git and other programs get for it - also a file where a folder above it is read as another one: for
// 'dir./x' Git removes the file 'dir' and makes a folder of it (measured)
static bool GcAlteredOnDisk(const std::wstring& dir, const std::string& name, bool exact)
{
    DWORD a;
    std::wstring rel = GcW(name);
    std::replace(rel.begin(), rel.end(), L'/', L'\\');
    if (exact)
        return GcItemThere(dir + L"\\" + rel, &a);
    std::wstring top = dir; // (in the plain form: Windows changes no name behind "\\\\?\\")
    if (top.compare(0, 8, L"\\\\?\\UNC\\") == 0)
        top = L"\\" + top.substr(7);
    else if (top.compare(0, 4, L"\\\\?\\") == 0)
        top = top.substr(4);
    for (size_t e = rel.find(L'\\');; e = rel.find(L'\\', e + 1))
    {
        bool whole = e == std::wstring::npos;
        std::wstring part = whole ? rel : rel.substr(0, e);
        if (whole || SalGitNameAltered(GcU8(part)))
        {
            std::wstring p = top + L"\\" + part;
            // plain path: asks on purpose for the name Windows makes of it (its exact form is then looked for: a
            // long plain path would be "not found")
            DWORD n = GetFullPathNameW(p.c_str(), 0, NULL, NULL);
            std::wstring full(n, L'\0');
            // plain path: asks on purpose for the name Windows makes of it
            DWORD got = n != 0 ? GetFullPathNameW(p.c_str(), n, &full[0], NULL) : 0;
            if (got == 0 || got >= n)
                return true; // (not known: as if it was there)
            full.resize(got);
            if (GcItemThere(full, &a) && (whole || a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY) == 0 ||
                                          (a & FILE_ATTRIBUTE_REPARSE_POINT) != 0))
                return true;
        }
        if (whole)
            return false;
    }
}

static bool GcReadWhole(const std::wstring& path, size_t limit, std::string* out);

// 545: what a stopped rebase, cherry-pick or revert keeps in the repository's folder
struct CGcGitState
{
    std::vector<std::string> States;  // commits the work tree goes to
    std::vector<std::string> Stashes; // what an --autostash put aside
    std::vector<std::string> Ranges;  // commits done again
    std::string Commits;              // the ones still to come, one per line
};

// not Ok() = a file is there and could not be read, or the place of the files is not known
template <class ASK>
static CGcResult GcReadGitState(const ASK& ask, const std::wstring& dir, CGcGitState* st)
{
    static const char* const names[] = {"rebase-merge/orig-head", "rebase-merge/onto", "rebase-merge/autostash", "rebase-merge/git-rebase-todo",
                                        "rebase-apply/orig-head", "rebase-apply/onto", "rebase-apply/autostash", "rebase-apply/git-rebase-todo",
                                        "sequencer/head", "sequencer/todo"};
    std::vector<std::string> what = {"rev-parse"};
    for (const char* n : names)
    {
        what.push_back("--git-path");
        what.push_back(n);
    }
    CGcResult l = ask(what);
    if (!l.Ok())
        return l;
    std::vector<std::string> text;
    size_t s = 0;
    while (text.size() < _countof(names))
    {
        size_t e = l.Out.find('\n', s);
        if (e == std::string::npos || l.OutCut)
        {
            l.Exit = 1;
            return l;
        }
        std::wstring p = GcW(SalGitTrimEol(l.Out.substr(s, e - s)));
        s = e + 1;
        std::replace(p.begin(), p.end(), L'/', L'\\');
        if (p.compare(0, 2, L"\\\\") != 0 && p.compare(1, 1, L":") != 0)
            p = dir + L"\\" + p;
        std::string t;
        if (!GcReadWhole(p, 16 * 1024 * 1024, &t))
        {
            DWORD a = GetFileAttributesW(GcExact(p).c_str());
            DWORD e2 = GetLastError();
            if (a != INVALID_FILE_ATTRIBUTES || (e2 != ERROR_FILE_NOT_FOUND && e2 != ERROR_PATH_NOT_FOUND))
            {
                l = CGcResult();
                l.StartError = ERROR_READ_FAULT;
                return l;
            }
            t.clear();
        }
        text.push_back(t);
    }
    auto id = [&text](size_t i)
    {
        std::string t = SalGitTrimEol(text[i]);
        return SalGitIsCommitId(t) ? t : std::string();
    };
    for (size_t b = 0; b <= 4; b += 4) // the two ways Git rebases
    {
        std::string orig = id(b), onto = id(b + 1), stash = id(b + 2);
        if (!orig.empty())
            st->States.push_back(orig);
        if (!onto.empty())
            st->States.push_back(onto);
        if (!orig.empty() && !onto.empty())
            st->Ranges.push_back(onto + ".." + orig);
        if (!stash.empty())
            st->Stashes.push_back(stash);
        st->Commits += SalGitTodoCommits(text[b + 3]);
    }
    if (!id(8).empty())
        st->States.push_back(id(8));
    st->Commits += SalGitTodoCommits(text[9]);
    return l;
}

// 545: a run that would read, store or remove another file than the one it names is not started (the rules:
// salgitrules.h). A run that takes every file of the work tree or of the index by itself (stage all, stash,
// reset --hard) first asks Git for the names; one that brings the work tree to another state (switch, merge ...)
// is judged by the names that differ, and only when core.protectNTFS is switched off - else Git itself leaves the
// other item alone. TRUE = the run may start; else 'r' says why not. 'protect': it goes into submodules, whose
// files are not looked at here - it has to run with core.protectNTFS switched on. 'noDirRenames': such a name was seen and
// Git would leave the other item to itself: a new file must not follow the rename of a folder to 'dir.', to a
// name that is in none of the states
static bool GcRunNamesOk(const CGcRun& run, CGcResult* r, bool* protect, bool* noDirRenames)
{
    if (run.NamesJudged)
        return true;
    std::wstring bad = GcRunAlteredName(run);
    int text = IDS_E_ALTEREDNAME;
    if (bad.empty() && run.Exe.empty())
    {
        std::vector<std::string> args;
        for (const std::wstring& a : run.Args)
            args.push_back(GcU8(a));
        args = SalGitCommandArgs(args);
        const std::wstring& dir = !run.Dir.empty() ? run.Dir : run.WorkDir;
        auto ask = [&run](const std::vector<std::string>& what, const std::string& input = std::string())
        {
            CGcRun q;
            q.HasStdin = !input.empty();
            q.Stdin = input;
            for (const std::string& a : what)
                q.Args.push_back(GcW(a));
            q.Dir = run.Dir;
            q.WorkDir = run.WorkDir;
            q.Untrusted = run.Untrusted;
            q.Neutralize = run.Neutralize;
            q.Config = run.Config;
            q.SafeDirectory = run.SafeDirectory;
            q.Env = run.Env;
            q.Log = run.Log;
            q.Cancel = run.Cancel;
            return GcRunRaw(q);
        };
        // the names are not known: nothing is changed
        auto unknown = [r](CGcResult& l)
        {
            if (l.Ok())
                l.Exit = 1;
            *r = l;
            return false;
        };
        const wchar_t* const on = L"core.protectNTFS=true";
        if (std::find(run.Config.begin(), run.Config.end(), on) == run.Config.end() && SalGitMayEnterSubmodules(args))
        {
            CGcResult c = ask({"config", "--type=bool", "--get", "submodule.recurse"});
            if (c.Cancelled)
                return unknown(c);
            if (!c.Started || !((c.Ok() && SalGitTrimEol(c.Out) == "false") || (c.Exit == 1 && c.Out.empty()))) // (1 = not set)
            {
                *protect = true;
                return true;
            }
        }
        if (SalGitRunSweepsUntracked(args))
        {
            CGcResult l = ask({"ls-files", "--others", "--exclude-standard", "-z"});
            if (!l.Ok() || l.OutCut)
                return unknown(l);
            bad = GcW(SalGitFirstAltered(l.Out));
        }
        bool sweeps = SalGitRunSweepsTracked(args);
        for (const std::string& name : SalGitAutostashSettings(args))
            if (bad.empty() && !sweeps)
            {
                CGcResult c = ask({"config", "--type=bool", "--get", name});
                if (c.Cancelled)
                    return unknown(c);
                sweeps = !(c.Started && ((c.Ok() && SalGitTrimEol(c.Out) == "false") || (c.Exit == 1 && c.Out.empty()))); // (1 = not set)
            }
        CSalGitMove move = SalGitMoveOf(args);
        if (bad.empty() && move.Moves)
        {
            CGcResult c = ask({"config", "--type=bool", "--get", "core.protectNTFS"});
            if (c.Cancelled)
                return unknown(c);
            if (c.Started && ((c.Ok() && SalGitTrimEol(c.Out) == "true") || (c.Exit == 1 && c.Out.empty()))) // (1 = not set)
                move.Moves = false;
        }
        std::map<std::string, std::string> index;
        if (bad.empty() && (sweeps || move.Moves))
        {
            CGcResult l = ask(SalGitAlteredTrackedArgs());
            if (!l.Ok() || l.OutCut)
                return unknown(l);
            std::set<std::string> leftAlone;
            index = SalGitAlteredEntries(l.Out, &leftAlone);
            text = IDS_E_ALTEREDTRACKED;
            for (const auto& n : index)
                if ((args[0] == "add" || args[0] == "commit") && leftAlone.count(n.first) != 0) // (Git does not open it)
                    continue;
                else if (GcAlteredOnDisk(dir, n.first, false) || (sweeps && GcAlteredOnDisk(dir, n.first, true)))
                {
                    if (!sweeps && !move.AnyName)
                        continue;
                    bad = GcW(n.first);
                    break;
                }
        }
        if (bad.empty() && move.Moves)
        {
            if (args[0] == "pull") // what comes is not known before it is here
            {
                CGcRun f = run;
                f.Args = {L"fetch"};
                bool options = true;
                for (size_t i = 1; i < args.size(); i++)
                {
                    options = options && args[i] != "--end-of-options";
                    if (!options || args[i] == "--progress" || args[i].empty() || args[i][0] != '-')
                        f.Args.push_back(GcW(args[i]));
                }
                CGcResult l = GcRunRaw(f);
                if (!l.Ok())
                    return unknown(l);
            }
            // a commit that is not there: Git says so itself. One that is there and cannot be read: not known
            auto exists = [&ask](const std::string& rev)
            {
                CGcResult l = ask({"rev-parse", "--verify", "--quiet", rev + "^{commit}"});
                return l.Cancelled || !l.Started || l.Ok();
            };
            auto touched = [&](const std::string& range, const std::string& commits, CGcResult* l)
            {
                *l = ask(SalGitAlteredTouchedArgs(range), commits);
                size_t s = 0;
                while (l->Ok() && !l->OutCut && bad.empty() && s < l->Out.size())
                {
                    size_t e = l->Out.find('\0', s);
                    if (e == std::string::npos)
                        e = l->Out.size();
                    std::string n = l->Out.substr(s, e - s);
                    *noDirRenames = *noDirRenames || SalGitNameAltered(n);
                    if (SalGitNameAltered(n) && GcAlteredOnDisk(dir, n, false))
                        bad = GcW(n);
                    s = e + 1;
                }
                return l->Ok() && !l->OutCut;
            };
            if (move.Resume)
            {
                CGcGitState st;
                CGcResult l = GcReadGitState(ask, dir, &st);
                if (!l.Ok())
                    return unknown(l);
                for (const std::string& c : st.States)
                    move.Pairs.push_back({"", c});
                for (const std::string& c : st.Stashes)
                    move.Pairs.push_back({c + "^", c});
                move.Replays.insert(move.Replays.end(), st.Ranges.begin(), st.Ranges.end());
                if (!st.Commits.empty() && !touched(std::string(), st.Commits, &l))
                    return unknown(l);
            }
            for (const std::string& range : move.Replays)
            {
                CGcResult l;
                if (bad.empty() && !touched(range, std::string(), &l) && (l.OutCut || exists(range.substr(0, range.find("..")))))
                    return unknown(l);
            }
            // a name of the index whose neighbour is there, for a change that follows a rename
            *noDirRenames = *noDirRenames || !index.empty();
            std::string neighbour;
            for (const auto& n : index)
                if (neighbour.empty() && GcAlteredOnDisk(dir, n.first, false))
                    neighbour = n.first;
            for (const auto& p : move.Pairs)
            {
                if (!bad.empty())
                    break;
                std::map<std::string, std::string> side[2];
                bool known = true;
                for (int i = 0; i < 2 && known; i++)
                {
                    const std::string& rev = i == 0 ? p.first : p.second;
                    if (rev.empty())
                    {
                        side[i] = index;
                        continue;
                    }
                    CGcResult l = ask({"ls-tree", "-r", "-z", "--full-tree", rev});
                    if (l.Cancelled || !l.Started || l.OutCut)
                        return unknown(l);
                    if (l.Ok())
                        side[i] = SalGitAlteredEntries(l.Out);
                    else if (exists(rev))
                        return unknown(l);
                    else if (i == 1) // (a first commit has nothing before it)
                        known = false;
                }
                if (!known)
                    continue;
                *noDirRenames = *noDirRenames || !side[0].empty() || !side[1].empty();
                for (const std::string& n : SalGitAlteredChanged(side[0], side[1]))
                    if (GcAlteredOnDisk(dir, n, false))
                    {
                        bad = GcW(n);
                        break;
                    }
                if (bad.empty() && !p.first.empty() && !neighbour.empty())
                {
                    CGcResult c = ask(SalGitChangedFilesArgs(p.first, p.second)), l;
                    if (c.Ok() && c.Out.empty())
                        continue;
                    if (c.Ok() && !c.OutCut)
                        l = ask({"ls-files", "-z", "--cached"});
                    if (!c.Ok() && !c.Cancelled && c.Started && !exists(p.first))
                        continue; // (a first commit: it changes nothing that was there)
                    if (!c.Ok() || c.OutCut)
                        return unknown(c);
                    if (!l.Ok() || l.OutCut)
                        return unknown(l);
                    if (SalGitChangeMayFollowRename(c.Out, l.Out))
                        bad = GcW(neighbour);
                }
            }
        }
    }
    if (bad.empty())
        return true;
    r->StartError = ERROR_INVALID_NAME;
    r->StartText = GcFormatStr(text, bad.c_str());
    return false;
}

// the system folder: the current folder of a Git run that must read no repository
static std::wstring GcSystemFolder()
{
    WCHAR b[MAX_PATH + 1];
    UINT n = GetSystemDirectoryW(b, _countof(b));
    return n > 0 && n < _countof(b) ? std::wstring(b, n) : std::wstring();
}

// the user chose the ssh program in the environment: GIT_SSH, GIT_SSH_COMMAND (the run's or inherited);
// the user's own SSH_ASKPASS asks in a trusted run in the foreground - GcEnvironment keeps it, batch
// mode would shut it out (verification 2 F4)
static bool GcUserSshCommandByEnv(const CGcRun& run)
{
    for (const auto& kv : run.Env)
        if (_wcsicmp(kv.first.c_str(), L"GIT_SSH") == 0 || _wcsicmp(kv.first.c_str(), L"GIT_SSH_COMMAND") == 0)
            return true;
    return GetEnvironmentVariableW(L"GIT_SSH", NULL, 0) != 0 || GetEnvironmentVariableW(L"GIT_SSH_COMMAND", NULL, 0) != 0;
}
static bool GcUserSshAskPassKept(const CGcRun& run)
{
    WCHAR probe[2];
    return !run.Background && !run.Untrusted && GetEnvironmentVariableW(L"SSH_ASKPASS", probe, 2) > 0;
}
static bool GcUserSshByEnv(const CGcRun& run)
{
    return GcUserSshCommandByEnv(run) || GcUserSshAskPassKept(run);
}

// 458 review round 4 (V3-3, decisions "Merge tool cancel (review round 3)"): the temporary files Git's
// mergetool writes next to each conflicted path - "<stem>_(BASE|LOCAL|REMOTE|BACKUP)_<pid><ext>"
// (SalGitMergeToolTemp) - in the folders of the run's paths (the arguments after "--"); files only, never
// a folder or a link
struct CGcToolTemp
{
    std::wstring Full;   // the file
    std::wstring Rel;    // relative to the run's folder (Windows form)
    std::wstring Merged; // the conflicted file it belongs to
    std::string Kind;    // BASE, LOCAL, REMOTE, BACKUP
};

#ifdef _DEBUG
static std::atomic<int> GcTestToolListings{0}; // review round 5 (V4-5): the folder listings of GcMergeToolTemps
static std::atomic<int> GcTestJobActive{-1};   // review round 5 (V4-3): a cancelled tool's job: its first count of processes
static std::atomic<int> GcTestJobWaitMs{-1};   // (and how long the wait for none took)
#endif

static std::vector<CGcToolTemp> GcMergeToolTemps(const CGcRun& run)
{
    std::vector<CGcToolTemp> found;
    if (run.Dir.empty())
        return found;
    // review round 5 (V4-5): each distinct folder of the run's paths is listed once, its entries matched
    // against every conflicted name in it (it was listed once per path)
    struct CFolder
    {
        std::wstring RelDir;            // "" or "sub\"
        std::vector<std::wstring> Rels; // the conflicted paths in it (Windows form)
        std::vector<std::string> Names; // their file names (UTF-8)
    };
    std::vector<CFolder> folders;
    size_t dd = std::find(run.Args.begin(), run.Args.end(), std::wstring(L"--")) - run.Args.begin();
    for (size_t i = dd + 1; i < run.Args.size(); i++)
    {
        std::wstring rel = run.Args[i];
        std::replace(rel.begin(), rel.end(), L'/', L'\\');
        size_t slash = rel.rfind(L'\\');
        std::wstring relDir = slash == std::wstring::npos ? std::wstring() : rel.substr(0, slash + 1);
        CFolder* f = NULL;
        for (CFolder& x : folders)
            if (CompareStringOrdinal(x.RelDir.c_str(), -1, relDir.c_str(), -1, TRUE) == CSTR_EQUAL)
                f = &x;
        if (f == NULL)
        {
            folders.push_back(CFolder());
            f = &folders.back();
            f->RelDir = relDir;
        }
        f->Rels.push_back(rel);
        f->Names.push_back(GcU8(slash == std::wstring::npos ? rel : rel.substr(slash + 1)));
    }
    for (const CFolder& f : folders)
    {
        std::wstring folder = run.Dir + L"\\" + f.RelDir;
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileExW(GcExact(folder + L"*").c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, NULL, 0);
#ifdef _DEBUG
        GcTestToolListings++;
#endif
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do
        {
            if ((fd.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) != 0)
                continue;
            std::string entry = GcU8(fd.cFileName), kind;
            for (size_t n = 0; n < f.Names.size(); n++)
            {
                if (!SalGitMergeToolTemp(f.Names[n], entry, &kind))
                    continue;
                CGcToolTemp t;
                t.Full = folder + fd.cFileName;
                t.Rel = f.RelDir + fd.cFileName;
                t.Merged = run.Dir + L"\\" + f.Rels[n];
                t.Kind = kind;
                found.push_back(t);
                break; // (an entry belongs to one conflicted file; the same path given twice is listed once)
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return found;
}

// the whole content of a file (FALSE: it could not be read, it is a link, or it is larger than 'limit')
static bool GcReadWhole(const std::wstring& path, size_t limit, std::string* out)
{
    HANDLE h = CreateFileW(GcExact(path).c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    BY_HANDLE_FILE_INFORMATION bi;
    LARGE_INTEGER size;
    bool ok = GetFileInformationByHandle(h, &bi) && (bi.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0 && GetFileSizeEx(h, &size) &&
              (ULONGLONG)size.QuadPart <= limit;
    if (ok)
    {
        out->resize((size_t)size.QuadPart);
        DWORD n = 0;
        ok = out->empty() || (ReadFile(h, &(*out)[0], (DWORD)out->size(), &n, NULL) && n == out->size());
    }
    CloseHandle(h);
    return ok;
}

// after the user's Cancel ended a merge tool's run: the temporary files the run left (new since 'before',
// not tracked) are removed - as Git's mergetool removes them when a tool fails - unless the user keeps them
// (mergetool.keepTemporaries). The BACKUP (the conflicted file as it was before the tool) only while the
// conflicted file still holds exactly that content: when the tool saved something into it, the backup is the
// only copy of the file as it was, and it stays. A read that fails removes nothing. Review round 5 (V4-2,
// V4-3): the BACKUP also stays unless every process of the run's job had ended ('jobEmptied') - a process
// still ending may yet save into the file; a tool that handed the files to a window it already had open
// (code --wait, BComp -> BCompare) may save later still, which nothing here can see (the outcome says a
// tool window may still be open)
static void GcMergeToolCleanup(const CGcRun& run, const std::vector<CGcToolTemp>& before, bool jobEmptied)
{
    std::vector<CGcToolTemp> added;
    for (const CGcToolTemp& t : GcMergeToolTemps(run))
    {
        bool old = false;
        for (const CGcToolTemp& b : before)
            old = old || CompareStringOrdinal(b.Full.c_str(), -1, t.Full.c_str(), -1, TRUE) == CSTR_EQUAL;
        if (!old)
            added.push_back(t);
    }
    if (added.empty())
        return;
    auto read = [&run](std::vector<std::wstring> args)
    {
        CGcRun q;
        q.Args = std::move(args);
        q.Dir = run.Dir;
        q.Untrusted = run.Untrusted;
        q.Neutralize = run.Neutralize;
        q.SafeDirectory = run.SafeDirectory;
        q.Env = run.Env;
        q.LimitMs = 10000;
        return GcRunRaw(q);
    };
    CGcResult keep = read({L"config", L"--type=bool", L"--get", L"mergetool.keepTemporaries"});
    if (!keep.Started || keep.TimedOut || (keep.Exit != 0 && keep.Exit != 1) || SalGitTrimEol(keep.Out) == "true")
        return;
    std::vector<std::wstring> lsArgs = {L"ls-files", L"-z", L"--"};
    for (const CGcToolTemp& t : added)
    {
        std::wstring rel = t.Rel;
        std::replace(rel.begin(), rel.end(), L'\\', L'/');
        lsArgs.push_back(rel);
    }
    CGcResult tracked = read(lsArgs);
    if (!tracked.Ok())
        return;
    std::vector<std::string> trackedNames = SalGitSplit(tracked.Out, '\0');
    for (const CGcToolTemp& t : added)
    {
        std::wstring rel = t.Rel;
        std::replace(rel.begin(), rel.end(), L'\\', L'/');
        if (std::find(trackedNames.begin(), trackedNames.end(), GcU8(rel)) != trackedNames.end())
            continue;
        if (t.Kind == "BACKUP")
        {
            if (!jobEmptied)
                continue;
            std::string a, b;
            bool same = GcReadWhole(t.Full, 256u * 1024 * 1024, &a) && GcReadWhole(t.Merged, 256u * 1024 * 1024, &b) && a == b;
            if (!same)
                continue;
        }
        std::wstring p = GcExact(t.Full);
        DWORD attr = GetFileAttributesW(p.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) == 0)
            DeleteFileW(p.c_str());
    }
}

// the merge tool's run: a run the user's Cancel ended stopped the tool - its temporary files are removed
// and the result says so (the outcome: the files are still in conflict)
static CGcResult GcRunMergeTool(const CGcRun& run)
{
    std::vector<CGcToolTemp> before = GcMergeToolTemps(run);
    CGcResult r = GcRunRaw(run);
    if (r.Started && r.Cancelled)
    {
        GcMergeToolCleanup(run, before, r.JobEmptied);
        r.ToolStopped = true;
    }
    return r;
}

// review round 4 (verification F2): ssh never asks unless the Git window can answer - with no askpass
// channel it would send an empty password (up to three times per run, every background fetch: an
// account lock-out, a ban of the address). 458 (R5-1 / R8-3): every run of Git that is not a read may
// reach a remote - a local write too (an LFS smudge, a partial clone's lazy fetch: 6 / 78 empty
// passwords measured) - so each gets the handling: ssh asks through the Git window (SshAsk: the run's
// session) or runs in batch mode (no password, passphrase or host-key question at all), unless the
// user chose the ssh command (GIT_SSH, GIT_SSH_COMMAND, core.sshCommand) - then the session's askpass
// asks, or refuses through the one refusal function (gccred.cpp). The user's core.sshCommand and
// core.askPass (457: the user's core.askPass keeps priority in the foreground - GIT_ASKPASS would win
// over it) come from one "git config" call (R8-5: a clone's with includes, any includeIf a choice)
CGcResult GcRun(const CGcRun& runIn)
{
    bool tool = GcIsMergeTool(runIn); // (R5-6: no session, ssh in batch mode)
    if (!tool && !GcCredWants(runIn))
        return GcRunRaw(runIn); // (a read, a program that is not Git)
    CGcRun run = runIn;
    bool sshByEnv = GcUserSshByEnv(run);
    bool userCommandByEnv = GcUserSshCommandByEnv(run); // (before the batch-mode command is added below)
    bool askPassMatters = !tool && !run.Background && !run.Untrusted && run.SignInOwner != NULL;
    CSalGitUserPrograms chosen;
    if (!sshByEnv || askPassMatters)
    {
        // a clone reads no repository's configuration: only the user's and the system's count
        // (verification 2 F6: -C <parent> read a repository around the target folder; it runs in
        // the system folder and the scopes are checked)
        bool clone = run.Args[0] == L"clone";
        CGcRun q;
        q.Args = {L"config", L"--show-scope", L"--show-origin", L"-z", L"--get-regexp",
                  clone ? L"^core\\.(sshcommand|askpass)$|^includeif\\." : L"^core\\.(sshcommand|askpass)$"};
        q.Dir = clone ? std::wstring() : run.Dir;
        if (clone)
            q.WorkDir = GcSystemFolder();
        q.Untrusted = run.Untrusted;
        q.Neutralize = run.Neutralize; // (untrusted: the repository's own value is emptied - unset)
        q.SafeDirectory = run.SafeDirectory;
        q.Env = run.Env; // (GIT_CEILING_DIRECTORIES of the tab)
        q.Cancel = run.Cancel;
        CGcResult c = GcRunRaw(q);
        if (c.Cancelled)
            return GcRunRaw(run); // (cancelled before it started: GcRunRaw reports it)
        // (a query that failed otherwise - not a repository, ownership - counts as not chosen)
        if (c.Started && c.Exit == 0)
            chosen = SalGitUserPrograms(SalGitParseScopedConfigZ(c.Out), clone);
    }
    if (!sshByEnv && !chosen.SshCommand)
    {
        // 457: a run in the foreground asks through the Git window (the Git Client's askpass): ssh's
        // own prompts only - a server's keyboard-interactive text never reaches the dialog (security
        // round 1, F5); a background run, or one that cannot ask, never asks
        if (askPassMatters && GcCredCanAsk())
            run.SshAsk = true; // (GcEnvironment: the command once the session exists)
        else
            run.Env.push_back({L"GIT_SSH_COMMAND", L"ssh -o BatchMode=yes"});
    }
    if (askPassMatters && chosen.AskPass)
        run.UserAskPassConfig = true;
    // review round 4 (V3-1): the user's ssh command is never put in batch mode - without a session (the
    // askpass program missing, the sign-in channel not started) the askpass it gets answers nothing and
    // ssh sends empty passwords (6 measured, foreground and background): such a run is not started
    // (GcRunRaw, once it knows whether the session exists), unless the user's own SSH_ASKPASS is kept
    if (!tool && (userCommandByEnv || chosen.SshCommand) && !GcUserSshAskPassKept(run))
        run.UserSshNoAsk = true;
    return tool ? GcRunMergeTool(run) : GcRunRaw(run);
}

#ifdef _DEBUG
// 458 (T019): the Debug-only test seam (the end of this file) - the runs started, the command lines and
// environments built
static std::atomic<int> GcTestRawRuns{0};
static SRWLOCK GcTestLock = SRWLOCK_INIT;
static std::string* GcTestDump = nullptr;         // (GcTestLock)
static std::atomic<bool> GcTestFailJob{false};    // the job cannot be made (R8-4)
static std::atomic<bool> GcTestFailAssign{false}; // the process cannot be put in its job (R8-4)
static std::atomic<bool> GcTestScanToken{false};  // 458 G2 (R1-4): count the token's UTF-16 copies at the run's end
static std::atomic<int> GcTestTokenCopies{-1};
// (the text before each copy found; set by GcTest458Run for its run only - 458 review round 3, E: a
// static allocated at load was never freed, and a Debug program's exit showed "Detected memory leaks!")
static std::string* GcTestTokenWhere = nullptr;
int GcTestRawRunCount()
{
    return GcTestRawRuns.load();
}

// the UTF-16 copies of 't' (ASCII) in one memory region (a region freed meanwhile ends the count)
static int GcTestScanRegion(const BYTE* b, size_t n, const char* t, size_t tn)
{
    int count = 0;
    __try
    {
        for (size_t i = 0; i + 2 * tn <= n; i += 2)
        {
            size_t k = 0;
            while (k < tn && b[i + 2 * k] == (BYTE)t[k] && b[i + 2 * k + 1] == 0)
                k++;
            if (k == tn)
            {
                count++;
                // (what stands before it: the variable's name in an environment block, a path, ...)
                if (GcTestTokenWhere != nullptr)
                {
                    std::string& w = *GcTestTokenWhere;
                    w += " [";
                    for (size_t j = i >= 400 ? i - 400 : 0; j < i; j += 2)
                        w += b[j] >= 0x20 && b[j] < 0x7f && b[j + 1] == 0 ? (char)b[j] : '.';
                    w += "]";
                }
            }
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
    }
    return count;
}

// the UTF-16 copies of 't' in the process's readable memory
static int GcTestCountUtf16(const std::string& t)
{
    int count = 0;
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    BYTE* p = (BYTE*)si.lpMinimumApplicationAddress;
    MEMORY_BASIC_INFORMATION mbi;
    while (p < (BYTE*)si.lpMaximumApplicationAddress && VirtualQuery(p, &mbi, sizeof(mbi)) == sizeof(mbi))
    {
        DWORD prot = mbi.Protect & 0xff;
        if (mbi.State == MEM_COMMIT && (mbi.Protect & PAGE_GUARD) == 0 &&
            (prot == PAGE_READWRITE || prot == PAGE_READONLY || prot == PAGE_WRITECOPY || prot == PAGE_EXECUTE_READWRITE))
        {
            int c = GcTestScanRegion((const BYTE*)mbi.BaseAddress, mbi.RegionSize, t.data(), t.size());
            if (c > 0 && GcTestTokenWhere != nullptr)
            {
                char d[160];
                sprintf_s(d, "{base=%p alloc=%p type=%lx size=%zx heap=%p}", mbi.BaseAddress, mbi.AllocationBase, mbi.Type,
                          mbi.RegionSize, GetProcessHeap());
                *GcTestTokenWhere += d;
            }
            count += c;
        }
        p = (BYTE*)mbi.BaseAddress + mbi.RegionSize;
    }
    return count;
}

// 458 G6 (R6-1, R6-2): every CRT heap block freed (or moved by realloc) while a scan runs is searched
// for a secret - its UTF-8 bytes and its UTF-16 form - before the debug heap fills it: a block freed
// with the secret in it is a copy the code left behind. The secret is kept XOR-masked (the scan never
// finds its own pattern); the hook never allocates
static unsigned char GcTestFreedPat[128];
static size_t GcTestFreedPatLen = 0;
static unsigned char GcTestFreedKey = 0;
static std::atomic<int> GcTestFreedHits{0};
static size_t GcTestFreedSizes[16]; // (the first blocks found: their sizes)
static _CRT_ALLOC_HOOK GcTestFreedPrev = NULL;

static bool GcTestFreedFind(const unsigned char* p, size_t n, size_t unit)
{
    size_t len = GcTestFreedPatLen * unit;
    if (GcTestFreedPatLen == 0 || n < len)
        return false;
    for (size_t i = 0; i + len <= n; i++)
    {
        size_t k = 0;
        while (k < GcTestFreedPatLen && p[i + k * unit] == (unsigned char)(GcTestFreedPat[k] ^ GcTestFreedKey) &&
               (unit == 1 || p[i + k * unit + 1] == 0))
            k++;
        if (k == GcTestFreedPatLen)
            return true;
    }
    return false;
}

static int __cdecl GcTestFreedHook(int type, void* data, size_t, int blockUse, long, const unsigned char*, int)
{
    if ((type == _HOOK_FREE || type == _HOOK_REALLOC) && data != NULL)
    {
        size_t n = _msize_dbg(data, blockUse);
        if (n != (size_t)-1 && (GcTestFreedFind((const unsigned char*)data, n, 1) || GcTestFreedFind((const unsigned char*)data, n, 2)))
        {
            int i = GcTestFreedHits++;
            if (i < 16)
                GcTestFreedSizes[i] = n;
        }
    }
    return TRUE;
}

// 'masked' (n bytes, ASCII) XOR 'key' is the secret
void GcTestFreedScanBegin(const unsigned char* masked, size_t n, unsigned char key)
{
    GcTestFreedPatLen = (std::min)(n, sizeof(GcTestFreedPat));
    memcpy(GcTestFreedPat, masked, GcTestFreedPatLen);
    GcTestFreedKey = key;
    GcTestFreedHits = 0;
    GcTestFreedPrev = _CrtSetAllocHook(GcTestFreedHook);
}

// the blocks freed with the secret; 'sizes' gets their sizes
int GcTestFreedScanEnd(std::string* sizes)
{
    _CrtSetAllocHook(GcTestFreedPrev);
    GcTestFreedPatLen = 0;
    int hits = GcTestFreedHits.load();
    if (sizes != nullptr)
        for (int i = 0; i < hits && i < 16; i++)
            *sizes += (sizes->empty() ? "" : ",") + std::to_string(GcTestFreedSizes[i]);
    return hits;
}

// the UTF-8 (ASCII) copies of the secret ('masked' XOR 'key') in the process's readable memory
int GcTestCountLive(const unsigned char* masked, size_t n, unsigned char key)
{
    int count = 0;
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    BYTE* p = (BYTE*)si.lpMinimumApplicationAddress;
    MEMORY_BASIC_INFORMATION mbi;
    while (p < (BYTE*)si.lpMaximumApplicationAddress && VirtualQuery(p, &mbi, sizeof(mbi)) == sizeof(mbi))
    {
        DWORD prot = mbi.Protect & 0xff;
        if (mbi.State == MEM_COMMIT && (mbi.Protect & PAGE_GUARD) == 0 &&
            (prot == PAGE_READWRITE || prot == PAGE_READONLY || prot == PAGE_WRITECOPY || prot == PAGE_EXECUTE_READWRITE))
        {
            const BYTE* b = (const BYTE*)mbi.BaseAddress;
            __try
            {
                for (size_t i = 0; i + n <= mbi.RegionSize; i++)
                {
                    size_t k = 0;
                    while (k < n && b[i + k] == (BYTE)(masked[k] ^ key))
                        k++;
                    if (k == n)
                        count++;
                }
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
            }
        }
        p = (BYTE*)mbi.BaseAddress + mbi.RegionSize;
    }
    return count;
}
#endif

// 458 review round 1 (N6): what the command log keeps of a "git config" read - review round 10 (N4): the
// pure SalGitConfigLogOutput (the classic options and Git 2.46's "config list" / "config get"); review round 11
// (N2): it finds the command after Git's own options itself ("-c <k>=<v> config --get ...") and returns the
// output of any other command unchanged
// what the command log reads of a run's output: a configuration read's listing redacted (SalGitConfigLogOutput),
// any other run's output itself - feature 504: never a copy of it (up to the run's OutLimit, 256 MiB); 'holder'
// keeps the redacted listing
static const std::string& GcConfigLogOut(const CGcRun& run, const std::string& out, std::string& holder)
{
    if (run.Args.empty() || out.empty())
        return out;
    std::vector<std::string> args;
    for (auto& x : run.Args)
        args.push_back(GcU8(x));
    if (!SalGitClassifyConfigArgs(args).Config)
        return out; // (SalGitConfigLogOutput returns such an output unchanged)
    holder = SalGitConfigLogOutput(args, out);
    return holder;
}

static CGcResult GcRunRaw(const CGcRun& run)
{
    CGcResult r;
#ifdef _DEBUG
    GcTestRawRuns++;
#endif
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
    bool protect = false, noDirRenames = false;
    if (!GcRunNamesOk(run, &r, &protect, &noDirRenames)) // 545
        return r;
    if (noDirRenames)
    {
        CGcRun p = run;
        p.Config.push_back(L"merge.directoryRenames=false");
        p.NamesJudged = true;
        return GcRunRaw(p);
    }
    if (protect)
    {
        CGcRun p = run;
        p.Config.push_back(L"core.protectNTFS=true"); // (Git hands it on to its runs in the submodules)
        return GcRunRaw(p);
    }
    HANDLE job = CreateJobObjectW(NULL, NULL);
    DWORD jobError = job == NULL ? GetLastError() : 0;
#ifdef _DEBUG
    if (GcTestFailJob && job != NULL)
    {
        CloseHandle(job);
        job = NULL;
    }
#endif
    // 458 (leftover L2): a run that may reach a remote is never started without its job - nothing could
    // be admitted to its session, and an ssh command the user chose (GIT_SSH, GIT_SSH_COMMAND,
    // core.sshCommand - not rewritten into batch mode) then ran with an askpass that answers nothing:
    // 6 empty passwords measured. It is reported as not started (like a run that cannot be put in its job)
    if (job == NULL && GcCredWants(run))
    {
        r.StartError = jobError != 0 ? jobError : ERROR_NOT_ENOUGH_QUOTA;
        return r;
    }
    if (job != NULL)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li;
        memset(&li, 0, sizeof(li));
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));
    }
    // 457: a run that may reach a remote gets a sign-in session (askpass, the Git Client's helper);
    // it is admitted only once the process is in its job (GcCredAttach), and always ended. (458 R8-4 /
    // L2: such a run without a job ended above; a merge tool's run has no session)
    std::shared_ptr<CGcCredSession> cred = job != NULL ? GcCredBegin(run) : NULL;
    // review round 4 (V3-1): the user's ssh command without a session would send empty passwords (GcRun)
    if (!cred && run.UserSshNoAsk)
    {
        bool noAskpass = GcAskpassExe().empty();
        r.StartError = noAskpass ? ERROR_FILE_NOT_FOUND : ERROR_PIPE_NOT_CONNECTED;
        r.StartTextId = noAskpass ? IDS_SI_E_NOASKPASS : IDS_SI_E_NOCHANNEL;
        if (job != NULL)
            CloseHandle(job);
        return r;
    }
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
    struct CWipeEnv // 458 (R1-4): the block holds the session's token - wiped on every way out
    {
        std::vector<WCHAR>& E;
        ~CWipeEnv()
        {
            if (!E.empty())
                SecureZeroMemory(E.data(), E.size() * sizeof(WCHAR));
        }
    } wipeEnv{env};
#ifdef _DEBUG
    std::string testToken; // (the session's token, for the R1-4 count at the end)
    for (const WCHAR* p = env.data(); GcTestScanToken && *p; p += wcslen(p) + 1)
        if (_wcsnicmp(p, L"TC_GITCLIENT_ASKPASS=", 21) == 0 && wcschr(p, L'|') != NULL)
            testToken = GcU8(wcschr(p, L'|') + 1);
    AcquireSRWLockExclusive(&GcTestLock);
    if (GcTestDump != nullptr)
    {
        *GcTestDump += "run: " + GcU8(cmd) + "\n";
        for (const WCHAR* p = env.data(); *p; p += wcslen(p) + 1)
            if (_wcsnicmp(p, L"SSH_", 4) == 0 || _wcsnicmp(p, L"GIT_", 4) == 0 || _wcsnicmp(p, L"TC_GITCLIENT", 12) == 0 ||
                _wcsnicmp(p, L"LC_ALL=", 7) == 0 || _wcsnicmp(p, L"LANGUAGE=", 9) == 0 || _wcsnicmp(p, L"GCM_", 4) == 0)
                *GcTestDump += "  env: " + GcU8(p) + "\n";
    }
    ReleaseSRWLockExclusive(&GcTestLock);
#endif

    // 455 S6: the pipes are created non-inheritable; the child's three ends become inheritable
    // only around CreateProcessW, which passes exactly them (PROC_THREAD_ATTRIBUTE_HANDLE_LIST) -
    // so the plug-in's own runs never get each other's pipes, and without the list nothing is
    // started (it would inherit every inheritable handle of the program). 458 (R8-7, corrected): the
    // list protects only processes started with it - for the moments between SetHandleInformation and
    // their close right after CreateProcessW the child's ends are inheritable, and a process the core (or another plug-in)
    // starts in those microseconds with all inheritable handles (bInheritHandles TRUE, no list)
    // inherits them too
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, FALSE};
    HANDLE outRead = NULL, outWrite = NULL, errRead = NULL, errWrite = NULL, inRead = NULL, inWrite = NULL;
    if (!CreatePipe(&outRead, &outWrite, &sa, 64 * 1024) || !CreatePipe(&errRead, &errWrite, &sa, 16 * 1024) ||
        !CreatePipe(&inRead, &inWrite, &sa, 64 * 1024))
    {
        r.StartError = GetLastError();
        GcCloseH(outRead), GcCloseH(outWrite), GcCloseH(errRead), GcCloseH(errWrite), GcCloseH(inRead), GcCloseH(inWrite);
        GcCloseH(job);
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
        GcCloseH(job);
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

    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    DWORD flags = CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT;
    for (HANDLE h : inherit)
        SetHandleInformation(h, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
    // plain path: the Git found on PATH; the working folder was judged by GcRunNamesOk
    BOOL started = CreateProcessW(exe.c_str(), cmdBuf.data(), NULL, NULL, TRUE, flags, env.data(),
                                  run.WorkDir.empty() ? NULL : run.WorkDir.c_str(), (STARTUPINFOW*)&si, &pi);
    if (!started)
        r.StartError = GetLastError();
    // 458 (R1-4): the child has its own copy - the token is not kept in this one while the run goes on
    SecureZeroMemory(env.data(), env.size() * sizeof(WCHAR));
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
        // assignment - no admission). 458 (R8-4): a run with a session is never resumed unadmitted -
        // every question of it would be refused unseen; it ends while still suspended and is
        // reported as not started
        bool assigned = AssignProcessToJobObject(job, pi.hProcess) != FALSE;
        DWORD assignError = assigned ? 0 : GetLastError();
#ifdef _DEBUG
        if (GcTestFailAssign)
            assigned = false, assignError = ERROR_ACCESS_DENIED;
#endif
        if (cred && (!assigned || !GcCredAttach(cred, job, pi.dwProcessId)))
        {
            TerminateProcess(pi.hProcess, 1);
            WaitForSingleObject(pi.hProcess, 5000);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            GcCloseH(outRead), GcCloseH(errRead), GcCloseH(inWrite);
            CloseHandle(job);
            r.StartError = assignError != 0 ? assignError : ERROR_ACCESS_DENIED;
            return r;
        }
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
    bool errCut = false; // (458 review round 17, MUST 1: more than errAll keeps came)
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
            if (errAll.size() + n > 1024 * 1024)
                errCut = true;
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
    std::atomic<bool> cancelled{false}, timedOut{false};
    std::thread cancelThread([&]()
                             {
        HANDLE h[3];
        int n = 0;
        h[n++] = doneEvent;
        h[n++] = pi.hProcess;
        if (run.Cancel != nullptr && run.Cancel->GetEvent() != NULL && (run.Class != gccWrite || run.CancelWrite))
            h[n++] = run.Cancel->GetEvent();
        bool stalled = false;
        DWORD w;
        DWORD t0 = GetTickCount();
        for (;;)
        {
            DWORD wait = run.Class == gccRead ? 1000 : INFINITE;
            if (run.LimitMs != 0) // 458 (R7-1): a call that never waits for the user ends at its limit
            {
                DWORD spent = GetTickCount() - t0;
                wait = (std::min)(wait, spent >= run.LimitMs ? 0 : run.LimitMs - spent);
            }
            w = WaitForMultipleObjects(n, h, FALSE, wait);
            if (w != WAIT_TIMEOUT)
                break;
            if (run.LimitMs != 0 && GetTickCount() - t0 >= run.LimitMs)
            {
                timedOut = true;
                break;
            }
            if (run.Class != gccRead)
                continue;
            bool quiet = GetTickCount() - lastOut.load() >= 30000;
            if (quiet != stalled)
            {
                stalled = quiet;
                GcStalledReads += quiet ? 1 : -1;
            }
        }
        if (stalled)
            GcStalledReads--;
        if (w == WAIT_OBJECT_0 + 2 || timedOut)
        {
            if (!timedOut)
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
        // 458 (R6-2): a credential run's stdout (a password) goes into a buffer reserved once; should
        // it ever need more, the old one is wiped before it is freed (a growing string left a copy of
        // the password in every buffer it outgrew). Review round 4 (note a): a "git config" run's output too -
        // a listing's values may hold a secret (an inline helper's password)
        bool wipeGrowth = run.Secret || (!run.Args.empty() && run.Args[0] == L"config");
        if (wipeGrowth && !run.OnStdout)
            r.Out.reserve(64 * 1024);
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
                size_t take = (std::min)((size_t)n, room);
                if (wipeGrowth && r.Out.size() + take > r.Out.capacity())
                {
                    std::string bigger;
                    bigger.reserve((std::max)(r.Out.capacity() * 2, r.Out.size() + take));
                    bigger.append(r.Out);
                    GcWipe(r.Out);
                    r.Out.swap(bigger); // ('bigger' frees the wiped buffer)
                }
                r.Out.append(buf, take);
            }
        }
        if (buf != NULL)
            SecureZeroMemory(buf, 65536); // 458 (R6-2): the last read may hold a password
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
    r.TimedOut = timedOut;
    r.Err = errAll;
    r.ErrCut = errCut;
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
        if (!cancelled && !timedOut)
        {
            // 455 P5: Git ended by itself - a program it started on purpose to outlive it (a
            // hook's detached process, Git's own maintenance) is not killed with the job handle;
            // a cancelled run took its processes along above
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION li;
            memset(&li, 0, sizeof(li));
            SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof(li));
        }
        else if (GcIsMergeTool(run))
        {
            // review round 5 (V4-3): Git has ended, the other processes of the job (the shell, the tool) end
            // asynchronously - the cleanup of a stopped tool's files (GcRunMergeTool) waits for them, at most 5 s
            DWORD t0 = GetTickCount();
            for (;;)
            {
                JOBOBJECT_BASIC_ACCOUNTING_INFORMATION ai;
                if (!QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &ai, sizeof(ai), NULL))
                    break;
#ifdef _DEBUG
                if (GcTestJobActive < 0)
                    GcTestJobActive = (int)ai.ActiveProcesses;
                GcTestJobWaitMs = (int)(GetTickCount() - t0);
#endif
                if (ai.ActiveProcesses == 0)
                {
                    r.JobEmptied = true;
                    break;
                }
                if (GetTickCount() - t0 >= 5000)
                    break;
                Sleep(20);
            }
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
        e.Cancelled = r.Cancelled || r.TimedOut;
        // the log keeps the start of what Git printed (500 entries per tab stay small); 457: never
        // a credential run's output, never the lines of the plug-in's internal programs
        if (run.Secret)
        {
            e.Out = GcU8(GcStr(IDS_LOG_SECRET));
            e.Err = SalGitLogExcerpt(r.Err, 64 * 1024, r.ErrCut);
        }
        else
        {
            std::string listing;
            e.Out = SalGitLogExcerpt(GcConfigLogOut(run, r.Out, listing), 16 * 1024, r.OutCut);
            e.Err = SalGitLogExcerpt(r.Err, 64 * 1024, r.ErrCut);
        }
        run.Log->Add(e);
    }
#ifdef _DEBUG
    if (!testToken.empty())
        GcTestTokenCopies = GcTestCountUtf16(testToken);
#endif
    return r;
}

#ifdef _DEBUG
// ---------------------------------------------------------------------------
// 458 (T019): a Debug-only test seam, never in a release build. A test program loads gitclient.spl
// on its own (no Tandem Commander: no SalamanderGeneral) and runs one Git command exactly as the
// plug-in does - GcRun with its sign-in session, the ssh handling, the arguments and the environment
// (specs/458-git-credential-security-audit/probe/g4). 'flags': 1 a background run, 2 an untrusted
// repository, 4 a Git window that cancels every question at once (as its dialog's Cancel), 8 no process
// can be put in its job, 16 no job can be made, 32 count the session token's UTF-16 copies in memory when
// the run ends (R1-4), 64 (458 G5, R8-1) the run is a clone: afterwards the Git window's cleanup of a
// clone that did not finish (GcCloneRemoveLeft) runs for its target, the last argument; 128 (458 G6,
// R6-2) a credential run (Secret): the freed heap blocks that held the secret named by GC458_SECRET; 256
// (review round 1, V1-3) the run's question counts as cancelled before the clone cleanup; 512 (N6) a
// command log: what it keeps of the output is in the report; review round 4: 1024 the sign-in channel's
// server cannot start, 2048 the run is cancelled after GC458_CANCELMS ms, 4096 as 128 for a run that is not
// Secret; review round 5: 8192 the channel's server is stopped once Git is admitted; 'args',
// 'neutralize': lists separated by '\n'. The report: the result, the questions, the command lines
// and the Git / ssh variables of every Git process started, Git's error output.

bool GcCloneRemoveLeft(const CGcResult& res, bool created, const std::wstring& target); // gcdialogs.cpp
void GcTestFailServer(int n);                                                           // gccred.cpp
void GcTestStopServerOnAttach(bool on);                                                 // gccred.cpp

static std::string GcTestQuestions; // (GcTestLock)

static LRESULT CALLBACK GcTestOwnerProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_GC_SIGNIN)
    {
        CGcSignInRequest* req = (CGcSignInRequest*)lParam;
        AcquireSRWLockExclusive(&GcTestLock);
        GcTestQuestions += "question: kind=" + std::to_string((int)req->Kind) + " host=" + req->Host +
                           " remote=" + std::to_string((int)req->HostIsRemote) + " text=" + req->PromptText + "\n";
        ReleaseSRWLockExclusive(&GcTestLock);
        req->Ok = false; // (GcSiFinish of a cancelled dialog)
        SetEvent(req->Done);
        req->Release();
        return 0;
    }
    if (msg == WM_DESTROY)
        PostQuitMessage(0);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

extern "C" __declspec(dllexport) int GcTest458Run(const wchar_t* gitExe, const wchar_t* dir, int cls, int flags,
                                                  const wchar_t* args, const wchar_t* neutralize, char* report, int reportSize)
{
    auto split = [](const wchar_t* s)
    {
        std::vector<std::wstring> v;
        std::wstring t = s != nullptr ? s : L"";
        size_t a = 0;
        while (a < t.size())
        {
            size_t e = t.find(L'\n', a);
            if (e == std::wstring::npos)
                e = t.size();
            if (e > a)
                v.push_back(t.substr(a, e - a));
            a = e + 1;
        }
        return v;
    };
    GcSetGitExe(gitExe);
    CGcRun run;
    run.Args = split(args);
    run.Dir = dir != nullptr ? dir : L"";
    run.Class = (CGcClass)cls;
    run.Background = (flags & 1) != 0;
    run.Untrusted = (flags & 2) != 0;
    run.Neutralize = split(neutralize);
    GcTestFailAssign = (flags & 8) != 0;
    GcTestFailJob = (flags & 16) != 0;
    GcTestScanToken = (flags & 32) != 0;
    GcTestTokenCopies = -1;
    // 458 G6 (R6-2), flag 128: a credential run (Secret) whose stdout holds the secret named by the
    // variable GC458_SECRET (hex of its bytes XOR 0x5A): the freed heap blocks that still hold it
    run.Secret = (flags & 128) != 0;
    unsigned char secretMasked[128];
    size_t secretLen = 0;
    // review round 4: 1024 the sign-in channel's server cannot start (V3-1); 2048 the run is cancelled
    // after GC458_CANCELMS ms (default 3000; V3-3, the merge tool's Cancel); 4096 as 128, but the run is
    // not Secret (note a: a configuration listing's freed copies)
    if (flags & 1024)
        GcTestFailServer(1000);
    // review round 5: 8192 the sign-in channel's server is stopped once Git is admitted (V4-4)
    if (flags & 8192)
        GcTestStopServerOnAttach(true);
    GcTestToolListings = 0;
    GcTestJobActive = -1;
    GcTestJobWaitMs = -1;
    if (flags & (128 | 4096))
    {
        char hex[260];
        DWORD hn = GetEnvironmentVariableA("GC458_SECRET", hex, sizeof(hex));
        for (DWORD i = 0; hn < sizeof(hex) && i + 1 < hn && secretLen < sizeof(secretMasked); i += 2)
        {
            char two[3] = {hex[i], hex[i + 1], 0};
            secretMasked[secretLen++] = (unsigned char)strtoul(two, NULL, 16);
        }
    }
    std::string tokenWhere;
    GcTestTokenWhere = &tokenWhere; // (cleared below, before the function's end)
    HWND owner = NULL;
    std::thread ownerThread;
    if (flags & 4)
    {
        HANDLE ready = CreateEventW(NULL, TRUE, FALSE, NULL);
        ownerThread = std::thread([&]()
                                  {
            WNDCLASSW wc;
            memset(&wc, 0, sizeof(wc));
            wc.lpfnWndProc = GcTestOwnerProc;
            wc.hInstance = DLLInstance;
            wc.lpszClassName = L"GcTest458Owner";
            RegisterClassW(&wc);
            owner = CreateWindowW(L"GcTest458Owner", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, DLLInstance, NULL);
            SetEvent(ready);
            MSG m;
            while (owner != NULL && GetMessageW(&m, NULL, 0, 0) > 0)
                DispatchMessageW(&m); });
        WaitForSingleObject(ready, INFINITE);
        CloseHandle(ready);
    }
    run.SignInOwner = owner;
    // review round 1 (N6), flag 512: the run's command log - what the log keeps of its output
    CGcCommandLog testLog;
    if (flags & 512)
        run.Log = &testLog;
    std::string dump;
    AcquireSRWLockExclusive(&GcTestLock);
    GcTestQuestions.clear();
    GcTestDump = &dump;
    ReleaseSRWLockExclusive(&GcTestLock);
    GcTestRawRuns = 0;
    std::wstring cloneTarget = (flags & 64) != 0 && !run.Args.empty() ? run.Args.back() : std::wstring();
    bool cloneCreated = !cloneTarget.empty() && GetFileAttributesW(GcExact(cloneTarget).c_str()) == INVALID_FILE_ATTRIBUTES;
    CGcCancel cancel;
    std::thread cancelThread;
    HANDLE runEnded = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (flags & 2048)
    {
        char v[32];
        DWORD vn = GetEnvironmentVariableA("GC458_CANCELMS", v, sizeof(v));
        DWORD after = vn > 0 && vn < sizeof(v) ? (DWORD)strtoul(v, NULL, 10) : 3000;
        run.Cancel = &cancel;
        cancelThread = std::thread([&cancel, runEnded, after]()
                                   {
            if (WaitForSingleObject(runEnded, after) == WAIT_TIMEOUT)
                cancel.Cancel(); });
    }
    DWORD t0 = GetTickCount();
    if (secretLen > 0)
        GcTestFreedScanBegin(secretMasked, secretLen, 0x5A);
    CGcResult r = GcRun(run);
    DWORD ms = GetTickCount() - t0;
    SetEvent(runEnded);
    if (cancelThread.joinable())
        cancelThread.join();
    CloseHandle(runEnded);
    if (flags & 1024)
        GcTestFailServer(0);
    if (flags & 8192)
        GcTestStopServerOnAttach(false);
    std::string secretReport;
    if (secretLen > 0)
    {
        size_t outBytes = r.Out.size();
        GcWipe(r.Out); // (as every caller of a credential run does)
        r.Out.shrink_to_fit();
        std::string sizes;
        int hits = GcTestFreedScanEnd(&sizes);
        secretReport = " out-bytes=" + std::to_string(outBytes) + " freed-with-secret=" + std::to_string(hits) + " sizes=" + sizes;
    }
    std::string cloneReport;
    if (!cloneTarget.empty())
    {
        bool existed = GetFileAttributesW(GcExact(cloneTarget).c_str()) != INVALID_FILE_ATTRIBUTES;
        if (flags & 256) // review round 1 (V1-3): a question of the run was cancelled, the clone went on
            r.SignIn.Cancelled = true;
        bool removed = GcCloneRemoveLeft(r, cloneCreated, cloneTarget);
        cloneReport = " clone.created=" + std::to_string((int)cloneCreated) + " clone.folder-after-run=" + std::to_string((int)existed) +
                      " clone.removed=" + std::to_string((int)removed) + " clone.folder-left=" +
                      std::to_string((int)(GetFileAttributesW(GcExact(cloneTarget).c_str()) != INVALID_FILE_ATTRIBUTES));
    }
    if (owner != NULL)
        PostMessageW(owner, WM_CLOSE, 0, 0);
    if (ownerThread.joinable())
        ownerThread.join();
    GcTestFailAssign = false;
    GcTestFailJob = false;
    GcTestScanToken = false;
    GcTestTokenWhere = nullptr; // (the copies were counted at the run's end, in GcRun)
    AcquireSRWLockExclusive(&GcTestLock);
    GcTestDump = nullptr;
    std::string rep = "exit=" + std::to_string((int)r.Exit) + " started=" + std::to_string((int)r.Started) +
                      " starterror=" + std::to_string(r.StartError) + " starttext=" + std::to_string(r.StartTextId) +
                      " toolstopped=" + std::to_string((int)r.ToolStopped) + " toollistings=" + std::to_string(GcTestToolListings.load()) + " jobemptied=" + std::to_string((int)r.JobEmptied) +
                      " jobactive-first=" + std::to_string(GcTestJobActive.load()) + " jobwait-ms=" + std::to_string(GcTestJobWaitMs.load()) + " cancelled=" + std::to_string((int)r.Cancelled) +
                      " ms=" + std::to_string(ms) + " gitprocesses=" + std::to_string(GcTestRawRuns.load()) +
                      " signin.asked=" + std::to_string((int)r.SignIn.Asked) + " signin.cancelled=" +
                      std::to_string((int)r.SignIn.Cancelled) + " signin.background=" + std::to_string((int)r.SignIn.Background) +
                      " signin.untrusted=" + std::to_string((int)r.SignIn.Untrusted) + cloneReport + secretReport +
                      ((flags & 32) != 0 ? " token-utf16-copies=" + std::to_string(GcTestTokenCopies.load()) + tokenWhere : std::string()) + "\n" +
                      GcTestQuestions + dump +
                      "stderr:\n" + r.Err;
    for (const CGcLogEntry& e : testLog.Get())
    {
        std::string out = e.Out;
        std::replace(out.begin(), out.end(), '\0', '|');
        // review round 11 (S1): and what it keeps of Git's error output; the message the run shows
        rep += "\nlog: " + e.Command + "\n  out: " + out + "\n  err: " + e.Err;
    }
    if ((flags & 512) != 0 && r.Exit != 0) // (the message of a failed run)
        rep += "\nmessage: " + GcU8(r.Message());
    ReleaseSRWLockExclusive(&GcTestLock);
    if (report != nullptr && reportSize > 0)
    {
        size_t n = (std::min)(rep.size(), (size_t)reportSize - 1);
        memcpy(report, rep.data(), n);
        report[n] = 0;
    }
    return (int)r.Exit;
}
#endif // _DEBUG
