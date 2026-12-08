// 458 review round 8 (N2): what tcgitaskpass.exe does with each reply of its channel for an SSH password
// question. The harness stands in for ssh: a copy of itself named ssh.exe, in a job, serves a pipe of the
// channel's name shape (\\.\pipe\TandemGitClient-<its pid>-<32 hex>, so the askpass's F2 check passes) that
// writes one fixed reply, and starts the askpass with "alice@127.0.0.1's password: " as ssh would. An askpass
// that ends the asking ssh terminates the copy with code 1; otherwise the copy exits 42 after the askpass.
//
// usage: fakessh.exe <tcgitaskpass.exe> <mode>...  modes: refuse (ok=0), bad (ok=2), empty (a frame of 0
//        bytes), junk (no ok line), refusemore (ok=0 and one more line), answer (ok=1 with an answer),
//        nosrv (no server at the name)
// build: cl /nologo /EHsc /std:c++latest fakessh.cpp
#include <windows.h>
#include <cstdio>
#include <string>

static std::string Reply(const std::wstring& mode)
{
    if (mode == L"refuse")
        return "ok=0\n";
    if (mode == L"bad")
        return "ok=2\n";
    if (mode == L"junk")
        return "garbage\n";
    if (mode == L"refusemore")
        return "ok=0\nx=1\n";
    if (mode == L"answer")
        return "ok=1\nanswer=s3cret\n";
    return ""; // empty
}

static bool ReadAll(HANDLE h, void* p, DWORD n)
{
    BYTE* b = (BYTE*)p;
    while (n > 0)
    {
        DWORD got = 0;
        if (!ReadFile(h, b, n, &got, nullptr) || got == 0)
            return false;
        b += got, n -= got;
    }
    return true;
}

struct CServe
{
    HANDLE Pipe;
    std::string Reply;
};

static DWORD WINAPI Serve(void* p)
{
    CServe* s = (CServe*)p;
    if (!ConnectNamedPipe(s->Pipe, nullptr) && GetLastError() != ERROR_PIPE_CONNECTED)
        return 0;
    unsigned char len[4];
    if (ReadAll(s->Pipe, len, 4))
    {
        DWORD n = len[0] | (len[1] << 8) | (len[2] << 16) | (len[3] << 24);
        std::string req(n, '\0');
        if (n == 0 || ReadAll(s->Pipe, &req[0], n))
        {
            DWORD m = (DWORD)s->Reply.size(), w = 0;
            unsigned char out[4] = {(unsigned char)(m & 0xff), (unsigned char)((m >> 8) & 0xff), (unsigned char)((m >> 16) & 0xff),
                                    (unsigned char)((m >> 24) & 0xff)};
            WriteFile(s->Pipe, out, 4, &w, nullptr);
            if (m > 0)
                WriteFile(s->Pipe, s->Reply.data(), m, &w, nullptr);
            char one;
            DWORD got = 0;
            ReadFile(s->Pipe, &one, 1, &got, nullptr); // (until the client closes)
        }
    }
    DisconnectNamedPipe(s->Pipe);
    return 0;
}

static int Child(const std::wstring& askpass, const std::wstring& mode)
{
    wchar_t pipe[128];
    swprintf_s(pipe, L"\\\\.\\pipe\\TandemGitClient-%lu-0123456789abcdef0123456789abcdef", GetCurrentProcessId());
    CServe s = {INVALID_HANDLE_VALUE, Reply(mode)};
    if (mode != L"nosrv")
    {
        s.Pipe = CreateNamedPipeW(pipe, PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
                                  1, 4096, 4096, 0, nullptr);
        if (s.Pipe == INVALID_HANDLE_VALUE)
            return 3;
        HANDLE t = CreateThread(nullptr, 0, Serve, &s, 0, nullptr);
        if (t != nullptr)
            CloseHandle(t);
    }
    std::wstring env = std::wstring(pipe) + L"|" + std::wstring(64, L'a');
    SetEnvironmentVariableW(L"TC_GITCLIENT_ASKPASS", env.c_str());
    SetEnvironmentVariableW(L"SSH_ASKPASS_PROMPT", nullptr);
    std::wstring cmd = L"\"" + askpass + L"\" \"alice@127.0.0.1's password: \"";
    SECURITY_ATTRIBUTES sa = {sizeof(sa), nullptr, TRUE};
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = si.hStdOutput = si.hStdError = nul;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(askpass.c_str(), &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return 4;
    WaitForSingleObject(pi.hProcess, 15000);
    return 42; // (the askpass ended and left this "ssh" running)
}

int wmain(int argc, wchar_t** argv)
{
    if (argc == 4 && wcscmp(argv[1], L"child") == 0)
        return Child(argv[2], argv[3]);
    if (argc < 3)
    {
        fprintf(stderr, "usage: fakessh.exe <tcgitaskpass.exe> <mode>...\n");
        return 2;
    }
    // the copy named ssh.exe (the askpass ends only a parent of that name)
    wchar_t self[MAX_PATH], dir[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    wcscpy_s(dir, self);
    *wcsrchr(dir, L'\\') = 0;
    std::wstring sshDir = std::wstring(dir) + L"\\r8ssh", ssh = sshDir + L"\\ssh.exe";
    CreateDirectoryW(sshDir.c_str(), nullptr);
    if (!CopyFileW(self, ssh.c_str(), FALSE))
        return 5;

    for (int a = 2; a < argc; a++)
    {
        HANDLE job = CreateJobObjectW(nullptr, nullptr);
        std::wstring cmd = L"\"" + ssh + L"\" child \"" + argv[1] + L"\" " + argv[a];
        STARTUPINFOW si = {sizeof(si)};
        PROCESS_INFORMATION pi = {};
        DWORD code = 99;
        if (job != nullptr &&
            CreateProcessW(ssh.c_str(), &cmd[0], nullptr, nullptr, FALSE, CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        {
            AssignProcessToJobObject(job, pi.hProcess);
            ResumeThread(pi.hThread);
            WaitForSingleObject(pi.hProcess, 30000);
            GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
        if (job != nullptr)
            CloseHandle(job);
        printf("RESULT r8-%ls: ssh-ended=%d child-exit=%lu\n", argv[a], code == 1 ? 1 : 0, code);
    }
    return 0;
}
