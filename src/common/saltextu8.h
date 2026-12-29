// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saltextu8.h (feature 546)
//
// Showing a text of the program: windows, dialogs, lists, trees, menus, message
// boxes and drawing. Contract: specs/546-loadstr-ui-letters/contracts/text-contract.md.
//
// Texts are UTF-8 (LoadStrU8 of the core and of the plug-ins, names, GetErrorText).
// Every function here takes the arguments of the Windows function it stands for,
// makes the text UTF-16 and calls the wide function, so no letter passes the
// system code page. A text that is not UTF-8 is read in the code page: plug-ins
// built for older versions give such texts. A UTF-8 text whose last letter was
// torn by a length limit is shown without that letter.
//
// Used by the core (decoding of salunicode.h) and by plug-ins (splunicode.h);
// header-only. A text pointer that is no text (NULL, LPSTR_TEXTCALLBACK, the bitmap
// of a menu item) is passed on as it is.
//
//*****************************************************************************

#include <windows.h>
#include <commctrl.h>
#include <stdlib.h>
#include <string.h>
#ifdef INSIDE_SALAMANDER
#include "salunicode.h"
#include "winlib.h"
#else
#include "../plugins/shared/splunicode.h"
#include "salwintext.h"
#endif
#include "saluifont.h" // feature 570: the size of the text of a dialog

// ---------------------------------------------------------------- decoding

// a literal of the source with a letter outside ASCII ("Copyright (c)") as UTF-8 text: a plain literal is
// compiled in the code page of the computer that builds, and one such letter makes a composed text code-page text
#define SAL_U8_LITERAL(text) ((const char*)u8"" text)

// how many bytes at the end of 'text' are a letter torn by a length limit: 0 when there is none, or when nothing
// says that the text is UTF-8 (a code-page text may end with one byte >= 0xC0: "Fichier utilis<E9>")
inline int SalShownTornTail(const char* text, int len)
{
    int back = 1;
    while (back <= 3 && back <= len && ((unsigned char)text[len - back] & 0xC0) == 0x80)
        back++;
    if (back > 3 || back > len)
        return 0;
    unsigned char lead = (unsigned char)text[len - back];
    int need = lead >= 0xC2 && lead <= 0xDF ? 2 : (lead & 0xF0) == 0xE0 ? 3
                                              : lead >= 0xF0 && lead <= 0xF4 ? 4
                                                                             : 0;
    if (need == 0 || back >= need)
        return 0;
    if (back >= 2)
        return back;
    for (int i = 0; i < len - back; i++) // a lone first byte: only after other letters that are UTF-8
        if ((unsigned char)text[i] >= 0x80)
            return back;
    return 0;
}

// copies a UTF-8 text of the program into a buffer of a fixed size (the name of a column); a longer one ends with a
// whole letter
inline void SalCopyTextU8(char* buf, int bufSize, const char* text)
{
    size_t len = strlen(text);
    if (len >= (size_t)bufSize)
    {
        len = (size_t)bufSize - 1;
        while (len > 0 && ((unsigned char)text[len] & 0xC0) == 0x80)
            len--;
    }
    memcpy(buf, text, len);
    buf[len] = 0;
}

// strictly UTF-8 (WTF-8) -> UTF-16, terminated, malloc'd; NULL = it is not UTF-8, or low memory
inline WCHAR* SalShownStrictAlloc(const char* text, int len, int* outLen)
{
#ifdef INSIDE_SALAMANDER
    WCHAR* w = SalU8ToWAlloc(text, len);
#else
    char* copy = (char*)malloc((size_t)len + 1);
    if (copy == NULL)
        return NULL;
    memcpy(copy, text, len);
    copy[len] = 0;
    WCHAR* w = SplU8ToWAlloc(copy);
    free(copy);
#endif
    if (w != NULL)
        *outLen = (int)wcslen(w);
    return w;
}

