// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"

#include <uxtheme.h>
#pragma comment(lib, "uxtheme.lib") // feature 427: SetWindowTheme of the combo box's drop-down list

#include <Shlwapi.h>

//#pragma comment(lib, "Shlwapi.lib")  // Petr: this does not work for me in VC2008, so I add it to the project

HFONT EnvFont;     // environment font (edit, toolbar, header, status)
int EnvFontHeight; // font height
HBRUSH HDitheredBrush = NULL;

// ****************************************************************************
//
// CFileHeaderWindow
//

// feature 075 (D5): store a header text without writing past the destination.
// Both entry points used an unbounded strcpy into Text[MAX_PATH]; the callers
// happen to be bounded by construction today (every path arrives through a
// MAX_PATH buffer), so this is defensive, not a repair of something visible.
// 'Text' is a UTF-8 path (interface 104, see WM_PAINT below), so the byte clamp
// can land inside a multi-byte character - the walk-back drops such a torn tail
// whole, because a torn name makes the wide draw reject the whole string. The
// core's SalU8TrimIncompleteTail is not reachable from a plugin and the shared
// headers must not grow for six lines, so it is repeated here.
//   The walk-back runs ONLY when the copy actually truncated (the shape of
// cmdshell.cpp's guarded trim).  Not every text arriving here is UTF-8: the
// remote entry point comes from the ANSI fcremote.exe, so a path can be
// code-page bytes, and an unconditional walk-back would eat the last character
// of an untruncated name ending in a byte >= 0xC0 ("...\Petru" with u-ring,
// "...\resume" with e-acute).  Those are exactly the names the narrow-draw
// fallback below exists to render.
// Returns the stored length.
static int StoreHeaderText(char* dst, int dstSize, const char* text)
{
    lstrcpynA(dst, text, dstSize);
    int len = (int)strlen(dst);
    if ((int)strlen(text) < dstSize)
        return len; // nothing was clamped - leave the text exactly as it arrived
    int i = len;
    while (i > 0 && ((unsigned char)dst[i - 1] & 0xC0) == 0x80)
        i--; // walk back over the continuation bytes
    if (i > 0)
    {
        unsigned char lead = (unsigned char)dst[i - 1];
        if (lead >= 0xC0) // a lead byte: is its sequence complete?
        {
            int seqLen = lead >= 0xF0 ? 4 : (lead >= 0xE0 ? 3 : 2);
            if (len - (i - 1) < seqLen) // fewer bytes present than promised
            {
                dst[i - 1] = 0; // the sequence was cut: drop it whole
                len = i - 1;
            }
        }
    }
    return len;
}

// feature 102: 'Text' is a heap buffer of FC_NAME_SIZE bytes, so every path the comparator
// can open fits (StoreHeaderText still bounds the copy); since feature 102 fcremote.exe
// delivers UTF-8 too, the narrow-draw fallback below only meets text that is not UTF-8 at all
// feature 102 (review): the header's text for a path of any length in a MAX_PATH buffer:
// the path itself when it fits, else its root ("C:\" or "\\server\share\", when short), "...\"
// and its end, which starts after a backslash when there is one and never inside a surrogate
// pair - so the file name stays visible and drawing costs the same for every length
static void HeaderDisplayText(const WCHAR* path, WCHAR* out)
{
    size_t len = wcslen(path);
    if (len < MAX_PATH)
    {
        lstrcpynW(out, path, MAX_PATH);
        return;
    }
    size_t root = 0;
    if (path[0] != 0 && path[1] == L':' && path[2] == L'\\')
        root = 3;
    else if (path[0] == L'\\' && path[1] == L'\\')
    {
        const WCHAR* s = wcschr(path + 2, L'\\');           // after the server
        const WCHAR* e = s != NULL ? wcschr(s + 1, L'\\') : NULL; // after the share
        if (e != NULL)
            root = (size_t)(e - path) + 1;
    }
    if (root > 60)
        root = 0; // a long server or share name: the end of the path is what matters
    const size_t tailMax = MAX_PATH - 1 - root - 4; // "...\"
    size_t tailStart = len - tailMax;
    size_t i;
    for (i = tailStart; i < len; i++)
    {
        if (path[i - 1] == L'\\')
        {
            tailStart = i; // a whole component
            break;
        }
    }
    if (tailStart < len && path[tailStart] >= 0xDC00 && path[tailStart] <= 0xDFFF)
        tailStart++; // not the low half of a pair
    memcpy(out, path, root * sizeof(WCHAR));
    memcpy(out + root, L"...\\", 4 * sizeof(WCHAR));
    lstrcpynW(out + root + 4, path + tailStart, (int)(MAX_PATH - root - 4));
}

CFileHeaderWindow::CFileHeaderWindow(const char* text)
{
    CALL_STACK_MESSAGE2("CFileHeaderWindow::CFileHeaderWindow(%s)", text);
    Text = (char*)malloc(FC_NAME_SIZE);
    TextLen = Text != NULL ? StoreHeaderText(Text, FC_NAME_SIZE, text) : 0;
    BkgndBrush = NULL;
}

