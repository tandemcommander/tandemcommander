// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

/*
	Automation Plugin for Open Salamander
	
	Copyright (c) 2009-2023 Milan Kase <manison@manison.cz>
	Copyright (c) 2010-2023 Open Salamander Authors
	
	cfgdlg.cpp
	Configuration dialog.
*/

#include "precomp.h"
#include "automationplug.h"
#include "cfgdlg.h"
#include "lang\lang.rh"

extern HINSTANCE g_hLangInst;
extern CAutomationPluginInterface g_oAutomationPlugin;
extern CSalamanderGeneralAbstract* SalamanderGeneral;

const _TCHAR CAutomationConfigDialog::SublassPropName[] = _T("AutCfgDlg");

// feature 527: the script folders are UTF-8, the list is used as UTF-16
static const int DIR_TEXT_SIZE = 3 * MAX_PATH; // MAX_PATH units of UTF-16 as UTF-8

static void SetDirText(HWND hwndList, int iItem, const char* dirU8)
{
    WCHAR* w = SplDisplayTextToWAlloc(dirU8);
    LVITEMW lvi = {
        0,
    };
    lvi.pszText = w != NULL ? w : const_cast<WCHAR*>(L"");
    SendMessageW(hwndList, LVM_SETITEMTEXTW, iItem, reinterpret_cast<LPARAM>(&lvi));
    free(w);
}

static void GetDirText(HWND hwndList, int iItem, char (&dirU8)[DIR_TEXT_SIZE])
{
    WCHAR w[MAX_PATH];
    LVITEMW lvi = {
        0,
    };
    w[0] = 0;
    lvi.pszText = w;
    lvi.cchTextMax = _countof(w);
    SendMessageW(hwndList, LVM_GETITEMTEXTW, iItem, reinterpret_cast<LPARAM>(&lvi));
    SplWToU8(w, dirU8, _countof(dirU8));
}

CAutomationConfigDialog::CAutomationConfigDialog(HWND hwndParent)
    : CDialog(g_hLangInst, IDD_CONFIG, IDD_CONFIG, hwndParent)
{
    m_hwndSubclassedEdit = NULL;
    m_pfnSubclassedEdit = NULL;
    m_pHeader = NULL;
    m_nBrowseBtnState = PBS_NORMAL;
    m_bMouseCaptured = false;
    m_bBrowsing = false;
}

INT_PTR CAutomationConfigDialog::DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
    {
        // Transfer variables first.
        INT_PTR res = CDialog::DialogProc(uMsg, wParam, lParam);
        OnInitDialog();
        return res;
    }

    case WM_NOTIFY:
    {
        NMHDR* pnmhdr = reinterpret_cast<NMHDR*>(lParam);
        if (pnmhdr->idFrom == IDC_DIRLIST)
        {
            return OnDirListNotify(pnmhdr);
        }
        break;
    }

    case WM_COMMAND:
    {
        HWND hwndFrom = reinterpret_cast<HWND>(lParam);
        HWND hwndList = GetDlgItem(HWindow, IDC_DIRLIST);
        if (hwndFrom == hwndList || GetParent(hwndFrom) == hwndList)
        {
            // command forwarded from the list view;
            // do not pass it to CDialog::DialogProc,
            // because IDOK would close the dialog
            return FALSE;
        }

        if (LOWORD(wParam) == IDC_DIRLISTHEADER)
        {
            if (OnHeaderCommand(HIWORD(wParam)))
            {
                return TRUE;
            }
        }

        break;
    }

    case WM_USER_RECALCWIDTH:
        // this is posted as the result of end-label-edit
        // notification which may require change of the column
        // width if the new text is longer than the previous one
        ListView_SetColumnWidth(GetDlgItem(HWindow, IDC_DIRLIST),
                                0, LVSCW_AUTOSIZE);
        break;
    }

    return CDialog::DialogProc(uMsg, wParam, lParam);
}