// 'text' ('len' bytes, -1 = terminated) as UTF-16, terminated; free(). NULL only for low memory
inline WCHAR* SalShownTextAlloc(const char* text, int len, int* outLen)
{
    *outLen = 0;
    if (text == NULL)
        text = "";
    if (len < 0)
        len = (int)strlen(text);
    if (len == 0)
        return (WCHAR*)calloc(1, sizeof(WCHAR));
    WCHAR* w = SalShownStrictAlloc(text, len, outLen);
    if (w != NULL)
        return w;
    int torn = SalShownTornTail(text, len);
    if (torn > 0)
    {
        if (torn == len)
            return (WCHAR*)calloc(1, sizeof(WCHAR));
        w = SalShownStrictAlloc(text, len - torn, outLen);
        if (w != NULL)
            return w;
    }
#ifdef INSIDE_SALAMANDER
    return SalTextToWDisplayAlloc(text, len, outLen);
#else
    int n = MultiByteToWideChar(CP_ACP, 0, text, len, NULL, 0);
    w = (WCHAR*)calloc((size_t)(n > 0 ? n : 0) + 1, sizeof(WCHAR));
    if (w != NULL && n > 0)
        *outLen = MultiByteToWideChar(CP_ACP, 0, text, len, w, n);
    return w;
#endif
}

// the text for one call: on the stack when it is short and ASCII, else on the heap. Text is never NULL;
// with low memory it is empty
class CSalShownText
{
public:
    WCHAR* Text;
    int Len;

    explicit CSalShownText(const char* text, int len = -1)
    {
        Text = Stack;
        Len = 0;
        Stack[0] = 0;
        if (text == NULL || len == 0)
            return;
        int i = 0;
        for (; i < _countof(Stack) - 1 && (len < 0 ? text[i] != 0 : i < len) && (unsigned char)text[i] < 0x80; i++)
            Stack[i] = (WCHAR)text[i];
        if (len < 0 ? text[i] == 0 : i == len)
        {
            Stack[i] = 0;
            Len = i;
            return;
        }
        Stack[0] = 0;
        WCHAR* heap = SalShownTextAlloc(text, len, &Len);
        if (heap != NULL)
            Text = heap;
        else
            Len = 0;
    }
    ~CSalShownText()
    {
        if (Text != Stack)
            free(Text);
    }

private:
    WCHAR Stack[256];
    CSalShownText(const CSalShownText&) = delete;
    CSalShownText& operator=(const CSalShownText&) = delete;
};

// as CSalShownText for a structure's text: NULL and LPSTR_TEXTCALLBACK stay what they are
class CSalShownItemText : public CSalShownText
{
public:
    WCHAR* Item;
    explicit CSalShownItemText(const char* text) : CSalShownText(SalIsText(text) ? text : NULL)
    {
        Item = SalIsText(text) ? Text : (WCHAR*)text;
    }

private:
    static BOOL SalIsText(const char* text) { return text != NULL && text != LPSTR_TEXTCALLBACKA; }
};

// ---------------------------------------------------------------- windows

// A window that a code-page procedure subclasses (the program's static text and button, any CWindow of a
// plug-in over a control) gets SetWindowTextW through the code page. It is asked by this message first:
// wParam = SAL_SETTEXTW_MAGIC, lParam = the UTF-16 text; it answers SAL_SETTEXTW_DONE when it took the text
#define SAL_SETTEXTW_MAGIC 0x54435457 // 'TCTW'
#define SAL_SETTEXTW_DONE 0x54435458

inline UINT SalSetTextWMessage()
{
    static UINT msg = RegisterWindowMessageW(L"TandemCommander SetTextW");
    return msg;
}

// the UTF-16 procedure of a control of Windows whose code-page procedure is 'proc' (what SetWindowLongPtrA gives
// for a control of user32: UTF-16 text given to it would end after its first letter); else 'proc' itself
inline WNDPROC SalWideProcOfControl(HWND hWnd, WNDPROC proc)
{
    WCHAR name[256];
    char nameA[256];
    WNDCLASSA a;
    WNDCLASSW w;
    if (GetClassNameW(hWnd, name, _countof(name)) > 0 && GetClassNameA(hWnd, nameA, _countof(nameA)) > 0 &&
        GetClassInfoA(NULL, nameA, &a) && a.lpfnWndProc == proc && GetClassInfoW(NULL, name, &w) && w.lpfnWndProc != NULL)
        return w.lpfnWndProc;
    return proc;
}

// for the procedure of such a window: 'defWndProc' is the procedure it subclasses. Passes the text on to a
// further subclass below it, else to the control itself
inline LRESULT SalOnSetTextW(WNDPROC defWndProc, HWND hWnd, WPARAM wParam, LPARAM lParam)
{
    if (wParam != SAL_SETTEXTW_MAGIC)
        return 0;
    if (defWndProc == NULL || defWndProc == DefWindowProcA || defWndProc == DefWindowProcW)
        DefWindowProcW(hWnd, WM_SETTEXT, 0, lParam);
    else
    {
        defWndProc = SalWideProcOfControl(hWnd, defWndProc);
        if (CallWindowProcW(defWndProc, hWnd, SalSetTextWMessage(), wParam, lParam) != SAL_SETTEXTW_DONE)
            CallWindowProcW(defWndProc, hWnd, WM_SETTEXT, 0, lParam);
    }
    return SAL_SETTEXTW_DONE;
}

