// 458 G2 (T030-T035, leftover L1): the askpass channel tests against the REAL server code - the
// Debug gitclient.spl's test seams GcTest458Chan (gccred.cpp) and GcTest458Purge (gcframe.cpp) drive
// the plug-in's own GcCredServerEnsure / GcPipeSd / GcSrvAccept / GcServeClient / GcHandleAskpass /
// GcSessionAllowed / GcFrameDestroyDrain; this program plays the hostile and the normal clients
// (the shape of evidence/R1/r1.cpp).
//
//   chan458 <spl> label                  the pipe's descriptor; a Low-IL and a Medium read-only open
//   chan458 <spl> flood <n> <low 0|1>    n read-only clients that send and read nothing (Low IL or
//                                        not): the server threads they hold, and after the stop
//   chan458 <spl> served                 a normal client gets its answer; no thread is left after it
//   chan458 <spl> restart                R1-3: a later instance fails once, then six times
//   chan458 <spl> allowed <git.exe> <dir> <untrusted 0|1> <threads>   the session's servers (L1, R8-8 a)
//   chan458 <spl> askwatch               R5-4: the askpass client dies during its question
//   chan458 <spl> askwatch_notice        review round 1 (V1-5): the same with a notice (a FIDO key's "touch")
//   chan458 <spl> purge                  R7-3: the Git window is destroyed with a question queued
// child modes: open <pipe> r|rw, flood-client <pipe> <n> <secs>, probe <pipe>, lowil <args...>
// build: cl /nologo /EHsc /std:c++latest chan458.cpp advapi32.lib
#include <windows.h>
#include <sddl.h>
#include <stdio.h>
#include <string>
#include <vector>

#pragma comment(lib, "advapi32.lib")
// (the plug-in imports Common Controls 6 functions by ordinal)
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

typedef int (*FChan)(const wchar_t*, const wchar_t*, char*, int);
typedef int (*FPurge)(char*, int);
static FChan Chan = nullptr;

static std::string Op(const wchar_t* op, const std::wstring& arg = std::wstring())
{
    std::vector<char> b(1 << 16);
    Chan(op, arg.c_str(), b.data(), (int)b.size());
    return b.data();
}

static std::wstring PipeOf(const std::string& start)
{
    size_t p = start.find("pipe=");
    if (p == std::string::npos)
        return std::wstring();
    size_t e = start.find(' ', p);
    std::string n = start.substr(p + 5, e == std::string::npos ? std::string::npos : e - p - 5);
    return std::wstring(n.begin(), n.end());
}

static int Workers()
{
    std::string w = Op(L"workers");
    return atoi(w.c_str() + 8);
}

// ---------------------------------------------------------------- children

static std::wstring Self()
{
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    return self;
}