void CAutomationConfigDialog::Transfer(CTransferInfo& ti)
{
    int bEnableDebugger;
    int cDirs;
    int iDir;
    LVITEM lvi = {
        0,
    };
    HWND hwndList = GetDlgItem(HWindow, IDC_DIRLIST);
    _ASSERTE(hwndList);

    if (ti.Type == ttDataToWindow)
    {
        bEnableDebugger = g_oAutomationPlugin.IsDebuggerEnabled();

        LVCOLUMN lvcol = {
            0,
        };
        ListView_InsertColumn(hwndList, 0, &lvcol);

        cDirs = g_oAutomationPlugin.GetScriptDirectoryCount();
        lvi.mask = LVIF_TEXT;
        for (iDir = 0; iDir < cDirs; iDir++)
        {
            lvi.iItem = iDir;
            lvi.pszText = const_cast<PTSTR>("");
            SetDirText(hwndList, ListView_InsertItem(hwndList, &lvi), g_oAutomationPlugin.GetScriptDirectoryRaw(iDir));
        }

        ListView_SetColumnWidth(hwndList, 0, LVSCW_AUTOSIZE);
    }

    ti.CheckBox(IDC_ENABLEDBG, bEnableDebugger);

    if (ti.Type == ttDataFromWindow)
    {
        g_oAutomationPlugin.EnableDebugger(!!bEnableDebugger);

        g_oAutomationPlugin.RemoveAllScriptDirectories();
        cDirs = ListView_GetItemCount(hwndList);
        for (iDir = 0; iDir < cDirs; iDir++)
        {
            char szDir[DIR_TEXT_SIZE];
            GetDirText(hwndList, iDir, szDir);
            g_oAutomationPlugin.AddScriptDirectory(szDir);
        }
    }
}

void CAutomationConfigDialog::OnInitDialog()
{
    if (Parent != NULL)
    {
        SalamanderGeneral->MultiMonCenterWindow(HWindow, Parent, TRUE);
    }

    m_pHeader = SalamanderGUI->AttachToolbarHeader(HWindow,
                                                   IDC_DIRLISTHEADER, GetDlgItem(HWindow, IDC_DIRLIST),
                                                   TLBHDRMASK_NEW | TLBHDRMASK_MODIFY | TLBHDRMASK_DELETE |
                                                       TLBHDRMASK_UP | TLBHDRMASK_DOWN);
    // enable/disable toolbar buttons
    DirSelChanged();
}

BOOL CAutomationConfigDialog::OnDirListNotify(NMHDR* pnmhdr)
{
    switch (pnmhdr->code)
    {
    case LVN_KEYDOWN:
        return OnDirListKeyDown(reinterpret_cast<NMLVKEYDOWN*>(pnmhdr));

    case LVN_BEGINLABELEDIT:
        return OnDirListBeginLabelEdit(reinterpret_cast<NMLVDISPINFO*>(pnmhdr));

    case LVN_ENDLABELEDIT:
        return OnDirListEndLabelEdit(reinterpret_cast<NMLVDISPINFO*>(pnmhdr));

    case LVN_ITEMCHANGED:
        return OnDirListItemChanged(reinterpret_cast<NMLISTVIEW*>(pnmhdr));
    }

    return FALSE;
}

BOOL CAutomationConfigDialog::OnDirListKeyDown(NMLVKEYDOWN* pnmkey)
{
    switch (pnmkey->wVKey)
    {
    case VK_F2:
        return EditDirectory();

    case VK_DELETE:
        return DeleteDirectory();

    case VK_INSERT:
        return NewDirectory();

    case VK_UP:
    case VK_DOWN:
    {
        if (GetKeyState(VK_MENU) & 0x8000) // Alt key
        {
            return MoveDirectory(pnmkey->wVKey == VK_UP ? -1 : +1);
        }
        break;
    }
    }

    return FALSE;
}

BOOL CAutomationConfigDialog::EditDirectory()
{
    int iSel;
    HWND hwndList;

    hwndList = GetDlgItem(HWindow, IDC_DIRLIST);

    iSel = ListView_GetNextItem(hwndList, -1, LVNI_ALL | LVNI_SELECTED);
    if (iSel >= 0)
    {
        ListView_EditLabel(hwndList, iSel);
        return TRUE;
    }

    return FALSE;
}

BOOL CAutomationConfigDialog::DeleteDirectory()
{
    int iSel;
    HWND hwndList;

    hwndList = GetDlgItem(HWindow, IDC_DIRLIST);

    iSel = ListView_GetNextItem(hwndList, -1, LVNI_ALL | LVNI_SELECTED);
    if (iSel >= 0)
    {
        ListView_DeleteItem(hwndList, iSel);

        if (ListView_GetItemCount(hwndList) > 0)
        {
            if (iSel > 0)
            {
                --iSel;
            }

            ListView_SetItemState(hwndList, iSel, LVIS_SELECTED, LVIS_SELECTED);
        }

        return TRUE;
    }

    return FALSE;
}

