// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcprocess.h - how the Git Client runs git.exe (contracts/git-invocation.md, research D2/D3):
// the absolute path found by detection, a scrubbed environment, fixed global options, a job
// object (a cancelled command takes its children along), pipes for stdin / stdout / stderr,
// redacted entries in the window's command log.

#pragma once

enum CGcClass
{
    gccRead,    // may be cancelled at any time, runs in parallel with others
    gccNetwork, // may be cancelled (the job is ended), one at a time per repository
    gccWrite,   // never cancelled, one at a time per repository
};

// one command of the log (memory only, Q088)
struct CGcLogEntry
{
    SYSTEMTIME Time;
    std::string Command; // redacted
    DWORD Exit = 0;
    DWORD Ms = 0;
    std::string Out; // first 16 KiB
    std::string Err; // first 64 KiB
    bool Cancelled = false;
};

class CGcCommandLog
{
public:
    CGcCommandLog() { InitializeCriticalSection(&CS); }
    ~CGcCommandLog() { DeleteCriticalSection(&CS); }
    void Add(const CGcLogEntry& e);
    std::vector<CGcLogEntry> Get();
    void Clear();
    unsigned Generation() { return Gen; }

private:
    CRITICAL_SECTION CS;
    std::deque<CGcLogEntry> Entries;
    std::atomic<unsigned> Gen{0};
};

// a cancel request shared by the UI and a worker
class CGcCancel
{
public:
    CGcCancel() { Event = CreateEventW(NULL, TRUE, FALSE, NULL); }
    ~CGcCancel()
    {
        if (Event != NULL)
            CloseHandle(Event);
    }
    void Cancel()
    {
        Requested = true;
        if (Event != NULL)
            SetEvent(Event);
    }
    bool IsCancelled() const { return Requested; }
    HANDLE GetEvent() const { return Event; }

private:
    std::atomic<bool> Requested{false};
    HANDLE Event;
};

// the job object of the step that runs now (451 D8): the progress window lists its processes to
// find a window Git waits in (a sign-in prompt, a hook's dialog); any thread
class CGcRunWatch
{
public:
    CGcRunWatch() { InitializeSRWLock(&Lock); }
    ~CGcRunWatch() { Set(NULL); }
    CGcRunWatch(const CGcRunWatch&) = delete;
    CGcRunWatch& operator=(const CGcRunWatch&) = delete;
    // 'job' is duplicated (query rights only); NULL = the step ended
    void Set(HANDLE job);
    // the processes of the job now (empty = none / no job)
    std::vector<DWORD> Processes();

private:
    SRWLOCK Lock;
    HANDLE Job = NULL;
};

struct CGcRun
{
    std::vector<std::wstring> Args; // after the global options
    std::wstring Exe;               // 455 P9: this executable instead of the detected one (detection's candidates)
    std::wstring Dir;               // "-C <Dir>" (Windows form); empty = none
    std::wstring WorkDir;           // 457: the process's current folder (empty = the program's)
    CGcClass Class = gccRead;
    bool HasStdin = false;
    std::string Stdin;
    bool Untrusted = false;                                 // "-c core.fsmonitor=false" (until the user trusted the repo)
    std::vector<std::wstring> Neutralize;                   // untrusted: "-c" values that switch the repo's programs off
    std::vector<std::wstring> Config;                       // 457: "-c" values of this run, trusted or not
    bool NamesJudged = false;                               // 545: GcRunRaw starts it again, the names were judged
    std::wstring SafeDirectory;                             // "-c safe.directory=<path>" (ownership: this time only)
    bool Background = false;                                // GCM_INTERACTIVE=never (background fetch)
    std::vector<std::pair<std::wstring, std::wstring>> Env; // extra variables
    // stderr pieces split at '\r' / '\n' (progress)
    std::function<void(const std::string& line)> OnProgress;
    // streaming stdout; when set, the result's Out stays empty
    std::function<void(const char* data, size_t len)> OnStdout;
    // every piece of stderr and stdout, split at CR / LF (empty pieces too); 'cr' = the piece
    // ended with CR (a progress line the next piece replaces), 'err' = stderr (451); the result
    // still gets Out and Err
    std::function<void(const std::string& piece, bool cr, bool err)> OnOutput;
    std::shared_ptr<CGcRunWatch> Watch; // the job object while the process runs (451 D8)
    // 457: a run that may reach a remote asks for a password through this Git window (NULL = it
    // cannot ask; a background run never asks); the tab it belongs to
    HWND SignInOwner = NULL;
    int TabId = 0;
    std::wstring TabTitle;
    // 457: stdin, stdout and stderr carry credentials (git credential ...): the log shows neither,
    // the message never comes from stdout; the caller wipes Stdin and the result's Out
    bool Secret = false;
    bool UserAskPassConfig = false; // (GcRun: the repository or the user configured core.askPass)
    // (GcRun: ssh may ask through the Git window - GIT_SSH_COMMAND is chosen once the run's session
    // exists: without one ssh never asks, review 457 #1)
    bool SshAsk = false;
    // 458 review round 4 (V3-1; GcRun): the user chose the ssh command (GIT_SSH, GIT_SSH_COMMAND,
    // core.sshCommand - never put in batch mode) and no askpass program of the user's is kept: without a
    // sign-in session the run is not started (ssh would send empty passwords)
    bool UserSshNoAsk = false;
    CGcCancel* Cancel = nullptr;
    CGcCommandLog* Log = nullptr;
    size_t OutLimit = 256u * 1024 * 1024;
    // 458 (R7-1): the time limit of a call that never waits for the user (a configuration read, the
    // Sign In dialog's "credential fill"); at its end the job is ended and the result says TimedOut.
    // 0 = none
    DWORD LimitMs = 0;
    // 458 (R7-1): Cancel ends this run although it is a write (the Sign In dialog's approve / reject:
    // the user's Cancel while Git or its helper does not answer)
    bool CancelWrite = false;
};

