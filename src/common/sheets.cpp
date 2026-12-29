// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <windows.h>
#include <crtdbg.h>
#include <tchar.h>
#include <ostream>
#include <uxtheme.h>

#if defined(_DEBUG) && defined(_MSC_VER) // without passing file+line to 'new' operator, list of memory leaks shows only 'crtdbg.h(552)'
#define new new (_NORMAL_BLOCK, __FILE__, __LINE__)
#endif

#pragma warning(3 : 4706) // warning C4706: assignment within conditional expression

#include "trace.h"
#include "handles.h"
#include "array.h"
#include "winlib.h"
#include "multimon.h"
#include "sheets.h"
#if defined(INSIDE_SALAMANDER) && !defined(UNICODE)
#include "saltextu8.h" // feature 546: the texts are UTF-8
#define SHEETS_DRAW_TEXT(hdc, text, r, format) SalDrawTextU8(hdc, text, -1, r, format)
#else
#define SHEETS_DRAW_TEXT(hdc, text, r, format) DrawText(hdc, text, -1, r, format)
#endif

// see sheets.h: optional theme hook (defaults to plain GetSysColor so other
// consumers of this library keep their behavior)
COLORREF(*SheetsGetSysColorHook)
(int index) = NULL;

// see sheets.h: optional dark-theme predicate (defaults to light)
BOOL(*SheetsIsDarkHook)
() = NULL;

static COLORREF SheetsGetSysColor(int index)
{
    return SheetsGetSysColorHook != NULL ? SheetsGetSysColorHook(index) : GetSysColor(index);
}

//
// ****************************************************************************
// CElasticLayout
//

CElasticLayout::CElasticLayout(HWND hWindow)
    : ResizeCtrls(2, 2), MoveCtrls(20, 20), HorzCtrls(20, 20)
{
    HWindow = hWindow;
    SplitY = 0;
    BaseWidth = 0;
    LastWidth = 0;
}

void CElasticLayout::Scale(int from, int to)
{
    SplitY = SalDpiScaleLength(SplitY, from, to);
    for (int i = 0; i < ResizeCtrls.Count; i++)
    {
        ResizeCtrls[i].Pos.x = SalDpiScaleLength(ResizeCtrls[i].Pos.x, from, to);
        ResizeCtrls[i].Pos.y = SalDpiScaleLength(ResizeCtrls[i].Pos.y, from, to);
    }
    BaseWidth = SalDpiScaleLength(BaseWidth, from, to);
    LastWidth = 0; // the next layout counts as a new width
    for (int i = 0; i < HorzCtrls.Count; i++)
    {
        HorzCtrls[i].Left = SalDpiScaleLength(HorzCtrls[i].Left, from, to);
        HorzCtrls[i].Right = SalDpiScaleLength(HorzCtrls[i].Right, from, to);
    }
}

void CElasticLayout::AddStretchCtrls(const CSalStretchRow* table, int count, int dlgID)
{
    RECT cR;
    GetClientRect(HWindow, &cR);
    BaseWidth = LastWidth = cR.right;
    for (int i = 0; i < count; i++)
    {
        if (table[i].DlgID != dlgID)
            continue;
        HWND hChild = GetDlgItem(HWindow, table[i].CtrlID);
        if (hChild == NULL)
        {
            TRACE_E("CElasticLayout::AddStretchCtrls() Unknown control: resID=" << table[i].CtrlID);
            continue;
        }
        RECT r;
        GetWindowRect(hChild, &r);
        MapWindowPoints(NULL, HWindow, (POINT*)&r, 2);
        CElasticHorzCtrl ctrl;
        ctrl.HCtrl = hChild;
        ctrl.Left = r.left;
        ctrl.Right = r.right;
        ctrl.Row = &table[i];
        HorzCtrls.Add(ctrl);
    }
}

const CElasticHorzCtrl* CElasticLayout::FindHorzCtrl(HWND hCtrl)
{
    for (int i = 0; i < HorzCtrls.Count; i++)
        if (HorzCtrls[i].HCtrl == hCtrl)
            return &HorzCtrls[i];
    return NULL;
}

void CElasticLayout::AddResizeCtrl(int resID)
{
    HWND hChild = GetDlgItem(HWindow, resID);
    if (hChild != NULL)
    {
        RECT r;
        GetWindowRect(hChild, &r);

        // pokud je spodni hrana prvku vetsi nez SplitY, posuneme SplitY hranici
        POINT p = {r.right, r.bottom};
        ScreenToClient(HWindow, &p);
        if (p.y > SplitY)
            SplitY = p.y;

        CElasticLayoutCtrl ctrl;
        ctrl.HCtrl = hChild;
        ctrl.Pos.x = r.right - r.left;
        ctrl.Pos.y = 0;
        ResizeCtrls.Add(ctrl);
    }
    else
    {
        TRACE_E("CElasticLayout::AddResizeCtrl() Unknown control: resID=" << resID);
    }
}

BOOL CALLBACK
CElasticLayout::FindMoveControls(HWND hChild, LPARAM lParam)
{
    CElasticLayout* el = (CElasticLayout*)lParam;
    // feature 569: not a window inside a control (an editor open in a list) - one of them in the batch of
    // DeferWindowPos and nothing on the page moves
    if (GetParent(hChild) != el->HWindow)
        return TRUE;

    // pokud prvek lezi pod SplitY, pridame ho do seznamu prvku, ktere budou posouvat
    RECT r;
    GetWindowRect(hChild, &r);
    POINT p = {r.left, r.top};
    ScreenToClient(el->HWindow, &p);
    if (p.y >= el->SplitY)
    {
        CElasticLayoutCtrl mc;
        mc.HCtrl = hChild;
        mc.Pos = p;
        el->MoveCtrls.Add(mc);
    }

    return TRUE;
}

void CElasticLayout::FindMoveCtrls()
{
    EnumChildWindows(HWindow, FindMoveControls, (LPARAM)this);

    // najdeme obalku vsech 'move' prvku
    if (MoveCtrls.Count == 0)
        return; // nothing below: the resized controls reach the bottom of the page
    RECT rEnvelope; // feature 569: began at {0}, wrong on a monitor above the primary one
    GetWindowRect(MoveCtrls[0].HCtrl, &rEnvelope);
    for (int i = 0; i < MoveCtrls.Count; i++)
    {
        HWND hCtrl = MoveCtrls[i].HCtrl;

        RECT r;
        GetWindowRect(hCtrl, &r);
        if (r.left < rEnvelope.left)
            rEnvelope.left = r.left;
        if (r.top < rEnvelope.top)
            rEnvelope.top = r.top;
        if (r.right > rEnvelope.right)
            rEnvelope.right = r.right;
        if (r.bottom > rEnvelope.bottom)
            rEnvelope.bottom = r.bottom;
    }
    POINT p = {rEnvelope.right, rEnvelope.bottom};
    ScreenToClient(HWindow, &p);
    int envelopeBottom = p.y;
    // souradnice 'MoveCtrlsY' budou vztazene od spodni hrany obalky
    for (int i = 0; i < MoveCtrls.Count; i++)
        MoveCtrls[i].Pos.y = envelopeBottom - MoveCtrls[i].Pos.y;

    // pro prvky ResizeCtrls ulozime jejich vzdalenost spodni hrany od spodni hrany obalky
    for (int i = 0; i < ResizeCtrls.Count; i++)
    {
        if (ResizeCtrls[i].Pos.y == 0)
        {
            RECT r;
            GetWindowRect(ResizeCtrls[i].HCtrl, &r);
            ResizeCtrls[i].Pos.y = max(0, rEnvelope.bottom - r.bottom);
        }
    }
}

// feature 569: the column that takes the width the other ones leave
static void FillListColumn(HWND hList, int column)
{
    int count = Header_GetItemCount(ListView_GetHeader(hList));
    if (column >= count)
        return;
    if (column == count - 1) // the rest of the width, never less than the longest text
    {
        ListView_SetColumnWidth(hList, column, LVSCW_AUTOSIZE_USEHEADER);
        return;
    }
    RECT r;
    GetClientRect(hList, &r);
    int width = r.right;
    for (int i = 0; i < count; i++)
        if (i != column)
            width -= ListView_GetColumnWidth(hList, i);
    if (width > 0)
        ListView_SetColumnWidth(hList, column, width);
}