BOOL CAutomationConfigDialog::MoveDirectory(int iDelta)
{
    int iSel, iNew;
    HWND hwndList;
    LVITEM lvi1 = {
        0,
    };
    LVITEM lvi2 = {
        0,
    };
    char szItemText1[DIR_TEXT_SIZE];
    char szItemText2[DIR_TEXT_SIZE];

    hwndList = GetDlgItem(HWindow, IDC_DIRLIST);

    iSel = ListView_GetNextItem(hwndList, -1, LVNI_ALL | LVNI_SELECTED);
    if (iSel < 0)
    {
        return FALSE;
    }

    iNew = iSel + iDelta;
    if (iNew < 0 || iNew >= ListView_GetItemCount(hwndList))
    {
        return FALSE;
    }

    lvi1.mask = LVIF_STATE;
    lvi1.stateMask = ~0u;
    lvi1.iItem = iSel;
    ListView_GetItem(hwndList, &lvi1);
    GetDirText(hwndList, iSel, szItemText1);

    lvi2.mask = LVIF_STATE;
    lvi2.stateMask = ~0u;
    lvi2.iItem = iNew;
    ListView_GetItem(hwndList, &lvi2);
    GetDirText(hwndList, iNew, szItemText2);

    lvi1.iItem = iNew;
    lvi2.iItem = iSel;
    lvi1.mask = lvi2.mask = LVIF_STATE;
    lvi1.stateMask = lvi2.stateMask = ~0u;

    // swap the items
    ListView_SetItem(hwndList, &lvi1);
    ListView_SetItem(hwndList, &lvi2);
    SetDirText(hwndList, iNew, szItemText1);
    SetDirText(hwndList, iSel, szItemText2);

    return TRUE;
}

BOOL CAutomationConfigDialog::NewDirectory()
{
    LVITEM lvi = {
        0,
    };
    int iSel;
    HWND hwndList;

    hwndList = GetDlgItem(HWindow, IDC_DIRLIST);

    lvi.mask = LVIF_STATE /*LVIF_TEXT*/;
    lvi.iItem = INT_MAX;
    lvi.state = LVIS_SELECTED;
    //lvi.pszText = const_cast<PTSTR>(g_oAutomationPlugin.GetScriptDirectoryRaw(iDir));
    iSel = ListView_InsertItem(hwndList, &lvi);
    ListView_EnsureVisible(hwndList, iSel, FALSE);
    ListView_EditLabel(hwndList, iSel);

    return TRUE;
}

BOOL CAutomationConfigDialog::OnDirListBeginLabelEdit(NMLVDISPINFO* nmlv)
{
    HWND hwndEdit = ListView_GetEditControl(nmlv->hdr.hwndFrom);
    _ASSERTE(IsWindow(hwndEdit));

    // autocomplete must be attached before we subclass
    // the edit control so as not to disrupt the subclass chain
    // during unsubclassing
    SHAutoComplete(hwndEdit, SHACF_FILESYS_DIRS);

    SubclassLabelEdit(hwndEdit);

    m_pHeader->EnableToolbar(0);

    return TRUE;
}

BOOL CAutomationConfigDialog::OnDirListEndLabelEdit(NMLVDISPINFO* nmlv)
{
    UnsubclassLabelEdit();

    if (nmlv->item.pszText == NULL)
    {
        if (!m_bBrowsing)
        {
            // the edit was cancelled,
            // if the text is empty (e.g. new directory insertion
            // was cancelled), delete the item
            TCHAR szText[MAX_PATH];
            LVITEM lvi = {
                0,
            };
            szText[0] = _T('\0');
            lvi.mask = LVIF_TEXT;
            lvi.iItem = nmlv->item.iItem;
            lvi.pszText = szText;
            lvi.cchTextMax = _countof(szText);
            if (ListView_GetItem(nmlv->hdr.hwndFrom, &lvi) && szText[0] == _T('\0'))
            {
                DeleteDirectory();
            }
        }

        DirSelChanged();

        return TRUE;
    }
    else if (nmlv->item.pszText[0] == _T('\0'))
    {
        // the text was deleted, remove the item
        DeleteDirectory();
        return TRUE;
    }

    // TODO: validate the path

    // accept the edited text
    SetWindowLongPtr(HWindow, DWLP_MSGRESULT, TRUE);

    // the column width might change;
    // defer recalculating it until the new text is set
    // after we return from this notification handler
    PostMessage(HWindow, WM_USER_RECALCWIDTH, 0, 0);

    DirSelChanged();

    return TRUE;
}

