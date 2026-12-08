// 458 review round 4 (note b): a Git program outside the Git for Windows folder (as r3/shim.cpp) that
// does not answer once when the file "hang" exists next to it (it deletes the file and sleeps 5 s, longer
// than GcGitOwnSsh's 2 s limit); otherwise it runs the real git.exe with its own command line's arguments and returns its exit
// code. build: cl /nologo /EHsc /std:c++latest /Fe:git.exe hangshim.cpp   (git.exe in a folder of its own)
#include <windows.h>
#include <string>

int wmain()
{
    WCHAR self[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(NULL, self, MAX_PATH * 2);
    std::wstring hang(self, n);
    hang = hang.substr(0, hang.find_last_of(L'\\') + 1) + L"hang";
    if (GetFileAttributesW(hang.c_str()) != INVALID_FILE_ATTRIBUTES)
    {
        DeleteFileW(hang.c_str()); // (once: the next run answers)
        Sleep(5000);
        return 1;
    }
    const WCHAR target[] = L"C:\\Program Files\\Git\\cmd\\git.exe";
    const WCHAR* cl = GetCommandLineW();
    bool quoted = *cl == L'"';
    if (quoted)
        cl++;
    while (*cl != 0 && (quoted ? *cl != L'"' : (*cl != L' ' && *cl != L'\t')))
        cl++;
    if (quoted && *cl == L'"')
        cl++;
    std::wstring cmd = L"\"" + std::wstring(target) + L"\"" + cl;
    STARTUPINFOW si = {sizeof(si)};
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(target, cmd.data(), NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi))
        return 127;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int)code;
}
