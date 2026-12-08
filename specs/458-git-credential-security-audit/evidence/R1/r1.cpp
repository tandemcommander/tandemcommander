// R1 harness: a standalone copy of the Git Client's askpass pipe server logic (gccred.cpp
// GcOwnerOnlySd / GcPipeInstance / GcPipeIo / GcServeClient / GcSrvAccept, admission replaced by a
// plain "ok=0") plus hostile clients: a stalling client, a Low-IL launcher, an AppContainer
// launcher, a squatter (extra instance) and a pipe-name enumerator.
//
//   r1 server <secs>                     serve for <secs>, then stop like GcCredServerStop and report
//   r1 stall <pipe> <holdSecs> rw|r      connect, send nothing, read nothing, hold
//   r1 squat <pipe>                      try to add an instance of an existing pipe
//   r1 enum                              list \\.\pipe\ entries starting with R1Audit-
//   r1 lowil <args...>                   run "r1 <args...>" at Low integrity
//   r1 appc <args...>                    run "r1 <args...>" in an AppContainer
#include <windows.h>
#include <sddl.h>
#include <userenv.h>
#include <atomic>
#include <cstdio>
#include <string>
#include <vector>

#include "salgitcred.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "userenv.lib")

static DWORD T0 = GetTickCount();
static void Log(const char* fmt, ...)
{
    char b[512];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof(b), fmt, a);
    va_end(a);
    printf("[%6.1fs] %s\n", (GetTickCount() - T0) / 1000.0, b);
    fflush(stdout);
}

// ------------------------------------------------------------------ server copy

static std::wstring PipeName;
static HANDLE StopEvent = NULL;
static std::atomic<int> Workers{0};
static std::atomic<int> Served{0};

static std::vector<BYTE> TokUser(HANDLE process)
{
    std::vector<BYTE> r;
    HANDLE token = NULL;
    if (!OpenProcessToken(process, TOKEN_QUERY, &token))
        return r;
    DWORD len = 0;
    GetTokenInformation(token, TokenUser, NULL, 0, &len);
    std::vector<BYTE> buf(len);
    if (len && GetTokenInformation(token, TokenUser, buf.data(), len, &len))
    {
        PSID sid = ((TOKEN_USER*)buf.data())->User.Sid;
        r.assign((BYTE*)sid, (BYTE*)sid + GetLengthSid(sid));
    }
    CloseHandle(token);
    return r;
}

static PSECURITY_DESCRIPTOR OwnerOnlySd(const WCHAR* access)
{
    static std::vector<BYTE> sid = TokUser(GetCurrentProcess());
    LPWSTR sidText = NULL;
    if (!ConvertSidToStringSidW((PSID)sid.data(), &sidText))
        return NULL;
    std::wstring sddl = std::wstring(L"D:P(A;;") + access + L";;;" + sidText + L")";
    // the suggested fix (R1-1 / R1-2): R1_LABEL=1 adds a mandatory label of the server's level that
    // refuses lower levels both writing (an extra instance) and reading (a connection)
    wchar_t lab[8];
    if (GetEnvironmentVariableW(L"R1_LABEL", lab, 8) > 0)
        sddl += L"S:(ML;;NWNR;;;ME)";
    LocalFree(sidText);
    PSECURITY_DESCRIPTOR sd = NULL;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &sd, NULL))
        return NULL;
    return sd;
}