// the height for SetWindowPos: a closed combo box answers with its field only, its list is part of it
static int GetCtrlHeight(HWND hCtrl, const RECT& r)
{
    int height = r.bottom - r.top;
    WCHAR className[50];
    RECT dropped;
    if (GetClassNameW(hCtrl, className, _countof(className)) != 0 && _wcsicmp(className, WC_COMBOBOXW) == 0 &&
        SendMessage(hCtrl, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&dropped) != 0 && dropped.bottom - dropped.top > height)
    {
        height = dropped.bottom - dropped.top;
    }
    return height;
}

void CElasticLayout::LayoutCtrls()
{
    if (ResizeCtrls.Count == 0 && HorzCtrls.Count == 0)
    {
        TRACE_E("No controls to layout!");
        return;
    }
    RECT cR;
    GetClientRect(HWindow, &cR);

    if (ResizeCtrls.Count != 0)
        FindMoveCtrls();

    BOOL widthChanged = HorzCtrls.Count != 0 && cR.right != LastWidth;
    int delta = max(0, cR.right - BaseWidth); // feature 569: a page is never narrower than its design

    HDWP hdwp = HANDLES(BeginDeferWindowPos(ResizeCtrls.Count + MoveCtrls.Count + HorzCtrls.Count));
    if (hdwp != NULL)
    {
        for (int i = 0; i < ResizeCtrls.Count && hdwp != NULL; i++)
        {
            HWND hCtrl = ResizeCtrls[i].HCtrl;
            RECT r;
            GetWindowRect(hCtrl, &r);
            POINT p = {r.left, r.top};
            ScreenToClient(HWindow, &p);
            int x = p.x;
            int width = ResizeCtrls[i].Pos.x;
            const CElasticHorzCtrl* horz = FindHorzCtrl(hCtrl);
            if (horz != NULL)
            {
                x = SalStretchEdge(horz->Left, horz->Row->Left, delta);
                width = SalStretchEdge(horz->Right, horz->Row->Right, delta) - x;
            }
            hdwp = HANDLES(DeferWindowPos(hdwp, hCtrl, NULL,
                                          x, p.y,
                                          width, cR.bottom - p.y - ResizeCtrls[i].Pos.y,
                                          SWP_NOZORDER | SWP_NOACTIVATE));
        }
        for (int i = 0; i < MoveCtrls.Count && hdwp != NULL; i++)
        {
            HWND hCtrl = MoveCtrls[i].HCtrl;
            if (FindHorzCtrl(hCtrl) != NULL)
                continue; // below, both directions at once
            hdwp = HANDLES(DeferWindowPos(hdwp, hCtrl, NULL,
                                          MoveCtrls[i].Pos.x, cR.bottom - MoveCtrls[i].Pos.y,
                                          0, 0,
                                          SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE));
        }
        for (int i = 0; i < HorzCtrls.Count && hdwp != NULL; i++)
        {
            const CElasticHorzCtrl* horz = &HorzCtrls[i];
            BOOL done = FALSE; // resized above
            for (int j = 0; j < ResizeCtrls.Count && !done; j++)
                done = ResizeCtrls[j].HCtrl == horz->HCtrl;
            if (done)
                continue;
            RECT r;
            GetWindowRect(horz->HCtrl, &r);
            int height = GetCtrlHeight(horz->HCtrl, r);
            POINT p = {r.left, r.top};
            ScreenToClient(HWindow, &p);
            for (int j = 0; j < MoveCtrls.Count; j++)
                if (MoveCtrls[j].HCtrl == horz->HCtrl)
                    p.y = cR.bottom - MoveCtrls[j].Pos.y;
            int x = SalStretchEdge(horz->Left, horz->Row->Left, delta);
            hdwp = HANDLES(DeferWindowPos(hdwp, horz->HCtrl, NULL,
                                          x, p.y,
                                          SalStretchEdge(horz->Right, horz->Row->Right, delta) - x, height,
                                          SWP_NOZORDER | SWP_NOACTIVATE |
                                              (horz->Row->Left == horz->Row->Right ? SWP_NOSIZE : 0)));
        }
        if (hdwp != NULL)
            HANDLES(EndDeferWindowPos(hdwp));
    }
    MoveCtrls.DestroyMembers();

    if (widthChanged)
    {
        LastWidth = cR.right;
        for (int i = 0; i < HorzCtrls.Count; i++)
        {
            const CElasticHorzCtrl* horz = &HorzCtrls[i];
            if (horz->Row->Left == horz->Row->Right)
                continue; // only moved
            if (horz->Row->Fill >= 0)
                FillListColumn(horz->HCtrl, horz->Row->Fill);
            // what is drawn at the right edge (a frame, a shortened text) is drawn anew; the page paints
            // the inside of a group box
            RECT r;
            GetWindowRect(horz->HCtrl, &r);
            MapWindowPoints(NULL, HWindow, (POINT*)&r, 2);
            r.right = max(r.right, cR.right);
            if ((SendMessage(horz->HCtrl, WM_GETDLGCODE, 0, 0) & DLGC_STATIC) != 0)
                InvalidateRect(HWindow, &r, TRUE);
            else
                InvalidateRect(horz->HCtrl, NULL, TRUE);
        }
    }
}

//
// ****************************************************************************
// CPropSheetPage
//

CPropSheetPage::CPropSheetPage(const TCHAR* title, HINSTANCE modul, int resID,
                               DWORD flags, HICON icon, CObjectOrigin origin)
    : CDialog(modul, resID, NULL, origin)
{
    Init(title, modul, resID, icon, flags, origin);
}

CPropSheetPage::CPropSheetPage(const TCHAR* title, HINSTANCE modul, int resID, UINT helpID,
                               DWORD flags, HICON icon, CObjectOrigin origin)
    : CDialog(modul, resID, helpID, NULL, origin)
{
    Init(title, modul, resID, icon, flags, origin);
}

void CPropSheetPage::Init(const TCHAR* title, HINSTANCE modul, int resID,
                          HICON icon, DWORD flags, CObjectOrigin origin)
{
    Title = NULL;
    if (title != NULL)
    {
        int len = (int)_tcslen(title);
        Title = new TCHAR[len + 1];
        if (Title != NULL)
            _tcscpy_s(Title, len + 1, title);
        else
            TRACE_ET(_T("Low memory!"));
    }
    Flags = flags;
    Icon = icon;

    ParentDialog = NULL; // nastavuje se z CPropertyDialog::Execute()
    ParentPage = NULL;
    HTreeItem = NULL;
    Expanded = NULL;
    ElasticLayout = NULL;
}

CPropSheetPage::~CPropSheetPage()
{
    if (Title != NULL)
        delete[] Title;
    if (ElasticLayout != NULL)
        delete ElasticLayout;
}

BOOL CPropSheetPage::ValidateData()
{
    CTransferInfo ti(HWindow, ttDataFromWindow);
    Validate(ti);
    if (!ti.IsGood())
    {
        if (PropSheet_GetCurrentPageHwnd(Parent) != HWindow)
            PropSheet_SetCurSel(Parent, HWindow, 0);

        ti.EnsureControlIsFocused(ti.FailCtrlID);
        return FALSE;
    }
    else
        return TRUE;
}

BOOL CPropSheetPage::TransferData(CTransferType type)
{
    CTransferInfo ti(HWindow, type);
    Transfer(ti);
    if (!ti.IsGood())
    {
        if (ti.Type == ttDataFromWindow &&
            PropSheet_GetCurrentPageHwnd(Parent) != HWindow)
            PropSheet_SetCurSel(Parent, HWindow, 0);

        ti.EnsureControlIsFocused(ti.FailCtrlID);
        return FALSE;
    }
    else
        return TRUE;
}