// a child window with a code-page procedure of this process: TRUE = it took the whole text
inline BOOL SalSetChildTextW(HWND hWnd, const WCHAR* text)
{
    if (hWnd == NULL || IsWindowUnicode(hWnd) || (GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_CHILD) == 0)
        return FALSE;
    DWORD pid = 0;
    GetWindowThreadProcessId(hWnd, &pid);
    return pid == GetCurrentProcessId() && SalSetTextWMessage() != 0 &&
           SendMessageW(hWnd, SalSetTextWMessage(), SAL_SETTEXTW_MAGIC, (LPARAM)text) == SAL_SETTEXTW_DONE;
}

#ifndef INSIDE_SALAMANDER // the core has these in winlib.h

inline BOOL SalSetWindowTextU8(HWND hWnd, const char* text)
{
    CSalShownText w(text);
    return SalSetChildTextW(hWnd, w.Text) || SplSetWindowTitleW(hWnd, w.Text);
}

inline BOOL SalSetDlgItemTextU8(HWND dlg, int id, const char* text)
{
    return SalSetWindowTextU8(GetDlgItem(dlg, id), text);
}

#endif // INSIDE_SALAMANDER

// CreateWindowEx; a class registered by RegisterClassA stays a code-page one (its title is corrected)
inline HWND SalCreateWindowExU8(DWORD exStyle, const char* className, const char* title, DWORD style, int x, int y,
                                int width, int height, HWND parent, HMENU menu, HINSTANCE instance, void* param)
{
    CSalShownText w(title);
    HWND hWnd;
    if (IS_INTRESOURCE(className))
        hWnd = CreateWindowExW(exStyle, (LPCWSTR)className, title != NULL ? w.Text : NULL, style, x, y, width, height, parent,
                               menu, instance, param);
    else
    {
        CSalShownText cls(className);
        hWnd = CreateWindowExW(exStyle, cls.Text, title != NULL ? w.Text : NULL, style, x, y, width, height, parent, menu,
                               instance, param);
    }
    if (hWnd != NULL && w.Len > 0 && !IsWindowUnicode(hWnd)) // the class took the title through the code page
    {
        for (const char* s = title; *s != 0; s++)
            if ((unsigned char)*s >= 0x80)
            {
                SalSetWindowTextU8(hWnd, title);
                break;
            }
    }
    return hWnd;
}

// ---------------------------------------------------------------- titles of dialogs

// the title in a dialog template (DLGTEMPLATE or DLGTEMPLATEEX, 'size' bytes); NULL when it has none or is damaged
inline const WCHAR* SalDialogTemplateTitle(const void* dlgTemplate, size_t size)
{
    const WORD* w = (const WORD*)dlgTemplate;
    size_t count = size / sizeof(WORD), i;
    if (w == NULL || count < 9)
        return NULL;
    i = w[0] == 1 && w[1] == 0xFFFF ? 13 : 9; // the fixed part: 26 bytes, 18 bytes
    for (int field = 0; field < 2; field++)   // the menu and the class: nothing, a number, or a name
    {
        if (i >= count)
            return NULL;
        if (w[i] == 0xFFFF)
            i += 2;
        else
        {
            while (i < count && w[i] != 0)
                i++;
            i++;
        }
    }
    for (size_t end = i; end < count; end++)
        if (w[end] == 0)
            return end > i ? (const WCHAR*)(w + i) : NULL;
    return NULL;
}

// Windows gives a dialog made by the code-page functions (DialogBoxParamA, CreateDialogParamA, a property page) its
// title through the code page: "Zmenit atributy" under 1252, though the template and the texts of its controls are
// UTF-16. Called first in WM_INITDIALOG: stores the title of the template 'resID' as it is written there
inline void SalDialogTitleFromTemplate(HWND dlg, HINSTANCE module, int resID)
{
    if (dlg == NULL || module == NULL || resID == 0 || IsWindowUnicode(dlg))
        return;
    HRSRC res = FindResourceW(module, MAKEINTRESOURCEW(resID), (LPCWSTR)RT_DIALOG);
    HGLOBAL data = res != NULL ? LoadResource(module, res) : NULL;
    const WCHAR* title = data != NULL ? SalDialogTemplateTitle(LockResource(data), SizeofResource(module, res)) : NULL;
    if (title == NULL)
        return;
    for (const WCHAR* s = title; *s != 0; s++)
        if (*s >= 0x80)
        {
            DefWindowProcW(dlg, WM_SETTEXT, 0, (LPARAM)title); // SetWindowTextW would pass the code page again
            break;
        }
}