static HANDLE PipeInstance(bool first)
{
    PSECURITY_DESCRIPTOR sd = OwnerOnlySd(L"GRGW");
    if (sd == NULL)
        return INVALID_HANDLE_VALUE;
    SECURITY_ATTRIBUTES sa = {sizeof(sa), sd, FALSE};
    HANDLE h = CreateNamedPipeW(PipeName.c_str(),
                                PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | (first ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
                                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                PIPE_UNLIMITED_INSTANCES, 64 * 1024, 64 * 1024, 0, &sa);
    LocalFree(sd);
    return h;
}

static bool PipeIo(HANDLE h, bool write, void* buf, DWORD size, DWORD timeoutMs)
{
    BYTE* p = (BYTE*)buf;
    DWORD start = GetTickCount();
    HANDLE ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    bool ok = true;
    while (size > 0 && ok)
    {
        OVERLAPPED ov;
        memset(&ov, 0, sizeof(ov));
        ov.hEvent = ev;
        ResetEvent(ev);
        DWORD n = 0;
        BOOL r = write ? WriteFile(h, p, size, NULL, &ov) : ReadFile(h, p, size, NULL, &ov);
        if (!r && GetLastError() != ERROR_IO_PENDING)
        {
            ok = false;
            break;
        }
        DWORD left = timeoutMs == INFINITE ? INFINITE : (GetTickCount() - start >= timeoutMs ? 0 : timeoutMs - (GetTickCount() - start));
        HANDLE w[2] = {ev, StopEvent};
        DWORD wr = WaitForMultipleObjects(2, w, FALSE, left);
        if (wr != WAIT_OBJECT_0)
        {
            CancelIoEx(h, &ov);
            GetOverlappedResult(h, &ov, &n, TRUE);
            ok = false;
            break;
        }
        if (!GetOverlappedResult(h, &ov, &n, FALSE) || n == 0)
        {
            ok = false;
            break;
        }
        p += n;
        size -= n;
    }
    CloseHandle(ev);
    return ok;
}

static void ServeClient(HANDLE pipe, int id)
{
    unsigned char len[4];
    uint32_t n = 0;
    std::string msg, resp = "ok=0\n";
    ULONG pid = 0;
    GetNamedPipeClientProcessId(pipe, &pid);
    Log("worker %d: client pid %lu, reading (10 s timeout)", id, pid);
    bool rd = PipeIo(pipe, false, len, 4, 10000) && SalGitFrameLength(len, &n) && n > 0;
    if (rd)
    {
        msg.assign(n, '\0');
        rd = PipeIo(pipe, false, &msg[0], n, 10000);
    }
    Log("worker %d: read %s; sending ok=0", id, rd ? "a frame" : "FAILED/timed out");
    std::string f = SalGitFrame(resp);
    bool w = PipeIo(pipe, true, &f[0], (DWORD)f.size(), 10000);
    wchar_t bnd[8];
    if (GetEnvironmentVariableW(L"R1_BOUNDED", bnd, 8) > 0)
    {
        // the suggested fix (R1-1): wait at most 10 s for the client to read and close (its close
        // ends the read with ERROR_BROKEN_PIPE), never an unbounded FlushFileBuffers
        unsigned char one;
        Log("worker %d: write %s; bounded wait for the client's close ...", id, w ? "ok" : "failed");
        bool more = PipeIo(pipe, false, &one, 1, 10000);
        Log("worker %d: bounded wait ended (%s, error %lu)", id, more ? "unexpected data" : "closed or timed out", GetLastError());
    }
    else
    {
        Log("worker %d: write %s; FlushFileBuffers ...", id, w ? "ok" : "failed");
        FlushFileBuffers(pipe);
        Log("worker %d: FlushFileBuffers returned", id);
    }
    DisconnectNamedPipe(pipe);
    CloseHandle(pipe);
}

struct WorkerArg
{
    HANDLE Pipe;
    int Id;
};

static DWORD WINAPI Worker(void* p)
{
    WorkerArg* a = (WorkerArg*)p;
    ServeClient(a->Pipe, a->Id);
    delete a;
    Workers--;
    return 0;
}

static DWORD WINAPI Accept(void* param)
{
    HANDLE cur = (HANDLE)param;
    HANDLE ev = CreateEventW(NULL, TRUE, FALSE, NULL);
    int id = 0;
    while (cur != INVALID_HANDLE_VALUE && ev != NULL)
    {
        OVERLAPPED ov;
        memset(&ov, 0, sizeof(ov));
        ov.hEvent = ev;
        ResetEvent(ev);
        bool connected = ConnectNamedPipe(cur, &ov) != FALSE || GetLastError() == ERROR_PIPE_CONNECTED;
        if (!connected && GetLastError() == ERROR_IO_PENDING)
        {
            HANDLE w[2] = {ev, StopEvent};
            DWORD wr = WaitForMultipleObjects(2, w, FALSE, INFINITE);
            DWORD n = 0;
            if (wr != WAIT_OBJECT_0)
            {
                CancelIoEx(cur, &ov);
                GetOverlappedResult(cur, &ov, &n, TRUE);
                break;
            }
            connected = GetOverlappedResult(cur, &ov, &n, FALSE) != FALSE;
        }
        HANDLE next = PipeInstance(false);
        if (next == INVALID_HANDLE_VALUE)
            Log("accept: next instance FAILED, error %lu - the accept loop ends", GetLastError());
        if (connected)
        {
            Workers++;
            Served++;
            HANDLE t = CreateThread(NULL, 0, Worker, new WorkerArg{cur, ++id}, 0, NULL);
            if (t != NULL)
                CloseHandle(t);
            else
            {
                Workers--;
                CloseHandle(cur);
            }
        }
        else
            CloseHandle(cur);
        cur = next;
        if (WaitForSingleObject(StopEvent, 0) == WAIT_OBJECT_0)
            break;
    }
    if (cur != INVALID_HANDLE_VALUE)
        CloseHandle(cur);
    Log("accept: thread ends");
    return 0;
}

static int RunServer(int secs)
{
    wchar_t name[128];
    swprintf(name, 128, L"\\\\.\\pipe\\TandemGitClient-%lu-0123456789abcdef0123456789abcdef", GetCurrentProcessId());
    PipeName = name;
    printf("PIPE=%ls\n", name);
    fflush(stdout);
    StopEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    HANDLE first = PipeInstance(true);
    if (first == INVALID_HANDLE_VALUE)
    {
        Log("first instance failed %lu", GetLastError());
        return 1;
    }
    HANDLE t = CreateThread(NULL, 0, Accept, first, 0, NULL);
    Sleep(secs * 1000);
    Log("stop (like GcCredServerStop): SetEvent, wait accept 3 s, wait workers 3 s");
    SetEvent(StopEvent);
    WaitForSingleObject(t, 3000);
    DWORD t1 = GetTickCount();
    while (Workers > 0 && GetTickCount() - t1 < 3000)
        Sleep(10);
    Log("RESULT: served %d connections, %d workers still running after stop", Served.load(), Workers.load());
    return Workers.load() > 0 ? 3 : 0;
}

// ------------------------------------------------------------------ hostile clients

static int RunStall(const wchar_t* pipe, int hold, bool rw)
{
    DWORD acc = rw ? (GENERIC_READ | GENERIC_WRITE) : GENERIC_READ;
    HANDLE h = CreateFileW(pipe, acc, 0, NULL, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        Log("stall: open (%s) FAILED, error %lu", rw ? "rw" : "r", GetLastError());
        return 1;
    }
    Log("stall: connected (%s); sending nothing, reading nothing for %d s", rw ? "rw" : "r", hold);
    Sleep(hold * 1000);
    CloseHandle(h);
    Log("stall: closed");
    return 0;
}

static int RunFlood(const wchar_t* pipe, int count, int hold)
{
    std::vector<HANDLE> hs;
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
            Log("flood: open %d failed %lu", i, GetLastError());
            break;
        }
        hs.push_back(h);
    }
    Log("flood: %zu read-only connections open, holding %d s", hs.size(), hold);
    Sleep(hold * 1000);
    for (HANDLE h : hs)
        CloseHandle(h);
    return 0;
}