BOOL CAutomationConfigDialog::OnDirListItemChanged(NMLISTVIEW* nmlv)
{
    DirSelChanged();
    return TRUE;
}

void CAutomationConfigDialog::DirSelChanged()
{
    DWORD dwEnable;
    int iSel;
    HWND hwndList;

    hwndList = GetDlgItem(HWindow, IDC_DIRLIST);
    dwEnable = TLBHDRMASK_NEW;

    iSel = ListView_GetNextItem(hwndList, -1, LVNI_ALL | LVNI_SELECTED);
    if (iSel >= 0)
    {
        dwEnable |= TLBHDRMASK_MODIFY | TLBHDRMASK_DELETE;

        if (iSel != 0)
        {
            dwEnable |= TLBHDRMASK_UP;
        }

        int cItems = ListView_GetItemCount(hwndList);
        _ASSERTE(cItems > 0);
        if (iSel != cItems - 1)
        {
            dwEnable |= TLBHDRMASK_DOWN;
        }
    }

    m_pHeader->EnableToolbar(dwEnable);
}

BOOL CAutomationConfigDialog::OnHeaderCommand(int nId)
{
    switch (nId)
    {
    case TLBHDR_MODIFY:
        return EditDirectory();

    case TLBHDR_NEW:
        return NewDirectory();

    case TLBHDR_DELETE:
        return DeleteDirectory();

    case TLBHDR_UP:
        return MoveDirectory(-1);

    case TLBHDR_DOWN:
        return MoveDirectory(1);

    default:
        _ASSERTE(0);
    }

    return FALSE;
}

void CAutomationConfigDialog::SubclassLabelEdit(HWND hwndEdit)
{
    if (!SetProp(hwndEdit, SublassPropName, this))
    {
        return;
    }

    m_hwndSubclassedEdit = hwndEdit;
    m_pfnSubclassedEdit = reinterpret_cast<WNDPROC>(SetWindowLongPtrW( // the W call keeps the edit a Unicode window
        hwndEdit, GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(&LabelEditSubclassProc)));

    m_nBrowseBtnState = PBS_NORMAL;
    m_bMouseCaptured = false;
}

void CAutomationConfigDialog::UnsubclassLabelEdit()
{
    if (IsWindow(m_hwndSubclassedEdit))
    {
        SetWindowLongPtrW(m_hwndSubclassedEdit, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(m_pfnSubclassedEdit));
        SetProp(m_hwndSubclassedEdit, SublassPropName, NULL);
    }

    m_hwndSubclassedEdit = NULL;
    m_pfnSubclassedEdit = NULL;
}

