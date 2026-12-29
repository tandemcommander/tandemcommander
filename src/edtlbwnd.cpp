// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#include "precomp.h"

#include "edtlbwnd.h"
#include "gui.h"

//****************************************************************************
//
// CEditLBEdit
//

CEditLBEdit::CEditLBEdit(CEditListBox* editLB)
    : CWindow(ooAllocated, TRUE /* feature 093: a Unicode edit, see CEditListBox::OnBeginEdit */)
{
    EditLB = editLB;
}

LRESULT
CEditLBEdit::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CEditLBEdit::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_GETDLGCODE:
    {
        return DLGC_WANTALLKEYS;
    }

    case WM_SYSKEYDOWN:
    {
        switch (wParam)
        {
        case VK_UP:
        case VK_DOWN:
        {
            if ((GetKeyState(VK_MENU) & 0x8000) != 0)
            {
                EditLB->OnPressButton();
                return 0;
            }
            break;
        }
        }
        break;
    }

    case WM_KEYDOWN:
    {
        switch (wParam)
        {
        case VK_RETURN:
        {
            EditLB->OnSaveEdit();
            if (EditLB->EditRefused) // feature 468: too long - the edit stays open, the message follows
                return 0;
            PostMessage(EditLB->HWindow, WM_COMMAND, MAKELPARAM(0, EN_KILLFOCUS), 0);
            EditLB->OnEndEdit();
            return 0;
        }

        case VK_ESCAPE:
        case VK_F2:
        {
            EditLB->OnEndEdit(); // discard changes
            return 0;
        }

        case VK_F4:
        {
            if (EditLB->Flags & ELB_RIGHTARROW)
            {
                EditLB->OnPressButton();
                return 0;
            }
            break;
        }

        case VK_TAB:
        {
            EditLB->OnSaveEdit();
            if (EditLB->EditRefused) // feature 468: too long - the edit stays open, the message follows
                return 0;
            PostMessage(EditLB->HWindow, WM_KEYDOWN, wParam, lParam);
            EditLB->OnEndEdit();
            return 0;
        }
        }
        break;
    }

    case WM_KILLFOCUS:
    {
        EditLB->OnSaveEdit(TRUE, (HWND)wParam); // feature 468: refused -> the list box keeps the edit open (EN_KILLFOCUS)
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

//****************************************************************************
//
// CEditListBox
//

// feature 093: the list box keeps its kind (contract D3), so the character that
// starts the in-place editing arrives as typed (see WM_CHAR)
CEditListBox::CEditListBox(HWND hDlg, int ctrlID, DWORD flags, CObjectOrigin origin)
    : CWindow(hDlg, ctrlID, origin, IsWindowUnicode(GetDlgItem(hDlg, ctrlID)))
{
    HDlg = hDlg;
    Header = NULL;
    Flags = flags;
    // feature 468 (review 3): the edit's state is set before DeleteAllItems - it reads it
    // (OnItemsChanging); uninitialised heap could end a never-opened edit through a dangling pointer
    EditLine = NULL;
    SaveDisabled = TRUE;
    EditRefused = FALSE;
    RefusalPosted = FALSE;
    ShowingRefusal = FALSE;
    EditIndex = -1;
    DeleteAllItems();
    DragAnchorIndex = -1;

    HNormalFont = NULL;
    HBoldFont = NULL;

    ButtonPressed = FALSE;
    ButtonDrag = FALSE;

    WaitForDrag = FALSE;
    Dragging = FALSE;
    HMarkWindow = NULL;

    CreateFonts();

    // MakeDragList subclasses the list box and we stop receiving basic messages
    // such as WM_LBUTTONDOWN, WM_MOUSEMOVE, ect. That makes this function unusable,
    // so we implement drag&drop support ourselves.
    //  MakeDragList(HWindow);
    //  DragNotify = RegisterWindowMessage(DRAGLISTMSGSTRING);
}

void CEditListBox::CreateFonts()
{
    HFONT hFont = (HFONT)SendMessage(HWindow, WM_GETFONT, 0, 0);

    LOGFONT lf;
    GetObject(hFont, sizeof(lf), &lf);
    // construct two fonts
    if (HNormalFont != NULL)
        HANDLES(DeleteObject(HNormalFont));
    if (HBoldFont != NULL)
        HANDLES(DeleteObject(HBoldFont));
    HNormalFont = HANDLES(CreateFontIndirect(&lf));
    lf.lfWeight = FW_BOLD;
    HBoldFont = HANDLES(CreateFontIndirect(&lf));

    TEXTMETRIC tm;
    HDC hdc = HANDLES(GetDC(HWindow));
    HFONT hOldFont = (HFONT)SelectObject(hdc, hFont);
    GetTextMetrics(hdc, &tm);
    SelectObject(hdc, hOldFont);
    HANDLES(ReleaseDC(HWindow, hdc));
    int itemHeight = max(tm.tmHeight + 4, SalDpiSmallIconOfWindow(HWindow));
    SendMessage(HWindow, LB_SETITEMHEIGHT, 0, MAKELPARAM(itemHeight, 0));
}

CEditListBox::~CEditListBox()
{
    if (HNormalFont != NULL)
        HANDLES(DeleteObject(HNormalFont));
    if (HBoldFont != NULL)
        HANDLES(DeleteObject(HBoldFont));
}

// feature 468 (review 2): the owner changes the list at 'index' while an in-place edit may be open -
// 'delta' 1 = an item inserted there, -1 = the item there deleted, 0 = the empty "new" row at 'index'
// turned into an item. A refused edit stays open across the owner's commands (Reset, Add, the Submenu
// check box, a dialog closed by its X), so its item can move or vanish: outside the edit's own save an
// edit whose item moves or changes is given up (nothing stored); inside the save (the owner adds the
// saved item) EditIndex follows the item. A change after the edit's item moves nothing.
void CEditListBox::OnItemsChanging(int index, int delta)
{
    if (EditLine == NULL || EditIndex < 0 || index > EditIndex)
        return;
    if (!SaveDisabled) // with an edit open, SaveDisabled is TRUE only inside OnSaveEdit (and OnEndEdit's DestroyWindow)
    {
        OnEndEdit();
        EditIndex = -1;
        return;
    }
    if (delta < 0 && index == EditIndex)
        EditIndex = -1;
    else
        EditIndex += delta;
}

int CEditListBox::AddItem(INT_PTR itemID)
{
    OnItemsChanging(ItemsCount, 1); // feature 468 (review 2)
    // If you create the list box with an owner-drawn style but without the
    // LBS_HASSTRINGS style, the value of the lpsz parameter is stored as item
    // data instead of the string it would otherwise point to. You can send the
    // LB_GETITEMDATA and LB_SETITEMDATA messages to retrieve or modify the item data.

    // Under Windows XP with Common Controls 6 connected (via manifest.xml) MS has a bug:
    // for an owner-draw list box without LBS_HASSTRINGS flag, cannot receive lParam == 0
    // in LB_ADDSTRING and LB_INSERTSTRING. The message returns LB_ERR (-1) and the item is
    // not inserted. We work around it by passing a dummy lParam == 1 and then
    // assigning the real value calling LB_SETITEMDATA for the newly added item
    LRESULT res = SendMessage(HWindow, LB_INSERTSTRING, ItemsCount, 1); // 1 is a dummy value, we are working around a WinXP bug
    if (res != LB_ERR)
    {
        SendMessage(HWindow, LB_SETITEMDATA, res, ((Flags & ELB_ITEMINDEXES) ? ItemsCount : itemID));
        ItemsCount++;
    }
    return (int)res;
}

int CEditListBox::InsertItem(INT_PTR itemID, int index)
{
    if (Flags & ELB_ITEMINDEXES)
    {
        TRACE_E("CEditListBox::InsertItem is not ready for ELB_ITEMINDEXES Flag");
        return LB_ERR;
    }
    OnItemsChanging(index < 0 ? ItemsCount + 1 : index, 1); // feature 468 (review 2); -1 = after the empty row
    LRESULT res = SendMessage(HWindow, LB_INSERTSTRING, index, 1); // 1 is a dummy value, we are working around a WinXP bug
    if (res != LB_ERR)
    {
        SendMessage(HWindow, LB_SETITEMDATA, res, itemID);
        ItemsCount++;
    }
    return (int)res;
}

BOOL CEditListBox::SetItemData(INT_PTR itemID)
{
    OnItemsChanging(ItemsCount, 0); // feature 468 (review 2): the empty row becomes the item
    int index = (int)SendMessage(HWindow, LB_ADDSTRING, 0, -1);
    if (Flags & ELB_ITEMINDEXES)
        itemID = ItemsCount;
    SendMessage(HWindow, LB_SETITEMDATA, ItemsCount, itemID);
    ItemsCount++;
    return TRUE;
}

BOOL CEditListBox::DeleteItem(int index)
{
    OnItemsChanging(index, -1); // feature 468 (review 2)
    LRESULT ret = SendMessage(HWindow, LB_DELETESTRING, index, 0);
    if (ret != LB_ERR)
    {
        ItemsCount--;
        if (Flags & ELB_ITEMINDEXES)
        {
            int i;
            for (i = 0; i < ItemsCount; i++)
            {
                INT_PTR tmp = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, i, 0);
                if (tmp > index)
                    SendMessage(HWindow, LB_SETITEMDATA, i, tmp - 1);
            }
        }
    }
    return ret != LB_ERR;
}