struct CSalDialogStart
{
    DLGPROC Proc;
    LPARAM Param;
    HINSTANCE Module;
    int ResID;
};

inline INT_PTR CALLBACK SalDialogStartProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg != WM_INITDIALOG)
        return FALSE;
    CSalDialogStart start = *(const CSalDialogStart*)lParam;
    SalDialogTitleFromTemplate(dlg, start.Module, start.ResID);
    SetWindowLongPtr(dlg, DWLP_DLGPROC, (LONG_PTR)start.Proc);
    return start.Proc(dlg, msg, wParam, start.Param);
}

// DialogBoxParam and CreateDialogParam with the whole title; 'proc' gets the messages from WM_INITDIALOG on
inline INT_PTR SalDialogBoxParamU8(HINSTANCE module, int resID, HWND parent, DLGPROC proc, LPARAM param)
{
    CSalDialogStart start = {proc, param, module, resID};
    CSalUiTemplate dlg(module, resID, parent); // feature 570: the text size of Windows
    if (dlg.Get() == NULL)
        return -1;
    return DialogBoxIndirectParam(module, dlg.Get(), parent, SalDialogStartProc, (LPARAM)&start);
}

inline HWND SalCreateDialogParamU8(HINSTANCE module, int resID, HWND parent, DLGPROC proc, LPARAM param)
{
    CSalDialogStart start = {proc, param, module, resID};
    CSalUiTemplate dlg(module, resID, parent);
    if (dlg.Get() == NULL)
        return NULL;
    return CreateDialogIndirectParam(module, dlg.Get(), parent, SalDialogStartProc, (LPARAM)&start);
}

// MessageBox of Windows (the program's own is SalMessageBox)
inline int SalWinMessageBoxU8(HWND parent, const char* text, const char* caption, UINT type)
{
    CSalShownText t(text), c(caption);
    return MessageBoxW(parent, t.Text, caption != NULL ? c.Text : NULL, type);
}

// a message whose lParam is a text to show or to look for: LB_ADDSTRING, LB_INSERTSTRING, LB_FINDSTRING..., CB_ADDSTRING, ...
inline LRESULT SalSendTextU8(HWND hWnd, UINT msg, WPARAM wParam, const char* text)
{
    CSalShownText w(text);
    return SendMessageW(hWnd, msg, wParam, (LPARAM)w.Text);
}

inline LRESULT SalSendDlgItemTextU8(HWND dlg, int id, UINT msg, WPARAM wParam, const char* text)
{
    return SalSendTextU8(GetDlgItem(dlg, id), msg, wParam, text);
}

// Data kept in the ANSI code page (a stored setting, a comment of an archive, lines of a listing) that is shown
// and read back in the code page (SalGetWindowTextCp): always the code page, never taken for UTF-8 - text that
// happens to be valid UTF-8 would come back changed. Never for a text of the program (LoadStrU8).
inline void SalSetWindowTextCp(HWND hWnd, const char* text)
{
    SendMessageA(hWnd, WM_SETTEXT, 0, (LPARAM)text); // code-page text: data in the code page, see above
}

inline LRESULT SalSendDlgItemTextCp(HWND dlg, int id, UINT msg, WPARAM wParam, const char* text)
{
    return SendMessageA(GetDlgItem(dlg, id), msg, wParam, (LPARAM)text); // code-page text: data in the code page
}

// ---------------------------------------------------------------- common controls

inline int SalListViewInsertColumnU8(HWND lv, int index, const LVCOLUMNA* col)
{
    LVCOLUMNW c = {0};
    c.mask = col->mask;
    c.fmt = col->fmt;
    c.cx = col->cx;
    c.iSubItem = col->iSubItem;
    c.iImage = col->iImage;
    c.iOrder = col->iOrder;
    CSalShownItemText w((col->mask & LVCF_TEXT) ? col->pszText : NULL);
    c.pszText = w.Item;
    return (int)SendMessageW(lv, LVM_INSERTCOLUMNW, index, (LPARAM)&c);
}