// runs this program with 'args', at Low integrity when 'low'; waits when 'wait'
static HANDLE Child(const std::wstring& args, bool low, bool wait)
{
    std::wstring cmd = L"\"" + Self() + L"\" " + args;
    std::vector<wchar_t> cb(cmd.begin(), cmd.end());
    cb.push_back(0);
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi = {};
    BOOL ok;
    if (low)
    {
        HANDLE tok = NULL, dup = NULL;
        OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_ADJUST_DEFAULT | TOKEN_QUERY | TOKEN_ASSIGN_PRIMARY, &tok);
        DuplicateTokenEx(tok, 0, NULL, SecurityImpersonation, TokenPrimary, &dup);
        PSID sid = NULL;
        ConvertStringSidToSidW(L"S-1-16-4096", &sid);
        TOKEN_MANDATORY_LABEL tml = {};
        tml.Label.Attributes = SE_GROUP_INTEGRITY;
        tml.Label.Sid = sid;
        SetTokenInformation(dup, TokenIntegrityLevel, &tml, sizeof(tml) + GetLengthSid(sid));
        ok = CreateProcessAsUserW(dup, NULL, cb.data(), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
        LocalFree(sid);
        CloseHandle(dup);
        CloseHandle(tok);
    }
    else
        ok = CreateProcessW(NULL, cb.data(), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    if (!ok)
    {
        printf("  (child did not start: %lu)\n", GetLastError());
        return NULL;
    }
    CloseHandle(pi.hThread);
    if (wait)
    {
        WaitForSingleObject(pi.hProcess, 60000);
        CloseHandle(pi.hProcess);
        return NULL;
    }
    return pi.hProcess;
}

static int ChildOpen(const wchar_t* pipe, bool rw)
{
    HANDLE h = CreateFileW(pipe, rw ? GENERIC_READ | GENERIC_WRITE : GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    DWORD e = GetLastError();
    printf("  open (%s) %ls: %s, error %lu\n", rw ? "rw" : "r", pipe, h != INVALID_HANDLE_VALUE ? "OPENED" : "refused", h != INVALID_HANDLE_VALUE ? 0 : e);
    fflush(stdout);
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    return 0;
}

static int ChildFlood(const wchar_t* pipe, int count, int secs)
{
    std::vector<HANDLE> hs;
    DWORD last = 0;
    for (int i = 0; i < count; i++)
    {
        HANDLE h = INVALID_HANDLE_VALUE;
        for (int a = 0; a < 50 && h == INVALID_HANDLE_VALUE; a++)
        {
            h = CreateFileW(pipe, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
            if (h == INVALID_HANDLE_VALUE && GetLastError() == ERROR_PIPE_BUSY)
                WaitNamedPipeW(pipe, 200);
            else if (h == INVALID_HANDLE_VALUE)
                break;
        }
        if (h == INVALID_HANDLE_VALUE)
        {
            last = GetLastError();
            break;
        }
        hs.push_back(h);
    }
    printf("  flood: %zu of %d read-only connections open (last error %lu); holding %d s\n", hs.size(), count, last, secs);
    fflush(stdout);
    Sleep(secs * 1000);
    for (HANDLE h : hs)
        CloseHandle(h);
    return 0;
}

static void Frame(const std::string& payload, std::string* out)
{
    unsigned n = (unsigned)payload.size(); // (the channel's frame: a little-endian length)
    out->assign(1, (char)n);
    out->push_back((char)(n >> 8));
    out->push_back((char)(n >> 16));
    out->push_back((char)(n >> 24));
    out->append(payload);
}

static int ChildProbe(const wchar_t* pipe)
{
    HANDLE h = CreateFileW(pipe, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        printf("  probe: open FAILED, error %lu\n", GetLastError());
        return 1;
    }
    std::string f;
    Frame("token=00\nop=get\n", &f);
    DWORD w = 0;
    WriteFile(h, f.data(), (DWORD)f.size(), &w, NULL);
    unsigned char len[4];
    DWORD r = 0;
    std::string resp;
    if (ReadFile(h, len, 4, &r, NULL) && r == 4)
    {
        unsigned n = ((unsigned)len[3] << 24) | ((unsigned)len[2] << 16) | ((unsigned)len[1] << 8) | len[0];
        resp.assign(n, '\0');
        DWORD g = 0;
        if (n > 0 && n < 4096)
            ReadFile(h, &resp[0], n, &g, NULL);
    }
    for (char& c : resp)
        if (c == '\n')
            c = '|';
    printf("  probe: SERVED, answer \"%s\"\n", resp.c_str());
    fflush(stdout);
    CloseHandle(h);
    return 0;
}

// ---------------------------------------------------------------- tests

static int TestLabel()
{
    std::string s = Op(L"start");
    std::wstring pipe = PipeOf(s);
    printf("%s\n%s\n", s.c_str(), Op(L"sddl").c_str());
    printf("Low IL client:\n");
    fflush(stdout);
    Child(L"open \"" + pipe + L"\" r", true, true);
    printf("Medium IL client:\n");
    fflush(stdout);
    Child(L"open \"" + pipe + L"\" r", false, true);
    Sleep(300);
    printf("%s\n", Op(L"stop").c_str());
    return 0;
}

static int TestFlood(int n, bool low)
{
    std::string s = Op(L"start");
    std::wstring pipe = PipeOf(s);
    printf("%s\n", s.c_str());
    fflush(stdout);
    HANDLE c = Child(L"flood-client \"" + pipe + L"\" " + std::to_wstring(n) + L" 40", low, false);
    // the threads the clients hold, once their number stops growing
    int prev = -1, w = 0;
    DWORD stable = GetTickCount(), t0 = GetTickCount();
    while (GetTickCount() - t0 < 20000)
    {
        w = Workers();
        if (w != prev)
            prev = w, stable = GetTickCount();
        else if (GetTickCount() - stable > 1500)
            break;
        Sleep(100);
    }
    printf("RESULT flood (%s IL, %d clients): server threads held=%d\n", low ? "Low" : "Medium", n, w);
    std::string st = Op(L"stop");
    printf("RESULT flood after the stop: %s\n", st.c_str());
    if (c != NULL)
    {
        TerminateProcess(c, 0);
        CloseHandle(c);
    }
    return 0;
}

static int TestServed()
{
    std::string s = Op(L"start");
    std::wstring pipe = PipeOf(s);
    printf("%s\n", s.c_str());
    fflush(stdout);
    Child(L"probe \"" + pipe + L"\"", false, true);
    Sleep(500);
    printf("RESULT served: %s (0 = the worker ended with the client)\n", Op(L"workers").c_str());
    printf("%s\n", Op(L"stop").c_str());
    return 0;
}

static int TestRestart()
{
    std::string s = Op(L"start");
    std::wstring pipe = PipeOf(s);
    printf("%s\n", s.c_str());
    printf("-- one later instance fails (%s)\n", Op(L"failnext", L"1").c_str());
    fflush(stdout);
    Child(L"probe \"" + pipe + L"\"", false, true);
    Sleep(1500);
    printf("next client on the same name:\n");
    fflush(stdout);
    Child(L"probe \"" + pipe + L"\"", false, true);
    s = Op(L"start");
    printf("RESULT restart-1: GcCredServerEnsure: %s (same name: %d)\n", s.c_str(), (int)(PipeOf(s) == pipe));
    printf("-- six later instances fail (%s)\n", Op(L"failnext", L"6").c_str());
    fflush(stdout);
    pipe = PipeOf(s);
    Child(L"probe \"" + pipe + L"\"", false, true);
    Sleep(2000);
    printf("next client on the same name:\n");
    fflush(stdout);
    Child(L"probe \"" + pipe + L"\"", false, true);
    s = Op(L"start");
    std::wstring pipe2 = PipeOf(s);
    printf("RESULT restart-6: GcCredServerEnsure: %s (new name: %d)\n", s.c_str(), (int)(pipe2 != pipe));
    printf("a client of a run started now:\n");
    fflush(stdout);
    Child(L"probe \"" + pipe2 + L"\"", false, true);
    printf("%s\n", Op(L"stop").c_str());
    return 0;
}

int wmain(int argc, wchar_t** argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc >= 4 && wcscmp(argv[1], L"open") == 0)
        return ChildOpen(argv[2], wcscmp(argv[3], L"rw") == 0);
    if (argc >= 5 && wcscmp(argv[1], L"flood-client") == 0)
        return ChildFlood(argv[2], _wtoi(argv[3]), _wtoi(argv[4]));
    if (argc >= 3 && wcscmp(argv[1], L"probe") == 0)
        return ChildProbe(argv[2]);
    if (argc < 3)
    {
        fprintf(stderr, "usage: chan458 <gitclient.spl> label|flood <n> <low>|served|restart|allowed ...|askwatch|purge\n");
        return 2;
    }
    HMODULE m = LoadLibraryW(argv[1]);
    Chan = m != NULL ? (FChan)GetProcAddress(m, "GcTest458Chan") : nullptr;
    FPurge purge = m != NULL ? (FPurge)GetProcAddress(m, "GcTest458Purge") : nullptr;
    if (Chan == nullptr || purge == nullptr)
    {
        fprintf(stderr, "no seam in %ls (error %lu) - a Debug build is needed\n", argv[1], GetLastError());
        return 2;
    }
    std::wstring t = argv[2];
    int r = 2;
    if (t == L"label")
        r = TestLabel();
    else if (t == L"flood" && argc >= 5)
        r = TestFlood(_wtoi(argv[3]), _wtoi(argv[4]) != 0);
    else if (t == L"served")
        r = TestServed();
    else if (t == L"restart")
        r = TestRestart();
    else if (t == L"allowed" && argc >= 7)
    {
        printf("%s\n", Op(L"git", argv[3]).c_str());
        printf("RESULT %s\n", Op(L"allowed", std::wstring(argv[4]) + L"|" + argv[5] + L"|" + argv[6]).c_str());
        r = 0;
    }
    else if (t == L"askwatch")
    {
        printf("RESULT %s\n", Op(L"askwatch", L"alice@127.0.0.1's password: ").c_str());
        r = 0;
    }
    else if (t == L"askwatch_notice") // (review round 1, V1-5: a notice ssh withdraws itself - gapOther)
    {
        printf("RESULT notice %s\n", Op(L"askwatch", L"Confirm user presence for key ED25519-SK SHA256:r1notice").c_str());
        r = 0;
    }
    else if (t == L"purge")
    {
        std::vector<char> b(4096);
        purge(b.data(), (int)b.size());
        printf("RESULT %s\n", b.data());
        r = 0;
    }
    fflush(stdout);
    TerminateProcess(GetCurrentProcess(), (UINT)r); // (threads the server left behind are not waited for)
    return r;
}