void CEditListBox::DeleteAllItems()
{
    OnItemsChanging(0, -1); // feature 468 (review 2): every item goes
    EditIndex = -1;
    SendMessage(HWindow, LB_RESETCONTENT, 0, 0);
    int ret = (int)SendMessage(HWindow, LB_ADDSTRING, 0, -1);
    ItemsCount = 0;
}

BOOL CEditListBox::SetCurSel(int index)
{
    LRESULT ret = (SendMessage(HWindow, LB_SETCURSEL, index, 0) != LB_ERR || index == -1);
    CommandParent(LBN_SELCHANGE);
    return (BOOL)ret;
}

BOOL CEditListBox::GetCurSel(int& index)
{
    LRESULT res = SendMessage(HWindow, LB_GETCURSEL, 0, 0);
    if (res != LB_ERR)
        index = (int)res;
    return res != LB_ERR;
}

BOOL CEditListBox::GetItemID(int index, INT_PTR& itemID)
{
    itemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, index, 0);
    return TRUE;
}

BOOL CEditListBox::SetItemID(int index, INT_PTR itemID)
{
    SendMessage(HWindow, LB_SETITEMDATA, index, itemID);
    return TRUE;
}

BOOL CEditListBox::GetCurSelItemID(INT_PTR& itemID)
{
    LRESULT res = SendMessage(HWindow, LB_GETCURSEL, 0, 0);
    if (res != LB_ERR)
    {
        itemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, res, 0);
        return TRUE;
    }
    return FALSE;
}

BOOL CEditListBox::MakeHeader(int ctrlID)
{
    Header = new CToolbarHeader(HDlg, ctrlID, HWindow,
                                TLBHDRMASK_MODIFY | TLBHDRMASK_NEW | TLBHDRMASK_DELETE |
                                    TLBHDRMASK_UP | TLBHDRMASK_DOWN);
    if (Header == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return FALSE;
    }
    Header->SetNotifyWindow(HWindow);
    return TRUE;
}