HPROPSHEETPAGE
CPropSheetPage::CreatePropSheetPage()
{
    PROPSHEETPAGE psp;
    psp.dwSize = sizeof(PROPSHEETPAGE);
    psp.dwFlags = Flags;
    psp.hInstance = Modul;
    psp.pszTemplate = MAKEINTRESOURCE(ResID);
    psp.hIcon = Icon;
    psp.pszTitle = Title;
    psp.pfnDlgProc = CPropSheetPage::CPropSheetPageProc;
    psp.lParam = (LPARAM)this;
    psp.pfnCallback = NULL;
    psp.pcRefParent = NULL;
#pragma warning(suppress : 4995) // code-page call: not used by the core, its sheets are CTreePropDialog
    return CreatePropertySheetPage(&psp);
}

BOOL CPropSheetPage::ElasticVerticalLayout(int count, ...)
{
    if (ElasticLayout != NULL)
    {
        TRACE_E("ElasticLayout already set!");
        return FALSE;
    }
    ElasticLayout = new CElasticLayout(HWindow);
    va_list list;
    va_start(list, count);
    for (int arg = 0; arg < count; arg++)
        ElasticLayout->AddResizeCtrl(va_arg(list, int));
    va_end(list);
    return TRUE;
}

void CPropSheetPage::ElasticHorizontalLayout(const CSalStretchRow* table, int count)
{
    BOOL found = FALSE;
    for (int i = 0; i < count && !found; i++)
        found = table[i].DlgID == ResID;
    if (!found)
        return; // nothing on this page follows the width
    if (ElasticLayout == NULL)
        ElasticLayout = new CElasticLayout(HWindow);
    ElasticLayout->AddStretchCtrls(table, count, ResID);
}

INT_PTR
CPropSheetPage::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        ParentDialog->HWindow = Parent;
        TransferData(ttDataToWindow);
        if (ElasticLayout != NULL)
            ElasticLayout->LayoutCtrls();
        return TRUE; // chci focus od DefDlgProc
    }

    case WM_SIZE:
    {
        if (ElasticLayout != NULL)
            ElasticLayout->LayoutCtrls();
        break;
    }

    case WM_HELP:
        break; // F1 nechame propadnout do parenta

    case WM_CONTEXTMENU:
        return TRUE;

    case WM_NOTIFY:
    {
        if (((NMHDR*)lParam)->code == PSN_KILLACTIVE) // deaktivace stranky
        {
            if (ValidateData())
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);
            else // nepovolime deaktivaci stranky
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
            return TRUE;
        }

        if (((NMHDR*)lParam)->code == PSN_SETACTIVE) // aktivace stranky
        {
            if (ParentDialog != NULL && ParentDialog->LastPage != NULL)
            { // zapamatovani posledni stranky
                *ParentDialog->LastPage = ParentDialog->GetCurSel();
            }
            break;
        }

        if (((NMHDR*)lParam)->code == PSN_APPLY)
        { // stisknuto tlacitko ApplyNow nebo OK
            if (TransferData(ttDataFromWindow))
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, PSNRET_NOERROR);
            else
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, PSNRET_INVALID_NOCHANGEPAGE);
            return TRUE;
        }

        if (((NMHDR*)lParam)->code == PSN_WIZFINISH)
        { // stisknuto tlacitko Finish
            // neprislo PSN_KILLACTIVE - provedu validaci
            if (!ValidateData())
            {
                SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                return TRUE;
            }

            // obehnu vsechny stranky pro transfer
            for (int i = 0; i < ParentDialog->Count; i++)
            {
                if (ParentDialog->At(i)->HWindow != NULL)
                {
                    if (!ParentDialog->At(i)->TransferData(ttDataFromWindow))
                    {
                        SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);
                        return TRUE;
                    }
                }
            }
            SetWindowLongPtr(HWindow, DWLP_MSGRESULT, FALSE);
            return TRUE;
        }
        break;
    }
    }
    return FALSE;
}

INT_PTR CALLBACK
CPropSheetPage::CPropSheetPageProc(HWND hwndDlg, UINT uMsg, WPARAM wParam,
                                   LPARAM lParam)
{
    CPropSheetPage* dlg;
    switch (uMsg)
    {
    case WM_INITDIALOG: // prvni zprava - pripojeni objektu k dialogu
    {
        dlg = (CPropSheetPage*)((PROPSHEETPAGE*)lParam)->lParam;
        if (dlg == NULL)
        {
            TRACE_ET(_T("Unable to create dialog."));
            return TRUE;
        }
        else
        {
            dlg->HWindow = hwndDlg;
            dlg->Parent = ::GetParent(hwndDlg);
            //--- zarazeni okna podle hwndDlg do seznamu oken
            if (!WindowsManager.AddWindow(hwndDlg, dlg)) // chyba
            {
                TRACE_ET(_T("Unable to create dialog."));
                return TRUE;
            }
            SalDialogTitleFromTemplate(hwndDlg, dlg->Modul, dlg->ResID); // feature 546
            dlg->NotifDlgJustCreated(); // zavedeno jako misto pro upravu layoutu dialogu
        }
        break;
    }

    case WM_DESTROY: // posledni zprava - odpojeni objektu od dialogu
    {
        dlg = (CPropSheetPage*)WindowsManager.GetWindowPtr(hwndDlg);
        INT_PTR ret = FALSE; // pro pripad, ze ji nezpracuje
        if (dlg != NULL && dlg->Is(otDialog))
        {
            // Petr: posunul jsem dolu pod wnd->WindowProc(), aby behem WM_DESTROY
            //       jeste dochazely zpravy (potreboval Lukas)
            // WindowsManager.DetachWindow(hwndDlg);

            ret = dlg->DialogProc(uMsg, wParam, lParam);

            WindowsManager.DetachWindow(hwndDlg);
            if (dlg->IsAllocated())
                delete dlg;
            else
                dlg->HWindow = NULL; // informace o odpojeni
        }
        return ret;
    }

    default:
    {
        dlg = (CPropSheetPage*)WindowsManager.GetWindowPtr(hwndDlg);
#ifdef __DEBUG_WINLIB
        if (dlg != NULL && !dlg->Is(otPropSheetPage))
        {
            TRACE_CT(_T("This should never happen."));
            dlg = NULL;
        }
#endif
    }
    }
    //--- zavolani metody DialogProc(...) prislusneho objektu dialogu
    if (dlg != NULL)
        return dlg->DialogProc(uMsg, wParam, lParam);
    else
        return FALSE; // chyba nebo message neprisla mezi WM_INITDIALOG a WM_DESTROY
}

//
// ****************************************************************************
// CPropertyDialog
//

INT_PTR
CPropertyDialog::Execute()
{
    if (Count > 0)
    {
        PROPSHEETHEADER psh;
        psh.dwSize = sizeof(PROPSHEETHEADER);
        psh.dwFlags = Flags;
        psh.hwndParent = Parent;
        psh.hInstance = Modul;
        psh.hIcon = Icon;
        psh.pszCaption = Caption;
        psh.nPages = Count;
        if (StartPage < 0 || StartPage >= Count)
            StartPage = 0;
        psh.nStartPage = StartPage;
        HPROPSHEETPAGE* pages = new HPROPSHEETPAGE[Count];
        if (pages == NULL)
        {
            TRACE_ET(_T("Low memory!"));
            return -1;
        }
        psh.phpage = pages;
        for (int i = 0; i < Count; i++)
        {
            psh.phpage[i] = At(i)->CreatePropSheetPage();
            At(i)->ParentDialog = this;
        }
        psh.pfnCallback = Callback;
#pragma warning(suppress : 4995) // code-page call: not used by the core, its sheets are CTreePropDialog
        INT_PTR ret = PropertySheet(&psh);
        delete pages;
        return ret;
    }
    else
    {
        TRACE_ET(_T("Incorrect call to CPropertyDialog::Execute."));
        return -1;
    }
}

int CPropertyDialog::GetCurSel()
{
    HWND tabCtrl = PropSheet_GetTabControl(HWindow);
    return TabCtrl_GetCurSel(tabCtrl);
}

//
// ****************************************************************************
// CTreePropDialog
//

