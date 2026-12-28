#include <windows.h>
#include <stdio.h>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"version.lib")
__declspec(dllimport) int DepFn(void);
static void Where(const wchar_t* n) { wchar_t b[600] = L"(not loaded)"; HMODULE m = GetModuleHandleW(n); if (m) GetModuleFileNameW(m, b, 600); wprintf(L"  %-14s %s\n", n, b); }
static void Try(const wchar_t* what, const wchar_t* n, DWORD f) { SetLastError(0); HMODULE m = LoadLibraryExW(n, NULL, f); DWORD e = GetLastError(); wchar_t b[600] = L"-"; if (m) GetModuleFileNameW((HMODULE)((UINT_PTR)m & ~3), b, 600); wprintf(L"  %-34s %s err %u %s\n", what, m ? L"ok" : L"FAILED", m ? 0 : e, b); }
int wmain(int c, wchar_t** v)
{
    DWORD d; GetFileVersionInfoSizeW(L"x", &d);
    if (c > 1 && !wcscmp(v[1], L"child")) { wchar_t b[300] = L"?"; DWORD n = GetDllDirectoryW(300, b); wprintf(L"  child: GetDllDirectory len %u; ", n); Try(L"cwdonly.dll in the child", L"cwdonly.dll", 0); return 0; }
    wprintf(L"  DepFn %d\n", DepFn()); Where(L"dep.dll"); Where(L"version.dll");
    if (c > 1 && !wcscmp(v[1], L"static")) return 0;
    Try(L"cwdonly.dll before", L"cwdonly.dll", 0);
    if (c > 1 && wcsstr(v[1], L"dir")) SetDllDirectoryW(L"");
    if (c > 1 && wcsstr(v[1], L"def")) SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    { HMODULE m = GetModuleHandleW(L"cwdonly.dll"); if (m) FreeLibrary(m); }
    Try(L"cwdonly.dll after", L"cwdonly.dll", 0);
    Try(L"winhttp.dll default", L"winhttp.dll", 0);
    Try(L"bcrypt.dll system32", L"bcrypt.dll", LOAD_LIBRARY_SEARCH_SYSTEM32);
    Try(L"imageres datafile system32", L"imageres.dll", LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_SEARCH_SYSTEM32);
    wchar_t full[600]; GetModuleFileNameW(NULL, full, 600); wcscpy(wcsrchr(full, L'\\') + 1, L"plug\\plug800.dll"); Try(L"plug800 (needs dep.dll, loaded)", full, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    wcscpy(wcsrchr(full, L'\\') + 1, L"plugown.dll"); Try(L"plugown plain (own.dll beside)", full, 0); Try(L"plugown dll_load_dir", full, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    Try(L"relative with dll_load_dir", L"plug\\plugown.dll", LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    fflush(stdout); STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; wchar_t cl[] = L"app.exe child"; wchar_t self[600]; GetModuleFileNameW(NULL, self, 600);
    if (CreateProcessW(self, cl, 0, 0, TRUE, 0, 0, 0, &si, &pi)) WaitForSingleObject(pi.hProcess, 9999);
    return 0;
}