int CEditListBox::NotifyParent(void* nmhdr, UINT code, BOOL send)
{
    NMHDR* hdr = (NMHDR*)nmhdr;
    hdr->hwndFrom = HWindow;
    hdr->idFrom = (UINT_PTR)GetMenu(HWindow);
    hdr->code = code;

    HWND hParent = GetParent(HWindow);

    if (send)
    {
        SendMessage(hParent, WM_NOTIFY, hdr->idFrom, (LPARAM)hdr);
        return (int)GetWindowLongPtr(hParent, DWLP_MSGRESULT);
    }

    SendMessage(GetParent(HWindow), WM_NOTIFY, hdr->idFrom, (LPARAM)hdr);
    return TRUE;
}

void CEditListBox::CommandParent(UINT code)
{
    SendMessage(GetParent(HWindow), WM_COMMAND,
                MAKELPARAM((WORD)(UINT_PTR)GetMenu(HWindow), code), (LPARAM)HWindow);
}

BYTE CEditListBox::GetEnabler()
{
    BYTE enabler = TLBHDRMASK_MODIFY | TLBHDRMASK_NEW | TLBHDRMASK_DELETE |
                   TLBHDRMASK_UP | TLBHDRMASK_DOWN;
    if (Flags & ELB_ENABLECOMMANDS)
    {
        int index = (int)SendMessage(HWindow, LB_GETCURSEL, 0, 0);
        DispInfo.ItemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, index, 0);
        DispInfo.Index = index;
        NotifyParent(&DispInfo, EDTLBN_ENABLECOMMANDS);
        enabler = DispInfo.Enable;
    }
    return enabler;
}

void CEditListBox::OnSelChanged()
{
    BOOL disableAll = EditLine != NULL;
    int index = (int)SendMessage(HWindow, LB_GETCURSEL, 0, 0);

    BYTE enabler = GetEnabler();

    DWORD mask = 0;
    if (!disableAll)
        mask |= (enabler & TLBHDRMASK_MODIFY) | (enabler & TLBHDRMASK_NEW);
    if (!disableAll && ItemsCount > 0 && index != ItemsCount)
        mask |= (enabler & TLBHDRMASK_DELETE);
    if (!disableAll && index > 0 && index < ItemsCount)
        mask |= (enabler & TLBHDRMASK_UP);
    if (!disableAll && index >= 0 && index < ItemsCount - 1)
        mask |= (enabler & TLBHDRMASK_DOWN);

    Header->EnableToolbar(mask);
}

void CEditListBox::OnMoveUp()
{
    CALL_STACK_MESSAGE1("CEditListBox::OnMoveUp()");
    int index;
    if (!GetCurSel(index))
        return;
    if (index == ItemsCount || index < 1)
        return;
    if ((GetEnabler() & TLBHDRMASK_UP) == 0)
        return;

    MoveItem(index - 1);
}

void CEditListBox::OnMoveDown()
{
    CALL_STACK_MESSAGE1("CEditListBox::OnMoveDown()");
    int index;
    if (!GetCurSel(index))
        return;
    if (index >= ItemsCount - 1)
        return;
    if ((GetEnabler() & TLBHDRMASK_DOWN) == 0)
        return;

    MoveItem(index + 2);
}

void CEditListBox::MoveItem(int newIndex)
{
    CALL_STACK_MESSAGE2("CEditListBox::MoveItem(%d)", newIndex);
    int index;
    if (!GetCurSel(index))
        return;
    if (index >= ItemsCount)
        return;
    if (newIndex < 0 || newIndex > ItemsCount)
        return;
    if (newIndex == index || newIndex == index + 1)
        return;
    if (newIndex > index)
        newIndex--; // shift downwards

    DispInfo.ItemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, index, 0);
    DispInfo.Index = index;
    DispInfo.NewIndex = newIndex;
    if (!NotifyParent(&DispInfo, EDTLBN_MOVEITEM2))
    {
        SendMessage(HWindow, LB_SETCURSEL, newIndex, 0);
        InvalidateRect(HWindow, NULL, FALSE);
        OnSelChanged();
    }
}

void CEditListBox::OnNew()
{
    CALL_STACK_MESSAGE1("CEditListBox::OnNew()");
    SendMessage(HWindow, LB_SETCURSEL, ItemsCount, 0);
    CommandParent(LBN_SELCHANGE);
    OnBeginEdit();
}

void CEditListBox::OnDelete()
{
    CALL_STACK_MESSAGE1("CEditListBox::OnDelete()");
    int index;
    if (!GetCurSel(index))
        return;
    if (index >= ItemsCount)
        return;
    if ((GetEnabler() & TLBHDRMASK_DELETE) == 0)
        return;

    DispInfo.ItemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, index, 0);
    DispInfo.Index = index;
    if (!NotifyParent(&DispInfo, EDTLBN_DELETEITEM))
    {
        SendMessage(HWindow, LB_DELETESTRING, index, 0);
        ItemsCount--;
        if (Flags & ELB_ITEMINDEXES)
        {
            int i;
            for (i = 0; i < ItemsCount; i++)
            {
                INT_PTR tmp = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, i, 0);
                if (tmp > index)
                    SendMessage(HWindow, LB_SETITEMDATA, i, tmp - 1);
            }
        }
        SendMessage(HWindow, LB_SETCURSEL, index, 0);
        CommandParent(LBN_SELCHANGE);
        OnSelChanged();
    }
}

