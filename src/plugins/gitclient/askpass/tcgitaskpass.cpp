// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// tcgitaskpass.exe - feature 457: the Git Client's askpass and credential-helper program.
// Contract: specs/457-git-sign-in-credentials/contracts/askpass-channel.md.
//
//   tcgitaskpass.exe "<prompt>"                      Git / ssh as GIT_ASKPASS / SSH_ASKPASS
//   tcgitaskpass.exe credential get|store|erase      Git as a credential helper
//
// It shows no window and has no console (an askpass question keeps a hidden window, so that an
// installer's Restart Manager can close it - review 457, packaging P3), never opens the store file
// and never writes to disk. It asks
// the Git Client (tandemcommander.exe) over the local pipe named in TC_GITCLIENT_ASKPASS, after
// checking that the pipe's server is the process the name says and runs as the same user
// (security round 1, F2). Secrets only pass through memory and are wiped.

#include <windows.h>

#include <string>
#include <vector>

#include "salgitcred.h"

// feature 521: code-page Windows file calls are refused (built as Unicode, so the guard only
// keeps an explicit A call out; included last)
#include "salnocpcalls.h"

namespace
{

    // overwrites a string's characters before it is released
    void Wipe(std::string& s)
    {
        if (!s.empty())
            SecureZeroMemory(&s[0], s.size());
        s.clear();
    }

    // (feature 522: the texts converted here are the question shown to the user, the pipe name and token
    // the program made itself, the credential operation word and a process image name compared with
    // "ssh.exe" - none finds or creates a file, so the lenient conversion loses no name)
    std::string ToU8(const wchar_t* w)
    {
        if (w == nullptr || *w == 0)
            return std::string();
        // encoding-check: allow lossy-lenient-at-intake - a prompt, the program's own ASCII pipe name / token, get|store|erase or an image name compared with ssh.exe; no file is found by it (522)
        int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
        if (n <= 1)
            return std::string();
        std::string r((size_t)n - 1, '\0');
        // encoding-check: allow lossy-lenient-at-intake - the same text as the measuring call above (522)
        WideCharToMultiByte(CP_UTF8, 0, w, -1, &r[0], n, nullptr, nullptr);
        return r;
    }

    std::wstring ToW(const std::string& s)
    {
        if (s.empty())
            return std::wstring();
        int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
        std::wstring r((size_t)n, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &r[0], n);
        return r;
    }

    // the user SID of a process token; empty when it cannot be read
    std::vector<BYTE> TokenUserOf(HANDLE process)
    {
        std::vector<BYTE> r;
        HANDLE token = nullptr;
        if (!OpenProcessToken(process, TOKEN_QUERY, &token))
            return r;
        DWORD len = 0;
        GetTokenInformation(token, TokenUser, nullptr, 0, &len);
        if (len > 0 && len < 4096)
        {
            std::vector<BYTE> buf(len);
            if (GetTokenInformation(token, TokenUser, buf.data(), len, &len))
            {
                PSID sid = ((TOKEN_USER*)buf.data())->User.Sid;
                if (IsValidSid(sid))
                {
                    DWORD sl = GetLengthSid(sid);
                    r.assign((BYTE*)sid, (BYTE*)sid + sl);
                }
            }
        }
        CloseHandle(token);
        return r;
    }

    bool ReadAll(HANDLE h, void* buf, DWORD size)
    {
        BYTE* p = (BYTE*)buf;
        while (size > 0)
        {
            DWORD got = 0;
            if (!ReadFile(h, p, size, &got, nullptr) || got == 0)
                return false;
            p += got;
            size -= got;
        }
        return true;
    }

    bool WriteAll(HANDLE h, const void* buf, DWORD size)
    {
        const BYTE* p = (const BYTE*)buf;
        while (size > 0)
        {
            DWORD put = 0;
            if (!WriteFile(h, p, size, &put, nullptr) || put == 0)
                return false;
            p += put;
            size -= put;
        }
        return true;
    }

