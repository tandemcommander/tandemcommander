// Feature 544 probe: a stand-in Simple MAPI client. Writes what it gets to C:\fake\mapi.log and returns the number
// in C:\fake\mapi_ret.txt (0 when missing). -DWITH_W also exports MAPISendMailW. Used in Windows Sandbox only.
#include <windows.h>
#include <stdio.h>
#include <mapi.h>
#include <MapiUnicodeHelp.h>

static HMODULE Me;

static void Hex(FILE* f, const char* what, const void* p, size_t bytes)
{
    fprintf(f, "%s=", what);
    for (size_t i = 0; i < bytes; i++)
        fprintf(f, "%02x", ((const unsigned char*)p)[i]);
    fprintf(f, "\n");
}

static ULONG Ret()
{
    ULONG r = 0;
    FILE* f = fopen("C:\\fake\\mapi_ret.txt", "r");
    if (f != NULL)
    {
        if (fscanf(f, "%lu", &r) != 1)
            r = 0;
        fclose(f);
    }
    return r;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD, LPVOID)
{
    Me = h;
    return TRUE;
}

static FILE* Open(const char* fn)
{
    FILE* f = fopen("C:\\fake\\mapi.log", "a");
    char m[MAX_PATH] = "";
    GetModuleFileNameA(Me, m, MAX_PATH);
    if (f != NULL)
        fprintf(f, "call=%s\nmodule=%s\n", fn, m);
    return f;
}

extern "C" ULONG WINAPI FakeSendMail(LHANDLE, ULONG_PTR, lpMapiMessage m, FLAGS flags, ULONG)
{
    FILE* f = Open("A");
    if (f != NULL)
    {
        fprintf(f, "flags=%lx\nfiles=%lu\n", flags, m->nFileCount);
        Hex(f, "subjectA", m->lpszSubject, m->lpszSubject ? strlen(m->lpszSubject) : 0);
        for (ULONG i = 0; i < m->nFileCount; i++)
        {
            Hex(f, "pathA", m->lpFiles[i].lpszPathName, strlen(m->lpFiles[i].lpszPathName));
            Hex(f, "nameA", m->lpFiles[i].lpszFileName, m->lpFiles[i].lpszFileName ? strlen(m->lpFiles[i].lpszFileName) : 0);
            fprintf(f, "opensA=%d\n", GetFileAttributesA(m->lpFiles[i].lpszPathName) != INVALID_FILE_ATTRIBUTES);
        }
        fprintf(f, "end\n");
        fclose(f);
    }
    return Ret();
}

#ifdef WITH_W
extern "C" ULONG WINAPI FakeSendMailW(LHANDLE, ULONG_PTR, lpMapiMessageW m, FLAGS flags, ULONG)
{
    FILE* f = Open("W");
    if (f != NULL)
    {
        fprintf(f, "flags=%lx\nfiles=%lu\n", flags, m->nFileCount);
        Hex(f, "subjectW", m->lpszSubject, m->lpszSubject ? wcslen(m->lpszSubject) * 2 : 0);
        for (ULONG i = 0; i < m->nFileCount; i++)
        {
            Hex(f, "pathW", m->lpFiles[i].lpszPathName, wcslen(m->lpFiles[i].lpszPathName) * 2);
            Hex(f, "nameW", m->lpFiles[i].lpszFileName, m->lpFiles[i].lpszFileName ? wcslen(m->lpFiles[i].lpszFileName) * 2 : 0);
            fprintf(f, "opensW=%d\n", GetFileAttributesW(m->lpFiles[i].lpszPathName) != INVALID_FILE_ATTRIBUTES);
        }
        fprintf(f, "end\n");
        fclose(f);
    }
    return Ret();
}
#pragma comment(linker, "/export:MAPISendMailW=FakeSendMailW")
#endif
#pragma comment(linker, "/export:MAPISendMail=FakeSendMail")