void CEditListBox::OnBeginEdit(int start, int end)
{
    CALL_STACK_MESSAGE3("CEditListBox::OnBeginEdit(%d, %d)", start, end);
    SaveDisabled = FALSE;
    if (EditLine != NULL)
        return;
    EditRefused = FALSE;
    int index;
    if (!GetCurSel(index))
        return;
    if ((GetEnabler() & TLBHDRMASK_MODIFY) == 0)
        return;
    EditIndex = index; // feature 468 (review 1): the edit is saved into this item

    RECT r;
    SendMessage(HWindow, LB_GETITEMRECT, index, (LPARAM)&r);

    EditLine = new CEditLBEdit(this);
    if (EditLine == NULL)
    {
        TRACE_E(LOW_MEMORY);
        return;
    }

    int buttonWidth = 0;
    if (Flags & ELB_RIGHTARROW)
    {
        buttonWidth = r.bottom - r.top;
        ButtonRect = r;
        ButtonRect.left = ButtonRect.right - buttonWidth;
        ButtonPressed = FALSE;
        ButtonDrag = FALSE;
    }

    int iconWidth = 0;
    if (Flags & ELB_SHOWICON)
        iconWidth = SalDpiSmallIconOfWindow(HWindow) + 2;

    // feature 093: created and subclassed wide - a code-page subclass would turn
    // the edit into a code-page control (text outside the code page lost)
    EditLine->CreateW(L"edit",
                      L"",
                      WS_BORDER | WS_CHILDWINDOW | ES_AUTOHSCROLL | ES_LEFT,
                      r.left + iconWidth,
                      r.top,
                      r.right - r.left - buttonWidth - iconWidth,
                      r.bottom - r.top,
                      HWindow,
                      (HMENU)0,
                      HInstance,
                      EditLine);

    SendMessage(EditLine->HWindow, WM_SETFONT, SendMessage(HWindow, WM_GETFONT, 0, 0), TRUE);
    // the inline editor is created long after the dialog's theming pass
    // (feature 049, defect A3)
    ThemeApplyToWindowTree(EditLine->HWindow);
    SetFocus(EditLine->HWindow);
    if (index != ItemsCount)
    {
        DispInfo.ToDo = edtlbGetData;
        DispInfo.ItemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, index, 0);
        DispInfo.Buffer = Buffer;
        DispInfo.Index = index;
        DispInfo.BufferLen = EDTLB_BUFFER_SIZE - 1;
        DispInfo.Buffer[0] = 0;
        DispInfo.Cut = FALSE;
        NotifyParent(&DispInfo, EDTLBN_GETDISPINFO);
        DispInfo.Buffer[EDTLB_BUFFER_SIZE - 1] = 0;
        // feature 469: a text the owner shows cut (longer than Buffer, e.g. a Find ignore path added from
        // the Find log) is not put into the edit - a changed cut text would be stored cut; the edit opens
        // empty: Enter or Esc keep the item whole (an empty edit is not saved), a typed text replaces it
        if (DispInfo.Cut)
            Buffer[0] = 0;
        SalSetWindowTextU8(EditLine->HWindow, Buffer); // owner data is UTF-8 (feature 010)
    }
    SendMessage(EditLine->HWindow, EM_SETLIMITTEXT, EDTLB_MAX_UNITS, 0); // feature 524: units, as Windows counts
    SendMessage(EditLine->HWindow, EM_SETSEL, start, end);
    ShowWindow(EditLine->HWindow, SW_SHOW);
    if (Flags & ELB_RIGHTARROW)
        PaintButton();
    OnSelChanged();
}

void CEditListBox::OnEndEdit()
{
    CALL_STACK_MESSAGE1("CEditListBox::OnEndEdit()");
    if (EditLine != NULL)
    {
        SaveDisabled = TRUE;
        DestroyWindow(EditLine->HWindow);
        EditLine = NULL;
    }
    EditRefused = FALSE;
    OnSelChanged();
}

BOOL CEditListBox::OnSaveEdit(BOOL focusChange, HWND focusTo)
{
    CALL_STACK_MESSAGE1("CEditListBox::OnSaveEdit()");
    if (ShowingRefusal) // feature 468: the refusal message took the focus - not a save (EditRefused stays)
        return FALSE;
    EditRefused = FALSE;
    // feature 468 (review 1): the item the edit was opened on (EditIndex), not the selection now - a
    // refused edit stays open and the selection must never decide which item its text renames
    int index = EditIndex;
    if (SaveDisabled || EditLine == NULL || index < 0 || index > ItemsCount)
        return FALSE;
    BOOL oldSD = SaveDisabled;
    SaveDisabled = TRUE;
    if (EditLine != NULL)
    {
        // feature 465: "is the edit empty?" asked of the wide text - an A read into 2 bytes was left
        // unterminated (U+0159) or read as empty (a CJK letter, an emoji) under the UTF-8 code page,
        // and the edit was then dropped
        if (GetWindowTextLengthW(EditLine->HWindow) > 0)
        {
            // feature 468: the owner's buffer holds EDTLB_BUFFER_SIZE bytes of UTF-8 (524; was MAX_PATH) and
            // the edit's limit counts UTF-16 units - a text that does not fit is refused, never handed
            // over cut (SalGetWindowTextU8 cuts at a whole letter: 100 CJK letters were stored as 86)
            if (!SalWindowTextFitsU8(EditLine->HWindow, EDTLB_BUFFER_SIZE))
            {
                HWND root = GetAncestor(HWindow, GA_ROOT);
                if (focusChange && focusTo != NULL && GetDlgCtrlID(focusTo) == IDCANCEL && root != NULL && IsChild(root, focusTo))
                {
                    // the dialog is being cancelled: the edit is given up (nothing stored, nothing asked)
                    SaveDisabled = oldSD;
                    return FALSE;
                }
                EditRefused = TRUE;
                // the focus went to another program (NULL): no message from a background window - the
                // edit keeps the text and is checked again when the user leaves it next time
                if (!(focusChange && focusTo == NULL) && !RefusalPosted && PostMessage(HWindow, WM_USER_EDTLB_TOOLONG, 0, 0))
                    RefusalPosted = TRUE;
                SaveDisabled = oldSD;
                return FALSE;
            }
            DispInfo.ToDo = edtlbSetData;
            DispInfo.ItemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, index, 0);
            DispInfo.Index = index;
            DispInfo.Buffer = Buffer;
            DispInfo.BufferLen = EDTLB_BUFFER_SIZE - 1;
            SalGetWindowTextU8(EditLine->HWindow, DispInfo.Buffer, EDTLB_BUFFER_SIZE); // hand UTF-8 back to the owner (feature 010); whole (468)
            BOOL ret = !NotifyParent(&DispInfo, EDTLBN_GETDISPINFO);
            SaveDisabled = oldSD;
            return ret;
        }
    }
    SaveDisabled = oldSD;
    return FALSE;
}