    // one request, one response over the pipe; FALSE when the server cannot be reached, is not the
    // Git Client's process of the same user, or answers nothing readable
    bool Ask(const std::string& pipe, const std::string& request, std::string* response)
    {
        response->clear();
        unsigned long pid = SalGitPipeProcessId(pipe);
        if (pid == 0)
            return false;
        std::wstring name = ToW(pipe);
        HANDLE h = INVALID_HANDLE_VALUE;
        for (int attempt = 0; attempt < 20; attempt++)
        {
            // plain path: the name of a pipe made by the Git Client
            h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                            SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
            if (h != INVALID_HANDLE_VALUE)
                break;
            if (GetLastError() != ERROR_PIPE_BUSY || !WaitNamedPipeW(name.c_str(), 500))
            {
                if (GetLastError() != ERROR_PIPE_BUSY && GetLastError() != ERROR_SEM_TIMEOUT)
                    return false;
            }
        }
        if (h == INVALID_HANDLE_VALUE)
            return false;

        // F2: the server is the process the name says, and it runs as this user
        bool trusted = false;
        ULONG serverPid = 0;
        if (GetNamedPipeServerProcessId(h, &serverPid) && serverPid == pid)
        {
            HANDLE server = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, serverPid);
            if (server != nullptr)
            {
                std::vector<BYTE> theirs = TokenUserOf(server), ours = TokenUserOf(GetCurrentProcess());
                trusted = !theirs.empty() && theirs == ours;
                CloseHandle(server);
            }
        }
        bool ok = false;
        if (trusted)
        {
            std::string frame = SalGitFrame(request);
            if (WriteAll(h, frame.data(), (DWORD)frame.size()))
            {
                unsigned char len[4];
                uint32_t n = 0;
                if (ReadAll(h, len, 4) && SalGitFrameLength(len, &n))
                {
                    response->assign(n, '\0');
                    ok = n == 0 || ReadAll(h, &(*response)[0], n);
                    if (!ok)
                        Wipe(*response);
                }
            }
            Wipe(frame);
        }
        CloseHandle(h);
        return ok;
    }

    bool WriteStdout(const std::string& s)
    {
        HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
        if (out == nullptr || out == INVALID_HANDLE_VALUE)
            return false;
        return s.empty() || WriteAll(out, s.data(), (DWORD)s.size());
    }

    // stdin up to EOF, at most SALGIT_CHANNEL_MAX bytes; FALSE when longer (one buffer reserved for
    // all of it: a password is never copied by a growing string - security round 2, S2-6)
    bool ReadStdin(std::string* in)
    {
        in->clear();
        in->reserve(SALGIT_CHANNEL_MAX + 1);
        HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
        if (h == nullptr || h == INVALID_HANDLE_VALUE)
            return false;
        char buf[4096];
        for (;;)
        {
            DWORD got = 0;
            if (!ReadFile(h, buf, sizeof(buf), &got, nullptr) || got == 0)
                break;
            if (in->size() + got > SALGIT_CHANNEL_MAX)
            {
                SecureZeroMemory(buf, sizeof(buf));
                Wipe(*in);
                return false;
            }
            in->append(buf, got);
        }
        SecureZeroMemory(buf, sizeof(buf));
        return true;
    }

    // a channel message: "token=", the operation's lines, then the request's fields as Git's lines
    // ("protocol=", "host=", "path=", "username=", "password="); one buffer reserved for all of it
    std::string Message(const std::string& token, const char* opLines, const CSalGitCredFields& f, bool withPassword)
    {
        std::string r;
        r.reserve(128 + token.size() + strlen(opLines) + f.Protocol.size() + f.Host.size() + f.Path.size() + f.User.size() +
                  f.Password.size());
        r.append("token=").append(token).append("\n").append(opLines);
        r.append("protocol=").append(f.Protocol).append("\nhost=").append(f.Host).append("\n");
        if (!f.Path.empty())
            r.append("path=").append(f.Path).append("\n");
        if (!f.User.empty())
            r.append("username=").append(f.User).append("\n");
        if (withPassword && f.HasPassword)
            r.append("password=").append(f.Password).append("\n");
        return r;
    }

    // a hidden top-level window on a thread of its own: Restart Manager (an installer started from
    // outside the program) closes a process that has one - it sends WM_QUERYENDSESSION /
    // WM_ENDSESSION / WM_CLOSE; the question then ends as cancelled. A process without a window counts
    // as one it cannot close, and the whole installation fails (feature 080)
    LRESULT CALLBACK HiddenProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
    {
        switch (msg)
        {
        case WM_QUERYENDSESSION:
            return TRUE;
        case WM_ENDSESSION:
            if (wp)
                ExitProcess(1);
            return 0;
        case WM_CLOSE:
            ExitProcess(1);
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    DWORD WINAPI HiddenThread(void*)
    {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = HiddenProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"TandemGitClientAskpass";
        RegisterClassW(&wc);
        // title theme: a hidden window that only receives messages, never shown
        HWND w = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"Tandem Commander Git Client", WS_OVERLAPPED, 0, 0, 0, 0,
                                 nullptr, nullptr, wc.hInstance, nullptr);
        if (w == nullptr)
            return 0;
        MSG m;
        while (GetMessageW(&m, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        return 0;
    }

    // the id of the process that started 'h' (ntdll's NtQueryInformationProcess, ProcessBasicInformation:
    // InheritedFromUniqueProcessId); 0 when unknown (as gccred.cpp's GcParentPid)
    DWORD ParentPid(HANDLE h)
    {
        typedef LONG(NTAPI * FQuery)(HANDLE, int, PVOID, ULONG, PULONG);
        FQuery q = (FQuery)(void*)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess");
        struct
        {
            LONG_PTR ExitStatus;
            PVOID PebBaseAddress;
            ULONG_PTR AffinityMask;
            LONG_PTR BasePriority;
            ULONG_PTR UniqueProcessId;
            ULONG_PTR InheritedFromUniqueProcessId;
        } pbi;
        ULONG len = 0;
        if (q == nullptr || q(h, 0 /* ProcessBasicInformation */, &pbi, sizeof(pbi), &len) != 0)
            return 0;
        return (DWORD)pbi.InheritedFromUniqueProcessId;
    }

    unsigned long long CreatedAt(HANDLE h)
    {
        FILETIME c, e, k, u;
        if (!GetProcessTimes(h, &c, &e, &k, &u))
            return 0;
        return ((unsigned long long)c.dwHighDateTime << 32) | c.dwLowDateTime;
    }

    // the file name of a process's executable ("ssh.exe"); "" when unknown
    std::string ImageName(HANDLE h)
    {
        std::vector<WCHAR> b(32768);
        DWORD n = (DWORD)b.size();
        if (!QueryFullProcessImageNameW(h, 0, b.data(), &n))
            return std::string();
        std::wstring p(b.data(), n);
        size_t slash = p.find_last_of(L"\\/");
        return ToU8((slash == std::wstring::npos ? p : p.substr(slash + 1)).c_str());
    }

    // 458 review round 5 (V4-4): ends the ssh that asked this question - this process's verified parents
    // (SalGitSshAncestorsToEnd, the rules of gccred.cpp's GcEndAskingSsh: each opened with terminate and
    // query rights, in a job, not created after its child, named ssh.exe; the walk stops at the first other
    // process - Git is never ended); the outermost ssh first (a fork ended first would let its parent read
    // the empty answer and send it). The count ended
    size_t EndAskingSsh()
    {
        std::vector<CSalGitAncestor> chain;
        std::vector<HANDLE> handles; // (held: an id is never reused while its process is open)
        DWORD pid = ParentPid(GetCurrentProcess());
        for (int depth = 0; depth < 4 && pid != 0; depth++)
        {
            CSalGitAncestor a;
            a.Pid = pid;
            HANDLE h = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid);
            if (h != nullptr)
            {
                BOOL in = FALSE;
                a.Opened = true;
                a.InJob = IsProcessInJob(h, nullptr, &in) && in;
                a.Created = CreatedAt(h);
                a.Image = ImageName(h);
            }
            chain.push_back(a);
            handles.push_back(h);
            if (h == nullptr || SalGitLower(a.Image) != "ssh.exe")
                break;
            pid = ParentPid(h);
        }
        size_t n = SalGitSshAncestorsToEnd(chain, CreatedAt(GetCurrentProcess()), 0);
        for (size_t i = n; i-- > 0;)
            if (TerminateProcess(handles[i], 1))
                WaitForSingleObject(handles[i], 2000);
        for (HANDLE h : handles)
            if (h != nullptr)
                CloseHandle(h);
        return n;
    }

    int RunAskpass(const std::string& pipe, const std::string& token, const std::string& prompt)
    {
        HANDLE t = CreateThread(nullptr, 0, HiddenThread, nullptr, 0, nullptr);
        if (t != nullptr)
            CloseHandle(t);
        std::string escPrompt = SalGitCredEscape(prompt), req, resp;
        req.reserve(64 + token.size() + escPrompt.size());
        req.append("token=").append(token).append("\nop=askpass\nprompt=").append(escPrompt).append("\n");
        bool asked = Ask(pipe, req, &resp);
        Wipe(req);
        int code = 1;
        // (the Git Client's refusal: it ended what it had to; review round 8: only the refusal as the Git Client
        // writes it - a malformed reply is no usable answer, SalGitAskpassReplyRefused)
        bool refused = asked && SalGitAskpassReplyRefused(resp);
        if (asked && SalGitMsgValue(resp, "ok") == "1")
        {
            bool found = false;
            std::string esc = SalGitMsgValue(resp, "answer", &found), answer;
            if (found && SalGitCredUnescape(esc, &answer) && answer.find_first_of(std::string("\r\n\0", 3)) == std::string::npos)
            {
                // (the line end written on its own: appending it could copy the secret, S2-6)
                if (WriteStdout(answer) && WriteStdout(std::string("\n")))
                    code = 0;
            }
            Wipe(esc);
            Wipe(answer);
        }
        Wipe(resp);
        // 458 review round 5 (V4-4): the channel could not be reached (or its answer not used: a malformed
        // reply too, round 8) - ssh would read the exit as an empty answer and send an empty password: the
        // asking ssh is ended first. (SSH_ASKPASS_PROMPT is ssh's own: a run never inherits one, round 8)
        if (code != 0 && !refused)
        {
            WCHAR hint[2];
            bool sshHint = GetEnvironmentVariableW(L"SSH_ASKPASS_PROMPT", hint, _countof(hint)) > 0;
            if (SalGitAskpassEndsSshUnreached(SalGitParsePrompt(prompt).Kind, sshHint))
                EndAskingSsh();
        }
        return code;
    }

    int RunHelper(const std::string& pipe, const std::string& token, const std::string& op)
    {
        std::string in;
        if (!ReadStdin(&in))
            return 0;
        CSalGitCredFields f;
        bool parsed = SalGitCredParseFields(in, &f);
        Wipe(in);
        if (!parsed) // F3: a request that could be read two ways is never answered
        {
            Wipe(f.Password);
            return 0;
        }
        std::string resp;
        if (op == "get")
        {
            std::string req = Message(token, "op=get\n", f, false);
            if (Ask(pipe, req, &resp) && SalGitMsgValue(resp, "ok") == "1")
            {
                bool hasUser = false, hasPass = false;
                std::string user = SalGitMsgValue(resp, "username", &hasUser), pass = SalGitMsgValue(resp, "password", &hasPass);
                if (hasPass && !pass.empty() && SalGitCredValueOk(pass) && SalGitCredValueOk(user))
                {
                    std::string out;
                    out.reserve(user.size() + pass.size() + 32);
                    if (hasUser && !user.empty())
                        out.append("username=").append(user).append("\n");
                    out.append("password=").append(pass).append("\n");
                    WriteStdout(out);
                    Wipe(out);
                }
                Wipe(user);
                Wipe(pass);
            }
            Wipe(req);
        }
        else if (op == "store")
        {
            // F2: two phases - the password leaves this process only when the Git Client keeps it
            std::string req = Message(token, "op=store\n", f, false);
            if (f.HasPassword && Ask(pipe, req, &resp) && SalGitMsgValue(resp, "ok") == "1" && SalGitMsgValue(resp, "want") == "1")
            {
                Wipe(resp);
                std::string req2 = Message(token, "op=store\nphase=2\n", f, true);
                Ask(pipe, req2, &resp);
                Wipe(req2);
            }
            Wipe(req);
        }
        else // erase: with the refused password (it must match the stored one)
        {
            if (f.HasPassword)
            {
                std::string req = Message(token, "op=erase\n", f, true);
                Ask(pipe, req, &resp);
                Wipe(req);
            }
        }
        Wipe(resp);
        Wipe(f.Password);
        return 0;
    }

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int)
{
    // F13: libraries load from System32 only
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);

    int argc = __argc;
    wchar_t** argv = __wargv;
    if (argv == nullptr)
        return 2;
    bool helper = argc == 3 && wcscmp(argv[1], L"credential") == 0 &&
                  (wcscmp(argv[2], L"get") == 0 || wcscmp(argv[2], L"store") == 0 || wcscmp(argv[2], L"erase") == 0);
    if (!helper && argc != 2)
        return 2;

    wchar_t env[512];
    DWORD n = GetEnvironmentVariableW(L"TC_GITCLIENT_ASKPASS", env, _countof(env));
    std::string pipe, token;
    bool haveChannel = n > 0 && n < _countof(env) && SalGitParseAskpassEnv(ToU8(env), &pipe, &token);
    SecureZeroMemory(env, sizeof(env));
    int code;
    if (helper)
    {
        if (!haveChannel)
        {
            std::string in;
            ReadStdin(&in); // (Git writes the request whatever happens: read it, answer nothing)
            Wipe(in);
            code = 0;
        }
        else
            code = RunHelper(pipe, token, ToU8(argv[2]));
    }
    else
        code = haveChannel ? RunAskpass(pipe, token, ToU8(argv[1])) : 1;
    Wipe(token);
    return code;
}
