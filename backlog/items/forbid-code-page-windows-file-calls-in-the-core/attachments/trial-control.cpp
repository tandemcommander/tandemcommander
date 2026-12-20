#include <windows.h>
#pragma warning(error : 4995)
#pragma deprecated(CreateFileA)
#pragma deprecated(DeleteFileA)
void f(const char* p, const wchar_t* w)
{
    DeleteFileW(w);
    DeleteFile(p);              // must fail
#pragma warning(suppress : 4995) // marked exception
    DeleteFile(p);
    ::CreateFileA(p, 0, 0, 0, 0, 0, 0); // must fail
    BOOL(WINAPI * q)(LPCSTR) = DeleteFileA; // pointer: must fail
    q(p);
}
