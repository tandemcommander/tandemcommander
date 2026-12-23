// Feature 544 probe: a stand-in mail app. Notes its command line in C:\fake\app.log and copies the .eml it is given
// to C:\fake\eml_<n>.eml. With C:\fake\hold.txt it keeps the file open for 5 s. Used in Windows Sandbox only.
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int)
{
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    FILE* f = _wfopen(L"C:\\fake\\app.log", L"a, ccs=UTF-8");
    if (f != NULL)
        fwprintf(f, L"%ls\n", GetCommandLineW());
    for (int i = 1; i < argc; i++)
    {
        size_t l = wcslen(argv[i]);
        if (l > 4 && _wcsicmp(argv[i] + l - 4, L".eml") == 0)
        {
            WCHAR to[100];
            swprintf_s(to, L"C:\\fake\\eml_%lu.eml", GetCurrentProcessId());
            BOOL ok = CopyFileW(argv[i], to, FALSE);
            if (f != NULL)
                fwprintf(f, L"copied=%d to=%ls\n", ok, to);
            if (GetFileAttributesW(L"C:\\fake\\hold.txt") != INVALID_FILE_ATTRIBUTES)
            {
                HANDLE h = CreateFileW(argv[i], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
                Sleep(5000);
                CloseHandle(h);
            }
        }
    }
    if (f != NULL)
        fclose(f);
    return 0;
}
