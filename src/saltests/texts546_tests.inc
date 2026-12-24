// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 546: texts of the user interface are UTF-8 and are shown with the wide functions (saltextu8.h):
//   (1) the decoding - UTF-8 first, a letter torn by a length limit is left out, else the code page;
//   (2) a text shown by a helper comes back from the window letter for letter, whatever the code page;
//       the code-page call that was there before loses it (negative control);
//   (3) a window with a code-page procedure over it gets the text by the registered message;
//   (4) the texts from Windows (dates, separators, errors) and the filters of the file dialogs;
//   (5) the numbers in the tight buffers: a cut never leaves half a letter.

// this program links the core's functions of the same names (salunicode.cpp): the plug-ins' ones get other names
#define SalGetLocaleInfoU8 Plug546GetLocaleInfoU8
#define SalGetDateFormatU8 Plug546GetDateFormatU8
#define SalGetTimeFormatU8 Plug546GetTimeFormatU8
#include "../common/saltextu8.h"
#undef SalGetLocaleInfoU8
#undef SalGetDateFormatU8
#undef SalGetTimeFormatU8

// Czech, Cyrillic, Chinese, Japanese and a letter outside the BMP: no code page has them all
#define TXT546_U8 "Zm\xC4\x9Bnit \xD0\x98\xD0\xB7 \xE4\xB8\xAD\xE6\x96\x87 \xE3\x81\x82 \xF0\x9F\x98\x80"
#define TXT546_W L"Zm\x011Bnit \x0418\x0437 \x4E2D\x6587 \x3042 \xD83D\xDE00"

static WNDPROC Txt546OldProc = NULL;
static LRESULT CALLBACK Txt546CodePageProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == SalSetTextWMessage())
        return SalOnSetTextW(Txt546OldProc, hWnd, wParam, lParam);
    return CallWindowProcA(Txt546OldProc, hWnd, msg, wParam, lParam);
}

// the text a control holds, read by the UTF-16 procedure of its class, not through the procedures over it
static int Txt546Stored(HWND hWnd, WCHAR* buf, int size)
{
    WCHAR name[100];
    WNDCLASSW w;
    buf[0] = 0;
    if (GetClassNameW(hWnd, name, _countof(name)) == 0 || !GetClassInfoW(NULL, name, &w))
        return 0;
    return (int)CallWindowProcW(w.lpfnWndProc, hWnd, WM_GETTEXT, size, (LPARAM)buf);
}

static INT_PTR CALLBACK Texts546DlgProc(HWND, UINT msg, WPARAM, LPARAM)
{
    return msg == WM_INITDIALOG;
}

