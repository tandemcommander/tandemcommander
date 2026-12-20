// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// Feature 514 harness: the Disk Map's own sources (scan, tree map, allocator) without the
// program. Built by build_harness.cmd against any source tree, so that the same test runs on
// the code before and after the fix.
//
//   fill <files>   a folder of that many files, all in memory, laid out as a map: the number
//                  of the allocator's blocks and whether the heap is intact
//   scan <n>       the real scan (worker thread) of a fixture folder; the n-th allocation of
//                  the worker fails (0 = none); then the map, then a second scan without a failure
//   map <n>        the same, the n-th allocation of the map's layout fails
//   cancel 0       200 scans cancelled at once, then a scan and a map: no leak
//   deep <dir>     the deepest folders the scan takes: the stack used, and whether it had to grow
//   all <dir>      runs scan and map for every n in child processes, one line per bad result

#include "precomp.h"
#include <crtdbg.h>
#include <new.h>
#include <vector>
#include <string>
#include "TreeMap.CDiskMap.h"

// what the plug-in's entry point defines
CMyThreadQueue ThreadQueue("harness");
CSalamanderGeneralAbstract* SalamanderGeneral = NULL;
CSalamanderDebugAbstract* SalamanderDebug = NULL;
int SalamanderVersion = 0;

static DWORD g_main;
static volatile LONG g_mode; // 0 off, 1 the worker's allocations, 2 the main thread's
static volatile LONG g_count;
static LONG g_failAt;
static volatile LONG g_box; // how often the program's box "Insufficient memory" would open

// stands for the core's handler (src/common/allochan.cpp); the answer is "Ignore"
static int __cdecl CoreHandler(size_t)
{
    InterlockedIncrement(&g_box);
    return 0;
}

static volatile LONG64 g_stackUsed, g_stackGrown; // of the scan's thread (deep)
static LONG64 g_stackLimit0;

static void NoteStack()
{
    ULONG_PTR low, high;
    GetCurrentThreadStackLimits(&low, &high);
    NT_TIB* tib = (NT_TIB*)NtCurrentTeb();
    char here;
    LONG64 used = (LONG64)(high - (ULONG_PTR)&here);
    if (used > g_stackUsed)
        g_stackUsed = used;
    if (g_stackLimit0 == 0)
        g_stackLimit0 = (LONG64)(ULONG_PTR)tib->StackLimit;
    g_stackGrown = g_stackLimit0 - (LONG64)(ULONG_PTR)tib->StackLimit;
}

static int __cdecl AllocHook(int type, void*, size_t, int block, long, const unsigned char*, int)
{
    if (type == _HOOK_FREE || block == _CRT_BLOCK || g_mode == 0)
        return TRUE;
    if ((g_mode == 1) == (GetCurrentThreadId() == g_main))
        return TRUE;
    if (g_mode == 1)
        NoteStack();
    return InterlockedIncrement(&g_count) != g_failAt;
}

class CTestRoot : public CZRoot
{
public:
    CTestRoot(CLogger* l) : CZRoot("C:\\x", l) {}
    void AddFile(CZFile* f)
    {
        _files->Add(f);
        _datasize += f->GetSizeEx(FILESIZE_DATA);
        _realsize += f->GetSizeEx(FILESIZE_REAL);
        _disksize += f->GetSizeEx(FILESIZE_DISK);
    }
};

class CCountingAllocator : public CRegionAllocator
{
public:
#ifdef MAX_BLOCK_COUNT
    size_t Blocks() { return (size_t)_blockCount; }
#else
    size_t Blocks() { return _blocks.size(); }
#endif
};