inline BOOL SalListViewSetColumnU8(HWND lv, int index, const LVCOLUMNA* col)
{
    LVCOLUMNW c = {0};
    c.mask = col->mask;
    c.fmt = col->fmt;
    c.cx = col->cx;
    c.iSubItem = col->iSubItem;
    c.iImage = col->iImage;
    c.iOrder = col->iOrder;
    CSalShownItemText w((col->mask & LVCF_TEXT) ? col->pszText : NULL);
    c.pszText = w.Item;
    return (BOOL)SendMessageW(lv, LVM_SETCOLUMNW, index, (LPARAM)&c);
}

inline LRESULT SalListViewItemMsgU8(HWND lv, UINT msgW, const LVITEMA* item)
{
    LVITEMW i = {0};
    i.mask = item->mask;
    i.iItem = item->iItem;
    i.iSubItem = item->iSubItem;
    i.state = item->state;
    i.stateMask = item->stateMask;
    i.iImage = item->iImage;
    i.lParam = item->lParam;
    i.iIndent = item->iIndent;
    if (item->mask & LVIF_GROUPID)
        i.iGroupId = item->iGroupId;
    CSalShownItemText w((item->mask & LVIF_TEXT) ? item->pszText : NULL);
    i.pszText = w.Item;
    return SendMessageW(lv, msgW, 0, (LPARAM)&i);
}
inline int SalListViewInsertItemU8(HWND lv, const LVITEMA* item) { return (int)SalListViewItemMsgU8(lv, LVM_INSERTITEMW, item); }
inline BOOL SalListViewSetItemU8(HWND lv, const LVITEMA* item) { return (BOOL)SalListViewItemMsgU8(lv, LVM_SETITEMW, item); }

#ifndef INSIDE_SALAMANDER // the core has it in winlib.h
inline void SalListViewSetItemTextU8(HWND lv, int item, int subItem, const char* text)
{
    LVITEMW i = {0};
    i.iSubItem = subItem;
    CSalShownItemText w(text);
    i.pszText = w.Item;
    SendMessageW(lv, LVM_SETITEMTEXTW, item, (LPARAM)&i);
}

// the text of a cell as UTF-8, the counterpart of SalListViewSetItemTextU8 (a code-page read gives '?' and
// never equals the text of the program it is compared with); cut only at a whole letter
inline void SalListViewGetItemTextU8(HWND lv, int item, int subItem, char* buf, int bufSize)
{
    WCHAR w[1024];
    w[0] = 0;
    LVITEMW i = {0};
    i.iSubItem = subItem;
    i.pszText = w;
    i.cchTextMax = _countof(w);
    SendMessageW(lv, LVM_GETITEMTEXTW, item, (LPARAM)&i);
    BOOL whole;
    SalWToCpBuf(CP_UTF8, i.pszText, (int)wcslen(i.pszText), buf, bufSize, &whole);
}
#endif // INSIDE_SALAMANDER

inline void SalTreeItemToW(TVITEMEXW* to, const TVITEMEXA* from, UINT mask)
{
    memset(to, 0, sizeof(*to));
    to->mask = mask;
    to->hItem = from->hItem;
    to->state = from->state;
    to->stateMask = from->stateMask;
    to->iImage = from->iImage;
    to->iSelectedImage = from->iSelectedImage;
    to->cChildren = from->cChildren;
    to->lParam = from->lParam;
    if (mask & TVIF_INTEGRAL) // only then the caller's structure is the long one
        to->iIntegral = from->iIntegral;
}

inline HTREEITEM SalTreeViewInsertItemU8(HWND tree, const TVINSERTSTRUCTA* ins)
{
    TVINSERTSTRUCTW i = {0};
    i.hParent = ins->hParent;
    i.hInsertAfter = ins->hInsertAfter;
    SalTreeItemToW(&i.itemex, &ins->itemex, ins->itemex.mask);
    CSalShownItemText w((ins->itemex.mask & TVIF_TEXT) ? ins->itemex.pszText : NULL);
    i.itemex.pszText = w.Item;
    return (HTREEITEM)SendMessageW(tree, TVM_INSERTITEMW, 0, (LPARAM)&i);
}