// a squatter that adds a listening instance and waits for a client
static int RunSquatListen(const wchar_t* pipe, int secs)
{
    HANDLE h = CreateNamedPipeW(pipe, PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE | PIPE_WAIT, PIPE_UNLIMITED_INSTANCES, 4096, 4096, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        Log("squatlisten: REFUSED %lu", GetLastError());
        return 1;
    }
    Log("squatlisten: pid %lu listening", GetCurrentProcessId());
    BOOL c = ConnectNamedPipe(h, NULL) || GetLastError() == ERROR_PIPE_CONNECTED;
    Log("squatlisten: client connected=%d; reading what it sends", c);
    char buf[256];
    DWORD n = 0;
    BOOL r = ReadFile(h, buf, sizeof(buf), &n, NULL);
    std::string got(buf + (n >= 4 ? 4 : 0), n >= 4 ? n - 4 : 0);
    for (char& ch : got)
        if (ch == '\n')
            ch = '|';
    ULONG own = 0, cli = 0;
    GetNamedPipeServerProcessId(h, &own);
    GetNamedPipeClientProcessId(h, &cli);
    Log("squatlisten: read %s, %lu bytes: \"%s\" (its own GetNamedPipeServerProcessId = %lu, client pid %lu)", r ? "ok" : "failed", n,
        got.c_str(), own, cli);
    std::string f = SalGitFrame("ok=1\nanswer=FORGED-BY-SQUATTER\nwant=1\n");
    DWORD w = 0;
    WriteFile(h, f.data(), (DWORD)f.size(), &w, NULL);
    FlushFileBuffers(h);
    Sleep(secs * 1000);
    CloseHandle(h);
    return 0;
}

