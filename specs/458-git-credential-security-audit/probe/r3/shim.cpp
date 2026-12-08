// 458 review round 3 (G): a Git program outside the Git for Windows folder, as a package manager's shim
// (Scoop's shims\git.exe) is: it runs the real git.exe named by the variable SHIM_TARGET (default
// "C:\Program Files\Git\cmd\git.exe") with its own command line's arguments, the same standard handles,
// and returns its exit code.
// build: cl /nologo /EHsc /std:c++latest /Fe:git.exe shim.cpp   (put git.exe in a folder of its own)
#include <windows.h>
#include <string>

int wmain()
{
    WCHAR target[MAX_PATH * 2];
    if (GetEnvironmentVariableW(L"SHIM_TARGET", target, MAX_PATH * 2) == 0)
        wcscpy_s(target, L"C:\\Program Files\\Git\\cmd\\git.exe");
    // the arguments: the command line after the program's own name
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