inline BOOL SalTreeViewSetItemU8(HWND tree, const TVITEMA* item)
{
    TVITEMEXW i;
    SalTreeItemToW(&i, (const TVITEMEXA*)item, item->mask);
    CSalShownItemText w((item->mask & TVIF_TEXT) ? item->pszText : NULL);
    i.pszText = w.Item;
    return (BOOL)SendMessageW(tree, TVM_SETITEMW, 0, (LPARAM)&i);
}

inline LRESULT SalTabItemMsgU8(HWND tab, UINT msgW, int index, const TCITEMA* item)
{
    TCITEMW i = {0};
    i.mask = item->mask;
    i.dwState = item->dwState;
    i.dwStateMask = item->dwStateMask;
    i.iImage = item->iImage;
    i.lParam = item->lParam;
    CSalShownItemText w((item->mask & TCIF_TEXT) ? item->pszText : NULL);
    i.pszText = w.Item;
    return SendMessageW(tab, msgW, index, (LPARAM)&i);
}
inline int SalTabInsertItemU8(HWND tab, int index, const TCITEMA* item) { return (int)SalTabItemMsgU8(tab, TCM_INSERTITEMW, index, item); }
inline BOOL SalTabSetItemU8(HWND tab, int index, const TCITEMA* item) { return (BOOL)SalTabItemMsgU8(tab, TCM_SETITEMW, index, item); }

inline LRESULT SalHeaderItemMsgU8(HWND header, UINT msgW, int index, const HDITEMA* item)
{
    HDITEMW i = {0};
    i.mask = item->mask;
    i.cxy = item->cxy;
    i.hbm = item->hbm;
    i.fmt = item->fmt;
    i.lParam = item->lParam;
    i.iImage = item->iImage;
    i.iOrder = item->iOrder;
    CSalShownItemText w((item->mask & HDI_TEXT) ? item->pszText : NULL);
    i.pszText = w.Item;
    i.cchTextMax = w.Len;
    return SendMessageW(header, msgW, index, (LPARAM)&i);
}
inline int SalHeaderInsertItemU8(HWND header, int index, const HDITEMA* item) { return (int)SalHeaderItemMsgU8(header, HDM_INSERTITEMW, index, item); }
inline BOOL SalHeaderSetItemU8(HWND header, int index, const HDITEMA* item) { return (BOOL)SalHeaderItemMsgU8(header, HDM_SETITEMW, index, item); }

// SB_SETTEXT: 'part' may hold the SBT_ drawing flags; an SBT_OWNERDRAW value is no text and must not come here
inline BOOL SalStatusSetPartU8(HWND status, WPARAM part, const char* text)
{
    CSalShownText w(text);
    return (BOOL)SendMessageW(status, SB_SETTEXTW, part, (LPARAM)w.Text);
}

// TTM_ADDTOOL, TTM_UPDATETIPTEXT, TTM_SETTOOLINFO: 'msgW' is the wide message
inline LRESULT SalToolTipMsgU8(HWND tip, UINT msgW, const TOOLINFOA* ti)
{
    TOOLINFOW i = {0};
    i.cbSize = TTTOOLINFOW_V2_SIZE; // without lpReserved, as every version of the controls takes it
    i.uFlags = ti->uFlags;
    i.hwnd = ti->hwnd;
    i.uId = ti->uId;
    i.rect = ti->rect;
    i.hinst = ti->hinst;
    i.lParam = ti->cbSize >= TTTOOLINFOA_V2_SIZE ? ti->lParam : 0;
    BOOL isText = !IS_INTRESOURCE(ti->lpszText);
    CSalShownItemText w(isText ? ti->lpszText : NULL);
    i.lpszText = isText ? w.Item : (WCHAR*)ti->lpszText;
    return SendMessageW(tip, msgW, 0, (LPARAM)&i);
}

// ---------------------------------------------------------------- menus

// InsertMenu, AppendMenu, ModifyMenu: a bitmap or owner-drawn item has no text
// a band of a rebar; its text (RBBIM_TEXT) is UTF-8
inline LRESULT SalRebarBandMsgU8(HWND rebar, UINT msgW, WPARAM index, const REBARBANDINFOA* band)
{
    REBARBANDINFOW w;
    memset(&w, 0, sizeof(w));
    memcpy(&w, band, band->cbSize < sizeof(w) ? band->cbSize : sizeof(w)); // only the type of the text differs
    CSalShownText text((band->fMask & RBBIM_TEXT) ? band->lpText : NULL);
    if (band->fMask & RBBIM_TEXT)
        w.lpText = (WCHAR*)text.Text;
    return SendMessageW(rebar, msgW, index, (LPARAM)&w);
}