CFileHeaderWindow::~CFileHeaderWindow()
{
    CALL_STACK_MESSAGE1("CFileHeaderWindow::~CFileHeaderWindow()");
    if (BkgndBrush)
        DeleteObject(BkgndBrush);
    free(Text);
}

void CFileHeaderWindow::SetText(const char* text)
{
    CALL_STACK_MESSAGE2("CFileHeaderWindow::SetText(%s)", text);
    if (Text != NULL)
        TextLen = StoreHeaderText(Text, FC_NAME_SIZE, text); // feature 075 (D5)
    InvalidateRect(HWindow, NULL, FALSE);
    UpdateWindow(HWindow);
}

void PaintDarkStaticEdge(HWND hWnd)
{
    if (!SG->IsDarkThemeActive() || (GetWindowLongPtr(hWnd, GWL_EXSTYLE) & WS_EX_STATICEDGE) == 0)
        return;
    RECT r;
    GetWindowRect(hWnd, &r);
    OffsetRect(&r, -r.left, -r.top);
    HDC dc = GetWindowDC(hWnd);
    if (dc == NULL)
        return;
    // the system draws the static edge with the light theme's shadow (top, left) and highlight
    // (bottom, right) - the white lines around the views in Dark; the core's Dark bevel pair
    HPEN shadow = CreatePen(PS_SOLID, 1, SG->GetThemeSysColor(COLOR_BTNSHADOW));
    HPEN light = CreatePen(PS_SOLID, 1, SG->GetThemeSysColor(COLOR_BTNHIGHLIGHT));
    if (shadow != NULL && light != NULL)
    {
        HPEN old = (HPEN)SelectObject(dc, shadow);
        MoveToEx(dc, 0, r.bottom - 1, NULL);
        LineTo(dc, 0, 0);
        LineTo(dc, r.right, 0);
        SelectObject(dc, light);
        MoveToEx(dc, r.right - 1, 0, NULL);
        LineTo(dc, r.right - 1, r.bottom - 1);
        LineTo(dc, -1, r.bottom - 1);
        SelectObject(dc, old);
    }
    if (shadow != NULL)
        DeleteObject(shadow);
    if (light != NULL)
        DeleteObject(light);
    ReleaseDC(hWnd, dc);
}

LRESULT
CFileHeaderWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CFileHeaderWindow::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg,
                        wParam, lParam);
    switch (uMsg)
    {
    case WM_NCPAINT:
    {
        LRESULT ret = CWindow::WindowProc(uMsg, wParam, lParam);
        PaintDarkStaticEdge(HWindow); // feature 427
        return ret;
    }

    case WM_CREATE:
    {
        BkColor = SG->GetCurrentColor(SALCOL_INACTIVE_CAPTION_BK);
        BkgndBrush = CreateSolidBrush(BkColor);

        return 0;
    }

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);
        HFONT oldFont = (HFONT)SelectObject(dc, EnvFont);

        // make sure we always have the current brush color
        COLORREF oldBk = BkColor;
        BkColor = SG->GetCurrentColor(SALCOL_INACTIVE_CAPTION_BK);
        if (BkColor != oldBk)
        {
            if (BkgndBrush)
                DeleteObject(BkgndBrush);
            BkgndBrush = CreateSolidBrush(BkColor);
        }

        COLORREF oldBkColor = SetBkColor(dc, SG->GetCurrentColor(SALCOL_INACTIVE_CAPTION_BK));
        COLORREF oldTexColor = SetTextColor(dc, SG->GetCurrentColor(SALCOL_INACTIVE_CAPTION_FG));
        RECT r;
        GetClientRect(HWindow, &r);
        FillRect(dc, &r, BkgndBrush);
        r.top++;
        r.bottom--;
        r.left++;
        r.right--;

        // DT_PATH_ELLIPSIS does not work on some strings, which prints clipped text
        // PathCompactPath() needs a copy in a local buffer, but it does not clip the text
        // 'Text' is a UTF-8 path (interface 104) -> render with the W text API so
        // non-ASCII names are not misread through the ANSI code page
        // feature 102: any length - a path of MAX_PATH units or more is first shortened to
        // root + "...\" + its end (HeaderDisplayText), then PathCompactPathW fits it to the
        // width; the cost no longer grows with the length (review: DrawTextW with
        // DT_PATH_ELLIPSIS on the whole path grows with its square - 30,000 units took 28.5 s
        // per repaint and froze the window)
        WCHAR* buff = Text != NULL ? SplU8ToWAlloc(Text) : NULL;
        if (buff != NULL)
        {
            WCHAR compact[MAX_PATH];
            HeaderDisplayText(buff, compact);
            PathCompactPathW(dc, compact, r.right - r.left);
            DrawTextW(dc, compact, -1, &r, /*DT_PATH_ELLIPSIS | */ DT_SINGLELINE | DT_NOPREFIX);
            free(buff);
        }
        else if (Text != NULL)
        {
            // feature 069 (D03): on a conversion failure fall back to the legacy
            // narrow draw instead of blanking the bar - dropping the text is a
            // regression, not a fallback (contract B2/B3-C2; the same shape the
            // window title needed in F-P5-09).  PathCompactPath edits in place,
            // so it gets a copy: 'Text' must stay as it is.
            char narrow[MAX_PATH];
            lstrcpynA(narrow, Text, _countof(narrow));
#pragma warning(suppress : 4995) // code-page call: only draws a header text whose UTF-8 conversion failed, names no file (feature 069)
            PathCompactPathA(dc, narrow, r.right - r.left);
            SalDrawTextU8(dc, narrow, -1, &r, /*DT_PATH_ELLIPSIS | */ DT_SINGLELINE | DT_NOPREFIX);
        }
        SetBkColor(dc, oldBkColor);
        SetTextColor(dc, oldTexColor);
        SelectObject(dc, oldFont);
        EndPaint(HWindow, &ps);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
