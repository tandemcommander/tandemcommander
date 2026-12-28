// Feature 560 probe: a program that loads a library by its bare name from its current folder and writes the result there.
#include <windows.h>
int WINAPI WinMain(HINSTANCE i, HINSTANCE p, LPSTR c, int s)
{
    WCHAR self[1024], dir[1024]; DWORD w; GetModuleFileNameW(NULL, self, 1024); *(wcsrchr(self, L'\\') + 1) = 0;
    HMODULE own = NULL; const char* r;
    // the library lies in the folder of the program; the copy is moved into a folder only the current one is
    wcscpy_s(dir, 1024, self); wcscat_s(dir, 1024, L"x"); SetCurrentDirectoryW(dir);
    wcscat_s(self, 1024, L"cwdonly560.dll"); MoveFileExW(self, L"cwdonly560.dll", MOVEFILE_REPLACE_EXISTING);
    own = LoadLibraryW(L"cwdonly560.dll"); r = own != NULL ? "loaded" : "NOT FOUND";
    HANDLE f = CreateFileW(L"..\\cwdload.txt", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    WriteFile(f, r, lstrlenA(r), &w, NULL); CloseHandle(f);
    return own == NULL;
}
