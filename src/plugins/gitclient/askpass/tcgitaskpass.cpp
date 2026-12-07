// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// tcgitaskpass.exe - feature 457: the Git Client's askpass and credential-helper program.
// Contract: specs/457-git-sign-in-credentials/contracts/askpass-channel.md.
//
//   tcgitaskpass.exe "<prompt>"                      Git / ssh as GIT_ASKPASS / SSH_ASKPASS
//   tcgitaskpass.exe credential get|store|erase      Git as a credential helper
//
// It has no window and no console, never opens the store file and never writes to disk. It asks
// the Git Client (tandemcommander.exe) over the local pipe named in TC_GITCLIENT_ASKPASS, after
// checking that the pipe's server is the process the name says and runs as the same user
// (security round 1, F2). Secrets only pass through memory and are wiped.

#include <windows.h>

#include <string>
#include <vector>

#include "salgitcred.h"

namespace
{

// overwrites a string's characters before it is released
void Wipe(std::string& s)
{
    if (!s.empty())
        SecureZeroMemory(&s[0], s.size());
    s.clear();
}

std::string ToU8(const wchar_t* w)
{
    if (w == nullptr || *w == 0)
        return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1)
        return std::string();
    std::string r((size_t)n - 1, '\0');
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

// stdin up to EOF, at most SALGIT_CHANNEL_MAX bytes; FALSE when longer
bool ReadStdin(std::string* in)
{
    in->clear();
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

// the request's fields as Git's lines ("protocol=", "host=", "path=", "username=", "password=")
std::string FieldLines(const CSalGitCredFields& f, bool withPassword)
{
    std::string r = "protocol=" + f.Protocol + "\nhost=" + f.Host + "\n";
    if (!f.Path.empty())
        r += "path=" + f.Path + "\n";
    if (!f.User.empty())
        r += "username=" + f.User + "\n";
    if (withPassword && f.HasPassword)
        r += "password=" + f.Password + "\n";
    return r;
}

int RunAskpass(const std::string& pipe, const std::string& token, const std::string& prompt)
{
    std::string req = "token=" + token + "\nop=askpass\nprompt=" + SalGitCredEscape(prompt) + "\n", resp;
    bool asked = Ask(pipe, req, &resp);
    Wipe(req);
    int code = 1;
    if (asked && SalGitMsgValue(resp, "ok") == "1")
    {
        bool found = false;
        std::string esc = SalGitMsgValue(resp, "answer", &found), answer;
        if (found && SalGitCredUnescape(esc, &answer) && answer.find_first_of(std::string("\r\n\0", 3)) == std::string::npos)
        {
            answer += "\n";
            if (WriteStdout(answer))
                code = 0;
        }
        Wipe(esc);
        Wipe(answer);
    }
    Wipe(resp);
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
        std::string req = "token=" + token + "\nop=get\n" + FieldLines(f, false);
        if (Ask(pipe, req, &resp) && SalGitMsgValue(resp, "ok") == "1")
        {
            bool hasUser = false, hasPass = false;
            std::string user = SalGitMsgValue(resp, "username", &hasUser), pass = SalGitMsgValue(resp, "password", &hasPass);
            if (hasPass && !pass.empty() && SalGitCredValueOk(pass) && SalGitCredValueOk(user))
            {
                std::string out = (hasUser && !user.empty() ? "username=" + user + "\n" : std::string()) + "password=" + pass + "\n";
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
        std::string req = "token=" + token + "\nop=store\n" + FieldLines(f, false);
        if (f.HasPassword && Ask(pipe, req, &resp) && SalGitMsgValue(resp, "ok") == "1" && SalGitMsgValue(resp, "want") == "1")
        {
            Wipe(resp);
            std::string req2 = "token=" + token + "\nop=store\nphase=2\n" + FieldLines(f, true);
            Ask(pipe, req2, &resp);
            Wipe(req2);
        }
        Wipe(req);
    }
    else // erase: with the refused password (it must match the stored one)
    {
        if (f.HasPassword)
        {
            std::string req = "token=" + token + "\nop=erase\n" + FieldLines(f, true);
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