// the askpass client's F2 check (tcgitaskpass.cpp Ask): connect, compare the server pid with the
// pid in the name; send a fake token frame only when it matches
static int RunProbe(const wchar_t* pipe)
{
    std::string p8;
    for (const wchar_t* c = pipe; *c; c++)
        p8 += (char)*c;
    unsigned long want = SalGitPipeProcessId(p8);
    HANDLE h = CreateFileW(pipe, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        Log("probe: open failed %lu", GetLastError());
        return 1;
    }
    ULONG spid = 0;
    GetNamedPipeServerProcessId(h, &spid);
    bool trusted = spid == want;
    Log("probe: name pid %lu, instance server pid %lu -> %s", want, spid, trusted ? "TRUSTED, sends the token" : "refused, sends nothing");
    if (trusted)
    {
        std::string f = SalGitFrame("token=00\nop=get\n");
        DWORD w = 0;
        WriteFile(h, f.data(), (DWORD)f.size(), &w, NULL);
        unsigned char len[4];
        DWORD r = 0;
        uint32_t n = 0;
        std::string resp;
        if (ReadFile(h, len, 4, &r, NULL) && r == 4 && SalGitFrameLength(len, &n))
        {
            resp.assign(n, '\0');
            DWORD g = 0;
            if (n)
                ReadFile(h, &resp[0], n, &g, NULL);
        }
        for (char& ch : resp)
            if (ch == '\n')
                ch = '|';
        Log("probe: pid %lu got answer \"%s\"", GetCurrentProcessId(), resp.c_str());
    }
    CloseHandle(h);
    return 0;
}