// feature 468: the open edit holds a text that does not fit the owner's buffer (OnSaveEdit refused it):
// the message, then the edit again with its whole text selected. Posted, not shown inside the focus
// change that refused it.
void CEditListBox::OnEditTooLong()
{
    CALL_STACK_MESSAGE1("CEditListBox::OnEditTooLong()");
    RefusalPosted = FALSE;
    if (EditLine == NULL || !EditRefused || ShowingRefusal)
        return;
    // a button pressed as the focus left the edit (OK of the dialog, ...) must not complete its click
    // under the message
    ReleaseCapture();
    ShowingRefusal = TRUE;
    SalMessageBox(HDlg, LoadStrU8((Flags & ELB_PATHITEMS) ? IDS_TOOLONGPATH : IDS_TEXTTOOLONG),
                  LoadStrU8(IDS_ERRORTITLE), MB_OK | MB_ICONEXCLAMATION);
    ShowingRefusal = FALSE;
    // a hidden page's edit waits for the user; the focus only within the active dialog (spec)
    if (EditLine != NULL && IsWindowVisible(EditLine->HWindow) && GetActiveWindow() == GetAncestor(HWindow, GA_ROOT))
    {
        SetFocus(EditLine->HWindow);
        SendMessage(EditLine->HWindow, EM_SETSEL, 0, -1);
    }
}

void CEditListBox::PaintButton()
{
    HDC hDC = HANDLES(GetDC(HWindow));
    if (IsDarkThemeActive())
    {
        // DrawFrameControl paints with real system colors (light 3D button
        // on the dark list); draw a flat dark button instead (feature 049)
        RECT r = ButtonRect;
        FillRect(hDC, &r, ThemeSysColorBrush(COLOR_BTNFACE));
        ThemeDrawEdge(hDC, &r, ButtonPressed ? BDR_SUNKENOUTER : BDR_RAISEDINNER, BF_RECT);
        int cx = (r.left + r.right) / 2 + (ButtonPressed ? 1 : 0);
        int cy = (r.top + r.bottom) / 2 + (ButtonPressed ? 1 : 0);
        int a = (r.bottom - r.top) / 6;
        if (a < 2)
            a = 2;
        POINT arrow[3];
        arrow[0].x = cx - a / 2;
        arrow[0].y = cy - a;
        arrow[1].x = cx - a / 2;
        arrow[1].y = cy + a;
        arrow[2].x = cx - a / 2 + a;
        arrow[2].y = cy;
        HBRUSH hBrush = ThemeSysColorBrush(COLOR_BTNTEXT);
        HPEN hPen = HANDLES(CreatePen(PS_SOLID, 1, ThemeSysColor(COLOR_BTNTEXT)));
        if (hPen != NULL)
        {
            HPEN hOldPen = (HPEN)SelectObject(hDC, hPen);
            HBRUSH hOldBrush = (HBRUSH)SelectObject(hDC, hBrush);
            Polygon(hDC, arrow, 3);
            SelectObject(hDC, hOldPen);
            SelectObject(hDC, hOldBrush);
            HANDLES(DeleteObject(hPen));
        }
    }
    else
    {
        DWORD flags = DFCS_SCROLLRIGHT;
        if (ButtonPressed)
            flags |= DFCS_PUSHED;
        DrawFrameControl(hDC, &ButtonRect, DFC_SCROLL, flags);
    }
    HANDLES(ReleaseDC(HWindow, hDC));
}

void CEditListBox::RedrawFocusedItem()
{
    CALL_STACK_MESSAGE1("CEditListBox::RedrawFocusedItem()");
    int index;
    if (!GetCurSel(index) || index == LB_ERR)
        return;
    RECT r;
    SendMessage(HWindow, LB_GETITEMRECT, index, (LPARAM)&r);
    InvalidateRect(HWindow, &r, FALSE);
}