#define _TPD_IDC_TREE 1
#define _TPD_IDC_GRIP 10
#define _TPD_IDC_SEP 11
#define _TPD_IDC_CAPTION 3
#define _TPD_IDC_RECT 4
#define _TPD_IDC_OK 5
// rozmery v dlg units
#define _TPD_LEFTMARGIN 4  // odsazeni TreeView a Captionu od leveho okraje
#define _TPD_TOPMARGIN 4   // odsazeni TreeView a Captionu od horniho okraje
#define _TPD_TREE_W 100    // sirka TreeView
#define _TPD_CAPTION_H 16  // vyska captionu
#define _TPD_BUTTON_W 50   // sirka tlacitek
#define _TPD_BUTTON_H 14   // vyska tlacitek
#define _TPD_BUTTON_MARG 4 // rozestup mezi tlacitky

CTPHCaptionWindow::CTPHCaptionWindow(HWND hDlg, int ctrlID)
    : CWindow(hDlg, ctrlID, ooAllocated)
{
    Allocated = 0;
    Text = NULL;
}

CTPHCaptionWindow::~CTPHCaptionWindow()
{
    if (Text != NULL)
        free(Text);
}

void CTPHCaptionWindow::SetText(const TCHAR* text)
{
    int l = (int)_tcslen(text);
    if (Allocated < l + 2)
    {
        if (Text != NULL)
            free(Text);
        Text = (TCHAR*)malloc((l + 2) * sizeof(TCHAR));
        if (Text == NULL)
        {
            TRACE_ET(_T("Low memory!"));
            Allocated = 0;
            return;
        }
        Allocated = l + 2;
    }
    _tcscpy_s(Text, Allocated, text);
    InvalidateRect(HWindow, NULL, TRUE);
    UpdateWindow(HWindow);
}