static int Fill(int files)
{
    CLogger* logger = new CLogger();
    CTestRoot* root = new CTestRoot(logger);
    FILETIME ft = {0, 0};
    for (int i = 0; i < files; i++)
        root->AddFile(new CZFile(root, "f.txt", 4096, 4096, 4096, &ft, &ft));
    CCountingAllocator* a = new CCountingAllocator();
    CTreeMapRendererMaxRatio r(dsLonger, 2.5);
    CTreeMap* map = new CTreeMap(a, root, &r, 1200, 800);
    _CrtSetReportMode(_CRT_WARN, 0);
    _CrtSetReportMode(_CRT_ERROR, 0);
    LARGE_INTEGER t1, t2, tf;
    QueryPerformanceFrequency(&tf);
    QueryPerformanceCounter(&t1);
    map->Prepare(FILESIZE_DISK);
    QueryPerformanceCounter(&t2);
    size_t blocks = a->Blocks();
    BOOL heap = _CrtCheckMemory();
    printf("fill %d: %u blocks, heap %s, layout %.0f ms\n", files, (unsigned)blocks, heap ? "intact" : "CORRUPTED",
           1000.0 * (t2.QuadPart - t1.QuadPart) / tf.QuadPart);
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), heap ? 0 : 1); // the teardown of 5 M files is not the test
    return 0;
}

class CTestMap : public CDiskMap
{
public:
    CTestMap(HWND w, CLogger* l) : CDiskMap(w, l) {}
    BOOL Ready() { return _mapReady; }
    BOOL HasMap() { return _map != NULL; }
    int Files()
    {
        int f, d;
        INT64 s;
        GetStats(f, d, s);
        return f;
    }
};

// the entries of ended threads are freed at the next start of a thread: not a leak
struct CDrain : public CMyThreadQueue
{
    BOOL Drained()
    {
        CS.Enter();
        ClearFinishedThreads();
        BOOL empty = Head == NULL;
        CS.Leave();
        return empty;
    }
};

static void DrainQueue()
{
    for (int i = 0; i < 1000 && !static_cast<CDrain&>(ThreadQueue).Drained(); i++)
        Sleep(5);
}

static CTestMap* g_map;
static BOOL g_done;

static LRESULT CALLBACK Wp(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_APP_DIRPOPULATED)
    {
        g_mode = 0;
        g_map->OnDirPopulated(w, l);
        g_done = TRUE;
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

static void Scan(const char* dir)
{
    g_done = FALSE;
    g_map->PopulateAsync(dir, strlen(dir), 512);
    MSG m;
    while (!g_done && GetMessageA(&m, NULL, 0, 0) > 0)
        DispatchMessageA(&m);
}

// exit code: 0 = the result is complete, 10 = refused cleanly (no map), others = a defect
static int One(const char* what, int n, const char* dir)
{
    _CrtSetReportMode(_CRT_WARN, 0);
    _CrtSetReportMode(_CRT_ERROR, 0);
    _CrtSetReportMode(_CRT_ASSERT, 0);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = Wp;
    wc.lpszClassName = "tc514";
    RegisterClassA(&wc);
    HWND w = CreateWindowA("tc514", "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    CTreeMapRendererMaxRatio r(dsLonger, 2.5);
    _set_new_mode(1);
    _set_new_handler(CoreHandler);
#if __has_include("Utils.CNoMemoryScope.h")
    CNoMemoryScope::Install();
#endif
    _CrtSetAllocHook(AllocHook);
    g_failAt = n;

    _CrtMemState before, after, diff;
    for (int round = 0; round < 2; round++) // the first round warms up the C runtime
    {
        DrainQueue(); // the entries of ended threads are not a leak
        _CrtMemCheckpoint(&before);
        {
            CLogger* logger = new CLogger();
            logger->AttachWindow(NULL, 0);
            g_map = new CTestMap(w, logger);
            g_count = 0;
            g_mode = round == 1 && strcmp(what, "scan") == 0 ? 1 : 0;
            Scan(dir);
            g_mode = 0;
            LONG scanCount = g_count;
            if (strcmp(what, "cancel") == 0) // Esc at once, the thread may not even run yet: no leak
                for (int i = 0; i < 200; i++)
                {
                    g_map->PopulateAsync(dir, strlen(dir), 512);
                    g_map->Abort();
                    MSG m;
                    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE))
                        DispatchMessageA(&m);
                }
            g_count = 0;
            g_mode = round == 1 && strcmp(what, "map") == 0 ? 2 : 0;
            g_map->PrepareView(800, 600, &r);
            g_mode = 0;
            LONG count = strcmp(what, "scan") == 0 ? scanCount : g_count;
            if (round == 1)
            {
                BOOL ready = g_map->Ready();
                int files = g_map->Files();
                if (!_CrtCheckMemory())
                    return 21; // the heap is corrupted
                if (n > 0 && count >= n && ready && strcmp(what, "map") == 0)
                    return 22; // a failed allocation gave a map all the same
                if (strcmp(what, "cancel") == 0)
                    ready = TRUE, files = 12; // the recovery and the leaks are the test
                if (n > 0 && ready != g_map->HasMap())
                    return 23; // a map is kept that is not shown
                if (g_box != 0)
                    return 28; // the program's box opens inside the scan or the layout
                // again, without a failure: the window must recover
                Scan(dir);
                g_map->PrepareView(800, 600, &r);
                if (!g_map->Ready() || g_map->Files() != 12)
                    return 24;
                delete g_map;
                delete logger;
                DrainQueue();
                _CrtMemCheckpoint(&after);
                if (_CrtMemDifference(&diff, &before, &after) && diff.lCounts[_NORMAL_BLOCK] != 0)
                {
                    printf("  leak: %d blocks, %d bytes\n", (int)diff.lCounts[_NORMAL_BLOCK], (int)diff.lSizes[_NORMAL_BLOCK]);
                    fflush(stdout);
                    _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
                    _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDOUT);
                    _CrtMemDumpAllObjectsSince(&before);
                    return 25;
                }
                if (!_CrtCheckMemory())
                    return 26;
                if (n == 0 || count < n)
                {
                    printf("  %s: %d allocations, %d files\n", what, (int)count, files);
                    return files == 12 && ready ? 0 : 27;
                }
                return ready ? 11 : 10;
            }
            delete g_map;
            delete logger;
        }
    }
    return 99;
}

