// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcprocess.cpp - starting git.exe (contracts/git-invocation.md).

#include "precomp.h"
#include "gcprocess.h"
#include "../../common/salgitparse.h"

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
// an empty value would make Git run an empty external diff - diffs pass --no-ext-diff instead)
static const WCHAR* GcGlobalOptions[] = {
    L"--no-pager",
    L"--literal-pathspecs",
    L"-c",
    L"color.ui=false",
    L"-c",
    L"core.quotePath=false",
    L"-c",
    L"log.showSignature=false",
    L"-c",
    L"diff.noprefix=false",
    L"-c",
    L"diff.mnemonicPrefix=false",
    L"-c",
    L"core.pager=cat",
    L"-c",
    L"advice.detachedHead=false",
    L"-c",
    L"gc.autoDetach=false",
};

static std::vector<std::wstring> GcFullArgs(const CGcRun& run)
{
    std::vector<std::wstring> a;
    for (const WCHAR* o : GcGlobalOptions)
        a.push_back(o);
    if (run.Untrusted)
    {
        a.push_back(L"-c");
        a.push_back(L"core.fsmonitor=false");
        a.push_back(L"-c");
        a.push_back(L"core.hooksPath=NUL"); // no hook of an untrusted repository runs
        for (const std::wstring& v : run.Neutralize)
        {
            a.push_back(L"-c");
            a.push_back(v); // its filters, textconv, helpers ... set to nothing (review:449)
        }
    }
    if (run.Class == gccRead)
    {
        // a read never goes to the network: no lazy fetch of a partial clone through a transport
        // the repository names (review:449)
        a.push_back(L"-c");
        a.push_back(L"protocol.allow=never");
    }
    if (!run.SafeDirectory.empty())
    {
        a.push_back(L"-c");
        a.push_back(L"safe.directory=" + run.SafeDirectory);
    }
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
                                   L"GIT_REDIRECT_STDOUT", L"GIT_REDIRECT_STDERR", L"GIT_REDIRECT_STDIN"};
    for (const WCHAR* e : exact)
        if (n == e)
            return true;
    if (n.compare(0, 15, L"GIT_CONFIG_KEY_") == 0 || n.compare(0, 17, L"GIT_CONFIG_VALUE_") == 0)
        return true;
    if (n.compare(0, 9, L"GIT_TRACE") == 0)
        return true;
    return false;
}