LRESULT
CTPHCaptionWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_SIZE: // feature 569: the gradient runs over the whole width
        InvalidateRect(HWindow, NULL, FALSE);
        break;

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(HWindow, &ps);

        RECT r;
        GetClientRect(HWindow, &r);

        int devCaps = GetDeviceCaps(hdc, NUMCOLORS);
        if (devCaps == -1) // gradient pouzijeme pouze pri vice nez 256 barvach
        {
            HBRUSH hOldBrush = (HBRUSH)GetCurrentObject(hdc, OBJ_BRUSH);
#define TPH_STEPS 100
            double stepW = (double)(r.right - r.left + 1) / TPH_STEPS;
            RECT r2 = r;
            r2.right = (long)(r2.left + stepW + 1);
            COLORREF base = SheetsGetSysColor(COLOR_BTNFACE);
            for (int i = 0; i <= TPH_STEPS; i++)
            {

                LOGBRUSH lb;
                lb.lbStyle = BS_SOLID;
                lb.lbColor = RGB(max(GetRValue(base) - TPH_STEPS / 2 + i / 2 + 1, 0),
                                 max(GetGValue(base) - TPH_STEPS / 2 + i / 2 + 1, 0),
                                 max(GetBValue(base) - TPH_STEPS / 2 + i / 2 + 1, 0));
                HBRUSH hColorBrush = CreateBrushIndirect(&lb);
                /*
        HBRUSH hColorBrush = CreateSolidBrush(RGB(max(GetRValue(base) - TPH_STEPS / 2 + i / 2 + 1, 0),
        max(GetGValue(base) - TPH_STEPS / 2 + i / 2 + 1, 0),
        max(GetBValue(base) - TPH_STEPS / 2 + i / 2 + 1, 0)));
        */
                FillRect(hdc, &r2, hColorBrush);
                DeleteObject(hColorBrush);
                r2.left = (long)(i * stepW);
                r2.right = (long)(r2.left + stepW + 1);
            }
        }
        else
            FillRect(hdc, &r, (HBRUSH)(COLOR_GRAYTEXT + 1));

        if (Text != NULL)
        {
            int oldBkMode = SetBkMode(hdc, TRANSPARENT);

            HFONT hFont = NULL;
            HFONT hOldFont = NULL;
            LOGFONT srcLF;
            // feature 570: the font of the dialog, in the scaling of its monitor (536), 1.2 times larger
            HFONT hSrcFont = (HFONT)SendMessage(HWindow, WM_GETFONT, 0, 0);
            if (hSrcFont == NULL || GetObject(hSrcFont, sizeof(srcLF), &srcLF) == 0)
                GetObject(SalUiFallbackFont(SalDpiOfWindow(HWindow)), sizeof(srcLF), &srcLF);
            srcLF.lfHeight = (int)(srcLF.lfHeight * 1.2);
            // srcLF.lfWeight = FW_BOLD; // na vistach vypada bold dost hnusne + necitelne
            hFont = CreateFontIndirect(&srcLF);
            hOldFont = (HFONT)SelectObject(hdc, hFont);

            int oldColor;
            if (devCaps == -1)
                oldColor = SetTextColor(hdc, SheetsGetSysColor(COLOR_BTNTEXT));
            else
                oldColor = SetTextColor(hdc, SheetsGetSysColor(COLOR_CAPTIONTEXT));
            r.left += 8;
#ifdef UNICODE
            DrawText(hdc, Text, (int)_tcslen(Text), &r, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
#else  // UNICODE
            SHEETS_DRAW_TEXT(hdc, Text, &r, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
#endif // UNICODE
            SetTextColor(hdc, oldColor);
            SelectObject(hdc, hOldFont);
            SetBkMode(hdc, oldBkMode);

            if (hFont != NULL)
                DeleteObject(hFont);
        }
        EndPaint(HWindow, &ps);
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

CTreePropHolderDlg::CTreePropHolderDlg(HWND hParent, DWORD* windowHeight, DWORD* windowWidth)
    : CDialog(NULL, 0, hParent, ooStatic)
{
    HTreeView = NULL;
    ChildDialog = NULL;
    CaptionWindow = NULL;
    CurrentPageIndex = -1;
    ExitButton = -1;
    MinWindowSize.cx = 0;
    MinWindowSize.cy = 0;
    WindowHeight = windowHeight;
    WindowWidth = windowWidth;
    Dpi = 0;
}

INT_PTR
CTreePropHolderDlg::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    // WM_INITDIALOG zavolame az ve chvili, kdy budeme znat rozmery okna
    if (TPD != NULL && uMsg != WM_INITDIALOG)
        TPD->DialogProc(uMsg, wParam, lParam); // forward zprav
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
#ifdef INSIDE_SALAMANDER
        SalSetWindowTextU8(HWindow, TPD->Caption); // feature 546: the dialog template took it through the code page
#endif
        // feature 536: this dialog lays out its own controls
        Dpi = SalDpiOfWindow(HWindow);
        SalDpiOwnDialogScaling(HWindow);

        HWND hwnd = GetDlgItem(HWindow, _TPD_IDC_RECT);
        GetWindowRect(hwnd, &ChildDialogRect);
        POINT p;
        p.x = ChildDialogRect.left;
        p.y = ChildDialogRect.top;
        ScreenToClient(HWindow, &p);
        int w = ChildDialogRect.right - ChildDialogRect.left;
        int h = ChildDialogRect.bottom - ChildDialogRect.top;
        ChildDialogRect.left = p.x;
        ChildDialogRect.top = p.y;
        ChildDialogRect.right = p.x + w;
        ChildDialogRect.bottom = p.y + h;
        DestroyWindow(hwnd);
        HTreeView = GetDlgItem(HWindow, _TPD_IDC_TREE);
        BOOL appIsThemed = IsAppThemed();
        if (appIsThemed)
        {
            // dark-aware from creation (feature 049): the light "explorer"
            // theme flashed until the page-driven theming pass replaced it
            BOOL sheetsDark = SheetsIsDarkHook != NULL && SheetsIsDarkHook();
            SetWindowTheme(HTreeView, sheetsDark ? L"DarkMode_Explorer" : L"explorer", NULL);
        }

        int treeIndent = 0;
        if (appIsThemed)
        {
            RECT rect = {0, 0, 4, 8};
            MapDialogRect(HWindow, &rect); // ziskame baseUnitX a baseUnitY pro prepocet dlg-units na pixels
            treeIndent = MulDiv(9 /* odsazeni v dlg-units */, rect.right /* baseUnitX */, 4);
            TreeView_SetIndent(HTreeView, treeIndent);
        }

        // dlg units -> pixels conversions
        RECT r = {_TPD_BUTTON_W, _TPD_BUTTON_H, _TPD_LEFTMARGIN, _TPD_TOPMARGIN};
        MapDialogRect(HWindow, &r);
        ButtonSize.cx = r.left;
        ButtonSize.cy = r.top;
        MarginSize.cx = r.right;
        MarginSize.cy = r.bottom;
        r = {_TPD_CAPTION_H, _TPD_BUTTON_MARG, 0, 0};
        MapDialogRect(HWindow, &r);
        CaptionHeight = r.left;
        ButtonMargin = r.top;

        CaptionWindow = new CTPHCaptionWindow(HWindow, _TPD_IDC_CAPTION);
        if (CaptionWindow == NULL)
            TRACE_ET(_T("Low memory!"));
        TreeWidth = BuildAndMeasureTree() + 2 * treeIndent + treeIndent / 2 + SalDpiMetric(SM_CXVSCROLL);
        if (TPD->StartPage < 0 || TPD->StartPage >= TPD->Count)
            TPD->StartPage = 0;
        TreeView_SelectItem(HTreeView, TPD->At(TPD->StartPage)->HTreeItem);

        // default rozmery jsou minimalni - ulozime si je, abychom je nasledne mohli hlidat
        GetWindowRect(HWindow, &r);
        RECT cR;
        GetClientRect(HWindow, &cR);
        int marginW = (r.right - r.left) - cR.right;
        int marginH = (r.bottom - r.top) - cR.bottom;
        MinWindowSize.cx = TreeWidth + ChildDialogRect.right - ChildDialogRect.left + 3 * MarginSize.cx + marginW;
        MinWindowSize.cy = MarginSize.cy + CaptionHeight + MarginSize.cy +
                           ChildDialogRect.bottom - ChildDialogRect.top +
                           MarginSize.cy + 1 + MarginSize.cy +
                           ButtonSize.cy + MarginSize.cy + marginH;

        // nastavime uzivatelsky rozmer okna a provedeme layout prvku
        int height = SalDpiScaleLength((int)*WindowHeight, SalDpiBase(), Dpi); // feature 536: stored in pixels of the system scaling
        RECT clipR; // nechceme byt vetsi nez vyska obrazovky
        MultiMonGetClipRectByWindow(HWindow, &clipR, NULL);
        if (height > clipR.bottom - clipR.top)
            height = clipR.bottom - clipR.top;
        if (height < MinWindowSize.cy)
            height = MinWindowSize.cy;
        int width = SalDpiScaleLength((int)*WindowWidth, SalDpiBase(), Dpi); // feature 569: the same for the width
        if (width > clipR.right - clipR.left)
            width = clipR.right - clipR.left;
        if (width < MinWindowSize.cx)
            width = MinWindowSize.cx;
        SetWindowPos(HWindow, NULL, 0, 0, width, height,
                     SWP_NOZORDER | SWP_NOMOVE);

        LayoutControls();
        TreeView_EnsureVisible(HTreeView, TPD->At(TPD->StartPage)->HTreeItem);

        TPD->DialogProc(uMsg, wParam, lParam); // forward zprav

        break;
    }

    case WM_HELP:
        return TRUE; // F1 nenechame propadnout do parenta (feature 548: the program has no manual)

    case WM_COMMAND:
    {
        switch (LOWORD(wParam))
        {
        case _TPD_IDC_OK:
        {
            // musim provest validaci aktualni stranky
            if (!ChildDialog->ValidateData())
                return TRUE;

            // obehnu vsechny stranky pro transfer
            for (int i = 0; i < TPD->Count; i++)
                if (TPD->At(i)->HWindow != NULL)
                    if (!TPD->At(i)->TransferData(ttDataFromWindow))
                        return TRUE;
            wParam = IDOK;
        }
        case IDCANCEL:
        {
            ExitButton = LOWORD(wParam);
            return TRUE;
        }
        }

        // preposleme message, aby chodil enter na default tlacitka
        if (ChildDialog != NULL && HIWORD(wParam) == BN_CLICKED)
            ::SendMessage(ChildDialog->HWindow, uMsg, wParam, lParam);

        break;
    }

    case WM_NOTIFY:
    {
        LPNMHDR pnmh = (LPNMHDR)lParam;
        if (pnmh->hwndFrom == HTreeView)
        {
            switch (pnmh->code)
            {
            case TVN_SELCHANGING:
            {
                LPNMTREEVIEW pnmtv = (LPNMTREEVIEW)lParam;
                CPropSheetPage* page = (CPropSheetPage*)pnmtv->itemOld.lParam;
                if (page != NULL && page->HWindow != NULL)
                {
                    NMHDR nmhdr;
                    nmhdr.hwndFrom = HWindow;
                    nmhdr.idFrom = _TPD_IDC_TREE;
                    nmhdr.code = PSN_KILLACTIVE;
                    SendMessage(page->HWindow, WM_NOTIFY, _TPD_IDC_TREE, (LPARAM)&nmhdr);
                    LONG_PTR res = GetWindowLongPtr(page->HWindow, DWLP_MSGRESULT);
                    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, res);
                    return TRUE;
                }
                break;
            }

            case TVN_SELCHANGED:
            {
                LPNMTREEVIEW pnmtv = (LPNMTREEVIEW)lParam;
                CPropSheetPage* page = (CPropSheetPage*)pnmtv->itemNew.lParam;
                if (page != NULL)
                {
                    for (int i = 0; i < TPD->Count; i++)
                        if (TPD->At(i) == page)
                        {
                            SelectPage(i);
                            NMHDR nmhdr;
                            nmhdr.hwndFrom = HWindow;
                            nmhdr.idFrom = _TPD_IDC_TREE;
                            nmhdr.code = PSN_SETACTIVE;
                            SendMessage(page->HWindow, WM_NOTIFY, _TPD_IDC_TREE, (LPARAM)&nmhdr);
                            break;
                        }
                }
                break;
            }

            case TVN_ITEMEXPANDED:
            {
                LPNMTREEVIEW pnmtv = (LPNMTREEVIEW)lParam;
                CPropSheetPage* page = (CPropSheetPage*)pnmtv->itemNew.lParam;
                if (page != NULL && page->Expanded != NULL)
                    *page->Expanded = (pnmtv->itemNew.state & TVIS_EXPANDED) != 0;
                break;
            }
            }
        }
        break;
    }

    case WM_GETMINMAXINFO:
    {
        LPMINMAXINFO lpmmi = (LPMINMAXINFO)lParam;
        lpmmi->ptMinTrackSize.x = MinWindowSize.cx;
        lpmmi->ptMinTrackSize.y = MinWindowSize.cy;

        // Adjust the height: https://blogs.msdn.microsoft.com/oldnewthing/20150504-00/?p=44944
        // FIXME
        //MONITORINFO mi = { sizeof(mi) };
        //GetMonitorInfo(MonitorFromWindow(HWindow,
        //               MONITOR_DEFAULTTOPRIMARY), &mi);
        //lpmmi->ptMaxSize.y = mi.rcWork.bottom - mi.rcWork.top -
        //                     lpmmi->ptMaxPosition.y + rc.bottom;
        break;
    }

    case WM_SIZE:
    {
        RECT r;
        GetWindowRect(HWindow, &r);
        if (Dpi != 0)
        {
            // feature 570: a window at its smallest size is not a size the user chose - with a large text of Windows it is
            // larger than the stored one, and the window would keep it after the return to the normal text
            auto store = [this](DWORD* stored, int size, int smallest)
            {
                if (size > smallest)
                    *stored = SalDpiScaleLength(size, Dpi, SalDpiBase());
                else if (SalDpiScaleLength((int)*stored, SalDpiBase(), Dpi) > smallest)
                    *stored = 0; // the user made it smaller
            };
            store(WindowHeight, r.bottom - r.top, MinWindowSize.cy);
            store(WindowWidth, r.right - r.left, MinWindowSize.cx); // feature 569
        }
        LayoutControls();
        break;
    }

    case WM_DPICHANGED:
    {
        if (Dpi == 0)
            break;
        OnDpiChanged(LOWORD(wParam), (const RECT*)lParam);
        return TRUE;
    }

    case WM_SYSCOLORCHANGE:
    {
        TreeView_SetBkColor(HTreeView, SheetsGetSysColor(COLOR_WINDOW));
        break;
    }
    }
    return CDialog::DialogProc(uMsg, wParam, lParam);
}