LRESULT CALLBACK CAutomationConfigDialog::LabelEditSubclassProc(
    HWND hwnd,
    UINT uMsg,
    WPARAM wParam,
    LPARAM lParam)
{
    LRESULT res;
    CAutomationConfigDialog* pDialog;
    pDialog = reinterpret_cast<CAutomationConfigDialog*>(GetProp(hwnd, SublassPropName));
    _ASSERTE(pDialog);

    switch (uMsg)
    {
    case WM_WINDOWPOSCHANGING:
    {
        WINDOWPOS* wp = reinterpret_cast<WINDOWPOS*>(lParam);
        if (!(wp->flags & SWP_NOSIZE))
        {
            HWND hwndList = GetDlgItem(pDialog->HWindow, IDC_DIRLIST);
            RECT rc = {
                0,
            };
#if 0				
				rc.left = LVIR_BOUNDS;
				SendMessage(hwndList, LVM_GETITEMRECT, 0,
					reinterpret_cast<LPARAM>(&rc));

#else
            GetClientRect(hwndList, &rc);
            rc.left += 4;
#endif
            wp->cx = rc.right - rc.left;
        }
        break;
    }

    case WM_NCCALCSIZE:
    {
        NCCALCSIZE_PARAMS* nccs;

        res = CallWindowProcW(pDialog->m_pfnSubclassedEdit,
                             hwnd, uMsg, wParam, lParam);

        nccs = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
        pDialog->m_rcBrowseBtn = nccs->rgrc[0];
        nccs->rgrc[0].right -= BROWSEBTN_WIDTH;
        pDialog->m_rcBrowseBtn.left = nccs->rgrc[0].right;
        if (wParam)
        {
            // convert button coordinates from parent
            // client coordinates to control window
            // coordinates
            OffsetRect(&pDialog->m_rcBrowseBtn,
                       -nccs->rgrc[1].left,
                       -nccs->rgrc[1].top);
        }

        // normalize rect
        LONG tmp;
        if (pDialog->m_rcBrowseBtn.left > pDialog->m_rcBrowseBtn.right)
        {
            tmp = pDialog->m_rcBrowseBtn.left;
            pDialog->m_rcBrowseBtn.left = pDialog->m_rcBrowseBtn.right;
            pDialog->m_rcBrowseBtn.right = tmp;
        }
        if (pDialog->m_rcBrowseBtn.top > pDialog->m_rcBrowseBtn.bottom)
        {
            tmp = pDialog->m_rcBrowseBtn.top;
            pDialog->m_rcBrowseBtn.top = pDialog->m_rcBrowseBtn.bottom;
            pDialog->m_rcBrowseBtn.bottom = tmp;
        }

        // FIXME
        OffsetRect(&pDialog->m_rcBrowseBtn, -1, -pDialog->m_rcBrowseBtn.top);

        return res;
    }

    case WM_NCPAINT:
    {
        res = CallWindowProcW(pDialog->m_pfnSubclassedEdit,
                             hwnd, uMsg, wParam, lParam);

        pDialog->DrawBrowseBtn();

        return res;
    }

    case WM_NCHITTEST:
    {
        res = CallWindowProcW(pDialog->m_pfnSubclassedEdit,
                             hwnd, uMsg, wParam, lParam);

        if (res == HTNOWHERE && pDialog->ScreenPointInButtonRect(MAKEPOINTS(lParam)))
        {
            res = HTMENU;
        }

        return res;
    }

    case WM_NCLBUTTONDOWN:
    {
        res = CallWindowProcW(pDialog->m_pfnSubclassedEdit,
                             hwnd, uMsg, wParam, lParam);

        if (pDialog->ScreenPointInButtonRect(MAKEPOINTS(lParam)))
        {
            SetCapture(hwnd);
            pDialog->m_bMouseCaptured = true;
            pDialog->m_nBrowseBtnState = PBS_PRESSED;
            pDialog->DrawBrowseBtn();
        }

        return res;
    }

    case WM_LBUTTONUP:
    {
        res = CallWindowProcW(pDialog->m_pfnSubclassedEdit,
                             hwnd, uMsg, wParam, lParam);

        if (pDialog->m_bMouseCaptured)
        {
            POINT pt;

            pt.x = GET_X_LPARAM(lParam);
            pt.y = GET_Y_LPARAM(lParam);

            ReleaseCapture();
            pDialog->m_bMouseCaptured = false;

            if (pDialog->m_nBrowseBtnState != PBS_NORMAL)
            {
                pDialog->m_nBrowseBtnState = PBS_NORMAL;
                pDialog->DrawBrowseBtn();
            }

            ClientToScreen(hwnd, &pt);
            if (pDialog->ScreenPointInButtonRect(pt))
            {
                pDialog->OnBrowseBtnClicked();
            }
        }

        return res;
    }

    case WM_NCDESTROY:
        SetProp(hwnd, SublassPropName, NULL);
        break;
    }

    return CallWindowProcW(pDialog->m_pfnSubclassedEdit, hwnd, uMsg, wParam, lParam);
}

void CAutomationConfigDialog::DrawBrowseBtn()
{
    bool bFallback = true;
    HDC hDC = GetWindowDC(m_hwndSubclassedEdit);

    HTHEME hTheme;

    hTheme = OpenThemeData(m_hwndSubclassedEdit, L"button");
    if (hTheme != NULL)
    {
        bFallback = false;
        DrawThemeBackground(hTheme, hDC, BP_PUSHBUTTON, m_nBrowseBtnState, &m_rcBrowseBtn, NULL);
        CloseThemeData(hTheme);
    }

    if (bFallback)
    {
        UINT uState = 0;

        if (m_nBrowseBtnState == PBS_HOT)
        {
            uState = DFCS_HOT;
        }
        else if (m_nBrowseBtnState == PBS_PRESSED)
        {
            uState = DFCS_PUSHED;
        }

        DrawFrameControl(hDC, &m_rcBrowseBtn, DFC_BUTTON, DFCS_BUTTONPUSH | uState);
    }

    int width = m_rcBrowseBtn.right - m_rcBrowseBtn.left;
    int height = m_rcBrowseBtn.bottom - m_rcBrowseBtn.top;
    HDC hMemDC = CreateCompatibleDC(hDC);
    HBITMAP hMaskBmp = CreateBitmap(width, height, 1, 1, NULL);
    HGDIOBJ hOldBmp = SelectObject(hMemDC, hMaskBmp);

    RECT rcArrow;
    rcArrow.left = rcArrow.top = 0;
    rcArrow.right = width;
    rcArrow.bottom = height;
    DrawFrameControl(hMemDC, &rcArrow, DFC_MENU, DFCS_MENUARROW);

    SetTextColor(hDC, GetSysColor(COLOR_BTNTEXT));
    BitBlt(hDC, m_rcBrowseBtn.left + 1, m_rcBrowseBtn.top + 1, width, height, hMemDC, 0, 0, SRCAND);
    SelectObject(hMemDC, hOldBmp);
    DeleteDC(hMemDC);

    ReleaseDC(m_hwndSubclassedEdit, hDC);
}

