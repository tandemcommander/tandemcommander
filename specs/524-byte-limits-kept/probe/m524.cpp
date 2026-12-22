// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Feature 524, measurement (research.md R1-R4): what Windows takes at the places this feature
// opens. Built twice - m524_lpa.exe (longPathAware manifest, like tandemcommander.exe) and
// m524.exe (no manifest). Usage: m524 <root> cwd|icon|7z [7z.exe path]
//   cwd   CreateProcessW with lpCurrentDirectory of N units (plain and \\?\ form) - does it start,
//         and which folder does a child report (cmd.exe = not long-path aware)
//   icon  ExtractIconExW / SHGetFileInfoW of an .exe copied into a folder of N units
//   7z    7z.exe a / l / x with the archive, the target and the working folder of N units, and a
//         list file (@list) in a folder of N units
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <string>
#include <vector>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")

static std::wstring Root;

// a folder of exactly 'units' UTF-16 units under Root: components of up to 200 letters of 'ch'
// (a CJK letter = 1 unit), the last component filling up to 'units'; created
static std::wstring MakeDeep(int units, wchar_t ch, const wchar_t* tag)
{
    std::wstring p = Root + L"\\" + tag;
    CreateDirectoryW((L"\\\\?\\" + p).c_str(), NULL);
    while ((int)p.size() < units)
    {
        int left = units - (int)p.size() - 1; // the backslash
        int n = left > 200 ? 200 : left;
        if (left - n > 0 && left - n < 3)
            n -= 3; // keep the next component at least 2 letters
        if (n < 1)
            n = 1;
        p += L"\\" + std::wstring(n, ch);
        CreateDirectoryW((L"\\\\?\\" + p).c_str(), NULL);
    }
    return p;
}

static std::wstring Ext(const std::wstring& p) { return L"\\\\?\\" + p; }