// folders nested as deep as the scan goes: how much of its stack it takes and whether the stack
// had to grow (it must not - growing needs memory); then the last allocation fails at the bottom
static int Deep(const char* dir)
{
    _CrtSetReportMode(_CRT_WARN, 0);
    std::string p = std::string("\\\\?\\") + dir;
    CreateDirectoryA(p.c_str(), NULL);
    int levels = 0;
    while (p.size() - 4 < 776 && (CreateDirectoryW((std::wstring(p.begin(), p.end()) + L"\\d").c_str(), NULL) || GetLastError() == ERROR_ALREADY_EXISTS))
    {
        p += "\\d";
        levels++;
        std::wstring f = std::wstring(p.begin(), p.end()) + L"\\f";
        HANDLE h = CreateFileW(f.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        DWORD wr;
        WriteFile(h, "x", 1, &wr, NULL);
        CloseHandle(h);
    }
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = Wp;
    wc.lpszClassName = "tc514";
    RegisterClassA(&wc);
    HWND w = CreateWindowA("tc514", "", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    CTreeMapRendererMaxRatio r(dsLonger, 2.5);
    _CrtSetAllocHook(AllocHook);
    CLogger* logger = new CLogger();
    logger->AttachWindow(NULL, 0);
    g_map = new CTestMap(w, logger);
    int bad = 0, last = 0;
    for (int round = 0; round < 2; round++)
    {
        g_failAt = round == 0 ? 0 : last;
        g_count = 0;
        g_stackUsed = g_stackGrown = g_stackLimit0 = 0;
        g_mode = 1;
        Scan(dir);
        g_mode = 0;
        last = g_count;
        int files = g_map->Files();
        g_map->PrepareView(800, 600, &r);
        printf("deep: %d levels, %d files, map %s, stack used %d KB, grown by %d KB\n", levels, files, g_map->Ready() ? "shown" : "refused",
               (int)(g_stackUsed >> 10), (int)(g_stackGrown >> 10));
        bad += g_stackGrown != 0 || g_map->Ready() != (round == 0) || (round == 0 && files < levels - 2);
    }
    return bad;
}

static void Put(const std::string& p, int size)
{
    HANDLE h = CreateFileA(p.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    std::vector<char> b(size, 'x');
    DWORD wr;
    if (size)
        WriteFile(h, b.data(), size, &wr, NULL);
    CloseHandle(h);
}

static int All(const char* self, const char* dir)
{
    std::string d(dir);
    CreateDirectoryA(d.c_str(), NULL);
    CreateDirectoryA((d + "\\sub").c_str(), NULL);
    CreateDirectoryA((d + "\\sub\\deep").c_str(), NULL);
    CreateDirectoryA((d + "\\empty").c_str(), NULL);
    for (int i = 0; i < 12; i++)
        Put(d + (i < 4 ? "\\a" : i < 8 ? "\\sub\\b" : "\\sub\\deep\\c") + std::to_string(i) + ".txt", 100 * (i + 1));
    system(("mklink /J \"" + d + "\\link\" \"" + d + "\\sub\" >nul 2>nul").c_str()); // a logged warning
    int bad = 0;
    const char* kinds[] = {"scan", "map"};
    for (const char* k : kinds)
    {
        int clean = 0, shown = 0, crashed = 0, other = 0, n;
        std::string ctl = std::string("\"\"") + self + "\" " + k + " 0 \"" + d + "\"\"";
        if (int c = system(ctl.c_str()))
        {
            printf("%s: the control without a failure ended with %d - nothing measured\n", k, c);
            return 97;
        }
        for (n = 1; n < 2000; n++)
        {
            std::string cmd = std::string("\"") + self + "\" " + k + " " + std::to_string(n) + " \"" + d + "\"";
            STARTUPINFOA si = {sizeof(si)};
            PROCESS_INFORMATION pi;
            if (!CreateProcessA(NULL, &cmd[0], NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
                return 98;
            DWORD code = 97;
            if (WaitForSingleObject(pi.hProcess, 20000) != WAIT_OBJECT_0)
                TerminateProcess(pi.hProcess, 97);
            WaitForSingleObject(pi.hProcess, 5000);
            GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            if (code == 0)
                break; // n is past the last allocation
            if (code == 10)
                clean++;
            else if (code == 11)
                shown++;
            else
            {
                if (code >= 0x80000000)
                    crashed++;
                else
                    other++;
                printf("  %s: allocation %d failed -> exit %lu (0x%lX)\n", k, n, code, code);
            }
        }
        printf("%s: %d allocations failed one by one: %d clean refusals, %d shown without, %d crashes, %d other defects\n",
               k, n - 1, clean, shown, crashed, other);
        fflush(stdout);
        bad += crashed + other;
    }
    return bad ? 1 : 0;
}

int main(int argc, char** argv)
{
    g_main = GetCurrentThreadId();
#if __has_include("Utils.CNoMemoryScope.h")
    if (argc == 2 && !strcmp(argv[1], "box")) // outside of a scope the program's handler is asked as before
    {
        _set_new_mode(1);
        _set_new_handler(CoreHandler);
        CNoMemoryScope::Install();
        LONG n[4];
        malloc((size_t)1 << 62);
        n[0] = g_box;
        {
            CNoMemoryScope s;
            malloc((size_t)1 << 62);
        }
        n[1] = g_box;
        malloc((size_t)1 << 62);
        n[2] = g_box;
        CNoMemoryScope::Remove();
        malloc((size_t)1 << 62);
        n[3] = g_box;
        BOOL ok = n[0] == 1 && n[1] == 1 && n[2] == 2 && n[3] == 3 && _query_new_handler() == CoreHandler;
        printf("box: %d %d %d %d - %s\n", n[0], n[1], n[2], n[3], ok ? "as expected" : "WRONG");
        return ok ? 0 : 1;
    }
#endif
    if (argc == 3 && !strcmp(argv[1], "fill"))
        return Fill(atoi(argv[2]));
    if (argc == 3 && !strcmp(argv[1], "all"))
        return All(argv[0], argv[2]);
    if (argc == 3 && !strcmp(argv[1], "deep"))
        return Deep(argv[2]);
    if (argc == 4)
        return One(argv[1], atoi(argv[2]), argv[3]);
    printf("usage: fill <files> | all <dir> | scan <n> <dir> | map <n> <dir>\n");
    return 2;
}