void CTreePropHolderDlg::OnDpiChanged(int dpi, const RECT* suggested)
{
    int from = Dpi;
    Dpi = dpi;

    int indent = TreeView_GetIndent(HTreeView);
    for (int i = 0; i < TPD->Count; i++)
    {
        CPropSheetPage* page = TPD->At(i);
        if (page->HWindow == NULL)
            continue; // created later, for the new scaling
        SalDpiScaleDialog(page->HWindow, from, dpi, &page->DpiFonts);
        if (page->ElasticLayout != NULL)
            page->ElasticLayout->Scale(from, dpi);
    }
    // the pages are direct children: their own layout runs here, with what was scaled above
    SalDpiScaleDialog(HWindow, from, dpi, &DpiFonts);
    TreeView_SetIndent(HTreeView, SalDpiScaleLength(indent, from, dpi));

    int* lengths[] = {(int*)&MinWindowSize.cx, (int*)&MinWindowSize.cy, &TreeWidth, &CaptionHeight,
                      (int*)&ButtonSize.cx, (int*)&ButtonSize.cy, &ButtonMargin,
                      (int*)&MarginSize.cx, (int*)&MarginSize.cy};
    for (int i = 0; i < _countof(lengths); i++)
        *lengths[i] = SalDpiScaleLength(*lengths[i], from, dpi);
    ChildDialogRect = SalDpiScaleRect(ChildDialogRect, from, dpi);

    SetWindowPos(HWindow, NULL, suggested->left, suggested->top, suggested->right - suggested->left,
                 suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
    LayoutControls();
    RedrawWindow(HWindow, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}

void CTreePropHolderDlg::LayoutControls()
{
    if (ChildDialog == NULL || ChildDialog->HWindow == NULL)
        return;

    RECT cRect;
    GetClientRect(HWindow, &cRect);

    int sepY = cRect.bottom - MarginSize.cy - ButtonSize.cy - MarginSize.cy - 1;

    GripSize.cx = SalDpiMetric(SM_CXVSCROLL);
    GripSize.cy = SalDpiMetric(SM_CYHSCROLL);

    HDWP hdwp = HANDLES(BeginDeferWindowPos(7));
    if (hdwp != NULL)
    {
        // treeview
        hdwp = HANDLES(DeferWindowPos(hdwp, HTreeView, NULL,
                                      MarginSize.cx,
                                      MarginSize.cy,
                                      TreeWidth,
                                      sepY - 2 * MarginSize.cy,
                                      SWP_NOZORDER));
        // caption
        int captionX = MarginSize.cx + TreeWidth + MarginSize.cx;
        HWND hCaption = GetDlgItem(HWindow, _TPD_IDC_CAPTION);
        hdwp = HANDLES(DeferWindowPos(hdwp, hCaption, NULL,
                                      captionX,
                                      MarginSize.cy,
                                      cRect.right - MarginSize.cx - captionX,
                                      CaptionHeight,
                                      SWP_NOZORDER));
        // child dialog
        int dlgX = MarginSize.cx + TreeWidth + MarginSize.cx;
        int dlgY = MarginSize.cy + CaptionHeight + MarginSize.cy;
        ChildDialogRect.left = dlgX;
        ChildDialogRect.top = dlgY;
        ChildDialogRect.right = cRect.right - MarginSize.cx;
        ChildDialogRect.bottom = sepY - MarginSize.cy;
        hdwp = HANDLES(DeferWindowPos(hdwp, ChildDialog->HWindow, NULL,
                                      ChildDialogRect.left,
                                      ChildDialogRect.top,
                                      ChildDialogRect.right - ChildDialogRect.left,
                                      ChildDialogRect.bottom - ChildDialogRect.top,
                                      SWP_NOZORDER));
        // separator
        HWND hSeparator = GetDlgItem(HWindow, _TPD_IDC_SEP);
        hdwp = HANDLES(DeferWindowPos(hdwp, hSeparator, NULL,
                                      MarginSize.cx,
                                      sepY,
                                      cRect.right - 2 * MarginSize.cx,
                                      1,
                                      SWP_NOZORDER));
        // OK button
        int buttonsX = cRect.right - (2 * ButtonSize.cx + ButtonMargin) - GripSize.cx / 2;
        int buttonsY = sepY + 1 + MarginSize.cy;
        HWND hOK = GetDlgItem(HWindow, _TPD_IDC_OK);
        hdwp = HANDLES(DeferWindowPos(hdwp, hOK, NULL,
                                      buttonsX,
                                      buttonsY,
                                      ButtonSize.cx,
                                      ButtonSize.cy,
                                      SWP_NOZORDER));
        // Cancel button
        HWND hCancel = GetDlgItem(HWindow, IDCANCEL);
        hdwp = HANDLES(DeferWindowPos(hdwp, hCancel, NULL,
                                      buttonsX + ButtonSize.cx + ButtonMargin,
                                      buttonsY,
                                      ButtonSize.cx,
                                      ButtonSize.cy,
                                      SWP_NOZORDER));
        // Grip (resize)
        HWND hGrip = GetDlgItem(HWindow, _TPD_IDC_GRIP);
        hdwp = HANDLES(DeferWindowPos(hdwp, hGrip, NULL,
                                      cRect.right - GripSize.cx,
                                      cRect.bottom - GripSize.cy,
                                      GripSize.cx,
                                      GripSize.cy,
                                      SWP_NOZORDER));

        HANDLES(EndDeferWindowPos(hdwp));
        // hack: v treeview/common controls je zrejme chyba: pokud naskoci diky obsahu scrollbar,
        // neprekresli se selected polozka, takze je vpravo orizla; muze to souviset s full row
        // select a jeste aero lookem; kazdopadne prekresleni pod W7 neblika, asi si ho muzeme dovolit
        InvalidateRect(HTreeView, NULL, false);
    }
}

int CTreePropHolderDlg::BuildAndMeasureTree()
{
    int width = 0;
    for (int i = 0; i < TPD->Count; i++)
    {
        TVINSERTSTRUCT tvis;
        tvis.hParent = NULL;
        if (TPD->At(i)->ParentPage != NULL)
            tvis.hParent = TPD->At(i)->ParentPage->HTreeItem;
        tvis.hInsertAfter = TVI_LAST;
        tvis.item.mask = TVIF_TEXT | TVIF_STATE | TVIF_PARAM;
        tvis.item.pszText = TPD->At(i)->Title;
        tvis.item.cchTextMax = (int)_tcslen(TPD->At(i)->Title);
        tvis.item.state = 0;
        // POZOR: expandovatelne polozky zde musime expandovat, jinak nasledne TreeView_GetItemRect() vrati FALSE
        // a nahodna data v obdelniku RECT r
        if (TPD->At(i)->Expanded != NULL)
            tvis.item.state |= TVIS_EXPANDED;
        tvis.item.stateMask = tvis.item.state;
        tvis.item.lParam = (LPARAM)TPD->At(i);
#if defined(INSIDE_SALAMANDER) && !defined(_UNICODE)
        TPD->At(i)->HTreeItem = SalTreeViewInsertItemU8(HTreeView, &tvis); // feature 546: the title is UTF-8
#else
        TPD->At(i)->HTreeItem = TreeView_InsertItem(HTreeView, &tvis);
#endif
        RECT r;
        // Radeji navratovou hodnotu TreeView_GetItemRect() vezmeme v potaz
        if (TreeView_GetItemRect(HTreeView, TPD->At(i)->HTreeItem, &r, TRUE) && r.right - r.left > width)
            width = r.right - r.left;
    }
    // Nyni jiz muzeme pozavirat neexpandovane polozky
    for (int i = 0; i < TPD->Count; i++)
    {
        if (TPD->At(i)->Expanded != NULL && *TPD->At(i)->Expanded == FALSE)
            TreeView_Expand(HTreeView, TPD->At(i)->HTreeItem, TVE_COLLAPSE);
    }
    return width;
}

void CTreePropHolderDlg::EnableButtons()
{
}

BOOL CTreePropHolderDlg::SelectPage(int pageIndex)
{
    if (pageIndex < 0 || pageIndex >= TPD->Count)
        return FALSE;
    HWND HHideWindow = NULL;
    if (ChildDialog != NULL)
    {
        HHideWindow = ChildDialog->HWindow;
        ChildDialog = NULL;
    }

    if (pageIndex != CurrentPageIndex)
    {
        ChildDialog = TPD->At(pageIndex);
        if (ChildDialog->HWindow == NULL)
        {
            ChildDialog->SetParent(HWindow);
            ChildDialog->FontPoints = TPD->FontPoints; // feature 570: the same text as the window around it
            ChildDialog->Create();
            if (ChildDialog->HWindow != NULL)
                SalDpiOwnDialogScaling(ChildDialog->HWindow); // feature 536: scaled in OnDpiChanged
        }

        NMHDR nmhdr;
        nmhdr.hwndFrom = HWindow;
        nmhdr.idFrom = 0;
        nmhdr.code = PSN_SETACTIVE;
        SendMessage(ChildDialog->HWindow, WM_NOTIFY, 0, (LPARAM)&nmhdr);

        if (HHideWindow != NULL)
            SetWindowPos(HHideWindow, 0, 0, 0, 0, 0, SWP_NOZORDER | SWP_NOMOVE | SWP_NOSIZE | SWP_NOREDRAW | SWP_HIDEWINDOW);

        CaptionWindow->SetText(ChildDialog->Title);

        SetWindowPos(ChildDialog->HWindow, HTreeView,
                     ChildDialogRect.left, ChildDialogRect.top,
                     ChildDialogRect.right - ChildDialogRect.left,
                     ChildDialogRect.bottom - ChildDialogRect.top,
                     SWP_SHOWWINDOW);
        CurrentPageIndex = pageIndex;
        EnableButtons();
    }
    return TRUE;
}

void CTreePropHolderDlg::OnCtrlTab(BOOL shift)
{
    int pageIndex = CurrentPageIndex;
    pageIndex += shift ? -1 : 1;
    if (pageIndex < 0)
        pageIndex = TPD->Count - 1;
    if (pageIndex >= TPD->Count)
        pageIndex = 0;
    if (pageIndex != CurrentPageIndex)
    {
        if (TreeView_SelectItem(HTreeView, TPD->At(pageIndex)->HTreeItem))
        {
            HWND hFocus = GetFocus();
            if (hFocus != HTreeView)
            {
                HWND hFirst = GetNextDlgTabItem(ChildDialog->HWindow, NULL, FALSE);
                if (hFirst != NULL)
                    SetFocus(hFirst);
                else
                    SetFocus(HTreeView);
            }
        }
    }
}

int CTreePropHolderDlg::ExecuteIndirect(LPCDLGTEMPLATE hDialogTemplate)
{
    HWND hOldFocus = GetFocus();
    EnableWindow(Parent, FALSE);
    // ui font: Execute wrote the points it chose for the window and its pages (FontPoints)
    // code-page text: the dialog's title is set from TPD->Caption in its WM_INITDIALOG
    CreateDialogIndirectParam(Modul, hDialogTemplate, Parent,
                              (DLGPROC)CDialog::CDialogProc, (LPARAM)this);
    MSG msg;
    // feature 093: wide loop - typed characters reach the Unicode text fields of
    // the pages intact; neutral for code-page windows
    while (ExitButton == -1 && GetMessageW(&msg, NULL, 0, 0))
    {
        CWindowsObject* wnd = WindowsManager.GetWindowPtr(GetActiveWindow());
        if ((msg.message == WM_KEYDOWN || msg.message == WM_KEYUP) &&
            msg.wParam == VK_TAB && (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0)
        {
            if (msg.message == WM_KEYDOWN)
                OnCtrlTab((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0);
        }
        else if (wnd == NULL || !wnd->Is(otDialog) || !IsDialogMessageW(wnd->HWindow, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(Parent, TRUE);
    DestroyWindow(HWindow);
    SetFocus(hOldFocus);
    return ExitButton;
}

WORD* CTreePropDialog::lpdwAlign(WORD* lpIn)
{
    DWORD_PTR ul;
    ul = (DWORD_PTR)lpIn;
    ul += 3;
    ul >>= 2;
    ul <<= 2;
    return (WORD*)ul;
}

// the narrow form of a page's title: UTF-8 in the program (feature 546)
#ifdef INSIDE_SALAMANDER
#define SHEETS_TEXT_CP CP_UTF8
#else
#define SHEETS_TEXT_CP CP_ACP
#endif

int WinLibCopyText(WCHAR* buf, const TCHAR* text, int bufLen)
{
#ifdef UNICODE
    lstrcpyn(buf, text, bufLen);
    return (int)wcslen(buf) + 1;
#elif defined(INSIDE_SALAMANDER)
    CSalShownText w(text); // feature 546: UTF-8, else the code page; cut at a whole letter
    int len = min(w.Len, bufLen - 1);
    if (len < w.Len && len > 0 && IS_LOW_SURROGATE(w.Text[len]) && IS_HIGH_SURROGATE(w.Text[len - 1]))
        len--;
    memcpy(buf, w.Text, len * sizeof(WCHAR));
    buf[len] = 0;
    return len + 1;
#else  // UNICODE
    return MultiByteToWideChar(CP_ACP, 0, text, -1, buf, bufLen);
#endif // UNICODE
}

int CTreePropDialog::AddItemEx(LPWORD& lpw, const TCHAR* className, WORD id, int x, int y, int cx, int cy,
                               UINT style, UINT exStyle, const TCHAR* text)
{
    lpw = lpdwAlign(lpw); // align DLGITEMTEMPLATEEX on DWORD boundary
    *(DWORD*)lpw = 0;     // helpID
    lpw += 2;
    *(DWORD*)lpw = exStyle; // exStyle
    lpw += 2;
    *(DWORD*)lpw = style; // style
    lpw += 2;
    *lpw++ = x;
    *lpw++ = y;
    *lpw++ = cx;
    *lpw++ = cy;
    *(DWORD*)lpw = id; // id
    lpw += 2;
    LPWSTR lpwsz = (LPWSTR)lpw;
    lpw += WinLibCopyText(lpwsz, className, 50);
    if (text == NULL)
        *lpw++ = 0; // no name
    else
    {
        lpwsz = (LPWSTR)lpw;
        lpw += WinLibCopyText(lpwsz, text, 50);
    }
    *lpw++ = 0; // no creation data
    return TRUE;
}

int CTreePropDialog::Execute(const TCHAR* buttonOK,
                             const TCHAR* buttonCancel)
{
    if (Count > 0)
    {
        RECT maxPageRect;
        SetRectEmpty(&maxPageRect);

        // zjistim maximalni rozmery
        for (int i = 0; i < Count; i++)
        {
            At(i)->ParentDialog = this;
            HRSRC hrsrc = FindResource(Modul, MAKEINTRESOURCE(At(i)->ResID), RT_DIALOG);
            if (hrsrc == NULL)
            {
                TRACE_ET(_T("Unable to find resource for page number: ") << i);
                return 0;
            }
            HGLOBAL hglb = LoadResource(Modul, hrsrc);
            WORD* pageTemplate = (WORD*)LockResource(hglb);
            if (pageTemplate == NULL)
            {
                TRACE_ET(_T("Unable to find resource for page number: ") << i);
                return 0;
            }
            BOOL dlgEx = *pageTemplate /*dlgVer*/ == 1 && *(pageTemplate + 1) /*signature*/ == 0xffff; // DLGEX
            if (!dlgEx)
                TRACE_CT(_T("CTreePropDialog::Execute(): DLG is no longer supported! PageResID=") << At(i)->ResID);
            DWORD dlgStyle = 0;
            short dlgCX = 0;
            short dlgCY = 0;
            WCHAR* dlgTitle = NULL;

            dlgStyle = *(DWORD*)(pageTemplate + 6); // style
            dlgCX = *(short*)(pageTemplate + 11);   // cx
            dlgCY = *(short*)(pageTemplate + 12);   // cy
            WORD* t = pageTemplate + 13;            // menu, preskocime na tridu dialogu, a pak na jeho titulek
            if (*t == 0)
                t++; // zadne menu
            else
            {
                if (*t == 0xffff)
                    t += 2; // menu ID
                else
                    t += wcslen((wchar_t*)t) + 1; // menu string
            }
            if (*t == 0)
                t++; // zadna trida dialogu
            else
            {
                if (*t == 0xffff)
                    t += 2; // ID tridy dialogu
                else
                    t += wcslen((wchar_t*)t) + 1; // string tridy dialogu
            }
            dlgTitle = (WCHAR*)t;

            if (At(i)->Title == NULL)
            {
                int len = 1;
                if (dlgStyle & WS_CAPTION)
                {
#ifdef UNICODE
                    len += (int)wcslen(dlgTitle) + 1;
#else  // UNICODE
                    len += WideCharToMultiByte(SHEETS_TEXT_CP, 0, dlgTitle, -1, NULL, 0, NULL, NULL);
#endif // UNICODE
                }
                At(i)->Title = new TCHAR[len];
                if (len > 1)
                {
#ifdef UNICODE
                    lstrcpyn(At(i)->Title, dlgTitle, len);
#else  // UNICODE
                    WideCharToMultiByte(SHEETS_TEXT_CP, 0, dlgTitle, -1, At(i)->Title, len, NULL, NULL);
#endif // UNICODE
                }
                At(i)->Title[len - 1] = 0;
            }

            if (dlgCX > maxPageRect.right)
                maxPageRect.right = dlgCX;
            if (dlgCY > maxPageRect.bottom)
                maxPageRect.bottom = dlgCY;
        }

        // vyska od spodniho okraje dialogu ke spodku TreeView a ChildDialogu
        int lowMargin = 2 * _TPD_TOPMARGIN + _TPD_BUTTON_H + _TPD_TOPMARGIN + _TPD_TOPMARGIN / 2;
        SIZE dialogSize;
        dialogSize.cx = _TPD_LEFTMARGIN + _TPD_TREE_W + _TPD_LEFTMARGIN + maxPageRect.right +
                        _TPD_LEFTMARGIN;
        dialogSize.cy = _TPD_TOPMARGIN + _TPD_CAPTION_H + _TPD_TOPMARGIN + maxPageRect.bottom +
                        lowMargin;
        const DWORD style = WS_VISIBLE | WS_POPUP | WS_BORDER | WS_SYSMENU | WS_CAPTION |
                            DS_SETFONT | DS_MODALFRAME | DS_CENTER | DS_FIXEDSYS | WS_SIZEBOX;
        // feature 570: one size of the text for the window and all its pages, so that the largest one fits the screen;
        // the tree takes up to 180 units (the longest title of a page in the shipped languages)
        FontPoints = SalUiFitPoints(Dialog.GetParent(), dialogSize.cx + 180 - _TPD_TREE_W, dialogSize.cy, style, 0);

        // postavim template dialogu: DLG nebo DLGEX, podle formatu stranek, musi byt shodny,
        // jinak dochazi k orezu controlu a lisi se pisma stranek a zbytku tree property dialogu

        HGLOBAL hgbl;

        LPWORD lpw;
        LPWSTR lpwsz;
        hgbl = GlobalAlloc(GMEM_ZEROINIT, 1024);
        if (!hgbl)
            return -1;
        lpw = (LPWORD)GlobalLock(hgbl); // Define a dialog box.
        *lpw++ = 1;
        *lpw++ = 0xffff;  // DLGEX
        *(DWORD*)lpw = 0; // helpID
        lpw += 2;
        *(DWORD*)lpw = 0; // exStyle
        lpw += 2;
        // style
        *(DWORD*)lpw = style;
        lpw += 2;
        *lpw++ = 7; // cDlgItems (number of controls)
        *lpw++ = 0; // x
        *lpw++ = 0; // y
        *lpw++ = 0; // cx
        *lpw++ = 0; // cy
        *lpw++ = 0; // no menu
        *lpw++ = 0; // predefined dialog box class (by default)
        lpwsz = (LPWSTR)lpw;
        lpw += WinLibCopyText(lpwsz, Caption, 100); // title
        *lpw++ = (WORD)FontPoints;                  // velikost fontu
        *lpw++ = FW_NORMAL;                         // font weight
        *(BYTE*)lpw = FALSE;                        // is font italic?
        *((BYTE*)lpw + 1) = DEFAULT_CHARSET;        // font charset, as in the pages
        lpw++;
        lpwsz = (LPWSTR)lpw; // font typeface
        lpw += WinLibCopyText(lpwsz, _T("Segoe UI"), 50);

        BOOL appIsThemed = IsAppThemed();

        // TreeView
        AddItemEx(lpw, WC_TREEVIEW, _TPD_IDC_TREE,
                  0, 0, 0, 0,
                  WS_BORDER | WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                      TVS_DISABLEDRAGDROP | TVS_HASBUTTONS | TVS_LINESATROOT | TVS_SHOWSELALWAYS |
                      (appIsThemed ? TVS_FULLROWSELECT : TVS_HASLINES),
                  0, NULL);
        // Caption
        AddItemEx(lpw, _T("static"), _TPD_IDC_CAPTION,
                  0, 0, 0, 0,
                  WS_CHILD | WS_VISIBLE, 0, NULL);
        // Static, ktery je behem initu nahrazen child dialogem
        AddItemEx(lpw, _T("static"), _TPD_IDC_RECT,
                  0, 0, maxPageRect.right, maxPageRect.bottom,
                  WS_CHILD, 0, NULL);
        // Separator
        AddItemEx(lpw, _T("static"), _TPD_IDC_SEP,
                  0, 0, 0, 0,
                  WS_GROUP | WS_CHILD | WS_VISIBLE | SS_ETCHEDHORZ, 0, NULL);
        // Spodni rada tlacitek
        AddItemEx(lpw, _T("button"), _TPD_IDC_OK,
                  0, 0, 0, 0,
                  WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON | WS_TABSTOP, 0, buttonOK);
        AddItemEx(lpw, _T("button"), IDCANCEL,
                  0, 0, 0, 0,
                  WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP, 0, buttonCancel);
        // Grip (resize)
        AddItemEx(lpw, _T("scrollbar"), _TPD_IDC_GRIP,
                  0, 0, 0, 0,
                  WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | SBS_SIZEBOX | SBS_SIZEBOXBOTTOMRIGHTALIGN, 0, _T(""));

        GlobalUnlock(hgbl);

        return Dialog.ExecuteIndirect((LPDLGTEMPLATE)hgbl);
    }
    else
    {
        TRACE_ET(_T("Incorrect call to CPropertyDialog::Execute."));
        return -1;
    }
}

int CTreePropDialog::GetCurSel()
{
    TVITEM item;
    item.hItem = TreeView_GetSelection(Dialog.HTreeView);
    item.mask = TVIF_PARAM;
    TreeView_GetItem(Dialog.HTreeView, &item);
    CPropSheetPage* page = (CPropSheetPage*)item.lParam;
    for (int i = 0; i < Count; i++)
        if (At(i) == page)
            return i;
    return -1;
}

int CTreePropDialog::Add(CPropSheetPage* page, CPropSheetPage* parent, BOOL* expanded)
{
    int ret = CPropertyDialog::Add(page);
    if (IsGood())
    {
        page->ParentPage = parent;
        if (expanded != NULL)
            page->Expanded = expanded;
    }
    return ret;
}
