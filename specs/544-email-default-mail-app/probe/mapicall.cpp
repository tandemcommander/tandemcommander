// Feature 544 measurement: calls the system's mapi32.dll as the program did (UTF-8 names through MAPISendMail) and through
// MAPISendMailW. Used in Windows Sandbox only, with fakemapi.dll registered.
#include <windows.h>
#include <stdio.h>
#include <mapi.h>
#include <MapiUnicodeHelp.h>

int main(int argc, char** argv)
{
    HMODULE m = LoadLibraryW(L"mapi32.dll");
    LPMAPISENDMAIL a = (LPMAPISENDMAIL)GetProcAddress(m, "MAPISendMail");
    LPMAPISENDMAILW w = (LPMAPISENDMAILW)GetProcAddress(m, "MAPISendMailW");
    WCHAR p[] = L"C:\\fake\\\x017elu\x0165 \x03b1 \x65e5.txt"; // Czech, Greek, Japanese
    WCHAR q[] = L"C:\\fake\\voil\x00e0.txt";                   // in code page 1252
    WCHAR* paths[2] = {p, q};
    if (argc > 1 && argv[1][0] == 'W')
    {
        MapiFileDescW f[2] = {};
        for (int i = 0; i < 2; i++)
        {
            f[i].nPosition = (ULONG)-1;
            f[i].lpszPathName = paths[i];
            f[i].lpszFileName = paths[i] + 8;
        }
        MapiMessageW msg = {};
        msg.lpszSubject = (PWSTR)L"subject";
        msg.lpszNoteText = (PWSTR)L"body";
        msg.nFileCount = argc > 2 ? 1 : 2;
        msg.lpFiles = argc > 2 ? f + 1 : f;
        printf("W exported=%d ret=%lu\n", w != NULL, w != NULL ? w(0, 0, &msg, MAPI_LOGON_UI | MAPI_DIALOG, 0) : 999);
    }
    else
    {
        char u[2][300];
        MapiFileDesc f[2] = {};
        for (int i = 0; i < 2; i++)
        {
            WideCharToMultiByte(CP_UTF8, 0, paths[i], -1, u[i], 300, NULL, NULL);
            f[i].nPosition = (ULONG)-1;
            f[i].lpszPathName = u[i];
            f[i].lpszFileName = u[i] + 8;
        }
        MapiMessage msg = {};
        msg.lpszSubject = (LPSTR) "subject";
        msg.lpszNoteText = (LPSTR) "body";
        msg.nFileCount = 2;
        msg.lpFiles = f;
        printf("A exported=%d ret=%lu\n", a != NULL, a != NULL ? a(0, 0, &msg, MAPI_LOGON_UI | MAPI_DIALOG, 0) : 999);
    }
    return 0;
}