bool CAutomationConfigDialog::ScreenPointInButtonRect(POINT pt)
{
    RECT rcEdit;

    GetWindowRect(m_hwndSubclassedEdit, &rcEdit);
    pt.x -= rcEdit.left;
    pt.y -= rcEdit.top;
    return !!PtInRect(&m_rcBrowseBtn, pt);
}

void CAutomationConfigDialog::OnBrowseBtnClicked()
{
    HMENU hMenu;
    HMENU hPopup;
    int nId;
    RECT rcBtnScreen;

    hMenu = LoadMenu(g_hLangInst, MAKEINTRESOURCE(IDM_BROWSE));
    _ASSERTE(hMenu);

    hPopup = GetSubMenu(hMenu, 0);
    _ASSERTE(hPopup);

    rcBtnScreen = m_rcBrowseBtn;
    MapWindowPoints(m_hwndSubclassedEdit, NULL, (POINT*)&rcBtnScreen, 2);

    nId = TrackPopupMenuEx(hPopup, TPM_NONOTIFY | TPM_RETURNCMD,
                           rcBtnScreen.right, rcBtnScreen.top,
                           m_hwndSubclassedEdit, NULL);

    DestroyMenu(hMenu);

    switch (nId)
    {
    case ID_BROWSE:
    {
        char szInit[DIR_TEXT_SIZE]; // UTF-8
        char szPath[DIR_TEXT_SIZE];

        SplGetWindowTextU8(m_hwndSubclassedEdit, szInit, _countof(szInit)); // empty when it does not fit

        m_bBrowsing = true;

        HWND hwndList = GetDlgItem(HWindow, IDC_DIRLIST);
        int iSel = ListView_GetNextItem(hwndList, -1, LVNI_ALL | LVNI_SELECTED);

        if (SalamanderGeneral->GetTargetDirectoryU8(
                HWindow,
                SplLoadStrU8(SalamanderGeneral, g_hLangInst, IDS_ADDDIRTITLE),
                SplLoadStrU8(SalamanderGeneral, g_hLangInst, IDS_ADDDIRDESCR),
                szPath, _countof(szPath), FALSE,
                szInit))
        {
            SetDirText(hwndList, iSel, szPath);
            ListView_SetColumnWidth(hwndList, 0, LVSCW_AUTOSIZE);
        }
        else
        {
            GetDirText(hwndList, iSel, szInit);
            if (iSel >= 0 && szInit[0] == 0)
            {
                DeleteDirectory();
            }
        }

        m_bBrowsing = false;

        DirSelChanged();

        break;
    }

    case ID_SALDIR:
        InsertVariable(_T("$(SalDir)"));
        break;

    case ID_ENVVAR:
        InsertVariable(_T("$[]"), 2);
        break;
    }
}

void CAutomationConfigDialog::InsertVariable(PCTSTR pszVar, int nCaretPos)
{
    int iStart, iEnd, nLen;

    nLen = GetWindowTextLength(m_hwndSubclassedEdit);
    SendMessage(m_hwndSubclassedEdit, EM_GETSEL, (WPARAM)&iStart, (LPARAM)&iEnd);
    if (iStart == 0 && iEnd == nLen)
    {
        iStart = nLen;
        SendMessage(m_hwndSubclassedEdit, EM_SETSEL, iStart, iStart);
    }

    SendMessage(m_hwndSubclassedEdit, EM_REPLACESEL, TRUE, (LPARAM)pszVar);

    if (nCaretPos < 0)
    {
        iStart += (int)_tcslen(pszVar);
    }
    else
    {
        iStart += nCaretPos;
    }

    SendMessage(m_hwndSubclassedEdit, EM_SETSEL, iStart, iStart);
}