inline BOOL SalMenuFlagsHaveText(UINT flags) { return (flags & (MF_BITMAP | MF_OWNERDRAW | MF_SEPARATOR)) == 0; }

inline BOOL SalInsertMenuU8(HMENU menu, UINT position, UINT flags, UINT_PTR id, const char* text)
{
    CSalShownText w(SalMenuFlagsHaveText(flags) ? text : NULL);
    return InsertMenuW(menu, position, flags, id, SalMenuFlagsHaveText(flags) && text != NULL ? w.Text : (LPCWSTR)text);
}

inline BOOL SalAppendMenuU8(HMENU menu, UINT flags, UINT_PTR id, const char* text)
{
    CSalShownText w(SalMenuFlagsHaveText(flags) ? text : NULL);
    return AppendMenuW(menu, flags, id, SalMenuFlagsHaveText(flags) && text != NULL ? w.Text : (LPCWSTR)text);
}

inline BOOL SalModifyMenuU8(HMENU menu, UINT position, UINT flags, UINT_PTR id, const char* text)
{
    CSalShownText w(SalMenuFlagsHaveText(flags) ? text : NULL);
    return ModifyMenuW(menu, position, flags, id, SalMenuFlagsHaveText(flags) && text != NULL ? w.Text : (LPCWSTR)text);
}

// 'mi' as for InsertMenuItemA / SetMenuItemInfoA; its dwTypeData is a text when the item is a string
inline BOOL SalMenuItemInfoMsgU8(BOOL insert, HMENU menu, UINT item, BOOL byPosition, const MENUITEMINFOA* mi)
{
    MENUITEMINFOW w = {0};
    w.cbSize = sizeof(w);
    w.fMask = mi->fMask;
    w.fType = mi->fType;
    w.fState = mi->fState;
    w.wID = mi->wID;
    w.hSubMenu = mi->hSubMenu;
    w.hbmpChecked = mi->hbmpChecked;
    w.hbmpUnchecked = mi->hbmpUnchecked;
    w.dwItemData = mi->dwItemData;
    if (mi->cbSize >= sizeof(MENUITEMINFOA))
        w.hbmpItem = mi->hbmpItem;
    BOOL isText = (mi->fMask & MIIM_STRING) != 0 ||
                  (mi->fMask & MIIM_TYPE) != 0 && (mi->fType & (MFT_BITMAP | MFT_SEPARATOR | MFT_OWNERDRAW)) == 0;
    CSalShownText text(isText ? mi->dwTypeData : NULL);
    w.dwTypeData = isText && mi->dwTypeData != NULL ? text.Text : (WCHAR*)mi->dwTypeData;
    w.cch = isText ? text.Len : mi->cch;
    return insert ? InsertMenuItemW(menu, item, byPosition, &w) : SetMenuItemInfoW(menu, item, byPosition, &w);
}
inline BOOL SalInsertMenuItemInfoU8(HMENU menu, UINT item, BOOL byPosition, const MENUITEMINFOA* mi)
{
    return SalMenuItemInfoMsgU8(TRUE, menu, item, byPosition, mi);
}
inline BOOL SalSetMenuItemInfoU8(HMENU menu, UINT item, BOOL byPosition, const MENUITEMINFOA* mi)
{
    return SalMenuItemInfoMsgU8(FALSE, menu, item, byPosition, mi);
}

// ---------------------------------------------------------------- drawing and measuring
// Measure and draw one text with the same family. 'len' is in bytes, as for the A functions

inline int SalDrawTextU8(HDC hdc, const char* text, int len, RECT* r, UINT format)
{
    CSalShownText w(text, len);
    return DrawTextW(hdc, w.Text, w.Len, r, format & ~DT_MODIFYSTRING); // the bytes cannot be written back
}

inline BOOL SalTextOutU8(HDC hdc, int x, int y, const char* text, int len)
{
    CSalShownText w(text, len);
    return TextOutW(hdc, x, y, w.Text, w.Len);
}

// without lpDx: per-byte positions have no wide counterpart
inline BOOL SalExtTextOutU8(HDC hdc, int x, int y, UINT options, const RECT* r, const char* text, UINT len)
{
    CSalShownText w(text, (int)len);
    return ExtTextOutW(hdc, x, y, options, r, w.Text, (UINT)w.Len, NULL);
}