// CSplitBarWindow
//

const char* SPLITBARWINDOW_CLASSNAME = "SFC Split Bar Class";

CSplitBarWindow::CSplitBarWindow(CSplitBarType type)
{
    CALL_STACK_MESSAGE_NONE
    Type = type;
    Tracking = FALSE;
    SplitProp = 0.5;
}

LRESULT
CSplitBarWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CSplitBarWindow::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg,
                             wParam, lParam);
    switch (uMsg)
    {
    case WM_CREATE:
    {
        ToolTip = new CToolTipWindow();
        if (!ToolTip)
            return Error(HWND(NULL), IDS_LOWMEM);
        if (!ToolTip->Create(CWINDOW_CLASSNAME,
                             "",
                             WS_POPUP | WS_BORDER,
                             0, 0, 0, 0,
                             GetParent(HWindow), // parent
                             NULL,               // menu
                             DLLInstance,
                             ToolTip))
        {
            TRACE_E("CreateWindowEx has failed; last error: " << GetLastError());
            return -1;
        }

        //CursorHeight = GetSystemMetrics(SM_CYCURSOR);

        return 0;
    }

    case WM_LBUTTONDOWN:
    {
        DoubleClick = FALSE;
        Tracking = TRUE;
        SetCapture(HWindow);
        Orig = (sbVertical == Type) ? LOWORD(lParam) : HIWORD(lParam);

        InvalidateRect(HWindow, NULL, FALSE);
        UpdateWindow(HWindow);

        char buf[20];
        sprintf(buf, "%.1f %%", SplitProp * 100);
        SG->PointToLocalDecimalSeparator(buf, _countof(buf));
        // encoding-check: allow utf8-to-legacy-sink - digits, '%' and the locale decimal separator, ASCII ',' or '.' unless the user sets another decimal symbol - latent, deferred like the core's twin (067, ledger L06) (255)
        SalSetWindowTextU8(ToolTip->HWindow, buf);

        POINT p;
        if (sbVertical == Type)
        {
            p.x = 0;
            p.y = (SHORT)HIWORD(lParam);
        }
        else
        {
            p.x = (SHORT)LOWORD(lParam);
            p.y = 0;
        }
        ClientToScreen(HWindow, &p);
        SetWindowPos(ToolTip->HWindow, HWND_TOPMOST, p.x + 5, p.y + 10, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);

        return 0;
    }

    case WM_CAPTURECHANGED:
        if (!Tracking)
            return 0;
        // keep going ...

    case WM_LBUTTONUP:
    {
        ShowWindow(ToolTip->HWindow, SW_HIDE);
        Tracking = FALSE;
        ReleaseCapture();

        InvalidateRect(HWindow, NULL, FALSE);
        UpdateWindow(HWindow);

        if (DoubleClick)
        {
            SplitProp = 0.5;
            SendMessage(GetParent(HWindow), WM_USER_SLITPOSCHANGED, (WPARAM)&SplitProp, 0);
        }

        return 0;
    }

    case WM_LBUTTONDBLCLK:
    {
        DoubleClick = TRUE;
        return 0;
    }

    case WM_RBUTTONUP:
    {
        if (Tracking)
            break;

        CGUIMenuPopupAbstract* menu = SalGUI->CreateMenuPopup();
        if (!menu)
            break;

        MENU_ITEM_INFO mii;
        mii.Mask = MENU_MASK_TYPE | MENU_MASK_ID | MENU_MASK_STATE |
                   MENU_MASK_STRING | MENU_MASK_SUBMENU | MENU_MASK_IMAGEINDEX;
        mii.Type = MENU_TYPE_STRING;
        mii.State = 0;
        mii.ImageIndex = -1;
        mii.SubMenu = NULL;

        char buff[20];
        int i;
        for (i = 2; i < 9; i++)
        {
            sprintf(buff, "&%d0 / %d0", i, 10 - i);
            mii.ID = i;
            mii.State = i == 5 ? MENU_STATE_DEFAULT : 0;
            mii.String = buff;
            menu->InsertItem(0xffffffff, TRUE, &mii);
        }

        POINT p;
        p.x = LOWORD(lParam);
        p.y = HIWORD(lParam);
        ClientToScreen(HWindow, &p);
        int cmd = menu->Track(MENU_TRACK_RETURNCMD | MENU_TRACK_RIGHTBUTTON,
                              p.x, p.y, HWindow, NULL);
        if (cmd != 0)
        {
            SplitProp = (double)cmd / 10;
            SendMessage(GetParent(HWindow), WM_USER_SLITPOSCHANGED, (WPARAM)&SplitProp, 0);
        }

        SalGUI->DestroyMenuPopup(menu);
        return 0;
    }

    case WM_MOUSEMOVE:
    {
        if ((wParam | MK_LBUTTON) && Tracking)
        {
            POINT pt;
            RECT r;
            double prop;

            pt.x = (SHORT)LOWORD(lParam);
            pt.y = (SHORT)HIWORD(lParam);
            HWND parent = GetParent(HWindow);
            MapWindowPoints(HWindow, parent, &pt, 1);
            GetClientRect(parent, &r);
            if (sbVertical == Type)
            {
                if (pt.x - Orig < 2)
                    pt.x = 2 + Orig;
                if (pt.x - Orig > r.right - 5)
                    pt.x = r.right - 5 + Orig;
                prop = (double)(pt.x - Orig + 1) / (double)r.right;
            }
            else
            {
                DWORD rebarHeight = (DWORD)SendMessage(GetParent(HWindow), WM_USER_GETREBARHEIGHT, 0, 0);
                DWORD headerHeight = (DWORD)SendMessage(GetParent(HWindow), WM_USER_GETHEADERHEIGHT, 0, 0);

                pt.y -= rebarHeight + headerHeight;
                r.bottom -= rebarHeight + 2 * headerHeight;
                if (pt.y - Orig < 2)
                    pt.y = 2 + Orig;
                if (pt.y - Orig > r.bottom - 5)
                    pt.y = r.bottom - 5 + Orig;
                prop = (double)(pt.y - Orig + 1) / (double)r.bottom;
            }
            if (SplitProp != prop)
            {
                SplitProp = prop;

                SendMessage(parent, WM_USER_SLITPOSCHANGED, (WPARAM)&SplitProp, 0);

                char buf[20];
                sprintf(buf, "%.1f %%", SplitProp * 100);
                SG->PointToLocalDecimalSeparator(buf, _countof(buf));
                // encoding-check: allow utf8-to-legacy-sink - digits, '%' and the locale decimal separator, ASCII ',' or '.' unless the user sets another decimal symbol - latent, deferred like the core's twin (067, ledger L06) (255)
                SalSetWindowTextU8(ToolTip->HWindow, buf);
            }

            if (sbVertical == Type)
            {
                pt.x = 0;
                pt.y = (SHORT)HIWORD(lParam);
            }
            else
            {
                pt.x = (SHORT)LOWORD(lParam);
                pt.y = 0;
            }
            char s[21];
            sprintf(s, "%d, %d\n", pt.x, pt.y);
            OutputDebugString(s);
            ClientToScreen(HWindow, &pt);
            SetWindowPos(ToolTip->HWindow, HWND_TOPMOST, pt.x + 5, pt.y + 10, 0, 0,
                         SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
            return 0;
        }
        break;
    }

    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);
        RECT r;
        GetClientRect(HWindow, &r);
        if (Tracking && HDitheredBrush)
        {
            COLORREF oldBk = SetBkColor(dc, SG->GetThemeSysColor(COLOR_BTNFACE));
            COLORREF oldText = SetTextColor(dc, SG->GetThemeSysColor(COLOR_3DDKSHADOW));
            FillRect(dc, &r, HDitheredBrush);
            SetBkColor(dc, oldBk);
            SetTextColor(dc, oldText);
        }
        else
            FillRect(dc, &r, SG->GetThemeSysColorBrush(COLOR_BTNFACE) /* feature 427 */);
        EndPaint(HWindow, &ps);
        return 0;
    }

    case WM_ERASEBKGND:
        return 1;

    case WM_SETCURSOR:
        if (sbHorizontal == Type)
        {
            SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_SPLIT_HOR)));
            return TRUE;
        }
        break;
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
// CToolTipWindow
//

