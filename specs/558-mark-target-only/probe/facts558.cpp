// facts558 <folder>: what Windows says about file ids, folders found by id, and times (research of feature 558)
#include <windows.h>
#include <stdio.h>
#include <string>
typedef std::wstring S;
struct FID { ULONGLONG vol; BYTE id[16]; };
static HANDLE open(S p, DWORD a = FILE_READ_ATTRIBUTES) { return CreateFileW(p.c_str(), a, 7, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, 0); }
static void show(const wchar_t* what, S p, S root)
{
    HANDLE h = open(p); FID f = {}; BOOL ok = GetFileInformationByHandleEx(h, (FILE_INFO_BY_HANDLE_CLASS)18, &f, sizeof f); DWORD e = ok ? 0 : GetLastError();
    BY_HANDLE_FILE_INFORMATION b = {}; GetFileInformationByHandle(h, &b);
    printf("%ls: FileIdInfo %d err %lu id %016llx %016llx; index %08lx%08lx serial %08lx\n", what, ok, e, ((ULONGLONG*)f.id)[1], ((ULONGLONG*)f.id)[0], b.nFileIndexHigh, b.nFileIndexLow, b.dwVolumeSerialNumber);
    HANDLE r = open(root);
    for (int t : {0, 2}) {
        FILE_ID_DESCRIPTOR d = {sizeof d, (FILE_ID_TYPE)t}; memcpy(&d.ObjectId, f.id, t == 2 ? 16 : 8); if (!ok) memcpy(&d.ObjectId, &b.nFileIndexLow, 4), memcpy((char*)&d.ObjectId + 4, &b.nFileIndexHigh, 4);
        HANDLE x = OpenFileById(r, &d, FILE_READ_ATTRIBUTES, 7, 0, FILE_FLAG_BACKUP_SEMANTICS); WCHAR n[1000] = L""; DWORD er = GetLastError();
        if (x != INVALID_HANDLE_VALUE) GetFinalPathNameByHandleW(x, n, 1000, 0), CloseHandle(x);
        printf("   by id type %d: %ls (err %lu)\n", t, n, x == INVALID_HANDLE_VALUE ? er : 0);
    }
    CloseHandle(r); CloseHandle(h);
}
static LONGLONG ct(S p) { HANDLE h = open(p); FILE_BASIC_INFO i = {}; GetFileInformationByHandleEx(h, FileBasicInfo, &i, sizeof i); CloseHandle(h); return i.ChangeTime.QuadPart; }
int wmain(int c, wchar_t** v)
{
    S d = v[1], net = S(L"\\\\?\\UNC\\localhost\\") + d[0] + L"$" + d.substr(2), loc = L"\\\\?\\" + d; WCHAR root[] = {L'\\', L'\\', L'?', L'\\', d[0], L':', L'\\', 0};
    S nroot = S(L"\\\\?\\UNC\\localhost\\") + d[0] + L"$\\";
    CreateDirectoryW((loc + L"\\T").c_str(), 0);
    show(L"local", loc + L"\\T", root); show(L"net", net + L"\\T", nroot);
    FID f = {}; HANDLE h = open(loc + L"\\T"); GetFileInformationByHandleEx(h, (FILE_INFO_BY_HANDLE_CLASS)18, &f, sizeof f); CloseHandle(h);
    MoveFileW((loc + L"\\T").c_str(), (loc + L"\\T2").c_str()); HANDLE r = open(root);
    FILE_ID_DESCRIPTOR de = {sizeof de, (FILE_ID_TYPE)2}; memcpy(&de.ObjectId, f.id, 16); WCHAR n[1000] = L"";
    HANDLE x = OpenFileById(r, &de, FILE_READ_ATTRIBUTES, 7, 0, FILE_FLAG_BACKUP_SEMANTICS); if (x != INVALID_HANDLE_VALUE) GetFinalPathNameByHandleW(x, n, 1000, 0), CloseHandle(x);
    printf("renamed, found by id: %ls\n", n); RemoveDirectoryW((loc + L"\\T2").c_str());
    x = OpenFileById(r, &de, FILE_READ_ATTRIBUTES, 7, 0, FILE_FLAG_BACKUP_SEMANTICS); printf("removed, by id: %s err %lu\n", x == INVALID_HANDLE_VALUE ? "no" : "yes", GetLastError()); CloseHandle(r);
    for (int k = 0; k < 2; k++) {
        S b = k ? net : loc; int bad = 0, same = 0; LONGLONG least = MAXLONGLONG;
        for (int i = 0; i < 300; i++) {
            S t = b + L"\\t" + std::to_wstring(i); CreateDirectoryW(t.c_str(), 0); LONGLONG from = ct(t);
            CloseHandle(CreateFileW((b + L"\\f" + std::to_wstring(i)).c_str(), GENERIC_WRITE, 7, 0, CREATE_ALWAYS, 0, 0)); LONGLONG w = ct(b + L"\\f" + std::to_wstring(i));
            bad += w < from; same += w == from; if (w - from < least) least = w - from;
            RemoveDirectoryW(t.c_str()); DeleteFileW((b + L"\\f" + std::to_wstring(i)).c_str());
        }
        printf("%s: a file made after the folder has an older change time %d times of 300, the same %d times; least difference %lld x 100 ns\n", k ? "net" : "local", bad, same, least);
    }
    // how long a stuck thread keeps the process: not here, see hang.exe
    return 0;
}