static DWORD RunWait(const std::wstring& cmd, const wchar_t* cwd, DWORD* exitCode, std::string* out)
{
    SECURITY_ATTRIBUTES sa = {sizeof(sa), NULL, TRUE};
    HANDLE rd, wr;
    CreatePipe(&rd, &wr, &sa, 0);
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si = {sizeof(si)};
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr;
    si.hStdError = wr;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi;
    std::vector<wchar_t> c(cmd.begin(), cmd.end());
    c.push_back(0);
    BOOL ok = CreateProcessW(NULL, c.data(), NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, cwd, &si, &pi);
    DWORD err = ok ? 0 : GetLastError();
    CloseHandle(wr);
    if (ok)
    {
        char buf[4096];
        DWORD r;
        while (ReadFile(rd, buf, sizeof(buf), &r, NULL) && r > 0)
            out->append(buf, r);
        WaitForSingleObject(pi.hProcess, 60000);
        GetExitCodeProcess(pi.hProcess, exitCode);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
    CloseHandle(rd);
    return err;
}

static void Cwd()
{
    int sizes[] = {200, 247, 248, 258, 259, 260, 300, 1000, 5000};
    for (int s : sizes)
    {
        std::wstring d = MakeDeep(s, 0x6F22, L"cwd"); // CJK
        for (int ext = 0; ext < 2; ext++)
        {
            std::wstring cwd = ext ? Ext(d) : d;
            DWORD code = 0;
            std::string out;
            DWORD err = RunWait(L"cmd.exe /c cd", cwd.c_str(), &code, &out);
            // the child prints the folder in the console code page; compare its length only
            size_t nl = out.find_first_of("\r\n");
            if (nl != std::string::npos)
                out.resize(nl);
            wprintf(L"cwd units=%d form=%s createprocess=%s err=%lu cmdexit=%lu childcdlen=%zu\n", s,
                    ext ? L"\\\\?\\" : L"plain", err == 0 ? L"OK" : L"FAIL", err, code, out.size());
            // the same with SetCurrentDirectoryW in this process
        }
        BOOL sc = SetCurrentDirectoryW(d.c_str());
        DWORD scErr = sc ? 0 : GetLastError();
        wprintf(L"setcurrentdirectory units=%d %s err=%lu\n", s, sc ? L"OK" : L"FAIL", scErr);
        SetCurrentDirectoryW(Root.c_str());
    }
}

static void Icon()
{
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring src = std::wstring(sys) + L"\\notepad.exe";
    int sizes[] = {200, 259, 260, 300, 1000};
    for (int s : sizes)
    {
        std::wstring d = MakeDeep(s - 6, 0x6F22, L"ico"); // + "\n.exe" = 6 units
        std::wstring f = d + L"\\n.exe";
        CopyFileW(Ext(src).c_str(), Ext(f).c_str(), FALSE);
        for (int ext = 0; ext < 2; ext++)
        {
            std::wstring name = ext ? Ext(f) : f;
            HICON big = NULL, sml = NULL;
            UINT n = ExtractIconExW(name.c_str(), 0, &big, &sml, 1);
            SHFILEINFOW fi = {};
            DWORD_PTR r = SHGetFileInfoW(name.c_str(), 0, &fi, sizeof(fi), SHGFI_ICON | SHGFI_SMALLICON);
            wprintf(L"icon units=%d form=%s ExtractIconEx=%u big=%s SHGetFileInfo=%s\n", (int)f.size(),
                    ext ? L"\\\\?\\" : L"plain", n, big != NULL ? L"yes" : L"no", r != 0 && fi.hIcon != NULL ? L"yes" : L"no");
            if (big)
                DestroyIcon(big);
            if (sml)
                DestroyIcon(sml);
            if (fi.hIcon)
                DestroyIcon(fi.hIcon);
        }
    }
}

static void SevenZip(const wchar_t* exe)
{
    // a file to pack
    std::wstring data = Root + L"\\data.txt";
    HANDLE h = CreateFileW(data.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w;
    WriteFile(h, "hello 524\r\n", 11, &w, NULL);
    CloseHandle(h);
    int sizes[] = {259, 260, 300, 1000, 5000};
    for (int s : sizes)
    {
        std::wstring d = MakeDeep(s - 7, 0x6F22, L"arc"); // + "\a.7z" ... archive path of s-2 units
        std::wstring arc = d + L"\\a.7z";
        DeleteFileW(Ext(arc).c_str());
        DWORD code = 0;
        std::string out;
        std::wstring cmd = L"\"" + std::wstring(exe) + L"\" a \"" + arc + L"\" \"" + data + L"\"";
        DWORD err = RunWait(cmd, Root.c_str(), &code, &out);
        DWORD attr = GetFileAttributesW(Ext(arc).c_str());
        wprintf(L"7z-add arcunits=%d start=%lu exit=%lu archive=%s\n", (int)arc.size(), err, code,
                attr != INVALID_FILE_ATTRIBUTES ? L"created" : L"missing");
        out.clear();
        cmd = L"\"" + std::wstring(exe) + L"\" l -slt \"" + arc + L"\"";
        err = RunWait(cmd, Root.c_str(), &code, &out);
        wprintf(L"7z-list arcunits=%d start=%lu exit=%lu listsdata=%s\n", (int)arc.size(), err, code,
                out.find("data.txt") != std::string::npos ? L"yes" : L"no");
        // extract into a target of s units
        std::wstring t = MakeDeep(s, 0x5B57, L"tgt");
        out.clear();
        cmd = L"\"" + std::wstring(exe) + L"\" x -y \"-o" + t + L"\" \"" + arc + L"\"";
        err = RunWait(cmd, Root.c_str(), &code, &out);
        attr = GetFileAttributesW(Ext(t + L"\\data.txt").c_str());
        wprintf(L"7z-extract tgtunits=%d start=%lu exit=%lu file=%s\n", (int)t.size(), err, code,
                attr != INVALID_FILE_ATTRIBUTES ? L"there" : L"missing");
        // the working folder of s units, relative names (as the program packs: cwd = source folder)
        std::wstring wd = MakeDeep(s, 0x5B58, L"wd");
        CopyFileW(Ext(data).c_str(), Ext(wd + L"\\rel.txt").c_str(), FALSE);
        std::wstring arc2 = Root + L"\\wd" + std::to_wstring(s) + L".7z";
        DeleteFileW(arc2.c_str());
        out.clear();
        cmd = L"\"" + std::wstring(exe) + L"\" a \"" + arc2 + L"\" rel.txt";
        err = RunWait(cmd, wd.c_str(), &code, &out);
        attr = GetFileAttributesW(arc2.c_str());
        wprintf(L"7z-cwd cwdunits=%d start=%lu exit=%lu archive=%s\n", (int)wd.size(), err, code,
                attr != INVALID_FILE_ATTRIBUTES ? L"created" : L"missing");
        // a list file in a folder of s units naming a file in a folder of s units (UTF-8 list, -scsUTF-8)
        std::wstring lst = wd + L"\\list.txt";
        std::wstring listed = wd + L"\\rel.txt";
        int n = WideCharToMultiByte(CP_UTF8, 0, listed.c_str(), -1, NULL, 0, NULL, NULL);
        std::string u8(n - 1, 0);
        WideCharToMultiByte(CP_UTF8, 0, listed.c_str(), -1, &u8[0], n, NULL, NULL);
        u8 += "\r\n";
        h = CreateFileW(Ext(lst).c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        WriteFile(h, u8.data(), (DWORD)u8.size(), &w, NULL);
        CloseHandle(h);
        std::wstring arc3 = Root + L"\\lst" + std::to_wstring(s) + L".7z";
        DeleteFileW(arc3.c_str());
        out.clear();
        cmd = L"\"" + std::wstring(exe) + L"\" a -scsUTF-8 \"" + arc3 + L"\" \"@" + lst + L"\"";
        err = RunWait(cmd, Root.c_str(), &code, &out);
        attr = GetFileAttributesW(arc3.c_str());
        wprintf(L"7z-listfile units=%d start=%lu exit=%lu archive=%s\n", (int)lst.size(), err, code,
                attr != INVALID_FILE_ATTRIBUTES ? L"created" : L"missing");
    }
}

// exe: CreateProcessW of a program whose own path has N units (a copy of where.exe, a console program)
static void Exe()
{
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring src = std::wstring(sys) + L"\\where.exe";
    int sizes[] = {200, 259, 260, 300, 1000};
    for (int s : sizes)
    {
        std::wstring d = MakeDeep(s - 6, 0x6F23, L"exe"); // + "\w.exe" = 6 units
        std::wstring f = d + L"\\w.exe";
        CopyFileW(Ext(src).c_str(), Ext(f).c_str(), FALSE);
        DWORD code = 0;
        std::string out;
        DWORD err = RunWait(L"\"" + f + L"\" /?", Root.c_str(), &code, &out);
        wprintf(L"exe units=%d createprocess=%s err=%lu\n", (int)f.size(), err == 0 ? L"OK" : L"FAIL", err);
    }
}

int wmain(int argc, wchar_t** argv)
{
    if (argc < 3)
        return 2;
    Root = argv[1];
    CreateDirectoryW(Root.c_str(), NULL);
    std::wstring mode = argv[2];
    if (mode == L"cwd")
        Cwd();
    else if (mode == L"icon")
        Icon();
    else if (mode == L"exe")
        Exe();
    else if (mode == L"7z" && argc > 3)
        SevenZip(argv[3]);
    return 0;
}
