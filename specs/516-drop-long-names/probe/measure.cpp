// Measurement of backlog item drop-onto-user-menu-bar-command-line-or-viewer-long-names at HEAD.
// The branches below are copied from the code at HEAD (toolbar5.cpp GetPathFromDataObject,
// editwnd.cpp GetNameFromDataObject, viewer3.cpp WM_DROPFILES); SalWToU8 is replaced by the
// equivalent strict CP_UTF8 conversion (0 when the buffer is too small).
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>

static int SalWToU8(const wchar_t* s, int l, char* buf, int size)
{
    return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s, l, buf, size, NULL, NULL);
}

static HGLOBAL MakeDrop(const void* name, int bytes, BOOL wide)
{
    int term = wide ? 4 : 2; // NUL + list terminator
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(DROPFILES) + bytes + term);
    DROPFILES* df = (DROPFILES*)GlobalLock(h);
    df->pFiles = sizeof(DROPFILES);
    df->fWide = wide;
    memcpy((char*)df + sizeof(DROPFILES), name, bytes);
    GlobalUnlock(h);
    return h;
}

struct Frame
{
    char path[MAX_PATH];
    char canary[64];
};

int main()
{
    // 1. user menu bar, narrow block, 400-byte name: strcpy(path, fileA) into char[MAX_PATH]
    {
        char nameA[401];
        memset(nameA, 'a', 400);
        memcpy(nameA, "C:\\", 3);
        nameA[400] = 0;
        HGLOBAL h = MakeDrop(nameA, 400, FALSE);
        DROPFILES* data = (DROPFILES*)GlobalLock(h);
        Frame f;
        strcpy(f.canary, "CANARY-INTACT");
        const char* fileA = ((char*)data) + data->pFiles;
        int l = (int)strlen(fileA);
        if (*(fileA + l + 1) == 0)
            memcpy(f.path, fileA, l + 1); // = strcpy(path, fileA) at HEAD
        printf("1 toolbar5 narrow 400 bytes: canary after copy = \"%.13s\" (%s)\n", f.canary,
               strncmp(f.canary, "CANARY-INTACT", 13) == 0 ? "intact" : "OVERWRITTEN");
        GlobalUnlock(h);
        GlobalFree(h);
    }
    // 2. user menu bar, wide block, 87 Chinese letters: UTF-8 does not fit -> CP_ACP fallback
    {
        wchar_t nameW[200] = L"C:\\T\\";
        int n = (int)wcslen(nameW);
        for (int i = 0; i < 87; i++)
            nameW[n++] = 0x4E2D; // U+4E2D
        nameW[n] = 0;
        char path[MAX_PATH];
        int l = (int)wcslen(nameW);
        if (SalWToU8(nameW, l + 1, path, MAX_PATH) == 0)
        {
            int wrote = WideCharToMultiByte(CP_ACP, 0, nameW, l + 1, path, MAX_PATH, NULL, NULL);
            path[wrote > 0 ? wrote - 1 : 0] = 0;
            printf("2 toolbar5 wide 87 CJK (%d units, %d UTF-8 bytes): fallback CP_ACP -> \"%.20s...\" (%d bytes)\n",
                   l, SalWToU8(nameW, l + 1, NULL, 0) - 1, path, (int)strlen(path));
        }
        else
            printf("2 toolbar5 wide: UTF-8 fitted\n");
    }
    // 3. command line, wide block of 300 units (ASCII): refused by l < MAX_PATH
    {
        wchar_t nameW[301];
        for (int i = 0; i < 300; i++)
            nameW[i] = L'b';
        memcpy(nameW, L"C:\\", 6);
        nameW[300] = 0;
        int l = (int)wcslen(nameW);
        printf("3 editwnd wide 300 units: accepted = %d\n", (l < MAX_PATH) ? 1 : 0);
    }
    // 4. viewer, WM_DROPFILES: DragQueryFileW into WCHAR[MAX_PATH] with a 300-unit name
    {
        wchar_t nameW[301];
        for (int i = 0; i < 300; i++)
            nameW[i] = L'c';
        memcpy(nameW, L"C:\\", 6);
        nameW[300] = 0;
        HGLOBAL h = MakeDrop(nameW, 600, TRUE);
        WCHAR pathW[MAX_PATH];
        UINT got = DragQueryFileW((HDROP)h, 0, pathW, MAX_PATH);
        UINT need = DragQueryFileW((HDROP)h, 0, NULL, 0);
        printf("4 viewer3 DragQueryFileW: real length %u, returned %u, buffer holds %d units (cut = %s)\n",
               need, got, (int)wcslen(pathW), wcslen(pathW) < need ? "YES" : "no");
        GlobalFree(h);
    }
    return 0;
}