void CEditListBox::OnDrawItem(LPARAM lParam)
{
    LPDRAWITEMSTRUCT lpdis = (LPDRAWITEMSTRUCT)lParam;
    switch (lpdis->itemAction)
    {
    case ODA_FOCUS:
    case ODA_SELECT:
    case ODA_DRAWENTIRE:
    {
        if (EditLine != NULL && lpdis->itemState & ODS_SELECTED && (Flags & ELB_RIGHTARROW))
        {
            PaintButton();
        }
        else
        {
            COLORREF bkColor;
            if (lpdis->itemState & ODS_SELECTED)
            {
                if (lpdis->itemState & ODS_FOCUS)
                    bkColor = COLOR_HIGHLIGHT;
                else
                    bkColor = COLOR_3DFACE;
            }
            else
                bkColor = COLOR_WINDOW;

            RECT itemRect = lpdis->rcItem;
            if (Flags & ELB_SHOWICON)
                itemRect.left += SalDpiSmallIconOfWindow(HWindow);

            FillRect(lpdis->hDC, &itemRect, ThemeSysColorBrush(bkColor));
            INT_PTR itemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, lpdis->itemID, 0);
            if (itemID == -1)
            {
                RECT r = itemRect;
                r.left += 4;
                r.top += 2;
                r.bottom -= 2;
                r.right = r.right / 3;
                DrawFocusRect(lpdis->hDC, &r);
            }
            else
            {
                DRAWTEXTPARAMS dtp;
                dtp.cbSize = sizeof(dtp);
                dtp.iLeftMargin = dtp.iRightMargin = 4;
                int oldBkMode = SetBkMode(lpdis->hDC, TRANSPARENT);
                int color;
                if (lpdis->itemState & ODS_SELECTED && lpdis->itemState & ODS_FOCUS)
                    color = COLOR_HIGHLIGHTTEXT;
                else
                    color = COLOR_WINDOWTEXT;
                int oldColor = SetTextColor(lpdis->hDC, ThemeSysColor(color));
                DispInfo.ToDo = edtlbGetData;
                DispInfo.ItemID = itemID;
                DispInfo.Index = lpdis->itemID;
                DispInfo.Buffer = Buffer;
                DispInfo.BufferLen = EDTLB_BUFFER_SIZE - 1;
                DispInfo.Buffer[0] = 0;
                DispInfo.Bold = FALSE;
                DispInfo.Cut = FALSE;
                NotifyParent(&DispInfo, EDTLBN_GETDISPINFO);
                DispInfo.Buffer[EDTLB_BUFFER_SIZE - 1] = 0;

                if (Flags & ELB_SHOWICON)
                {
                    if (DispInfo.HIcon != NULL)
                    {
                        // If a brush is passed to DrawIconEx as (HBRUSH)(COLOR_WINDOW + 1),
                        // under NT 4.0 US with 256 colors a black spot appears in the background;
                        // this patch fixes the problem.
                        HBRUSH hBrush = HANDLES(CreateSolidBrush(ThemeSysColor(COLOR_WINDOW)));
                        int iconSize = SalDpiSmallIconOfWindow(HWindow);
                        DrawIconEx(lpdis->hDC, lpdis->rcItem.left + 1, lpdis->rcItem.top + 1,
                                   DispInfo.HIcon, iconSize, iconSize, 0, hBrush /*(HBRUSH)(COLOR_WINDOW + 1)*/, DI_NORMAL);
                        HANDLES(DeleteObject(hBrush));
                    }
                    else
                    {
                        // must clear the background
                        RECT r = lpdis->rcItem;
                        r.right = SalDpiSmallIconOfWindow(HWindow) + 2;
                        FillRect(lpdis->hDC, &r, ThemeSysColorBrush(COLOR_WINDOW));
                    }
                }

                HFONT hOldFont;
                if (DispInfo.Bold)
                    hOldFont = (HFONT)SelectObject(lpdis->hDC, HBoldFont);
                else
                    hOldFont = (HFONT)SelectObject(lpdis->hDC, HNormalFont);
                // owner data is UTF-8 (feature 010): draw wide, legacy ANSI
                // route stays as the invalid-UTF-8 fallback
                // feature 464: text that is not UTF-8 is the code page's, decoded for display
                WCHAR* bufferW = SalTextToWDisplayAlloc(Buffer);
                if (bufferW != NULL)
                {
                    DrawTextExW(lpdis->hDC, bufferW,
                                -1, &itemRect,
                                DT_NOPREFIX | DT_SINGLELINE | DT_LEFT | DT_VCENTER | DT_END_ELLIPSIS,
                                &dtp);
                    free(bufferW);
                }
                SelectObject(lpdis->hDC, hOldFont);
                SetTextColor(lpdis->hDC, oldColor);
                SetBkMode(lpdis->hDC, oldBkMode);
            }
            if (lpdis->itemState & ODS_FOCUS)
                DrawFocusRect(lpdis->hDC, &itemRect);
        }
        break;
    }
    }
}

void CEditListBox::OnPressButton()
{
    int index;
    if (!GetCurSel(index))
        return;
    DispInfo.ItemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, index, 0);
    DispInfo.Index = index;
    DispInfo.HEdit = EditLine->HWindow;
    DispInfo.Point.x = ButtonRect.right;
    DispInfo.Point.y = ButtonRect.top;
    ClientToScreen(HWindow, &DispInfo.Point);
    NotifyParent(&DispInfo, EDTLBN_CONTEXTMENU, FALSE);
}

void CEditListBox::EnableDrag(HWND hMarkWindow)
{
    HMarkWindow = hMarkWindow;
}

/*
BOOL
CEditListBox::IsDragNotifyMessage(UINT uMsg, WPARAM wParam, LPARAM lParam, HWND HDropMarkWindow)
{
  if (DragNotify != 0 && DragNotify == uMsg)
  {
    DRAGLISTINFO *dli = (DRAGLISTINFO*)lParam;
    switch (dli->uNotification)
    {
      case DL_BEGINDRAG:
      {
        BOOL enableDrag = TRUE;
        if ((GetEnabler() & (TLBHDRMASK_UP | TLBHDRMASK_DOWN)) == 0) enableDrag = FALSE;
        int index = LBItemFromPt(HWindow, dli->ptCursor, TRUE);
        if (index >= ItemsCount) enableDrag = FALSE; // we must not allow dragging of an empty item
        Dragging = enableDrag;
        SetWindowLongPtr(GetParent(HWindow), DWLP_MSGRESULT, enableDrag);
        break;
      }

      case DL_DRAGGING:
      {
        int index = LBItemFromPt(HWindow, dli->ptCursor, TRUE);
        DrawInsert(HDropMarkWindow, HWindow, index);

        SetWindowLongPtr(GetParent(HWindow), DWLP_MSGRESULT, 0); // prevent cursor change
        break;
      }

      case DL_DROPPED:
      {
        if (Dragging)
        {
          DrawInsert(HDropMarkWindow, HWindow, -1);
          int index = LBItemFromPt(HWindow, dli->ptCursor, TRUE);
          MoveItem(index);
          Dragging = FALSE;
        }
        break;
      }

      case DL_CANCELDRAG:
      {
        DrawInsert(HDropMarkWindow, HWindow, -1);
        break;
      }
    }
    return TRUE;
  }
  return FALSE;
}
*/