LRESULT
CToolTipWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CToolTipWindow::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg,
                        wParam, lParam);
    switch (uMsg)
    {
    case WM_CREATE:
    {
        // code-page text: a percentage or an offset, digits only
        SalGetWindowTextCp(HWindow, Text, _countof(Text)); // feature 465: terminated (measured below)

        // measure the string length
        HDC hdc = GetDC(NULL);
        HFONT oldFont = (HFONT)SelectObject(hdc, EnvFont);
        SIZE s;
        SalGetTextExtentPoint32U8(hdc, Text, int(strlen(Text)), &s);
        SelectObject(hdc, oldFont);
        ReleaseDC(NULL, hdc);

        SetWindowPos(HWindow, 0, 0, 0, s.cx + 4, EnvFontHeight + 4,
                     SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOREDRAW |
                         SWP_NOREPOSITION | SWP_NOZORDER);
        return 0;
    }

    case WM_ERASEBKGND:
    {
        // fill the background and draw the text at the same time
        HDC hDC = (HDC)wParam;
        RECT r;
        GetClientRect(HWindow, &r);
        FillRect(hDC, &r, SG->GetThemeSysColorBrush(COLOR_INFOBK)); // feature 550: no light flash in Dark
        HFONT hOldFont = (HFONT)SelectObject(hDC, EnvFont);
        COLORREF oldTextColor = SetTextColor(hDC, SG->GetThemeSysColor(COLOR_INFOTEXT));
        COLORREF oldBkColor = SetBkColor(hDC, SG->GetThemeSysColor(COLOR_INFOBK));
        SalExtTextOutU8(hDC, 2, 1, ETO_OPAQUE, &r, Text, TextLen);
        SetBkColor(hDC, oldBkColor);
        SetTextColor(hDC, oldTextColor);
        SelectObject(hDC, hOldFont);
        return TRUE;
    }

    case WM_PAINT:
    {
        // do nothing - WM_ERASEBKGND already handles everything
        PAINTSTRUCT ps;
        BeginPaint(HWindow, &ps);
        EndPaint(HWindow, &ps);
        return 0;
    }

    case WM_SETTEXT:
    {
        lstrcpyn(Text, (char*)lParam, 10);
        TextLen = int(strlen(Text));

        // find out the text length
        HDC hdc = GetDC(NULL);
        HFONT oldFont = (HFONT)SelectObject(hdc, EnvFont);
        SIZE s;
        SalGetTextExtentPoint32U8(hdc, Text, int(strlen(Text)), &s);
        SelectObject(hdc, oldFont);
        ReleaseDC(NULL, hdc);

        // set the window size
        SetWindowPos(HWindow, 0, 0, 0, s.cx + 6, EnvFontHeight + 4,
                     SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOOWNERZORDER |
                         SWP_NOREPOSITION | SWP_NOZORDER);
        InvalidateRect(HWindow, NULL, TRUE);
        UpdateWindow(HWindow);
        return TRUE;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
// CComboBoxEdit
//

LRESULT
CComboBoxEdit::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CComboBoxEdit::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg,
                        wParam, lParam);
    SalRefusePostedSize(uMsg, lParam); // feature 570
    switch (uMsg)
    {
    case WM_KEYDOWN:
    {
        BOOL ctrlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;

        switch (wParam)
        {
        case VK_RETURN:
        {
            if (!ctrlPressed && !shiftPressed && !altPressed)
            {
                HWND combo = GetParent(HWindow);
                if (SendMessage(combo, CB_GETDROPPEDSTATE, 0, 0))
                {
                    SendMessage(combo, WM_KEYDOWN, VK_RETURN, 0);
                }
            }
            break;
        }

            /*case VK_DOWN:
        {
          TRACE_I("VK_DOWN");
          if (!ctrlPressed && !shiftPressed && altPressed)
          {
            HWND combo = GetParent(HWindow);
            if (SendMessage(combo, CB_GETDROPPEDSTATE, 0, 0))
            {
              SendMessage(combo, CB_SHOWDROPDOWN, TRUE, 0);
              return 0;
            }
          }
          break;
        }
        */
        }
        break;
    }

    case EM_SETSEL:
    {
        if (GetFocus() != HWindow)
        {
            wParam = lParam = 0;
        }
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
// CComboBox
//

CComboBox::CComboBox()
{
    CALL_STACK_MESSAGE1("CComboBox::CComboBox()");
    BtnFacePen = CreatePen(PS_SOLID, 0, SG->GetThemeSysColor(COLOR_BTNFACE));
    BtnShadowPen = CreatePen(PS_SOLID, 0, SG->GetThemeSysColor(COLOR_BTNSHADOW));
    BtnHilightPen = CreatePen(PS_SOLID, 0, SG->GetThemeSysColor(COLOR_BTNHIGHLIGHT));
    Tracking = FALSE;
    ListDarkened = FALSE;
}

CComboBox::~CComboBox()
{
    CALL_STACK_MESSAGE1("CComboBox::~CComboBox()");
    if (BtnFacePen)
        DeleteObject(BtnFacePen);
    if (BtnShadowPen)
        DeleteObject(BtnShadowPen);
    if (BtnHilightPen)
        DeleteObject(BtnHilightPen);
}

void CComboBox::ChangeColors()
{
    CALL_STACK_MESSAGE1("CComboBox::ChangeColors()");
    if (BtnFacePen)
        DeleteObject(BtnFacePen);
    if (BtnShadowPen)
        DeleteObject(BtnShadowPen);
    if (BtnHilightPen)
        DeleteObject(BtnHilightPen);
    BtnFacePen = CreatePen(PS_SOLID, 0, SG->GetThemeSysColor(COLOR_BTNFACE));
    BtnShadowPen = CreatePen(PS_SOLID, 0, SG->GetThemeSysColor(COLOR_BTNSHADOW));
    BtnHilightPen = CreatePen(PS_SOLID, 0, SG->GetThemeSysColor(COLOR_BTNHIGHLIGHT));
    // feature 427: the drop-down list's scrollbar in the theme's style (the list is a popup the
    // core's ThemeApplyToDialog does not reach); only once it was darkened does Default reset it
    COMBOBOXINFO cbi;
    memset(&cbi, 0, sizeof(cbi));
    cbi.cbSize = sizeof(cbi);
    if (HWindow != NULL && GetComboBoxInfo(HWindow, &cbi) && cbi.hwndList != NULL)
    {
        if (SG->IsDarkThemeActive())
        {
            SetWindowTheme(cbi.hwndList, L"DarkMode_Explorer", NULL);
            ListDarkened = TRUE;
        }
        else if (ListDarkened)
        {
            SetWindowTheme(cbi.hwndList, NULL, NULL);
            ListDarkened = FALSE;
        }
    }
}

LRESULT
CComboBox::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    SLOW_CALL_STACK_MESSAGE4("CComboBox::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam,
                             lParam);
    SalRefusePostedSize(uMsg, lParam); // feature 570
    switch (uMsg)
    {
    case WM_LBUTTONDOWN:
    {
        int sbWidth = GetSystemMetrics(SM_CXVSCROLL);
        RECT cr;
        GetClientRect(HWindow, &cr);
        if (!SendMessage(HWindow, CB_GETDROPPEDSTATE, 0, 0) &&
            LOWORD(lParam) > cr.right - 3 - sbWidth &&
            LOWORD(lParam) < cr.right - 2 &&
            HIWORD(lParam) > cr.top + 1 &&
            HIWORD(lParam) < cr.bottom - 2)
        {
            Tracking = TRUE;
        }
        break;
    }

    case WM_CAPTURECHANGED:

    case WM_LBUTTONUP:
    {
        Tracking = FALSE;
        break;
    }

    case WM_CTLCOLORSTATIC:
    {
        SetBkColor((HDC)wParam, SG->GetThemeSysColor(COLOR_WINDOW));
        SetTextColor((HDC)wParam, SG->GetThemeSysColor(COLOR_WINDOWTEXT));
        return (LRESULT)SG->GetThemeSysColorBrush(COLOR_WINDOW) /* feature 427 */;
    }

    case WM_CTLCOLORLISTBOX:
    {
        // feature 427 (review 3, S3): the drop-down list of differences in the theme's colours - it
        // stayed white in Dark; the same colours as the system's in Default
        SetBkColor((HDC)wParam, SG->GetThemeSysColor(COLOR_WINDOW));
        SetTextColor((HDC)wParam, SG->GetThemeSysColor(COLOR_WINDOWTEXT));
        return (LRESULT)SG->GetThemeSysColorBrush(COLOR_WINDOW);
    }

    case WM_PAINT:
    {
        RECT cr;
        GetClientRect(HWindow, &cr);
        // ensure the double-line frame around the combo box is not wiped during painting
        RECT r;
        r.left = 0;
        r.top = 0;
        r.right = cr.right;
        r.bottom = 2;
        ValidateRect(HWindow, &r);
        r.left = 0;
        r.top = cr.bottom - 2;
        r.right = cr.right;
        r.bottom = cr.bottom;
        ValidateRect(HWindow, &r);
        r.left = 0;
        r.top = 2;
        r.right = 2;
        r.bottom = cr.bottom - 2;
        ValidateRect(HWindow, &r);
        r.left = cr.right - 2;
        r.top = 2;
        r.right = cr.right;
        r.bottom = cr.bottom - 2;
        ValidateRect(HWindow, &r);

        // draw our own frame (one outer gray and the inner sunken)
        HDC hDC = GetDC(HWindow);
        HPEN hOldPen = (HPEN)SelectObject(hDC, BtnFacePen);
        SelectObject(hDC, GetStockObject(NULL_BRUSH));
        Rectangle(hDC, cr.left, cr.top, cr.right, cr.bottom);
        SelectObject(hDC, BtnShadowPen);
        MoveToEx(hDC, cr.left + 1, cr.bottom - 2, NULL);
        LineTo(hDC, cr.left + 1, cr.top + 1);
        LineTo(hDC, cr.right - 2, cr.top + 1);
        SelectObject(hDC, BtnHilightPen);
        MoveToEx(hDC, cr.right - 2, cr.top + 1, NULL);
        LineTo(hDC, cr.right - 2, cr.bottom - 2);
        LineTo(hDC, cr.left, cr.bottom - 2);

        if (IsAppThemed())
        {
            SelectObject(hDC, hOldPen);
            ReleaseDC(HWindow, hDC);
            break;
        }

        // ensure the double-line frame around the button is not wiped during painting
        int sbWidth = GetSystemMetrics(SM_CXVSCROLL);
        r.left = cr.right - 2 - sbWidth;
        r.top = 2;
        r.right = cr.right - 2;
        r.bottom = 4;
        ValidateRect(HWindow, &r);
        r.left = cr.right - 2 - sbWidth;
        r.top = cr.bottom - 4;
        r.right = cr.right - 2;
        r.bottom = cr.bottom - 2;
        ValidateRect(HWindow, &r);
        r.left = cr.right - 2 - sbWidth;
        r.top = 2;
        r.right = cr.right - 2 - sbWidth + 2;
        r.bottom = cr.bottom - 2;
        ValidateRect(HWindow, &r);
        r.left = cr.right - 4;
        r.top = 2;
        r.right = cr.right - 2;
        r.bottom = cr.bottom - 2;
        ValidateRect(HWindow, &r);

        // draw our own frame around the button
        HPEN leftTopPen;
        HPEN bottomRightPen;
        POINT pos;
        GetCursorPos(&pos);
        ScreenToClient(HWindow, &pos);
        if (Tracking && pos.x > cr.right - 3 - sbWidth &&
            pos.x < cr.right - 2 &&
            pos.y > cr.top + 1 &&
            pos.y < cr.bottom - 2)
        {
            // draw a sunken frame
            leftTopPen = BtnShadowPen;
            //bottomRightPen = BtnHilightPen;
            bottomRightPen = BtnShadowPen;
        }
        else
        {
            // draw a normal frame
            leftTopPen = BtnHilightPen;
            bottomRightPen = BtnShadowPen;
        }
        SelectObject(hDC, BtnFacePen);
        SelectObject(hDC, GetStockObject(NULL_BRUSH));
        Rectangle(hDC, cr.right - 2 - sbWidth + 1, 3, cr.right - 3, cr.bottom - 3);
        SelectObject(hDC, leftTopPen);
        MoveToEx(hDC, cr.right - 2 - sbWidth, cr.bottom - 4, NULL);
        LineTo(hDC, cr.right - 2 - sbWidth, cr.top + 2);
        LineTo(hDC, cr.right - 3, cr.top + 2);
        SelectObject(hDC, bottomRightPen);
        MoveToEx(hDC, cr.right - 3, cr.top + 2, NULL);
        LineTo(hDC, cr.right - 3, cr.bottom - 3);
        LineTo(hDC, cr.right - 2 - sbWidth - 1, cr.bottom - 3);

        SelectObject(hDC, hOldPen);
        ReleaseDC(HWindow, hDC);

        break;
    }
    }

    return CWindow::WindowProc(uMsg, wParam, lParam);
}

// ****************************************************************************
//
// CRebar
//

int CRebar::TextWidth(const char* text)
{
    CALL_STACK_MESSAGE1("CRebar::TextWidth()");
    // drop the prefix
    char buffer[512];
    lstrcpynA(buffer, text, _countof(buffer));
    char* prefix = strchr(buffer, '&');
    if (prefix)
        memmove(prefix, prefix + 1, strlen(prefix));

    // measure the string length
    HDC hdc = GetDC(NULL);
    HFONT oldFont = (HFONT)SelectObject(hdc, EnvFont);
    SIZE s;
    SalGetTextExtentPoint32U8(hdc, buffer, int(strlen(buffer)), &s);
    SelectObject(hdc, oldFont);
    ReleaseDC(NULL, hdc);
    return s.cx + 13;
}

BOOL CRebar::InsertBand(UINT uIndex, LPREBARBANDINFO lprbbi)
{
    CALL_STACK_MESSAGE2("CRebar::InsertBand(0x%X, )", uIndex);

    if (lprbbi->fMask & RBBIM_TEXT)
    {
        lprbbi->fMask |= RBBIM_HEADERSIZE;
        lprbbi->cxHeader = TextWidth(lprbbi->lpText);
    }
    return SalRebarBandMsgU8(HWindow, RB_INSERTBANDW, (WPARAM)uIndex, lprbbi) != 0;
}

BOOL CRebar::GetBandParams(UINT id, CBandParams* params)
{
    CALL_STACK_MESSAGE2("CRebar::GetBandParams(0x%X, )", id);
    LRESULT index = SendMessage(HWindow, RB_IDTOINDEX, id, 0);
    if (index == -1)
    {
        TRACE_E("RB_IDTOINDEX failed");
        return FALSE;
    }
    REBARBANDINFOW rbbi;
    rbbi.cbSize = sizeof(REBARBANDINFOW);
    rbbi.fMask = RBBIM_SIZE | RBBIM_STYLE;
    if (!SendMessage(HWindow, RB_GETBANDINFOW, index, (LPARAM)&rbbi))
    {
        TRACE_E("RB_GETBANDINFO failed");
        return FALSE;
    }
    params->Width = rbbi.cx;
    params->Style = rbbi.fStyle & RBBS_BREAK;
    params->Index = int(index);
    return TRUE;
}

BOOL CRebar::SetBandParams(UINT id, CBandParams* params)
{
    CALL_STACK_MESSAGE2("CRebar::SetBandParams(0x%X, )", id);
    LRESULT index = SendMessage(HWindow, RB_IDTOINDEX, id, 0);
    if (index == -1)
    {
        TRACE_E("RB_IDTOINDEX failed");
        return FALSE;
    }
    if (params->Index != index)
    {
        if (!SendMessage(HWindow, RB_MOVEBAND, index, params->Index))
        {
            TRACE_E("RB_MOVEBAND failed");
            return FALSE;
        }
        index = params->Index;
    }
    REBARBANDINFOW rbbi;
    rbbi.cbSize = sizeof(REBARBANDINFOW);
    rbbi.fMask = RBBIM_STYLE;
    if (!SendMessage(HWindow, RB_GETBANDINFOW, index, (LPARAM)&rbbi))
    {
        TRACE_E("RB_GETBANDINFO failed");
        return FALSE;
    }
    rbbi.fMask |= RBBIM_SIZE;
    rbbi.fStyle = (rbbi.fStyle & ~RBBS_BREAK) | params->Style;
    rbbi.cx = params->Width;
    if (!SendMessage(HWindow, RB_SETBANDINFOW, index, (LPARAM)&rbbi))
    {
        TRACE_E("RB_SETBANDINFO failed");
        return FALSE;
    }
    return TRUE;
}

LRESULT
CRebar::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CRebar::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam,
                        lParam);
    SalRefusePostedSize(uMsg, lParam); // feature 570
    switch (uMsg)
    {
    case WM_PAINT:
    {
        int bandCount = int(SendMessage(HWindow, RB_GETBANDCOUNT, 0, 0));
        // make sure the underline is drawn for text with a prefix (e.g. &Differences)
        int i;
        for (i = 0; i < bandCount; i++)
        {
            WCHAR text[512];
            *text = 0;
            REBARBANDINFOW rbbi;
            rbbi.cbSize = sizeof(REBARBANDINFOW);
            rbbi.fMask = RBBIM_TEXT | RBBIM_HEADERSIZE;
            rbbi.lpText = text;
            rbbi.cch = 512;
            SendMessage(HWindow, RB_GETBANDINFOW, i, (LPARAM)&rbbi);

            if (*text)
            {
                RECT r;
                SendMessage(HWindow, RB_GETRECT, i, (LPARAM)&r);
                //SendMessage(HWindow, RB_GETBANDBORDERS, i, (LPARAM)&borders);

                r.left += 9;
                r.right = r.left + rbbi.cxHeader;
                r.top = r.top + (r.bottom - r.top - EnvFontHeight) / 2 - 1;
                r.bottom = r.top + EnvFontHeight + 1;

                // make sure our text is not wiped during painting
                ValidateRect(HWindow, &r);
                r.right -= 13;

                // draw our own text
                HDC hdc = GetDC(HWindow);
                HFONT oldFont = (HFONT)SelectObject(hdc, (HFONT)EnvFont);
                SetBkColor(hdc, SG->GetThemeSysColor(COLOR_BTNFACE));
                SetTextColor(hdc, SG->GetThemeSysColor(COLOR_BTNTEXT)); // feature 427: light in Dark
                DrawTextW(hdc, text, -1, &r, DT_SINGLELINE | DT_TOP);

                // line under the text
                r.top += EnvFontHeight;
                FillRect(hdc, &r, SG->GetThemeSysColorBrush(COLOR_BTNFACE) /* feature 427 */);
                r.top -= EnvFontHeight;

                // area behind the text
                r.left = r.right;
                r.right += 13;
                FillRect(hdc, &r, SG->GetThemeSysColorBrush(COLOR_BTNFACE) /* feature 427 */);

                SelectObject(hdc, oldFont);
                ReleaseDC(HWindow, hdc);
            }
        }

        break;
    }

    case WM_CTLCOLORSTATIC:
    {
        //SetBkColor((HDC)wParam, SG->GetThemeSysColor(COLOR_WINDOW));
        SetTextColor((HDC)wParam, SG->GetThemeSysColor(COLOR_WINDOWTEXT));
        //return 0;
        return (LRESULT)SG->GetThemeSysColorBrush(COLOR_WINDOW) /* feature 427 */;
    }
    }

    return CWindow::WindowProc(uMsg, wParam, lParam);
}