static void TestTexts546()
{
    // ---- (1) decoding ----
    {
        CSalShownText t(TXT546_U8);
        CHECK(wcscmp(t.Text, TXT546_W) == 0 && t.Len == (int)wcslen(TXT546_W));
        CSalShownText none(NULL), empty("");
        CHECK(none.Text[0] == 0 && none.Len == 0 && empty.Text[0] == 0 && empty.Len == 0);
        CSalShownText part("abcdef", 3);
        CHECK(part.Len == 3 && wcscmp(part.Text, L"abc") == 0);
        CSalShownText partU8("\xC4\x9B\xC4\x9B", 2); // the length is in bytes
        CHECK(partU8.Len == 1 && wcscmp(partU8.Text, L"\x011B") == 0);
        // every cut of the text: a prefix of the letters, never '?' or a letter of the code page
        const char* all = TXT546_U8;
        for (int cut = 0; cut <= (int)strlen(all); cut++)
        {
            CSalShownText c(all, cut);
            BOOL ok = c.Len <= (int)wcslen(TXT546_W) && wcsncmp(c.Text, TXT546_W, c.Len) == 0;
            CHECK(ok || cut == 3); // 3 = "Zm" and one lone first byte: nothing says it is UTF-8 yet
        }
        // a text of an older plug-in in the code page
        WCHAR w[32];
        MultiByteToWideChar(CP_ACP, 0, "Fichier utilis\xE9", -1, w, _countof(w));
        CSalShownText old("Fichier utilis\xE9");
        CHECK(wcscmp(old.Text, w) == 0);
        // long, not ASCII at its end only: the stack part is left
        char longText[1000];
        memset(longText, 'a', sizeof(longText));
        strcpy_s(longText + 900, sizeof(longText) - 900, "\xC4\x9B");
        CSalShownText l(longText);
        CHECK(l.Len == 901 && l.Text[900] == 0x011B && l.Text[901] == 0);
        CSalShownItemText callback(LPSTR_TEXTCALLBACKA), nullItem(NULL), item("a");
        CHECK(callback.Item == LPSTR_TEXTCALLBACKW && nullItem.Item == NULL && wcscmp(item.Item, L"a") == 0);
    }
    // ---- (2) windows ----
    HWND parent = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 100, 100, NULL, NULL, GetModuleHandleW(NULL), NULL);
    CHECK(parent != NULL);
    WCHAR got[200];
    char gotU8[400];
    {
        HWND edit = SalCreateWindowExU8(0, "EDIT", TXT546_U8, WS_CHILD, 0, 0, 10, 10, parent, NULL, GetModuleHandleW(NULL), NULL);
        CHECK(GetWindowTextW(edit, got, _countof(got)) > 0 && wcscmp(got, TXT546_W) == 0);
        SalSetWindowTextU8(edit, "x");
        SalSetWindowTextU8(edit, TXT546_U8);
        CHECK(GetWindowTextW(edit, got, _countof(got)) > 0 && wcscmp(got, TXT546_W) == 0);
        // the call that was there before (negative control): not the text, except under the UTF-8 code page
        SendMessageA(edit, WM_SETTEXT, 0, (LPARAM)TXT546_U8);
        GetWindowTextW(edit, got, _countof(got));
        CHECK((wcscmp(got, TXT546_W) == 0) == (GetACP() == CP_UTF8));
        // data in the code page: always the code page, also when the bytes are valid UTF-8
        SalSetWindowTextCp(edit, "\xC4\x9B");
        WCHAR cp[10];
        MultiByteToWideChar(CP_ACP, 0, "\xC4\x9B", -1, cp, _countof(cp));
        GetWindowTextW(edit, got, _countof(got));
        CHECK(wcscmp(got, cp) == 0);
        char back[10];
        CHECK(SalGetWindowTextCp(edit, back, _countof(back)) == 2 && strcmp(back, "\xC4\x9B") == 0);
        DestroyWindow(edit);

        HWND combo = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST, 0, 0, 100, 100, parent, NULL, GetModuleHandleW(NULL), NULL);
        CHECK(SalSendTextU8(combo, CB_ADDSTRING, 0, "a") == 0 && SalSendTextU8(combo, CB_ADDSTRING, 0, TXT546_U8) == 1);
        CHECK(SendMessageW(combo, CB_GETLBTEXT, 1, (LPARAM)got) > 0 && wcscmp(got, TXT546_W) == 0);
        CHECK(SalSendTextU8(combo, CB_SELECTSTRING, (WPARAM)-1, TXT546_U8) == 1);
        DestroyWindow(combo);

        HMODULE comctl = LoadLibraryW(L"comctl32.dll");
        void(WINAPI * init)() = (void(WINAPI*)())GetProcAddress(comctl, "InitCommonControls");
        CHECK(init != NULL);
        if (init != NULL)
            init();
        HWND lv = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | LVS_REPORT, 0, 0, 100, 100, parent, NULL, GetModuleHandleW(NULL), NULL);
        CHECK(lv != NULL);
        LVCOLUMNA col = {0};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        col.cx = 50;
        col.pszText = (LPSTR)TXT546_U8;
        CHECK(SalListViewInsertColumnU8(lv, 0, &col) == 0);
        col.iSubItem = 1;
        CHECK(SalListViewInsertColumnU8(lv, 1, &col) == 1);
        LVCOLUMNW colW = {0};
        colW.mask = LVCF_TEXT;
        colW.pszText = got;
        colW.cchTextMax = _countof(got);
        got[0] = 0;
        CHECK(SendMessageW(lv, LVM_GETCOLUMNW, 1, (LPARAM)&colW) && wcscmp(got, TXT546_W) == 0);
        LVITEMA it = {0};
        it.mask = LVIF_TEXT | LVIF_PARAM;
        it.lParam = 546;
        it.pszText = (LPSTR) "a";
        CHECK(SalListViewInsertItemU8(lv, &it) == 0);
        SalListViewSetItemTextU8(lv, 0, 1, TXT546_U8);
        SalListViewGetItemTextU8(lv, 0, 1, gotU8, _countof(gotU8));
        CHECK(strcmp(gotU8, TXT546_U8) == 0);
        SalListViewGetItemTextU8(lv, 0, 1, gotU8, 5); // room for "Zm" and half of a two-byte letter + 1
        CHECK(strcmp(gotU8, "Zm\xC4\x9B") == 0);
        SalListViewGetItemTextU8(lv, 0, 1, gotU8, 4);
        CHECK(strcmp(gotU8, "Zm") == 0); // the letter does not fit: whole letters only
        DestroyWindow(lv);

        HMENU menu = CreatePopupMenu();
        CHECK(SalAppendMenuU8(menu, MF_STRING, 1, TXT546_U8));
        CHECK(GetMenuStringW(menu, 0, got, _countof(got), MF_BYPOSITION) > 0 && wcscmp(got, TXT546_W) == 0);
        MENUITEMINFOA mi = {0};
        mi.cbSize = sizeof(mi);
        mi.fMask = MIIM_TYPE | MIIM_ID;
        mi.fType = MFT_STRING;
        mi.wID = 2;
        mi.dwTypeData = (LPSTR)TXT546_U8;
        CHECK(SalInsertMenuItemInfoU8(menu, 1, TRUE, &mi));
        CHECK(GetMenuStringW(menu, 2, got, _countof(got), MF_BYCOMMAND) > 0 && wcscmp(got, TXT546_W) == 0);
        CHECK(SalAppendMenuU8(menu, MF_SEPARATOR, 0, NULL) && GetMenuItemCount(menu) == 3);
        DestroyMenu(menu);
    }
    // ---- (3) a code-page procedure over the control ----
    {
        static const WCHAR* const classes[] = {L"STATIC", L"BUTTON", L"EDIT"};
        for (int i = 0; i < _countof(classes); i++)
        {
            HWND st = CreateWindowExW(0, classes[i], L"", WS_CHILD | (i == 2 ? ES_MULTILINE : 0), 0, 0, 10, 10, parent, NULL, GetModuleHandleW(NULL), NULL);
            Txt546OldProc = (WNDPROC)SetWindowLongPtrA(st, GWLP_WNDPROC, (LONG_PTR)Txt546CodePageProc);
            CHECK(!IsWindowUnicode(st));
            CHECK(SalSetWindowTextU8(st, TXT546_U8));
            // what the control holds: the stored text, not read through the code page of the subclass
            got[0] = 0;
            CHECK(Txt546Stored(st, got, _countof(got)) > 0 && wcscmp(got, TXT546_W) == 0);
            // without the message the subclass takes the text through the code page (negative control)
            SetWindowTextW(st, TXT546_W);
            Txt546Stored(st, got, _countof(got));
            CHECK((wcscmp(got, TXT546_W) == 0) == (GetACP() == CP_UTF8));
            DestroyWindow(st);
        }
    }
    // ---- drawing: the width of the text is the width of its letters ----
    {
        HDC dc = CreateCompatibleDC(NULL);
        SIZE u8 = {0}, w = {0};
        CHECK(SalGetTextExtentPoint32U8(dc, TXT546_U8, (int)strlen(TXT546_U8), &u8));
        CHECK(GetTextExtentPoint32W(dc, TXT546_W, (int)wcslen(TXT546_W), &w) && u8.cx == w.cx && u8.cx > 0);
        DeleteDC(dc);
    }
    DestroyWindow(parent);
    // ---- (4) texts from Windows, filters ----
    {
        SYSTEMTIME st = {2026, 9, 3, 23, 12, 34, 56, 0};
        LCID cs = MAKELCID(MAKELANGID(LANG_CZECH, SUBLANG_DEFAULT), SORT_DEFAULT);
        WCHAR dW[100];
        char d[300];
        int n = GetDateFormatW(cs, 0, &st, L"dddd d. MMMM yyyy", dW, _countof(dW));
        int m = Plug546GetDateFormatU8(cs, 0, &st, "dddd d. MMMM yyyy", d, _countof(d));
        CHECK(n > 0 && m == (int)strlen(d) + 1);
        CHECK(wcscmp(CSalShownText(d).Text, dW) == 0 && strstr(d, "st\xC5\x99" "eda") != NULL);
        CHECK(Plug546GetDateFormatU8(cs, 0, &st, "dddd d. MMMM yyyy", d, 5) == 0); // does not fit: refused, not cut
        LCID ru = MAKELCID(MAKELANGID(LANG_RUSSIAN, SUBLANG_DEFAULT), SORT_DEFAULT);
        CHECK(Plug546GetDateFormatU8(ru, 0, &st, "MMMM", d, _countof(d)) > 0 && (unsigned char)d[0] >= 0xD0 && strchr(d, '?') == NULL);
        CHECK(Plug546GetTimeFormatU8(cs, 0, &st, NULL, d, _countof(d)) > 0 && strstr(d, "34") != NULL);
        CHECK(Plug546GetLocaleInfoU8(cs, LOCALE_SDAYNAME3, d, _countof(d)) > 0 && strcmp(d, "st\xC5\x99" "eda") == 0);

        char core[300]; // the core's functions give the same
        CHECK(SalGetDateFormatU8(cs, 0, &st, "dddd d. MMMM yyyy", core, _countof(core)) == m && strcmp(core, d) != 0);
        CHECK(Plug546GetDateFormatU8(cs, 0, &st, "dddd d. MMMM yyyy", d, _countof(d)) == m && strcmp(core, d) == 0);
        CHECK(SalGetLocaleInfoU8(ru, LOCALE_SMONTHNAME9, core, _countof(core)) == Plug546GetLocaleInfoU8(ru, LOCALE_SMONTHNAME9, d, _countof(d)) &&
              strcmp(core, d) == 0);

        char f[100];
        memset(f, 1, sizeof(f));
        SalFileFilterU8("V\xC5\xA1" "e|*.*|", f, _countof(f));
        CHECK(memcmp(f, "V\xC5\xA1" "e\0*.*\0\0", 11) == 0);

        int len = SalSystemErrorTextU8(ERROR_FILE_NOT_FOUND, d, _countof(d));
        CHECK(len > 0 && len == (int)strlen(d) && MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, d, -1, NULL, 0) > 0);
        CHECK(SalSystemErrorTextU8(0x2FFFFFF1, d, _countof(d)) >= 0 && strlen(d) < _countof(d));
        for (int size = 1; size < 30; size++) // tight buffers: terminated, whole letters
        {
            memset(d, 'x', sizeof(d));
            SalSystemErrorTextU8(ERROR_ACCESS_DENIED, d, size);
            CHECK((int)strnlen(d, sizeof(d)) < size && SalShownTornTail(d, (int)strlen(d)) == 0);
        }
    }

    // ---- a copy into a buffer of a fixed size ----
    {
        char name[8];
        SalCopyTextU8(name, _countof(name), "abc");
        CHECK(strcmp(name, "abc") == 0);
        SalCopyTextU8(name, _countof(name), "1234567");
        CHECK(strcmp(name, "1234567") == 0);
        for (int size = 1; size <= 8; size++) // whole letters of two and three bytes
        {
            memset(name, 'x', sizeof(name));
            SalCopyTextU8(name, size, "\xC4\x9B\xE6\x97\xA5\xC5\x99\xC4\x9B");
            int want = size <= 2 ? 0 : size <= 5 ? 2 : size <= 7 ? 5 : 7;
            CHECK((int)strlen(name) == want);
        }
    }
    // ---- the title of a dialog template ----
    {
        // DLGTEMPLATE: 9 words, no menu, no class, the title
        WORD plain[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, /*menu*/ 0, /*class*/ 0, L'Z', L'm', 0x011B, 0x65E5, 0, 8, 0};
        const WCHAR* t = SalDialogTemplateTitle(plain, sizeof(plain));
        CHECK(t != NULL && wcscmp(t, L"Zm\x011B\x65E5") == 0);
        // DLGTEMPLATEEX: 13 words, a menu by number, a class by name
        WORD ex[] = {1, 0xFFFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, /*menu*/ 0xFFFF, 101, /*class*/ L'C', L'x', 0, 0x011B, 0, 8, 0, 0, 0};
        t = SalDialogTemplateTitle(ex, sizeof(ex));
        CHECK(t != NULL && wcscmp(t, L"\x011B") == 0);
        // no title
        WORD none[] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0};
        CHECK(SalDialogTemplateTitle(none, sizeof(none)) == NULL);
        // damaged: every shorter size gives nothing or the whole title, and reads nothing behind the end
        for (size_t size = 0; size < sizeof(plain); size++)
        {
            t = SalDialogTemplateTitle(plain, size);
            CHECK(size >= 16 * sizeof(WORD) ? t == (const WCHAR*)(plain + 11) : t == NULL);
        }
        CHECK(SalDialogTemplateTitle(NULL, 100) == NULL);
        WORD open[] = {1, 0xFFFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFFFF};
        CHECK(SalDialogTemplateTitle(open, sizeof(open)) == NULL);
    }
    // ---- the title of a real code-page dialog: stored whole, read back whole (the core has the same code in winlib.cpp) ----
    {
        DWORD style = WS_POPUP | WS_CAPTION;
        alignas(4) WORD dt[] = {LOWORD(style), HIWORD(style), 0, 0, 0, 0, 0, 50, 50, /*menu*/ 0, /*class*/ 0, L'Z', L'm', 0x011B, 0x0436, 0x65E5, 0, 0};
        const WCHAR* want = SalDialogTemplateTitle(dt, sizeof(dt));
        const char* wantU8 = "Zm\xC4\x9B\xD0\xB6\xE6\x97\xA5";
        HWND dlg = CreateDialogIndirectParamA(GetModuleHandleW(NULL), (LPCDLGTEMPLATEA)dt, NULL, Texts546DlgProc, 0);
        CHECK(dlg != NULL && !IsWindowUnicode(dlg) && want != NULL);
        // what Windows makes of the title (negative control): it went through the code page
        InternalGetWindowText(dlg, got, _countof(got));
        CHECK((wcscmp(got, want) == 0) == (GetACP() == CP_UTF8));
        DefWindowProcW(dlg, WM_SETTEXT, 0, (LPARAM)want); // as SalDialogTitleFromTemplate does
        InternalGetWindowText(dlg, got, _countof(got));
        CHECK(wcscmp(got, want) == 0);
        GetWindowTextW(dlg, got, _countof(got)); // the read that was used before (negative control)
        CHECK((wcscmp(got, want) == 0) == (GetACP() == CP_UTF8));
        CHECK(SplGetWindowTextU8(dlg, gotU8, _countof(gotU8)) == (int)strlen(wantU8) && strcmp(gotU8, wantU8) == 0);
        WCHAR longTitle[1001]; // longer than the first buffer
        wmemset(longTitle, 0x0436, 1000);
        longTitle[1000] = 0;
        DefWindowProcW(dlg, WM_SETTEXT, 0, (LPARAM)longTitle);
        char* all = SplGetWindowTextU8Alloc(dlg);
        InternalGetWindowText(dlg, longTitle, _countof(longTitle));
        CHECK(all != NULL && strlen(all) == 2 * wcslen(longTitle) && wcslen(longTitle) > 255);
        free(all);
        DestroyWindow(dlg);
    }
}
