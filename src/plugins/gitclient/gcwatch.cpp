// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcwatch.cpp - the refresh watcher (gcwatch.h).

#include "precomp.h"
#include "gcframe.h"
#include "gcwatch.h"

static CThreadQueue GcWatchQueue("Git Client Watchers");

struct CGcWatchShared
{
    std::atomic<bool> Suppressed{false};
    std::atomic<DWORD> SuppressEnd{0}; // GetTickCount when the suppression ended (a short grace time)
    HANDLE Stop = NULL;
    ~CGcWatchShared()
    {
        if (Stop != NULL)
            CloseHandle(Stop);
    }
};

static SRWLOCK GcWatchLock = SRWLOCK_INIT;
static std::map<int, std::shared_ptr<CGcWatchShared>>* GcWatches = nullptr;
// freed when the DLL unloads (GcWatchStopAll has stopped the threads; the map may still hold entries)
static struct CGcWatchesLife
{
    ~CGcWatchesLife()
    {
        delete GcWatches;
        GcWatches = nullptr;
    }
} GcWatchesLife;

bool GcWatchRelevant(const std::wstring& relIn, bool inGitDir)
{
    std::wstring rel = relIn;
    for (auto& c : rel)
        c = (wchar_t)towlower(c);
    auto starts = [&](const wchar_t* p)
    { return rel.compare(0, wcslen(p), p) == 0; };
    auto ends = [&](const wchar_t* p)
    {
        size_t n = wcslen(p);
        return rel.size() >= n && rel.compare(rel.size() - n, n, p) == 0;
    };
    if (!inGitDir)
    {
        // inside the work tree: its .git folder is watched as the Git directory
        if (rel == L".git" || starts(L".git\\"))
        {
            rel = rel.size() > 5 ? rel.substr(5) : std::wstring();
            inGitDir = true;
        }
    }
    if (inGitDir)
    {
        if (rel.empty())
            return false;
        if (ends(L".lock"))
            return false; // the change that matters is the rename that follows
        if (starts(L"objects") || starts(L"logs") || starts(L"lfs") || starts(L"modules\\") || starts(L"fsmonitor") ||
            starts(L"gc.") || starts(L"refs\\tandem") || starts(L"worktrees\\") || rel == L"fetch_head" || rel == L"orig_head" ||
            rel == L"description" || starts(L"hooks") || starts(L"info"))
            return false;
        return true; // HEAD, index, refs, packed-refs, MERGE_HEAD, rebase-merge, config, ...
    }
    return true;
}

// the errors a folder without change notifications gives (an SMB share of some NAS, WebDAV, ...)
static bool GcWatchNoNotifications(DWORD err)
{
    return err == ERROR_INVALID_FUNCTION || err == ERROR_NOT_SUPPORTED || err == ERROR_INVALID_PARAMETER;
}

class CGcWatcher : public CThread
{
public:
    CGcWatcher(HWND target, int tabId, const std::wstring& dir, bool gitDir, std::shared_ptr<CGcWatchShared> shared)
        : CThread("Git Client Watcher"), Target(target), TabId(tabId), Dir(dir), GitDir(gitDir), Shared(shared) {}