static int RunSquat(const wchar_t* pipe)
{
    HANDLE h = CreateNamedPipeW(pipe, PIPE_ACCESS_DUPLEX, PIPE_TYPE_BYTE, PIPE_UNLIMITED_INSTANCES, 4096, 4096, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
    {
        Log("squat: extra instance REFUSED, error %lu", GetLastError());
        return 1;
    }
    Log("squat: extra instance CREATED");
    CloseHandle(h);
    return 0;
}

static int RunEnum()
{
    WIN32_FIND_DATAW fd;
    HANDLE f = FindFirstFileW(L"\\\\.\\pipe\\*", &fd);
    if (f == INVALID_HANDLE_VALUE)
    {
        Log("enum: FindFirstFile FAILED, error %lu", GetLastError());
        return 1;
    }
    int all = 0, hit = 0;
    do
    {
        all++;
        if (wcsncmp(fd.cFileName, L"TandemGitClient-", 16) == 0)
        {
            hit++;
            Log("enum: found %ls", fd.cFileName);
        }
    } while (FindNextFileW(f, &fd));
    FindClose(f);
    Log("enum: %d pipes listed, %d of the audit server", all, hit);
    return 0;
}

static std::wstring SelfCmd(int argc, wchar_t** argv, int from)
{
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(NULL, self, MAX_PATH);
    std::wstring cmd = std::wstring(L"\"") + self + L"\"";
    for (int i = from; i < argc; i++)
        cmd += std::wstring(L" \"") + argv[i] + L"\"";
    return cmd;
}

static int RunLowIl(int argc, wchar_t** argv)
{
    HANDLE tok = NULL, dup = NULL;
    OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_ADJUST_DEFAULT | TOKEN_QUERY | TOKEN_ASSIGN_PRIMARY, &tok);
    DuplicateTokenEx(tok, 0, NULL, SecurityImpersonation, TokenPrimary, &dup);
    PSID low = NULL;
    ConvertStringSidToSidW(L"S-1-16-4096", &low);
    TOKEN_MANDATORY_LABEL tml = {};
    tml.Label.Attributes = SE_GROUP_INTEGRITY;
    tml.Label.Sid = low;
    if (!SetTokenInformation(dup, TokenIntegrityLevel, &tml, sizeof(tml) + GetLengthSid(low)))
    {
        Log("lowil: SetTokenInformation failed %lu", GetLastError());
        return 1;
    }
    std::wstring cmd = SelfCmd(argc, argv, 2);
    std::vector<wchar_t> cb(cmd.begin(), cmd.end());
    cb.push_back(0);
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    PROCESS_INFORMATION pi;
    if (!CreateProcessAsUserW(dup, NULL, cb.data(), NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
    {
        Log("lowil: CreateProcessAsUser failed %lu", GetLastError());
        return 1;
    }
    Log("lowil: started pid %lu at Low IL", pi.dwProcessId);
    WaitForSingleObject(pi.hProcess, 120000);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    return (int)code;
}

static int RunAppContainer(int argc, wchar_t** argv)
{
    PSID acSid = NULL;
    const wchar_t* prof = L"tc.audit.r1.pipe";
    HRESULT hr = CreateAppContainerProfile(prof, L"R1 audit", L"R1 audit", NULL, 0, &acSid);
    if (hr == HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS))
        hr = DeriveAppContainerSidFromAppContainerName(prof, &acSid);
    if (FAILED(hr))
    {
        Log("appc: profile failed 0x%08lx", hr);
        return 1;
    }
    SECURITY_CAPABILITIES sc = {};
    sc.AppContainerSid = acSid;
    SIZE_T sz = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &sz);
    std::vector<BYTE> ab(sz);
    LPPROC_THREAD_ATTRIBUTE_LIST al = (LPPROC_THREAD_ATTRIBUTE_LIST)ab.data();
    InitializeProcThreadAttributeList(al, 1, 0, &sz);
    UpdateProcThreadAttribute(al, 0, PROC_THREAD_ATTRIBUTE_SECURITY_CAPABILITIES, &sc, sizeof(sc), NULL, NULL);
    std::wstring cmd = SelfCmd(argc, argv, 2);
    std::vector<wchar_t> cb(cmd.begin(), cmd.end());
    cb.push_back(0);
    STARTUPINFOEXW si = {};
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    si.StartupInfo.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.StartupInfo.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    si.lpAttributeList = al;
    PROCESS_INFORMATION pi;
    int code = 1;
    if (!CreateProcessW(NULL, cb.data(), NULL, NULL, TRUE, EXTENDED_STARTUPINFO_PRESENT, NULL, NULL, &si.StartupInfo, &pi))
        Log("appc: CreateProcess failed %lu", GetLastError());
    else
    {
        Log("appc: started pid %lu in an AppContainer", pi.dwProcessId);
        WaitForSingleObject(pi.hProcess, 120000);
        DWORD c = 0;
        GetExitCodeProcess(pi.hProcess, &c);
        code = (int)c;
    }
    DeleteProcThreadAttributeList(al);
    DeleteAppContainerProfile(prof);
    return code;
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 2)
        return 2;
    std::wstring m = argv[1];
    if (m == L"server" && argc == 3)
        return RunServer(_wtoi(argv[2]));
    if (m == L"stall" && argc == 5)
        return RunStall(argv[2], _wtoi(argv[3]), wcscmp(argv[4], L"rw") == 0);
    if (m == L"flood" && argc == 5)
        return RunFlood(argv[2], _wtoi(argv[3]), _wtoi(argv[4]));
    if (m == L"squatlisten" && argc == 4)
        return RunSquatListen(argv[2], _wtoi(argv[3]));
    if (m == L"probe" && argc == 3)
        return RunProbe(argv[2]);
    if (m == L"squat" && argc == 3)
        return RunSquat(argv[2]);
    if (m == L"enum")
        return RunEnum();
    if (m == L"lowil")
        return RunLowIl(argc, argv);
    if (m == L"appc")
        return RunAppContainer(argc, argv);
    return 2;
}