// 457: what a run's sign-in ended with (gccred.cpp)
struct CGcSignInOutcome
{
    bool Asked = false;      // a dialog was shown
    bool Cancelled = false;  // the user cancelled it
    bool Refused = false;    // a credential of the Git Client's store was refused (marked)
    bool Untrusted = false;  // Git asked in an untrusted repository (no dialog, no store)
    bool Background = false; // Git asked in a background run (no dialog)
    // 458 (decisions Q5): a refused SSH question of a write step whose asking ssh could not be found
    // and ended (no verified ssh above the askpass): it was answered "no" only
    bool SshLeft = false;
    // 458 (R2-5): a password to remember or a refused mark could not be stored in the Git Client's
    // store - the reason ("" = nothing lost); the run's outcome says "not remembered"
    std::wstring NotRemembered;
};

struct CGcResult
{
    bool Started = false;
    DWORD StartError = 0;
    int StartTextId = 0; // 458 review round 4 (V3-1): why it was not started, in the plug-in's words (0 = StartError's text)
    std::wstring StartText; // 545: the same with the name it is about (an altered name)
    DWORD Exit = (DWORD)-1;
    bool Cancelled = false;
    bool TimedOut = false; // 458 (R7-1): ended at the run's LimitMs
    DWORD Ms = 0;
    std::string Out;
    std::string Err;
    bool OutCut = false; // stdout went past the run's OutLimit (Out holds its start only)
    // 458 review round 17 (MUST 1): stderr went past the 1 MiB GcRun keeps (Err holds its start only) - the message
    // and the log redact it as a cut text (SalGitRunMessage, SalGitLogExcerpt)
    bool ErrCut = false;
    bool Secret = false; // (the run's flag: Message never reads Out)
    bool Remote = false; // 457: the run may have reached a remote (fetch, pull, push, clone, ...)
    // 458 review round 4 (V3-3): a merge tool's run ended by the user's Cancel - the tool was stopped, the
    // temporary files Git's mergetool left for it removed, the files still in conflict
    bool ToolStopped = false;
    // review round 5 (V4-3): a cancelled merge tool's run - no process of its job was left when it returned
    // (GcRunRaw waits up to 5 s for the job's processes to end; false without a job)
    bool JobEmptied = false;
    CGcSignInOutcome SignIn;
    bool Ok() const { return Started && !Cancelled && Exit == 0; }
    // Git's message for the error panel: stderr (redacted), else stdout, else the start error
    std::wstring Message() const;
};

// 545: the \\?\ form of a full path (salexactpath.h) - a file function of Windows then takes a name ending
// with a dot or a space as it is written, and a path of any length. Never for the shell, for Git or for a
// working folder: ask SalPathWin32AltersW there and say GcAlteredText
std::wstring GcExact(const std::wstring& path);
// 545: creates the folder and those above it under exactly these names (SHCreateDirectoryExW does not take the
// exact form); true = the folder is there
bool GcCreateFolders(const std::wstring& path);
// the system's text of an error code
std::wstring GcWinErrorText(DWORD code);
// 545: "Windows and other programs read the name of this item as a different name ... Nothing was done"
std::wstring GcAlteredText(const std::wstring& name);
// 545: the folder or the name because of which the run would work with another item ("" = none); a run that
// takes all untracked files is judged only when it starts (GcRun)
std::wstring GcRunAlteredName(const CGcRun& run);

// runs git with the detected executable; any thread (not the UI thread for long commands)
CGcResult GcRun(const CGcRun& run);
// 458 (R5-6): the run of "git mergetool" (the user's merge tool runs in it: no session, no forced askpass)
bool GcIsMergeTool(const CGcRun& run);
// 455 P3: ends every Git process tree that runs now (a forced unload of the plug-in); the count
int GcTerminateAllRuns();
// the runs that have a process now
int GcRunningRuns();
// reads that printed nothing for 30 s and still run: the window reports "Git does not answer" with
// Cancel (contracts/git-invocation.md); the reads are never stopped by the watchdog itself
extern std::atomic<int> GcStalledReads;

// the command line as shown in the log (redacted, UTF-8)
std::string GcCommandText(const CGcRun& run);

// the path of git.exe used for every command (gcgit.cpp sets it after detection)
void GcSetGitExe(const std::wstring& path);
std::wstring GcGetGitExe();