LONG GetMessagePosClient(HWND hwnd, LPPOINT ppt)
{
    LPARAM lParam;
    POINT pt;
    if (!ppt)
        ppt = &pt;

    lParam = GetMessagePos();
    ppt->x = GET_X_LPARAM(lParam);
    ppt->y = GET_Y_LPARAM(lParam);
    ScreenToClient(hwnd, ppt);

    return MAKELONG(ppt->x, ppt->y);
}

#define IDT_EDITLB_TIMERLEN 50

LRESULT
CEditListBox::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CEditListBox::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);
    if (EditLine != NULL && EditRefused)
    {
        // feature 468 (review 1): a refused edit is open - the list box takes no key (a selection move,
        // Delete or Insert would act on the items under the open edit) and gives the focus to the edit
        switch (uMsg)
        {
        case WM_SETFOCUS:
        case WM_KEYDOWN:
        case WM_CHAR:
        {
            if (IsWindowVisible(EditLine->HWindow))
                SetFocus(EditLine->HWindow);
            return 0;
        }
        }
    }
    switch (uMsg)
    {
    case WM_SETFONT: // feature 536: the dialog moved to another scaling
    {
        LRESULT ret = CWindow::WindowProc(uMsg, wParam, lParam);
        CreateFonts();
        InvalidateRect(HWindow, NULL, TRUE);
        return ret;
    }

    case WM_SIZE: // feature 569: an open edit and its button keep to the right side of the list
    {
        LRESULT ret = CWindow::WindowProc(uMsg, wParam, lParam);
        RECT r;
        if (EditLine != NULL && EditLine->HWindow != NULL && GetWindowRect(EditLine->HWindow, &r))
        {
            MapWindowPoints(NULL, HWindow, (POINT*)&r, 2);
            RECT client;
            GetClientRect(HWindow, &client);
            int right = client.right;
            if (Flags & ELB_RIGHTARROW)
            {
                InvalidateRect(HWindow, &ButtonRect, TRUE);
                OffsetRect(&ButtonRect, client.right - ButtonRect.right, 0);
                InvalidateRect(HWindow, &ButtonRect, TRUE);
                right = ButtonRect.left;
            }
            SetWindowPos(EditLine->HWindow, NULL, 0, 0, max(0, right - r.left), r.bottom - r.top,
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return ret;
    }

    case WM_COMMAND:
    {
        if (HIWORD(wParam) == EN_KILLFOCUS && !EditRefused && !ShowingRefusal) // feature 468: a refused edit stays open
            OnEndEdit();

        if (LOWORD(wParam) == (WORD)(UINT_PTR)GetMenu(Header->HWindow))
        {
            if (EditLine != NULL && EditRefused) // feature 468: the message about the open edit comes first
                return 0;
            if (GetFocus() != HWindow)
                SetFocus(HWindow);
            switch (HIWORD(wParam))
            {
            case TLBHDR_MODIFY:
                OnBeginEdit();
                break;
            case TLBHDR_NEW:
                OnNew();
                break;
            case TLBHDR_DELETE:
                OnDelete();
                break;
            case TLBHDR_UP:
                OnMoveUp();
                break;
            case TLBHDR_DOWN:
                OnMoveDown();
                break;
            }
        }
        return 0;
    }

    case WM_CHAR:
    {
        if (Dragging) // We don't want the listbox processing this if we are dragging.
            return 0;
        if (wParam >= 32)
        {
            // should we deliver the SPACE message as a click on the icon?
            if (wParam == 32 && (Flags & ELB_SPACEASICONCLICK))
            {
                int index;
                if (GetCurSel(index))
                {
                    DispInfo.ItemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, index, 0);
                    DispInfo.Index = index;
                    NotifyParent(&DispInfo, EDTLBN_ICONCLICKED);
                }
            }
            else
            {
                OnBeginEdit();
                if (EditLine != NULL)
                {
                    if (UnicodeWnd) // wParam is a UTF-16 unit
                        PostMessageW(EditLine->HWindow, WM_CHAR, wParam, lParam);
                    else
                        PostMessage(EditLine->HWindow, WM_CHAR, wParam, lParam);
                }
            }
        }
        return 0;
    }

    case WM_VSCROLL:
    case WM_HSCROLL:
    {
        if (EditLine != NULL)
            return 0;
    }

    case WM_KEYUP:
    {
        if (Dragging) // We don't want the listbox processing this if we are dragging.
            return 0;
        break;
    }

    case WM_KEYDOWN:
    {
        if (Dragging)
        {
            if (wParam == VK_ESCAPE)
                SendMessage(HWindow, WM_RBUTTONDOWN, 0, 0); // cancel d&d
            return 0;
        }
        switch (wParam)
        {
        case VK_F2:
            OnBeginEdit();
            return 0;
        case VK_INSERT:
            OnNew();
            return 0;
        case VK_DELETE:
            OnDelete();
            return 0;
        }
        break;
    }

    case WM_SYSKEYDOWN:
    {
        if (Dragging)
        {
            if (wParam == VK_ESCAPE)
                SendMessage(HWindow, WM_RBUTTONDOWN, 0, 0); // cancel d&d
            return 0;
        }
        if (GetKeyState(VK_MENU) & 0x8000)
        {
            switch (wParam)
            {
            case VK_UP:
                OnMoveUp();
                return 0;
            case VK_DOWN:
                OnMoveDown();
                return 0;
            }
        }
        break;
    }

    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    {
        int index;
        if (GetCurSel(index))
        {
            if (EditLine != NULL && (Flags & ELB_RIGHTARROW))
            {
                POINT p;
                p.x = LOWORD(lParam);
                p.y = HIWORD(lParam);
                if (PtInRect(&ButtonRect, p))
                {
                    ButtonPressed = TRUE;
                    ButtonDrag = TRUE;
                    SetCapture(HWindow);
                    PaintButton();
                    return 0;
                }
            }

            if (GetFocus() != HWindow)
            {
                // probably unnecessary under W2K+: without closing the edit window Salamander crashed:
                // it was enough to start editing an item and click on another
                if (EditLine != NULL)
                {
                    OnSaveEdit();
                    if (EditRefused) // feature 468: too long - the edit stays open, the click is not taken
                        return 0;
                    OnEndEdit();
                }
                SendMessage(GetParent(HWindow), WM_NEXTDLGCTL, (WPARAM)HWindow, TRUE);
            }

            int item = LOWORD(SendMessage(HWindow, LB_ITEMFROMPOINT, 0,
                                          MAKELPARAM(LOWORD(lParam), HIWORD(lParam))));

            // ignore clicks outside the item
            RECT r;
            SendMessage(HWindow, LB_GETITEMRECT, item, (LPARAM)&r);
            POINT pt;
            pt.x = LOWORD(lParam);
            pt.y = HIWORD(lParam);
            if (!PtInRect(&r, pt))
                return 0;

            SelChanged = item != index;
            if (item != index)
            {
                index = item;
                SendMessage(HWindow, LB_SETCURSEL, index, 0);
                CommandParent(LBN_SELCHANGE);
            }

            if ((Flags & ELB_SHOWICON) && (pt.x < SalDpiSmallIconOfWindow(HWindow) + 2))
            {
                DispInfo.ItemID = (INT_PTR)SendMessage(HWindow, LB_GETITEMDATA, index, 0);
                DispInfo.Index = index;
                NotifyParent(&DispInfo, EDTLBN_ICONCLICKED);
            }
            else if (HMarkWindow != NULL && item < ItemsCount) // we must not allow dragging of an empty item
            {
                WaitForDrag = TRUE;
                DragAnchor = pt;
                DragAnchorIndex = index;
                SetCapture(HWindow);
            }
            return 0;
        }
        break;
    }

    case WM_TIMER:
    {
        if (wParam != IDT_EDITLB)
            break;
        POINT pt;
        pt.x = GET_X_LPARAM(lParam);
        pt.y = GET_Y_LPARAM(lParam);
        lParam = GetMessagePosClient(HWindow, &pt);
    }
    // fall through
    case WM_MOUSEMOVE:
    {
        POINT p;
        p.x = LOWORD(lParam);
        p.y = HIWORD(lParam);
        if (ButtonDrag)
        {
            BOOL down = PtInRect(&ButtonRect, p);
            if (down != ButtonPressed)
            {
                ButtonPressed = down;
                PaintButton();
            }
            return 0;
        }
        if (!Dragging && WaitForDrag)
        {
            int dxClickRect = GetSystemMetrics(SM_CXDRAG);
            int dyClickRect = GetSystemMetrics(SM_CYDRAG);
            if (dxClickRect < 1)
                dxClickRect = 1;
            if (dyClickRect < 1)
                dyClickRect = 1;
            RECT r;
            SetRect(&r, DragAnchor.x - dxClickRect, DragAnchor.y - dyClickRect,
                    DragAnchor.x + dxClickRect, DragAnchor.y + dyClickRect);
            if (!PtInRect(&r, p))
            {
                SetTimer(HWindow, IDT_EDITLB, IDT_EDITLB_TIMERLEN, NULL);
                Dragging = TRUE;
                WaitForDrag = FALSE;
            }
        }
        if (Dragging)
        {
            POINT pt;
            DWORD pos = GetMessagePos();
            pt.x = GET_X_LPARAM(pos);
            pt.y = GET_Y_LPARAM(pos);
            int index = LBItemFromPt(HWindow, pt, TRUE);
            DrawInsert(HMarkWindow, HWindow, index);
            return 0;
        }
        break;
    }

    case WM_RBUTTONDOWN:
    case WM_CANCELMODE:
    case WM_LBUTTONUP:
    {
        if (ButtonDrag)
        {
            BOOL pressed = ButtonPressed;
            ButtonPressed = FALSE;
            ButtonDrag = FALSE;
            KillTimer(HWindow, IDT_EDITLB);
            ReleaseCapture();
            PaintButton();
            if (pressed && EditLine != NULL)
                OnPressButton();
            return 0;
        }

        POINT pt;
        DWORD pos = GetMessagePos();
        pt.x = GET_X_LPARAM(pos);
        pt.y = GET_Y_LPARAM(pos);
        int index = LBItemFromPt(HWindow, pt, TRUE);

        if (Dragging)
        {
            DrawInsert(HMarkWindow, HWindow, -1);

            if (uMsg == WM_LBUTTONUP)
            {
                MoveItem(index);
            }
            ReleaseCapture();
            Dragging = FALSE;
            int anchor = DragAnchorIndex;
            return 0;
        }
        else
        {
            ReleaseCapture();
            if ((Flags & ELB_SHOWICON) && (LOWORD(lParam) < SalDpiSmallIconOfWindow(HWindow) + 2))
            {
            }
            else if (!SelChanged && index != -1)
                OnBeginEdit();
        }
        WaitForDrag = FALSE;
        DragAnchorIndex = -1;
        break;
    }

    case WM_USER_EDTLB_TOOLONG:
    {
        OnEditTooLong();
        return 0;
    }

    case WM_MOUSEWHEEL:
    case WM_USER_MOUSEWHEEL:
    case WM_USER_MOUSEHWHEEL:
    {
        if (EditLine != NULL)
            return 0;
        break;
    }

    case WM_GETDLGCODE:
    {
        if (Dragging)
        {
            LRESULT ret = CWindow::WindowProc(uMsg, wParam, lParam);
            return ret | DLGC_WANTMESSAGE; // we want Escape
        }
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}