    virtual unsigned Body() override
    {
        CALL_STACK_MESSAGE1("CGcWatcher::Body()");
        std::wstring dir = Dir;
        if (dir.size() > MAX_PATH - 12 && dir.compare(0, 4, L"\\\\?\\") != 0)
            dir = dir.compare(0, 2, L"\\\\") == 0 ? L"\\\\?\\UNC\\" + dir.substr(2) : L"\\\\?\\" + dir;
        HANDLE h = CreateFileW(GcExact(dir).c_str(), FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                               OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
        if (h == INVALID_HANDLE_VALUE)
            return 0;
        HANDLE ev = CreateEventW(NULL, TRUE, FALSE, NULL);
        std::vector<BYTE> buf(64 * 1024);
        bool pendingPost = false;
        DWORD firstChange = 0;
        bool firstRead = true;
        bool poll = false;
        for (;;)
        {
            OVERLAPPED ov = {};
            ov.hEvent = ev;
            ResetEvent(ev);
            DWORD filter = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE;
            if (!ReadDirectoryChangesW(h, buf.data(), (DWORD)buf.size(), TRUE, filter, NULL, &ov, NULL))
            {
                poll = firstRead && GcWatchNoNotifications(GetLastError());
                break;
            }
            HANDLE waits[2] = {Shared->Stop, ev};
            bool stop = false;
            for (;;)
            {
                // a burst of changes is reported once, 250 ms after it began
                DWORD timeout = pendingPost ? 250 : INFINITE;
                DWORD w = WaitForMultipleObjects(2, waits, FALSE, timeout);
                if (w == WAIT_OBJECT_0)
                {
                    stop = true;
                    break;
                }
                if (w == WAIT_TIMEOUT)
                {
                    if (pendingPost && GetTickCount() - firstChange >= 250)
                    {
                        pendingPost = false;
                        if (!IsWindow(Target) || !PostMessageW(Target, WM_GC_FSCHANGE, (WPARAM)TabId, 0))
                        {
                            stop = true;
                            break;
                        }
                    }
                    continue;
                }
                break; // the read completed
            }
            if (stop)
            {
                CancelIoEx(h, &ov);
                DWORD dummy;
                GetOverlappedResult(h, &ov, &dummy, TRUE);
                break;
            }
            DWORD bytes = 0;
            if (!GetOverlappedResult(h, &ov, &bytes, FALSE))
            {
                poll = firstRead && GcWatchNoNotifications(GetLastError());
                break;
            }
            firstRead = false;
            bool relevant = bytes == 0; // an overflow: something changed
            for (DWORD off = 0; bytes > 0 && off < bytes;)
            {
                FILE_NOTIFY_INFORMATION* fi = (FILE_NOTIFY_INFORMATION*)(buf.data() + off);
                std::wstring rel(fi->FileName, fi->FileNameLength / sizeof(WCHAR));
                if (GcWatchRelevant(rel, GitDir))
                {
                    relevant = true;
                    break;
                }
                if (fi->NextEntryOffset == 0)
                    break;
                off += fi->NextEntryOffset;
            }
            bool quiet = Shared->Suppressed.load() || GetTickCount() - Shared->SuppressEnd.load() < 500;
            if (relevant && !quiet && !pendingPost)
            {
                pendingPost = true;
                firstChange = GetTickCount();
            }
        }
        CloseHandle(ev);
        CloseHandle(h);
        if (poll)
            Poll();
        return 0;
    }

    // A share without change notifications (spec Q094, research D8): a check every 10 s while the
    // window is in front - the window refreshes the active tab and marks the others stale.
    void Poll()
    {
        while (WaitForSingleObject(Shared->Stop, 10000) == WAIT_TIMEOUT)
        {
            if (!IsWindow(Target))
                return;
            HWND fg = GetForegroundWindow();
            bool inFront = fg != NULL && (fg == Target || GetAncestor(fg, GA_ROOTOWNER) == Target);
            bool quiet = Shared->Suppressed.load() || GetTickCount() - Shared->SuppressEnd.load() < 500;
            if (inFront && !quiet && !PostMessageW(Target, WM_GC_FSCHANGE, (WPARAM)TabId, 0))
                return;
        }
    }

private:
    HWND Target;
    int TabId;
    std::wstring Dir;
    bool GitDir;
    std::shared_ptr<CGcWatchShared> Shared;
};

void GcWatchStart(HWND target, int tabId, const std::wstring& workTree, const std::wstring& gitDir)
{
    GcWatchStop(tabId);
    auto shared = std::make_shared<CGcWatchShared>();
    shared->Stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    AcquireSRWLockExclusive(&GcWatchLock);
    if (GcWatches == nullptr)
        GcWatches = new std::map<int, std::shared_ptr<CGcWatchShared>>;
    (*GcWatches)[tabId] = shared;
    ReleaseSRWLockExclusive(&GcWatchLock);
    // the work tree (with its .git inside), and a Git directory elsewhere (linked worktree, bare)
    std::vector<std::pair<std::wstring, bool>> dirs;
    if (!workTree.empty())
        dirs.push_back({workTree, false});
    std::wstring inner = workTree + L"\\.git";
    if (!gitDir.empty() && _wcsicmp(gitDir.c_str(), inner.c_str()) != 0 && _wcsicmp(gitDir.c_str(), workTree.c_str()) != 0)
        dirs.push_back({gitDir, true});
    for (auto& d : dirs)
    {
        CGcWatcher* w = new CGcWatcher(target, tabId, d.first, d.second, shared);
        if (w->Create(GcWatchQueue) == NULL)
            delete w;
    }
}

void GcWatchStop(int tabId)
{
    std::shared_ptr<CGcWatchShared> s;
    AcquireSRWLockExclusive(&GcWatchLock);
    if (GcWatches != nullptr)
    {
        auto it = GcWatches->find(tabId);
        if (it != GcWatches->end())
        {
            s = it->second;
            GcWatches->erase(it);
        }
    }
    ReleaseSRWLockExclusive(&GcWatchLock);
    if (s && s->Stop != NULL)
        SetEvent(s->Stop); // the threads hold the shared state; the event is closed with it
}

void GcWatchSuppress(int tabId, bool on)
{
    AcquireSRWLockShared(&GcWatchLock);
    if (GcWatches != nullptr)
    {
        auto it = GcWatches->find(tabId);
        if (it != GcWatches->end())
        {
            it->second->Suppressed = on;
            if (!on)
                it->second->SuppressEnd = GetTickCount();
        }
    }
    ReleaseSRWLockShared(&GcWatchLock);
}

BOOL GcWatchStopAll(BOOL force)
{
    std::vector<int> ids;
    AcquireSRWLockShared(&GcWatchLock);
    if (GcWatches != nullptr)
        for (auto& kv : *GcWatches)
            ids.push_back(kv.first);
    ReleaseSRWLockShared(&GcWatchLock);
    for (int id : ids)
        GcWatchStop(id);
    // review round 4 (A-F2): the result counts - a watcher still running when the DLL goes runs
    // unmapped code; forced, a thread that does not end is terminated (KillAll's force)
    return GcWatchQueue.KillAll(force, 3000);
}
