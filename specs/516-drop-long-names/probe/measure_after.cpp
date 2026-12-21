// Measurement after feature 516: the four cases of measure.cpp through the new shared reader
// (src/common/salclip.cpp compiled in), plus the Windows-limit boundary. Exit code = failed cases.
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "salunicode.h"
#include "salpath.h"
#include "salclip.h"

static BYTE* Block(const void* list, SIZE_T bytes, BOOL wide, SIZE_T* size)
{
    *size = sizeof(DROPFILES) + bytes;
    BYTE* b = (BYTE*)calloc(1, *size);
    ((DROPFILES*)b)->pFiles = sizeof(DROPFILES);
    ((DROPFILES*)b)->fWide = wide;
    memcpy(b + sizeof(DROPFILES), list, bytes);
    return b;
}

int main()
{
    int failed = 0;
    char* p;
    int n;
    SIZE_T size;
    // 1. narrow 400 bytes (a canary after the old char[MAX_PATH] was overwritten)
    {
        char list[402];
        memset(list, 'a', 400);
        memcpy(list, "C:\\", 3);
        list[400] = list[401] = 0;
        BYTE* b = Block(list, sizeof(list), FALSE, &size);
        int r = SalDropFilesFirstPathU8((DROPFILES*)b, size, CP_ACP, &p, &n);
        BOOL ok = r == SAL_DROPPATH_OK && strlen(p) == 400;
        printf("1 narrow 400 bytes: result %d, length %d, heap copy, nothing written to a fixed buffer: %s\n", r,
               ok ? (int)strlen(p) : -1, ok ? "PASS" : "FAIL");
        failed += !ok;
        free(p);
        free(b);
    }
    // 2. wide C:\T\ + 87 CJK
    {
        WCHAR list[100] = L"C:\\T\\";
        int k = (int)wcslen(list);
        for (int i = 0; i < 87; i++)
            list[k++] = 0x4E2D;
        list[k++] = 0;
        list[k++] = 0;
        BYTE* b = Block(list, k * sizeof(WCHAR), TRUE, &size);
        int r = SalDropFilesFirstPathU8((DROPFILES*)b, size, CP_ACP, &p, &n);
        WCHAR* back = r == 0 ? SalU8ToWAlloc(p) : NULL;
        BOOL ok = back != NULL && wcscmp(back, list) == 0 && strchr(p, '?') == NULL;
        printf("2 wide 87 CJK: result %d, %d UTF-8 bytes, round-trips to the dropped name: %s\n", r,
               r == 0 ? (int)strlen(p) : -1, ok ? "PASS" : "FAIL");
        failed += !ok;
        free(back);
        free(p);
        free(b);
    }
    // 3./4. wide 300 units (command line ignored it, the viewer cut it to 259)
    {
        WCHAR list[302];
        for (int i = 0; i < 300; i++)
            list[i] = L'c';
        memcpy(list, L"C:\\", 6);
        list[300] = list[301] = 0;
        BYTE* b = Block(list, sizeof(list), TRUE, &size);
        int r = SalDropFilesFirstPathU8((DROPFILES*)b, size, CP_ACP, &p, &n);
        BOOL ok = r == 0 && strlen(p) == 300;
        printf("3 wide 300 units: result %d, length %d: %s\n", r, ok ? (int)strlen(p) : -1, ok ? "PASS" : "FAIL");
        failed += !ok;
        free(p);
        free(b);
    }
    // boundary: 32,766 units taken, 32,767 refused
    {
        WCHAR* list = (WCHAR*)calloc(SAL_MAX_PATH_W + 2, sizeof(WCHAR));
        for (int i = 0; i < SAL_MAX_PATH_W - 1; i++)
            list[i] = L'e';
        BYTE* b = Block(list, (SAL_MAX_PATH_W + 1) * sizeof(WCHAR), TRUE, &size);
        int r1 = SalDropFilesFirstPathU8((DROPFILES*)b, size, CP_ACP, &p, &n);
        free(p);
        free(b);
        list[SAL_MAX_PATH_W - 1] = L'e';
        b = Block(list, (SAL_MAX_PATH_W + 2) * sizeof(WCHAR), TRUE, &size);
        int r2 = SalDropFilesFirstPathU8((DROPFILES*)b, size, CP_ACP, &p, &n);
        BOOL ok = r1 == SAL_DROPPATH_OK && r2 == SAL_DROPPATH_TOOLONG;
        printf("B 32,766 units -> %d, 32,767 units -> %d: %s\n", r1, r2, ok ? "PASS" : "FAIL");
        failed += !ok;
        free(b);
        free(list);
    }
    // malformed: offset into the header
    {
        const WCHAR list[] = L"C:\\x\0";
        BYTE* b = Block(list, sizeof(list), TRUE, &size);
        ((DROPFILES*)b)->pFiles = 4;
        ((DROPFILES*)b)->pt.x = 0x00410041; // the header reads as the name "AA" from offset 4
        int r = SalDropFilesFirstPathU8((DROPFILES*)b, size, CP_ACP, &p, &n);
        BOOL ok = r == SAL_DROPPATH_NONE;
        printf("M offset into the header -> %d: %s\n", r, ok ? "PASS" : "FAIL");
        failed += !ok;
        free(b);
    }
    // R4: does an edit cut text inserted beyond its limit? (the reason the command line checks first)
    {
        HWND e = CreateWindowExW(0, L"EDIT", L"", WS_POPUP | ES_AUTOHSCROLL, 0, 0, 100, 20, NULL, NULL, NULL, NULL);
        SendMessageW(e, EM_LIMITTEXT, 100, 0);
        SetWindowTextW(e, L"0123456789");
        SendMessageW(e, EM_SETSEL, 10, 10);
        WCHAR ins[201];
        for (int i = 0; i < 200; i++)
            ins[i] = L'x';
        ins[200] = 0;
        SendMessageW(e, EM_REPLACESEL, TRUE, (LPARAM)ins);
        int len = GetWindowTextLengthW(e);
        printf("R4 edit limit 100, text 10 + inserted 200 -> %d units (%s)\n", len,
               len < 210 ? "the edit CUT the inserted text" : "inserted whole");
        DestroyWindow(e);
    }
    printf("failed: %d\n", failed);
    return failed;
}