inline BOOL SalGetTextExtentPoint32U8(HDC hdc, const char* text, int len, SIZE* sz)
{
    CSalShownText w(text, len);
    return GetTextExtentPoint32W(hdc, w.Text, w.Len, sz);
}

#ifdef INSIDE_SALAMANDER
// strict UTF-8 first, else the display decoding of the code page, with 'extra' more units of room
// (PathCompactPathW edits in place); free(); NULL only for NULL text or low memory
inline WCHAR* SalTextToWDisplayAllocRoom(const char* text, int extra)
{
    int len = 0;
    WCHAR* w = SalTextToWDisplayAlloc(text, -1, &len);
    if (w == NULL || extra <= 0)
        return w;
    WCHAR* r = (WCHAR*)realloc(w, (len + 1 + extra) * sizeof(WCHAR));
    if (r == NULL)
        free(w);
    return r;
}

// the extents of every BYTE of a text that is not UTF-8 (the callers index the bytes)
inline BOOL SalGetTextExtentExPointAcp(HDC hdc, const char* text, int len, int maxExtent, int* fit, int* dx, SIZE* sz)
{
#pragma warning(suppress : 4995) // code-page call: per-byte extents of a text that is not UTF-8
    return GetTextExtentExPointA(hdc, text, len, maxExtent, fit, dx, sz);
}
#endif // INSIDE_SALAMANDER

#ifndef INSIDE_SALAMANDER // the core has these in salunicode.cpp

// texts Windows makes itself (a date, a time, a number, a setting of the user's locale) as UTF-8. Return the
// bytes written with the terminator, 0 = failed or the buffer is too small - the counting of the functions
// they replace. 'u8Format' may be NULL
inline int SalLocaleTextToU8(const WCHAR* w, int units, char* buf, int bufSize)
{
    int n = units > 0 ? SplWToU8(w, buf, bufSize) : 0;
    if (n == 0 && buf != NULL && bufSize > 0)
        buf[0] = 0;
    return n;
}

inline int SalGetLocaleInfoU8(LCID locale, LCTYPE type, char* buf, int bufSize)
{
    WCHAR w[512];
    return SalLocaleTextToU8(w, GetLocaleInfoW(locale, type, w, 512), buf, bufSize);
}

inline int SalGetDateFormatU8(LCID locale, DWORD flags, const SYSTEMTIME* date, const char* u8Format, char* buf,
                              int bufSize)
{
    WCHAR* format = u8Format != NULL ? SplU8ToWAlloc(u8Format) : NULL;
    WCHAR w[512];
    int units = u8Format == NULL || format != NULL ? GetDateFormatW(locale, flags, date, format, w, 512) : 0;
    free(format);
    return SalLocaleTextToU8(w, units, buf, bufSize);
}

inline int SalGetTimeFormatU8(LCID locale, DWORD flags, const SYSTEMTIME* time, const char* u8Format, char* buf,
                              int bufSize)
{
    WCHAR* format = u8Format != NULL ? SplU8ToWAlloc(u8Format) : NULL;
    WCHAR w[512];
    int units = u8Format == NULL || format != NULL ? GetTimeFormatW(locale, flags, time, format, w, 512) : 0;
    free(format);
    return SalLocaleTextToU8(w, units, buf, bufSize);
}

// "Text files|*.txt|All files|*.*|" (a text of a language module, UTF-8) -> the filter of a file dialog in 'buf'
// (the texts end with a null each, the list with one more). Returns 'buf'
inline char* SalFileFilterU8(const char* text, char* buf, int bufSize)
{
    SplU8CopyTrunc(buf, bufSize - 1, text);
    buf[strlen(buf) + 1] = 0;
    for (char* s = buf; *s != 0; s++)
    {
        if (*s == '|')
            *s = 0;
    }
    return buf;
}

// the text of a system error as UTF-8 (empty when Windows has none), cut at a whole letter when 'buf' is too
// small; returns its length in bytes
inline int SalSystemErrorTextU8(DWORD err, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return 0;
    buf[0] = 0;
    WCHAR* w = NULL;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL,
                   err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (WCHAR*)&w, 0, NULL);
    if (w == NULL)
        return 0;
    char* u8 = SplWToU8Alloc(w);
    LocalFree(w);
    if (u8 != NULL)
        SplU8CopyTrunc(buf, bufSize, u8);
    free(u8);
    return (int)strlen(buf);
}

#endif // INSIDE_SALAMANDER