static std::vector<WCHAR> GcEnvironment(const CGcRun& run)
{
    std::vector<std::wstring> vars;
    WCHAR* env = GetEnvironmentStringsW();
    if (env != NULL)
    {
        for (WCHAR* p = env; *p; p += wcslen(p) + 1)
        {
            const WCHAR* eq = wcschr(p + (*p == L'=' ? 1 : 0), L'=');
            if (eq == NULL)
                continue;
            std::wstring name(p, eq - p);
            if (!GcEnvDropped(name))
                vars.push_back(p);
        }
        FreeEnvironmentStringsW(env);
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
        vars.push_back(kv.first + L"=" + kv.second);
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
    std::string m = !Err.empty() ? Err : Out;
    // the progress noise of network commands is not part of the message
    std::string clean;
    size_t p = 0;
    while (p < m.size())
    {
        size_t e = m.find_first_of("\r\n", p);
        std::string line = m.substr(p, e == std::string::npos ? std::string::npos : e - p);
        CSalGitProgress pr = SalGitParseProgress(line);
        if (!pr.Valid && !line.empty())
            clean += line + "\n";
        if (e == std::string::npos)
            break;
        p = e + 1;
    }
    while (!clean.empty() && clean.back() == '\n')
        clean.pop_back();
    if (clean.size() > 64 * 1024)
        clean.resize(64 * 1024);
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

CGcResult GcRun(const CGcRun& run)
{
    CGcResult r;
    std::wstring exe = GcGetGitExe();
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
    std::wstring cmd = SalGitQuoteArg(exe);
    for (auto& a : GcFullArgs(run))
        cmd += L" " + SalGitQuoteArg(a);
    std::vector<WCHAR> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(0);
    std::vector<WCHAR> env = GcEnvironment(run);

    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    HANDLE outRead = NULL, outWrite = NULL, errRead = NULL, errWrite = NULL, inRead = NULL, inWrite = NULL;
    if (!CreatePipe(&outRead, &outWrite, &sa, 64 * 1024) || !CreatePipe(&errRead, &errWrite, &sa, 16 * 1024) ||
        !CreatePipe(&inRead, &inWrite, &sa, 64 * 1024))
    {
        r.StartError = GetLastError();
        GcCloseH(outRead), GcCloseH(outWrite), GcCloseH(errRead), GcCloseH(errWrite), GcCloseH(inRead), GcCloseH(inWrite);
        return r;
    }
    SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(errRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);

    // only the three pipe ends are inherited (another thread may be starting a process too)
    HANDLE inherit[3] = {inRead, outWrite, errWrite};
    SIZE_T attrSize = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &attrSize);
    std::vector<BYTE> attrBuf(attrSize);
    LPPROC_THREAD_ATTRIBUTE_LIST attrs = (LPPROC_THREAD_ATTRIBUTE_LIST)attrBuf.data();
    BOOL attrsOk = InitializeProcThreadAttributeList(attrs, 1, 0, &attrSize) &&
                   UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof(inherit), NULL, NULL);

    STARTUPINFOEXW si;
    memset(&si, 0, sizeof(si));
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.StartupInfo.wShowWindow = SW_HIDE;
    si.StartupInfo.hStdInput = inRead;
    si.StartupInfo.hStdOutput = outWrite;
    si.StartupInfo.hStdError = errWrite;
    si.lpAttributeList = attrsOk ? attrs : NULL;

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
    DWORD flags = CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED | (attrsOk ? EXTENDED_STARTUPINFO_PRESENT : 0);
    BOOL started = CreateProcessW(exe.c_str(), cmdBuf.data(), NULL, NULL, TRUE, flags, env.data(), NULL,
                                  (STARTUPINFOW*)&si, &pi);
    if (!started)
        r.StartError = GetLastError();
    if (attrsOk)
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
    if (job != NULL)
    {
        AssignProcessToJobObject(job, pi.hProcess);
        if (run.Watch)
            run.Watch->Set(job);
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    r.Started = true;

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
        GcCloseH(inWrite); });
    // the time of the last output (the read watchdog)
    std::atomic<DWORD> lastOut{GetTickCount()};
    // stderr
    std::string errAll;
    std::thread errThread([&]()
                          {
        char buf[4096];
        std::string pending;
        for (;;)
        {
            DWORD n = 0;
            if (!ReadFile(errRead, buf, sizeof(buf), &n, NULL) || n == 0)
                break;
            lastOut = GetTickCount();
            if (errAll.size() < 1024 * 1024)
                errAll.append(buf, (std::min)((size_t)n, 1024 * 1024 - errAll.size()));
            if (run.OnProgress || run.OnOutput)
            {
                pending.append(buf, n);
                size_t p;
                while ((p = pending.find_first_of("\r\n")) != std::string::npos)
                {
                    std::string line = pending.substr(0, p);
                    bool cr = pending[p] == '\r';
                    pending.erase(0, p + 1);
                    if (run.OnOutput)
                        run.OnOutput(line, cr, true);
                    if (run.OnProgress && !line.empty())
                        run.OnProgress(line);
                }
            }
        }
        if (!pending.empty())
        {
            if (run.OnOutput)
                run.OnOutput(pending, false, true);
            if (run.OnProgress)
                run.OnProgress(pending);
        } });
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
    // stdout on this thread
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
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    SetEvent(doneEvent);
    cancelThread.join();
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
    if (run.Watch)
        run.Watch->Set(NULL);
    if (job != NULL)
        CloseHandle(job);
    r.Ms = GetTickCount() - start;

    if (run.Log != nullptr)
    {
        CGcLogEntry e;
        GetLocalTime(&e.Time);
        e.Command = GcCommandText(run);
        e.Exit = r.Exit;
        e.Ms = r.Ms;
        e.Cancelled = r.Cancelled;
        // the log keeps the start of what Git printed (500 entries per tab stay small)
        e.Out = SalGitRedact(r.Out.substr(0, 16 * 1024));
        e.Err = SalGitRedact(r.Err.substr(0, 64 * 1024));
        run.Log->Add(e);
    }
    return r;
}
