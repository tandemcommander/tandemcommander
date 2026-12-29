// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcwidgets.cpp - the custom-painted controls of the Git window (see gcwidgets.h).

#include "precomp.h"
#include "gcwidgets.h"
#include "gcprocess.h" // GcExact
#include "gcdarkmenu.h"
#include "../../common/salgitpage.h" // 462, 463: SalGitDragSlotAt, SalGitGlideOffset

#include <uxtheme.h>

thread_local int GcModalDepth = 0;
std::atomic<int> GcModalThreads{0};

bool GcProbeShellCall(HWND hwnd)
{
#ifdef _DEBUG
    WCHAR ms[32];
    DWORD n = GetEnvironmentVariableW(L"TC455_SHELL_DELAY_MS", ms, _countof(ms));
    if (n == 0 || n >= _countof(ms))
        return false;
    DWORD end = GetTickCount() + (DWORD)_wtoi(ms);
    while ((int)(end - GetTickCount()) > 0)
    {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
            {
                PostQuitMessage((int)msg.wParam);
                end = GetTickCount();
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);
    }
    WCHAR log[MAX_PATH];
    n = GetEnvironmentVariableW(L"TC455_SHELL_LOG", log, _countof(log));
    if (n > 0 && n < _countof(log))
    {
        HANDLE f = CreateFileW(GcExact(log).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, 0, NULL);
        if (f != INVALID_HANDLE_VALUE)
        {
            const char* t = IsWindow(hwnd) ? "alive=1\r\n" : "alive=0\r\n";
            DWORD w;
            WriteFile(f, t, (DWORD)strlen(t), &w, NULL);
            CloseHandle(f);
        }
    }
    return true;
#else
    (void)hwnd;
    return false;
#endif
}

// ---------------------------------------------------------------------------
// base

void GcRegisterWidgetClasses()
{
    static bool done = false;
    if (done)
        return;
    WNDCLASSEXW wc = {sizeof(wc)};
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = CGcWnd::StaticProc;
    wc.hInstance = DLLInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = GC_WIDGET_CLASS;
    if (RegisterClassExW(&wc) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS)
        done = true;
}

HWND CGcWnd::Create(const wchar_t* cls, DWORD style, DWORD exStyle, HWND parent, int id)
{
    GcRegisterWidgetClasses();
    // title theme: the widgets are children, every caller gives WS_CHILD
    HWindow = CreateWindowExW(exStyle, cls, L"", style, 0, 0, 0, 0, parent, (HMENU)(INT_PTR)id, DLLInstance, this);
    return HWindow;
}

LRESULT CALLBACK CGcWnd::StaticProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    CGcWnd* w;
    if (msg == WM_NCCREATE)
    {
        w = (CGcWnd*)((CREATESTRUCTW*)lParam)->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)w);
        if (w != nullptr)
            w->HWindow = hwnd;
    }
    else
        w = (CGcWnd*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (w == nullptr)
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    LRESULT r = w->WndProc(msg, wParam, lParam);
    if (msg == WM_NCDESTROY)
    {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        w->HWindow = NULL;
    }
    return r;
}

LRESULT CGcWnd::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_MEASUREITEM:
        if (wParam == 0 && GcDarkMenuMeasureItem((MEASUREITEMSTRUCT*)lParam, Dpi()))
            return TRUE;
        break;
    case WM_DRAWITEM:
        if (wParam == 0 && GcDarkMenuDrawItem((const DRAWITEMSTRUCT*)lParam, Dpi()))
            return TRUE;
        break;
    case WM_MENUCHAR:
    {
        // owner-drawn items (the Dark menus, the Light menu bar) lose the system's '&' matching
        LRESULT r = GcDarkMenuHandleMenuChar((HMENU)lParam, wParam);
        if (HIWORD(r) != MNC_IGNORE)
            return r;
        break;
    }
    case WM_ERASEBKGND:
        return TRUE;
    }
    return DefWindowProcW(HWindow, msg, wParam, lParam);
}

void GcTrackLeave(HWND hwnd)
{
    TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, hwnd, 0};
    TrackMouseEvent(&t);
}

HWND GcCreateTooltip(HWND owner)
{
    HWND tip = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP, CW_USEDEFAULT,
                               CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, owner, NULL, DLLInstance, NULL);
    if (tip != NULL)
    {
        SendMessageW(tip, WM_SETFONT, (WPARAM)SalUiStatusFont((int)GetDpiForWindow(owner)), FALSE); // feature 570
        SendMessageW(tip, TTM_SETMAXTIPWIDTH, 0, GcDip(480, GetDpiForWindow(owner)));
        if (GcPal().Dark())
            SetWindowTheme(tip, L"DarkMode_Explorer", NULL);
    }
    return tip;
}

void GcSetTooltip(HWND tip, HWND owner, const RECT& r, const std::wstring& text, UINT_PTR id)
{
    if (tip == NULL)
        return;
    TTTOOLINFOW ti = {sizeof(ti)};
    ti.hwnd = owner;
    ti.uId = id;
    SendMessageW(tip, TTM_DELTOOLW, 0, (LPARAM)&ti);
    if (text.empty())
        return;
    ti.uFlags = TTF_SUBCLASS;
    ti.rect = r;
    ti.hinst = DLLInstance;
    ti.lpszText = (LPWSTR)text.c_str();
    SendMessageW(tip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

int GcTrackMenu(HMENU menu, HWND owner, int x, int y, UINT flags)
{
    bool dark = GcPal().Dark();
    if (dark)
        GcDarkMenuApplyPopup(menu);
    CGcModalScope modal;
    int cmd = (int)TrackPopupMenuEx(menu, flags | TPM_RETURNCMD | TPM_RIGHTBUTTON, x, y, owner, NULL);
    if (dark)
        GcDarkMenuRelease(menu);
    return cmd;
}

void GcMenuAdd(HMENU menu, UINT id, const std::wstring& text, bool enabled, bool checked, bool radio)
{
    MENUITEMINFOW mi = {sizeof(mi)};
    mi.fMask = MIIM_ID | MIIM_STRING | MIIM_STATE | MIIM_FTYPE;
    mi.fType = radio ? MFT_RADIOCHECK : MFT_STRING;
    mi.wID = id;
    mi.dwTypeData = (LPWSTR)text.c_str();
    mi.fState = (enabled ? MFS_ENABLED : MFS_DISABLED) | (checked ? MFS_CHECKED : 0);
    InsertMenuItemW(menu, GetMenuItemCount(menu), TRUE, &mi);
}

void GcMenuAddSep(HMENU menu)
{
    MENUITEMINFOW mi = {sizeof(mi)};
    mi.fMask = MIIM_FTYPE;
    mi.fType = MFT_SEPARATOR;
    InsertMenuItemW(menu, GetMenuItemCount(menu), TRUE, &mi);
}

void GcMenuAddSub(HMENU menu, HMENU sub, const std::wstring& text, bool enabled)
{
    MENUITEMINFOW mi = {sizeof(mi)};
    mi.fMask = MIIM_SUBMENU | MIIM_STRING | MIIM_STATE;
    mi.hSubMenu = sub;
    mi.dwTypeData = (LPWSTR)text.c_str();
    mi.fState = enabled ? MFS_ENABLED : MFS_DISABLED;
    InsertMenuItemW(menu, GetMenuItemCount(menu), TRUE, &mi);
}

// an edit's own context menu is a modal loop: counted, so no window closes and the plug-in never
// unloads inside it (rule 143; review 451 rounds 3-4 - the edit opens it with TPM_NONOTIFY, so no
// WM_ENTERMENULOOP arrives: the whole WM_CONTEXTMENU is counted; balanced even if the edit goes)
static LRESULT CALLBACK GcEditMenuLoopSubclass(HWND h, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR)
{
    if (msg == WM_CONTEXTMENU)
    {
        CGcModalScope m;
        return DefSubclassProc(h, msg, wParam, lParam);
    }
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(h, GcEditMenuLoopSubclass, 0x451E);
    return DefSubclassProc(h, msg, wParam, lParam);
}

HWND GcCreateEdit(HWND parent, int id, bool multiLine, bool readOnly, const std::wstring& cue)
{
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL;
    if (multiLine)
        style = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL;
    if (readOnly)
        style |= ES_READONLY;
    // title theme: an edit field, a child window
    HWND e = CreateWindowExW(0, L"EDIT", L"", style, 0, 0, 0, 0, parent, (HMENU)(INT_PTR)id, DLLInstance, NULL);
    if (e != NULL)
    {
        SetWindowSubclass(e, GcEditMenuLoopSubclass, 0x451E, 0);
        if (GcPal().Dark())
            SetWindowTheme(e, L"DarkMode_Explorer", NULL);
        if (!cue.empty())
            GcStyleField(e, false, cue);
        SendMessageW(e, WM_SETFONT, (WPARAM)GcFonts(GetDpiForWindow(parent)).Normal, FALSE);
    }
    return e;
}

struct CGcFieldStyle
{
    bool Flat;
    std::wstring Placeholder;
    bool WasEmpty;
};

static bool GcFieldEmpty(HWND h)
{
    WCHAR cls[16];
    return GetClassNameW(h, cls, _countof(cls)) > 0 && _wcsicmp(cls, L"EDIT") == 0 && GetWindowTextLengthW(h) == 0;
}

static void GcPaintFieldFrame(HWND h)
{
    if ((GetWindowLongW(h, GWL_EXSTYLE) & WS_EX_CLIENTEDGE) == 0)
        return;
    RECT w;
    GetWindowRect(h, &w);
    OffsetRect(&w, -w.left, -w.top);
    HDC dc = GetWindowDC(h);
    if (dc == NULL)
        return;
    const CGcPalette& p = GcPal();
    bool focus = GetFocus() == h;
    bool enabled = IsWindowEnabled(h) != FALSE;
    // the client edge is 2 px: the outer one is the frame, the inner one the field's own fill
    int e = GetSystemMetricsForDpi(SM_CXEDGE, GetDpiForWindow(h));
    if (e < 1)
        e = 2;
    RECT in = w;
    InflateRect(&in, -1, -1);
    HBRUSH frame = CreateSolidBrush(enabled ? p.InputBorder : p.Line);
    FrameRect(dc, &w, frame);
    DeleteObject(frame);
    HBRUSH fill = CreateSolidBrush(p.BgInput);
    for (int i = 1; i < e; i++)
    {
        FrameRect(dc, &in, fill);
        InflateRect(&in, -1, -1);
    }
    DeleteObject(fill);
    if (focus)
    {
        RECT line = {w.left + 1, w.bottom - 2, w.right - 1, w.bottom};
        GcFill(dc, line, p.Accent);
    }
    ReleaseDC(h, dc);
}

static void GcPaintPlaceholder(HWND h, const std::wstring& text)
{
    HDC dc = GetDC(h);
    if (dc == NULL)
        return;
    RECT r;
    SendMessageW(h, EM_GETRECT, 0, (LPARAM)&r);
    // GetDC is not clipped to the edit's update region: a transparent draw landed on the placeholder
    // drawn by the previous paint and every partial repaint thickened its anti-aliased edges (the
    // "doubled", hairy hint of the Add remote dialog). The text rectangle is cleared with the field's
    // own background first, and the caret is kept out of the way of the draw.
    bool ro = (GetWindowLongW(h, GWL_STYLE) & ES_READONLY) != 0 || !IsWindowEnabled(h);
    HBRUSH bg = (HBRUSH)SendMessageW(GetParent(h), ro ? WM_CTLCOLORSTATIC : WM_CTLCOLOREDIT, (WPARAM)dc, (LPARAM)h);
    BOOL caretHidden = HideCaret(h);
    if (bg != NULL)
        FillRect(dc, &r, bg);
    else
        GcFill(dc, r, GcPal().BgInput);
    HGDIOBJ of = SelectObject(dc, (HFONT)SendMessageW(h, WM_GETFONT, 0, 0));
    SetTextColor(dc, GcPal().Placeholder);
    SetBkMode(dc, TRANSPARENT);
    bool multi = (GetWindowLongW(h, GWL_STYLE) & ES_MULTILINE) != 0;
    DrawTextW(dc, text.c_str(), (int)text.size(), &r,
              DT_NOPREFIX | DT_EDITCONTROL | (multi ? DT_WORDBREAK : DT_SINGLELINE | DT_END_ELLIPSIS));
    SelectObject(dc, of);
    if (caretHidden)
        ShowCaret(h);
    ReleaseDC(h, dc);
}

static LRESULT CALLBACK GcFieldSubclass(HWND h, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR id, DWORD_PTR ref)
{
    CGcFieldStyle* st = (CGcFieldStyle*)ref;
    switch (msg)
    {
    case WM_NCPAINT:
    {
        LRESULT r = DefSubclassProc(h, msg, wParam, lParam);
        if (st->Flat)
            GcPaintFieldFrame(h);
        return r;
    }
    case WM_PAINT:
    {
        LRESULT r = DefSubclassProc(h, msg, wParam, lParam);
        if (!st->Placeholder.empty() && GcFieldEmpty(h))
            GcPaintPlaceholder(h, st->Placeholder);
        return r;
    }
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
    {
        LRESULT r = DefSubclassProc(h, msg, wParam, lParam);
        if (st->Flat)
            GcPaintFieldFrame(h);
        return r;
    }
    case WM_NCDESTROY:
        RemoveWindowSubclass(h, GcFieldSubclass, id);
        delete st;
        return DefSubclassProc(h, msg, wParam, lParam);
    }
    LRESULT r = DefSubclassProc(h, msg, wParam, lParam);
    if (!st->Placeholder.empty())
    {
        // the placeholder goes when the first character comes (the edit repaints only the new text)
        // and comes back when the last one goes
        switch (msg)
        {
        case WM_CHAR:
        case WM_KEYDOWN:
        case WM_SETTEXT:
        case WM_PASTE:
        case WM_CUT:
        case WM_CLEAR:
        case WM_UNDO:
        case EM_UNDO:
        case EM_REPLACESEL:
        case WM_IME_COMPOSITION:
        case WM_IME_ENDCOMPOSITION:
        {
            bool empty = GcFieldEmpty(h);
            if (empty != st->WasEmpty)
            {
                st->WasEmpty = empty;
                InvalidateRect(h, NULL, TRUE);
            }
            break;
        }
        }
    }
    return r;
}

void GcStyleField(HWND ctl, bool flatFrame, const std::wstring& placeholder)
{
    if (ctl == NULL || (!flatFrame && placeholder.empty()))
        return;
    CGcFieldStyle* st = new CGcFieldStyle{flatFrame, placeholder, GcFieldEmpty(ctl)};
    if (!SetWindowSubclass(ctl, GcFieldSubclass, 0x4643, (DWORD_PTR)st))
    {
        delete st;
        return;
    }
    if (flatFrame)
        SetWindowPos(ctl, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void GcSetFieldPlaceholder(HWND ctl, const std::wstring& placeholder)
{
    DWORD_PTR data = 0;
    if (ctl == NULL || !GetWindowSubclass(ctl, GcFieldSubclass, 0x4643, &data) || data == 0)
        return;
    CGcFieldStyle* st = (CGcFieldStyle*)data;
    if (st->Placeholder == placeholder)
        return;
    st->Placeholder = placeholder;
    InvalidateRect(ctl, NULL, TRUE);
}

static CRITICAL_SECTION GcBrushCS;
static HBRUSH GcInputBrush = NULL, GcContentBrush = NULL;
static COLORREF GcInputBrushColor = CLR_INVALID, GcContentBrushColor = CLR_INVALID;
struct CGcBrushLife
{
    CGcBrushLife() { InitializeCriticalSection(&GcBrushCS); }
    ~CGcBrushLife()
    {
        if (GcInputBrush != NULL)
            DeleteObject(GcInputBrush);
        if (GcContentBrush != NULL)
            DeleteObject(GcContentBrush);
        DeleteCriticalSection(&GcBrushCS);
    }
} GcBrushLife;

LRESULT GcCtlColor(HDC dc, bool input)
{
    const CGcPalette& p = GcPal();
    COLORREF bg = input ? p.BgInput : p.BgContent;
    SetTextColor(dc, p.Text);
    SetBkColor(dc, bg);
    EnterCriticalSection(&GcBrushCS);
    HBRUSH& b = input ? GcInputBrush : GcContentBrush;
    COLORREF& c = input ? GcInputBrushColor : GcContentBrushColor;
    if (b == NULL || c != bg)
    {
        if (b != NULL)
            DeleteObject(b);
        b = CreateSolidBrush(bg);
        c = bg;
    }
    HBRUSH r = b;
    LeaveCriticalSection(&GcBrushCS);
    return (LRESULT)r;
}

// ---------------------------------------------------------------------------
// CGcList

HWND CGcList::Create(HWND parent, int id, CGcListOwner* owner)
{
    Owner = owner;
    HWND h = CGcWnd::Create(GC_WIDGET_CLASS, WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | WS_CLIPSIBLINGS, 0, parent, id);
    if (h != NULL && GcPal().Dark())
        SetWindowTheme(h, L"DarkMode_Explorer", NULL);
    Tip = GcCreateTooltip(h);
    return h;
}

int CGcList::VisibleRows() const
{
    RECT r;
    GetClientRect(HWindow, &r);
    int h = r.bottom - HeaderHeight();
    return h > 0 ? h / RowHeight() : 0;
}

void CGcList::UpdateScroll()
{
    int count = Owner != nullptr ? Owner->ListCount(const_cast<CGcList*>(this)) : 0;
    int vis = VisibleRows();
    if (Top > count - vis)
        Top = count - vis;
    if (Top < 0)
        Top = 0;
    SCROLLINFO si = {sizeof(si)};
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS; // the bar shows only when there is something to scroll
    si.nMin = 0;
    si.nMax = count > 0 ? count - 1 : 0;
    si.nPage = (UINT)(vis > 0 ? vis : 1);
    si.nPos = Top;
    SetScrollInfo(HWindow, SB_VERT, &si, TRUE);
    if (Owner != nullptr)
        Owner->ListScrolled(this);
}

void CGcList::Reset()
{
    int count = Owner != nullptr ? Owner->ListCount(this) : 0;
    std::set<int> keep;
    for (int s : Sel)
        if (s < count)
            keep.insert(s);
    Sel.swap(keep);
    if (Focus >= count)
        Focus = count - 1;
    if (Anchor >= count)
        Anchor = Focus;
    Hot = -1;
    UpdateScroll();
    Invalidate();
}

void CGcList::ScrollTo(int top)
{
    int count = Owner->ListCount(this);
    int vis = VisibleRows();
    if (top > count - vis)
        top = count - vis;
    if (top < 0)
        top = 0;
    if (top != Top)
    {
        Top = top;
        UpdateScroll();
        Invalidate();
    }
}

void CGcList::EnsureVisible(int row)
{
    if (row < 0)
        return;
    int vis = VisibleRows();
    if (row < Top)
        ScrollTo(row);
    else if (vis > 0 && row >= Top + vis)
        ScrollTo(row - vis + 1);
}

bool CGcList::IsSelected(int row) const { return Sel.count(row) != 0; }

std::vector<int> CGcList::Selection() const { return std::vector<int>(Sel.begin(), Sel.end()); }

void CGcList::SelectOnly(int row)
{
    Sel.clear();
    if (row >= 0 && (Owner == nullptr || Owner->ListSelectable(this, row)))
        Sel.insert(row);
    Invalidate();
}

void CGcList::SelectAll()
{
    if (!MultiSelect)
        return;
    int count = Owner->ListCount(this);
    Sel.clear();
    for (int i = 0; i < count; i++)
        if (Owner->ListSelectable(this, i))
            Sel.insert(i);
    Invalidate();
    Owner->ListSelChanged(this);
}

void CGcList::ClearSelection()
{
    Sel.clear();
    Invalidate();
}

void CGcList::SetSelection(const std::vector<int>& rows)
{
    Sel.clear();
    for (int r : rows)
        Sel.insert(r);
    Invalidate();
}

void CGcList::SetFocusRow(int row, bool select, bool ensureVisible)
{
    int count = Owner->ListCount(this);
    if (row >= count)
        row = count - 1;
    Focus = row;
    Anchor = row;
    if (select)
        SelectOnly(row);
    if (ensureVisible)
        EnsureVisible(row);
    Invalidate();
    if (select)
        Owner->ListSelChanged(this);
}

int CGcList::RowAt(int y) const
{
    int hh = HeaderHeight();
    if (y < hh)
        return -1;
    int row = Top + (y - hh) / RowHeight();
    int count = Owner->ListCount(const_cast<CGcList*>(this));
    return row < count ? row : -1;
}

RECT CGcList::RowRect(int row) const
{
    RECT c;
    GetClientRect(HWindow, &c);
    int y = HeaderHeight() + (row - Top) * RowHeight();
    RECT r = {0, y, c.right, y + RowHeight()};
    return r;
}

void CGcList::InvalidateRow(int row)
{
    if (row < 0)
        return;
    RECT r = RowRect(row);
    InvalidateRect(HWindow, &r, FALSE);
}

void CGcList::ComputeColumns(std::vector<std::pair<int, int>>* xs) const
{
    RECT c;
    GetClientRect(HWindow, &c);
    int fixed = 0;
    int fillCount = 0;
    for (const CGcColumn& col : Columns)
        if (col.Visible)
        {
            if (col.Fill)
                fillCount++;
            else
                fixed += ColumnPx(col, col.Width);
        }
    int rest = c.right - fixed;
    int x = 0;
    xs->clear();
    for (const CGcColumn& col : Columns)
    {
        if (!col.Visible)
        {
            xs->push_back({-1, -1});
            continue;
        }
        int w = col.Fill ? (fillCount > 0 ? (std::max)(rest, ColumnPx(col, col.MinWidth)) / fillCount : 0) : ColumnPx(col, col.Width);
        xs->push_back({x, x + w});
        x += w;
    }
}

bool CGcList::ColumnRange(int id, int* left, int* right) const
{
    std::vector<std::pair<int, int>> xs;
    ComputeColumns(&xs);
    for (size_t i = 0; i < Columns.size(); i++)
        if (Columns[i].Id == id)
        {
            if (xs[i].first < 0)
                return false;
            *left = xs[i].first;
            *right = xs[i].second;
            return true;
        }
    return false;
}

int CGcList::HeaderDivider(int x) const
{
    std::vector<std::pair<int, int>> xs;
    ComputeColumns(&xs);
    int slop = Dip(3);
    for (size_t i = 0; i < Columns.size(); i++)
        if (xs[i].first >= 0 && !Columns[i].Fill && abs(x - xs[i].second) <= slop)
            return (int)i;
    return -1;
}

void CGcList::Paint(HDC dc, const RECT& clip)
{
    const CGcPalette& p = GcPal();
    const CGcFonts& f = GcFonts(Dpi());
    RECT c;
    GetClientRect(HWindow, &c);
    COLORREF bg = Background != nullptr ? *Background : p.BgContent;
    GcFill(dc, c, bg);
    int hh = HeaderHeight();
    if (hh > 0)
    {
        RECT hr = {0, 0, c.right, hh};
        GcFill(dc, hr, p.BgChrome);
        GcHLine(dc, 0, c.right, hh - 1, p.Line);
        std::vector<std::pair<int, int>> xs;
        ComputeColumns(&xs);
        for (size_t i = 0; i < Columns.size(); i++)
        {
            if (xs[i].first < 0)
                continue;
            RECT tr = {xs[i].first + Dip(6), 0, xs[i].second - Dip(4), hh - 1};
            GcText(dc, Columns[i].Title, tr, p.Text2, f.Normal, Columns[i].Align);
            if (xs[i].second < c.right - 1)
                GcVLine(dc, xs[i].second - 1, Dip(4), hh - Dip(4), p.Line);
        }
    }
    int count = Owner != nullptr ? Owner->ListCount(this) : 0;
    bool hasFocus = GetFocus() == HWindow;
    int rh = RowHeight();
    if (count == 0 && Owner != nullptr)
    {
        std::wstring e = Owner->ListEmptyText(this);
        if (!e.empty())
        {
            RECT er = {Dip(12), hh + Dip(12), c.right - Dip(12), c.bottom};
            GcText(dc, e, er, p.Text2, f.Normal, DT_LEFT | DT_TOP | DT_WORDBREAK);
        }
    }
    for (int row = Top; row < count; row++)
    {
        int y = hh + (row - Top) * rh;
        if (y >= c.bottom)
            break;
        RECT r = {0, y, c.right, y + rh};
        if (r.bottom < clip.top || r.top > clip.bottom)
            continue;
        CGcRowState st;
        st.Selected = Sel.count(row) != 0;
        st.Focused = row == Focus;
        st.HasFocus = hasFocus;
        st.Hot = row == Hot;
        if (!Owner->ListPaintsBackground(this))
        {
            if (st.Selected)
                GcFill(dc, r, hasFocus ? p.SelFocusBg : p.SelNoFocusBg);
            else if (st.Hot && !p.HC())
                GcFill(dc, r, p.Hover);
        }
        HRGN rgn = CreateRectRgn(0, 0, 0, 0);
        int hadClip = GetClipRgn(dc, rgn);
        IntersectClipRect(dc, r.left, r.top, r.right, r.bottom);
        Owner->ListPaintRow(this, dc, row, r, st);
        SelectClipRgn(dc, hadClip == 1 ? rgn : NULL);
        DeleteObject(rgn);
        if (st.Focused && hasFocus && (p.HC() || (Sel.size() > 1 || !st.Selected)))
        {
            RECT fr = r;
            InflateRect(&fr, -1, 0);
            DrawFocusRect(dc, &fr);
        }
    }
}

void CGcList::ClickRow(int row, bool ctrl, bool shift)
{
    if (row < 0)
        return;
    if (!MultiSelect || (!ctrl && !shift))
    {
        Sel.clear();
        if (Owner->ListSelectable(this, row))
            Sel.insert(row);
        Anchor = row;
    }
    else if (shift)
    {
        int a = Anchor >= 0 ? Anchor : row;
        if (!ctrl)
            Sel.clear();
        for (int i = (std::min)(a, row); i <= (std::max)(a, row); i++)
            if (Owner->ListSelectable(this, i))
                Sel.insert(i);
    }
    else
    {
        if (Sel.count(row))
            Sel.erase(row);
        else if (Owner->ListSelectable(this, row))
            Sel.insert(row);
        Anchor = row;
    }
    Focus = row;
    Invalidate();
    Owner->ListSelChanged(this);
}

void CGcList::MoveFocus(int row, bool shift, bool ctrl)
{
    int count = Owner->ListCount(this);
    if (count == 0)
        return;
    if (row < 0)
        row = 0;
    if (row >= count)
        row = count - 1;
    if (ctrl && !shift)
    {
        Focus = row;
        EnsureVisible(row);
        Invalidate();
        return;
    }
    if (shift && MultiSelect)
    {
        int a = Anchor >= 0 ? Anchor : (Focus >= 0 ? Focus : row);
        Sel.clear();
        for (int i = (std::min)(a, row); i <= (std::max)(a, row); i++)
            if (Owner->ListSelectable(this, i))
                Sel.insert(i);
        Anchor = a;
    }
    else
    {
        Sel.clear();
        if (Owner->ListSelectable(this, row))
            Sel.insert(row);
        Anchor = row;
    }
    Focus = row;
    EnsureVisible(row);
    Invalidate();
    Owner->ListSelChanged(this);
}

LRESULT CGcList::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);
        RECT c;
        GetClientRect(HWindow, &c);
        {
            CGcBuffer buf(HWindow, dc, c);
            Paint(buf.DC(), ps.rcPaint);
        }
        EndPaint(HWindow, &ps);
        return 0;
    }
    case WM_SIZE:
        UpdateScroll();
        Invalidate();
        break;
    case WM_VSCROLL:
    {
        SCROLLINFO si = {sizeof(si)};
        si.fMask = SIF_ALL;
        GetScrollInfo(HWindow, SB_VERT, &si);
        int top = Top;
        switch (LOWORD(wParam))
        {
        case SB_LINEUP:
            top--;
            break;
        case SB_LINEDOWN:
            top++;
            break;
        case SB_PAGEUP:
            top -= VisibleRows();
            break;
        case SB_PAGEDOWN:
            top += VisibleRows();
            break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION:
            top = si.nTrackPos;
            break;
        case SB_TOP:
            top = 0;
            break;
        case SB_BOTTOM:
            top = si.nMax;
            break;
        }
        ScrollTo(top);
        return 0;
    }
    case WM_MOUSEWHEEL:
    {
        int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        UINT lines = 3;
        SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
        if (lines == WHEEL_PAGESCROLL)
            lines = (UINT)VisibleRows();
        // review round 4 (E-F7): a touchpad's small steps add up (each alone scrolled nothing)
        if ((WheelRest > 0 && delta < 0) || (WheelRest < 0 && delta > 0))
            WheelRest = 0;
        int acc = WheelRest + delta * (int)lines;
        WheelRest = acc % WHEEL_DELTA;
        ScrollTo(Top - acc / WHEEL_DELTA);
        return 0;
    }
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
        Invalidate();
        if (Owner != nullptr)
            Owner->ListFocusChanged(this, msg == WM_SETFOCUS);
        break;
    case WM_GETDLGCODE:
        return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_MOUSEMOVE:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (DragColumn >= 0)
        {
            int w = DragStartW + MulDiv(pt.x - DragStartX, 960, (std::max)(1, ColumnPx(Columns[DragColumn], 960)));
            if (w < Columns[DragColumn].MinWidth)
                w = Columns[DragColumn].MinWidth;
            Columns[DragColumn].Width = w;
            Invalidate();
            return 0;
        }
        if (!Tracking)
        {
            GcTrackLeave(HWindow);
            Tracking = true;
        }
        int row = RowAt(pt.y);
        if (row != Hot)
        {
            InvalidateRow(Hot);
            Hot = row;
            InvalidateRow(Hot);
        }
        if (Tip != NULL && row != TipRow)
        {
            TipRow = row;
            std::wstring t = row >= 0 ? Owner->ListTooltip(this, row, pt) : std::wstring();
            if (t != TipText)
            {
                TipText = t;
                RECT c;
                GetClientRect(HWindow, &c);
                GcSetTooltip(Tip, HWindow, c, t);
            }
        }
        break;
    }
    case WM_MOUSELEAVE:
        Tracking = false;
        InvalidateRow(Hot);
        Hot = -1;
        break;
    case WM_SETCURSOR:
    {
        POINT pt;
        GetCursorPos(&pt);
        ScreenToClient(HWindow, &pt);
        if (pt.y < HeaderHeight() && HeaderDivider(pt.x) >= 0)
        {
            SetCursor(LoadCursor(NULL, IDC_SIZEWE));
            return TRUE;
        }
        break;
    }
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    case WM_RBUTTONDOWN:
    {
        SetFocus(HWindow);
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (pt.y < HeaderHeight())
        {
            if (msg == WM_LBUTTONDOWN)
            {
                int d = HeaderDivider(pt.x);
                if (d >= 0)
                {
                    DragColumn = d;
                    DragStartX = pt.x;
                    DragStartW = Columns[d].Width;
                    SetCapture(HWindow);
                }
            }
            else if (msg == WM_RBUTTONDOWN)
            {
                POINT s = pt;
                ClientToScreen(HWindow, &s);
                Owner->ListContext(this, -2, s); // -2 = the header
            }
            return 0;
        }
        int row = RowAt(pt.y);
        if (Owner->ListClick(this, row, pt, msg == WM_LBUTTONDBLCLK))
            return 0;
        if (msg == WM_RBUTTONDOWN)
        {
            if (row >= 0 && !IsSelected(row))
                ClickRow(row, false, false);
            return 0;
        }
        if (row < 0)
            return 0;
        if (msg == WM_LBUTTONDBLCLK)
        {
            Owner->ListActivate(this, row);
            return 0;
        }
        ClickRow(row, (GetKeyState(VK_CONTROL) & 0x8000) != 0, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
        return 0;
    }
    case WM_LBUTTONUP:
        if (DragColumn >= 0)
        {
            DragColumn = -1;
            ReleaseCapture();
            Owner->ListColumnsChanged(this);
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (DragColumn >= 0)
        {
            DragColumn = -1;
            Owner->ListColumnsChanged(this);
        }
        break;
    case WM_RBUTTONUP:
    case WM_CONTEXTMENU:
    {
        POINT s;
        int row = Focus;
        if (msg == WM_RBUTTONUP)
        {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            if (pt.y < HeaderHeight())
                return 0;
            row = RowAt(pt.y);
            s = pt;
            ClientToScreen(HWindow, &s);
        }
        else
        {
            if (GET_X_LPARAM(lParam) != -1 || GET_Y_LPARAM(lParam) != -1)
            {
                if (msg == WM_CONTEXTMENU)
                    return 0; // the WM_RBUTTONUP above handled the mouse
            }
            RECT r = RowRect(row >= 0 ? row : Top);
            s.x = r.left + Dip(20);
            s.y = r.bottom;
            ClientToScreen(HWindow, &s);
        }
        Owner->ListContext(this, row, s);
        return 0;
    }
    case WM_KEYDOWN:
    {
        bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (Owner->ListKey(this, (UINT)wParam))
            return 0;
        int count = Owner->ListCount(this);
        switch (wParam)
        {
        case VK_UP:
            MoveFocus(Focus - 1, shift, ctrl);
            return 0;
        case VK_DOWN:
            MoveFocus(Focus < 0 ? 0 : Focus + 1, shift, ctrl);
            return 0;
        case VK_PRIOR:
            MoveFocus(Focus - (std::max)(1, VisibleRows() - 1), shift, ctrl);
            return 0;
        case VK_NEXT:
            MoveFocus(Focus + (std::max)(1, VisibleRows() - 1), shift, ctrl);
            return 0;
        case VK_HOME:
            MoveFocus(0, shift, ctrl);
            return 0;
        case VK_END:
            MoveFocus(count - 1, shift, ctrl);
            return 0;
        case VK_SPACE:
            if (ctrl && Focus >= 0)
                ClickRow(Focus, true, false);
            return 0;
        case 'A':
            if (ctrl)
            {
                SelectAll();
                return 0;
            }
            break;
        case VK_RETURN:
            if (Focus >= 0)
                Owner->ListActivate(this, Focus);
            return 0;
        case VK_F10:
            if (shift)
            {
                SendMessageW(HWindow, WM_CONTEXTMENU, (WPARAM)HWindow, MAKELPARAM(-1, -1));
                return 0;
            }
            break;
        case VK_APPS:
            SendMessageW(HWindow, WM_CONTEXTMENU, (WPARAM)HWindow, MAKELPARAM(-1, -1));
            return 0;
        }
        break;
    }
    case WM_DPICHANGED_AFTERPARENT:
        UpdateScroll();
        Invalidate();
        break;
    }
    return CGcWnd::WndProc(msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// CGcBand

HWND CGcBand::Create(HWND parent, int id)
{
    HWND h = CGcWnd::Create(GC_WIDGET_CLASS, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, parent, id);
    Tip = GcCreateTooltip(h);
    return h;
}

void CGcBand::SetItems(const std::vector<CGcBandItem>& items)
{
    Items = items;
    HotItem = PressItem = -1;
    Relayout();
}

CGcBandItem* CGcBand::Find(int id)
{
    for (CGcBandItem& i : Items)
        if (i.Id == id)
            return &i;
    return nullptr;
}

void CGcBand::SetText(int id, const std::wstring& t)
{
    CGcBandItem* i = Find(id);
    if (i != nullptr && i->Text != t)
    {
        i->Text = t;
        Relayout();
    }
}

void CGcBand::SetEnabled(int id, bool e)
{
    CGcBandItem* i = Find(id);
    if (i != nullptr && i->Enabled != e)
    {
        i->Enabled = e;
        Invalidate();
    }
}

void CGcBand::SetChecked(int id, bool c)
{
    CGcBandItem* i = Find(id);
    if (i != nullptr && i->Checked != c)
    {
        i->Checked = c;
        Invalidate();
    }
}

RECT CGcBand::ItemRect(int id)
{
    CGcBandItem* i = Find(id);
    RECT r = {0, 0, 0, 0};
    return i != nullptr ? i->Rect : r;
}

int CGcBand::IdealHeight() const
{
    return RowDip(28);
}

void CGcBand::Relayout(int width, int height)
{
    if (HWindow == NULL)
        return;
    RECT c;
    GetClientRect(HWindow, &c);
    if (width >= 0 && height >= 0)
        c = {0, 0, width, height};
    HDC dc = GetDC(HWindow);
    const CGcFonts& f = GcFonts(Dpi());
    int pad = Dip(PadDip);
    int gap = Dip(6);
    int h = c.bottom;
    int btnH = (std::min)(h - Dip(6), RowDip(22));
    std::vector<int> widths(Items.size());
    size_t spacer = Items.size();
    for (size_t k = 0; k < Items.size(); k++)
    {
        CGcBandItem& it = Items[k];
        HFONT font = it.Bold ? f.Bold : f.Normal;
        int w = it.Text.empty() ? 0 : GcTextWidth(dc, it.Text, font);
        switch (it.Kind)
        {
        case gbiButton:
            w += (it.IconId != 0 ? Dip(16) + (it.Text.empty() ? 0 : Dip(4)) : 0) + Dip(16);
            break;
        case gbiToggle:
            w += Dip(13) + Dip(6) + Dip(4);
            break;
        case gbiDropdown:
            w += Dip(8) + Dip(10) + Dip(8) + (it.IconId != 0 ? Dip(20) : 0);
            break;
        case gbiIcon:
            w = Dip(16);
            break;
        case gbiSpacer:
            w = 0;
            spacer = k;
            break;
        case gbiSeparator:
            w = Dip(1);
            break;
        case gbiBar:
            w = 0; // MinWidthDip
            break;
        case gbiLabel:
        case gbiCounter:
        case gbiLink:
            w += it.IconId != 0 ? Dip(20) : 0;
            break;
        }
        w = (std::max)(w, TextDip(it.MinWidthDip));
        widths[k] = w;
    }
    ReleaseDC(HWindow, dc);
    // left part
    int x = pad;
    for (size_t k = 0; k < Items.size() && k < spacer; k++)
    {
        int ih = Items[k].Kind == gbiButton || Items[k].Kind == gbiDropdown ? btnH : h;
        Items[k].Rect = {x, (h - ih) / 2, x + widths[k], (h - ih) / 2 + ih};
        x += widths[k] + gap;
    }
    // right part (from the right edge)
    int rx = c.right - pad;
    bool full = false;
    for (size_t k = Items.size(); k-- > spacer + 1 && spacer < Items.size();)
    {
        int ih = Items[k].Kind == gbiButton || Items[k].Kind == gbiDropdown ? btnH : h;
        int left = rx - widths[k];
        // no room: hidden (the band never overlaps items), and every item left of it too - the
        // items drop in one order at every width (a narrower one further left never comes back)
        if (full || left < x)
        {
            full = true;
            Items[k].Rect = {0, 0, 0, 0};
            continue;
        }
        Items[k].Rect = {left, (h - ih) / 2, rx, (h - ih) / 2 + ih};
        rx = left - gap;
    }
    // a left label that runs into the right part is ellipsized
    for (size_t k = 0; k < Items.size() && k < spacer; k++)
        if (Items[k].Rect.right > rx + gap && (Items[k].Kind == gbiLabel || Items[k].Kind == gbiCounter))
            Items[k].Rect.right = (std::max)((int)Items[k].Rect.left, rx);
    if (Tip != NULL)
        for (size_t k = 0; k < Items.size(); k++)
            GcSetTooltip(Tip, HWindow, Items[k].Rect, Items[k].Tooltip, k + 1);
    Invalidate();
}

int CGcBand::ItemAt(POINT p) const
{
    for (size_t k = 0; k < Items.size(); k++)
    {
        const CGcBandItem& it = Items[k];
        if (it.Kind == gbiLabel || it.Kind == gbiSpacer || it.Kind == gbiCounter || it.Kind == gbiSeparator || it.Kind == gbiIcon ||
            it.Kind == gbiBar)
            continue;
        if (PtInRect(&it.Rect, p))
            return (int)k;
    }
    return -1;
}

void CGcBand::Paint(HDC dc)
{
    const CGcPalette& p = GcPal();
    const CGcFonts& f = GcFonts(Dpi());
    RECT c;
    GetClientRect(HWindow, &c);
    COLORREF bg = Bg != CLR_INVALID ? Bg : p.BgChrome;
    COLORREF fg = Fg != CLR_INVALID ? Fg : p.Text;
    GcFill(dc, c, bg);
    if (TopLine)
        GcHLine(dc, 0, c.right, 0, p.Line);
    if (BottomLine)
        GcHLine(dc, 0, c.right, c.bottom - 1, p.Line);
    for (int x : Ticks)
    {
        RECT t = {x, c.bottom - GcDip(6, Dpi()), x + 1, c.bottom};
        if (x >= 0 && x < c.right)
            GcFill(dc, t, p.Text2);
    }
    for (size_t k = 0; k < Items.size(); k++)
    {
        const CGcBandItem& it = Items[k];
        RECT r = it.Rect;
        if (r.right <= r.left)
            continue;
        HFONT font = it.Bold ? f.Bold : f.Normal;
        COLORREF tc = it.Color != CLR_INVALID ? it.Color : fg;
        if (!it.Enabled)
            tc = p.TbDisabledText;
        bool hot = (int)k == HotItem && it.Enabled;
        bool pressed = (int)k == PressItem && hot;
        switch (it.Kind)
        {
        case gbiLabel:
        case gbiCounter:
        {
            RECT tr = r;
            if (it.Kind == gbiLabel && it.Text.empty() && it.IconId == 0 && it.MinWidthDip > 0)
            {
                // the frame of an edit placed over this item (filter / jump fields)
                int h = RowDip(26);
                RECT box = {r.left, (r.top + r.bottom - h) / 2, r.right, (r.top + r.bottom - h) / 2 + h};
                GcRoundRect(dc, box, Dip(4), p.BgInput, p.Line, true);
                break;
            }
            if (it.IconId != 0)
            {
                GcDrawIcon(dc, it.IconId, r.left, (r.top + r.bottom - Dip(16)) / 2, Dip(16), !it.Enabled);
                tr.left += Dip(20);
            }
            GcText(dc, it.Text, tr, it.Kind == gbiCounter && it.Color == CLR_INVALID ? p.Text2 : tc, font);
            break;
        }
        case gbiIcon:
            if (it.Color != CLR_INVALID && it.Enabled) // a banner's icon in the banner's colour (V2-12)
                GcDrawIconTinted(dc, it.IconId, r.left, (r.top + r.bottom - Dip(16)) / 2, Dip(16), it.Color);
            else
                GcDrawIcon(dc, it.IconId, r.left, (r.top + r.bottom - Dip(16)) / 2, Dip(16), !it.Enabled);
            break;
        case gbiSeparator:
            GcVLine(dc, r.left, r.top + Dip(6), r.bottom - Dip(6), p.Line);
            break;
        case gbiBar:
        {
            // a 4 DIP track; the done part, or a moving part while Git gives no numbers (451)
            int th = Dip(4);
            RECT tr = {r.left, (r.top + r.bottom - th) / 2, r.right, (r.top + r.bottom - th) / 2 + th};
            COLORREF track = p.HC() ? p.Text2 : p.Line;
            COLORREF fill = p.HC() ? p.SelFocusBg : p.Accent;
            GcRoundRect(dc, tr, Dip(2), track, track, false);
            int w = tr.right - tr.left;
            if (it.Percent >= 0)
            {
                RECT fr = tr;
                fr.right = tr.left + MulDiv(w, (std::min)(it.Percent, 100), 100);
                if (fr.right > fr.left)
                    GcRoundRect(dc, fr, Dip(2), fill, fill, false);
            }
            else
            {
                int seg = w / 3;
                int pos = (int)((GetTickCount64() / 12) % (unsigned long long)(w + seg)) - seg;
                RECT fr = {tr.left + (std::max)(0, pos), tr.top, tr.left + (std::min)(w, pos + seg), tr.bottom};
                if (fr.right > fr.left)
                    GcRoundRect(dc, fr, Dip(2), fill, fill, false);
            }
            break;
        }
        case gbiButton:
        case gbiDropdown:
        {
            if (it.Primary && it.Enabled && !p.HC())
            {
                GcRoundRect(dc, r, Dip(3), pressed ? p.Chips[gchHead].Border : p.SelFocusBg, p.SelFocusBg, false);
                tc = p.SelFocusFg;
            }
            else if (pressed || hot || (it.Kind == gbiDropdown && it.Checked))
                GcRoundRect(dc, r, Dip(3), pressed ? p.TbPressed : p.TbHot, p.Line, p.HC());
            else
                GcRoundRect(dc, r, Dip(3), bg, p.Line, true);
            RECT tr = r;
            tr.left += Dip(8);
            if (it.IconId != 0)
            {
                GcDrawIcon(dc, it.IconId, tr.left, (r.top + r.bottom - Dip(16)) / 2, Dip(16), !it.Enabled);
                tr.left += Dip(16) + (it.Text.empty() ? 0 : Dip(4));
            }
            if (it.Kind == gbiDropdown)
            {
                tr.right -= Dip(18);
                // the chevron
                int cx = r.right - Dip(12), cy = (r.top + r.bottom) / 2;
                for (int i = 0; i < Dip(4); i++)
                    GcHLine(dc, cx - Dip(4) + i, cx + Dip(4) - i + 1, cy - Dip(2) + i, tc);
            }
            GcText(dc, it.Text, tr, tc, font, it.Kind == gbiDropdown ? DT_LEFT : DT_LEFT);
            break;
        }
        case gbiLink:
        {
            RECT tr = r;
            if (it.IconId != 0)
            {
                GcDrawIcon(dc, it.IconId, r.left, (r.top + r.bottom - Dip(16)) / 2, Dip(16), !it.Enabled);
                tr.left += Dip(20);
            }
            COLORREF lc = it.Enabled ? p.Link : p.TbDisabledText;
            GcText(dc, it.Text, tr, lc, font);
            if (hot)
                GcHLine(dc, tr.left, tr.left + GcTextWidth(dc, it.Text, font), (r.top + r.bottom) / 2 + f.NormalH / 2, lc);
            break;
        }
        case gbiToggle:
        {
            int box = Dip(13);
            RECT br = {r.left, (r.top + r.bottom - box) / 2, r.left + box, (r.top + r.bottom - box) / 2 + box};
            if (p.Dark())
            {
                // feature 512 (F-05): the program's checkbox in Dark - the radio family of the palette:
                // inside COLOR_WINDOW (disabled COLOR_BTNFACE), a 1-px square border COLOR_GRAYTEXT, the
                // mark COLOR_BTNTEXT (disabled COLOR_GRAYTEXT); no hot look. High Contrast and the
                // light theme keep the look below.
                FillRect(dc, &br, SalamanderGeneral->GetThemeSysColorBrush(it.Enabled ? COLOR_WINDOW : COLOR_BTNFACE));
                FrameRect(dc, &br, SalamanderGeneral->GetThemeSysColorBrush(COLOR_GRAYTEXT));
                if (it.Checked)
                {
                    HPEN pen = CreatePen(PS_SOLID, (std::max)(1, Dip(2)),
                                         SalamanderGeneral->GetThemeSysColor(it.Enabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
                    HPEN old = (HPEN)SelectObject(dc, pen);
                    MoveToEx(dc, br.left + box * 3 / 13, br.top + box * 7 / 13, NULL);
                    LineTo(dc, br.left + box * 5 / 13, br.top + box * 9 / 13);
                    LineTo(dc, br.left + box * 10 / 13, br.top + box * 4 / 13);
                    SelectObject(dc, old);
                    DeleteObject(pen);
                }
            }
            else if (it.Checked)
            {
                GcRoundRect(dc, br, Dip(2), p.HC() ? p.Text : p.SelFocusBg, p.SelFocusBg, false);
                // the check mark
                HPEN pen = CreatePen(PS_SOLID, (std::max)(1, Dip(2) - 1), p.HC() ? p.BgContent : RGB(255, 255, 255));
                HPEN old = (HPEN)SelectObject(dc, pen);
                MoveToEx(dc, br.left + box * 3 / 13, br.top + box * 7 / 13, NULL);
                LineTo(dc, br.left + box * 5 / 13, br.top + box * 9 / 13);
                LineTo(dc, br.left + box * 10 / 13, br.top + box * 4 / 13);
                SelectObject(dc, old);
                DeleteObject(pen);
            }
            else
                GcRoundRect(dc, br, Dip(2), hot ? p.TbHot : p.BgInput, it.Enabled ? p.Text2 : p.TbDisabledText, true);
            RECT tr = r;
            tr.left += box + Dip(6);
            GcText(dc, it.Text, tr, tc, font);
            break;
        }
        case gbiSpacer:
            break;
        }
    }
}

LRESULT CGcBand::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);
        RECT c;
        GetClientRect(HWindow, &c);
        {
            CGcBuffer buf(HWindow, dc, c);
            Paint(buf.DC());
        }
        EndPaint(HWindow, &ps);
        return 0;
    }
    case WM_SIZE:
        Relayout();
        break;
    case WM_DPICHANGED_AFTERPARENT:
        Relayout();
        break;
    case WM_MOUSEMOVE:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (!Tracking)
        {
            GcTrackLeave(HWindow);
            Tracking = true;
        }
        int i = ItemAt(pt);
        if (i != HotItem)
        {
            HotItem = i;
            Invalidate();
        }
        break;
    }
    case WM_MOUSELEAVE:
        Tracking = false;
        HotItem = -1;
        Invalidate();
        break;
    case WM_SETCURSOR:
        if (HotItem >= 0 && Items[HotItem].Kind == gbiLink && Items[HotItem].Enabled)
        {
            SetCursor(LoadCursor(NULL, IDC_HAND));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int i = ItemAt(pt);
        if (i >= 0 && Items[i].Enabled)
        {
            PressItem = i;
            SetCapture(HWindow);
            Invalidate();
        }
        return 0;
    }
    case WM_LBUTTONUP:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int i = ItemAt(pt);
        int pressed = PressItem;
        PressItem = -1;
        if (GetCapture() == HWindow)
            ReleaseCapture();
        Invalidate();
        if (i >= 0 && i == pressed && Items[i].Enabled)
        {
            if (Items[i].Kind == gbiToggle)
                Items[i].Checked = !Items[i].Checked;
            HWND target = CommandTarget != NULL ? CommandTarget : GetParent(HWindow);
            PostMessageW(target, WM_COMMAND, MAKEWPARAM(Items[i].Id, 0), (LPARAM)HWindow);
        }
        return 0;
    }
    }
    return CGcWnd::WndProc(msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// CGcToolbar

HWND CGcToolbar::Create(HWND parent, int id)
{
    HWND h = CGcWnd::Create(GC_WIDGET_CLASS, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, parent, id);
    Tip = GcCreateTooltip(h);
    return h;
}

CGcToolButton* CGcToolbar::Find(int id)
{
    for (CGcToolButton& b : Buttons)
        if (b.Id == id)
            return &b;
    return nullptr;
}

std::vector<int> CGcToolbar::FoldedIds() const
{
    std::vector<int> v;
    for (const CGcToolButton& b : Buttons)
        if (b.Folded && !b.Hidden)
            v.push_back(b.Id);
    return v;
}

void CGcToolbar::Relayout()
{
    if (HWindow == NULL)
        return;
    RECT c;
    GetClientRect(HWindow, &c);
    HDC dc = GetDC(HWindow);
    const CGcFonts& f = GcFonts(Dpi());
    int sep = Dip(9);
    int pad = Dip(6);
    auto widthOf = [&](const CGcToolButton& b)
    {
        if (!Labels)
            return Dip(36);
        int w = GcTextWidth(dc, b.Label, f.Normal) + Dip(16);
        return (std::max)(w, Dip(56));
    };
    // the right group from the right edge; when the left group does not fit, the right group folds
    int total = pad;
    for (const CGcToolButton& b : Buttons)
        if (!b.Hidden)
            total += widthOf(b) + (b.GroupStart ? sep : 0);
    total += pad;
    Overflow = total > c.right || FoldRight; // below 920 DIP the right group folds (contract delta 3)
    int moreW = Overflow ? (Labels ? Dip(48) : Dip(30)) : 0;
    int x = pad;
    int limit = c.right - pad - moreW;
    // left group
    for (CGcToolButton& b : Buttons)
    {
        b.Folded = false;
        if (b.Hidden || b.RightGroup)
            continue;
        if (b.GroupStart && x > pad)
            x += sep;
        int w = widthOf(b);
        if (x + w > limit)
        {
            b.Folded = true;
            b.Rect = {0, 0, 0, 0};
            continue;
        }
        b.Rect = {x, Dip(2), x + w, c.bottom - Dip(2)};
        x += w;
    }
    // right group
    int rx = limit;
    for (size_t k = Buttons.size(); k-- > 0;)
    {
        CGcToolButton& b = Buttons[k];
        if (b.Hidden || !b.RightGroup)
            continue;
        int w = widthOf(b);
        if (Overflow || rx - w < x + sep)
        {
            b.Folded = true;
            b.Rect = {0, 0, 0, 0};
            continue;
        }
        b.Rect = {rx - w, Dip(2), rx, c.bottom - Dip(2)};
        rx -= w;
    }
    MoreRect = Overflow ? RECT{c.right - pad - moreW, Dip(2), c.right - pad, c.bottom - Dip(2)} : RECT{0, 0, 0, 0};
    ReleaseDC(HWindow, dc);
    if (Tip != NULL)
    {
        for (size_t k = 0; k < Buttons.size(); k++)
            GcSetTooltip(Tip, HWindow, Buttons[k].Rect, Buttons[k].Folded ? std::wstring() : Buttons[k].Tip, k + 1);
        GcSetTooltip(Tip, HWindow, MoreRect, Overflow ? GcStr(IDS_TB_MORE) : std::wstring(), 1000);
    }
    Invalidate();
}

int CGcToolbar::HitTest(POINT p) const
{
    if (Overflow && PtInRect(&MoreRect, p))
        return -2;
    for (size_t k = 0; k < Buttons.size(); k++)
        if (!Buttons[k].Hidden && !Buttons[k].Folded && PtInRect(&Buttons[k].Rect, p))
            return (int)k;
    return -1;
}

void CGcToolbar::Paint(HDC dc)
{
    const CGcPalette& p = GcPal();
    const CGcFonts& f = GcFonts(Dpi());
    RECT c;
    GetClientRect(HWindow, &c);
    GcFill(dc, c, p.BgChrome);
    GcHLine(dc, 0, c.right, c.bottom - 1, p.Line);
    int icon = Labels ? Dip(24) : Dip(20);
    int prevRight = -1;
    for (size_t k = 0; k < Buttons.size(); k++)
    {
        const CGcToolButton& b = Buttons[k];
        if (b.Hidden || b.Folded)
            continue;
        RECT r = b.Rect;
        if (b.GroupStart && prevRight >= 0 && !b.RightGroup)
            GcVLine(dc, (prevRight + r.left) / 2, Dip(10), c.bottom - Dip(10), p.Line);
        prevRight = r.right;
        bool hot = (int)k == Hot && b.Enabled;
        bool pressed = (int)k == Press && hot;
        if (hot || pressed)
            GcRoundRect(dc, r, Dip(4), pressed ? p.TbPressed : p.TbHot, p.Line, p.HC());
        int ix = (r.left + r.right - icon) / 2;
        int iy = Labels ? r.top + Dip(5) : (r.top + r.bottom - icon) / 2;
        GcDrawIcon(dc, b.IconId, ix, iy, icon, !b.Enabled);
        if (Labels)
        {
            RECT tr = {r.left + Dip(2), iy + icon + Dip(2), r.right - Dip(2), r.bottom - Dip(2)};
            GcText(dc, b.Label, tr, b.Enabled ? p.Text : p.TbDisabledText, f.Normal, DT_CENTER);
        }
        if (b.Badge > 0)
        {
            std::wstring t = b.Badge > 99 ? L"99+" : std::to_wstring(b.Badge);
            // a count of changes: an accent-filled pill with white digits (Rec5); ahead / behind keep theirs
            const CGcChipColors& cc = b.BadgeKind == 2 ? p.Behind : b.BadgeKind == 1 ? p.Ahead
                                                                                     : p.Chips[gchHead];
            // feature 570: over an icon without a label the count keeps its size - a larger one would cover the next icon
            int bh = Labels ? RowDip(15) : Dip(15);
            HFONT bf = Labels ? f.Small : GcFonts(Dpi(), SAL_UI_POINTS_NORMAL).Small;
            int bw = (std::max)(bh, GcTextWidth(dc, t, bf) + Dip(8));
            RECT br = {ix + icon - Dip(6), iy - Dip(3), ix + icon - Dip(6) + bw, iy - Dip(3) + bh};
            GcRoundRect(dc, br, bh / 2, cc.Fill, p.BgChrome, true);
            GcText(dc, t, br, cc.Text, bf, DT_CENTER);
        }
    }
    if (Overflow)
    {
        bool hot = Hot == -2;
        if (hot)
            GcRoundRect(dc, MoreRect, Dip(4), Press == -2 ? p.TbPressed : p.TbHot, p.Line, p.HC());
        int ix = (MoreRect.left + MoreRect.right - icon) / 2;
        int iy = Labels ? MoreRect.top + Dip(5) : (MoreRect.top + MoreRect.bottom - icon) / 2;
        GcDrawIcon(dc, IDR_GCI_TMORE, ix, iy, icon);
        if (Labels)
        {
            RECT tr = {MoreRect.left, iy + icon + Dip(2), MoreRect.right, MoreRect.bottom - Dip(2)};
            GcText(dc, GcStr(IDS_TB_MORE), tr, p.Text, f.Normal, DT_CENTER);
        }
    }
}

LRESULT CGcToolbar::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);
        RECT c;
        GetClientRect(HWindow, &c);
        {
            CGcBuffer buf(HWindow, dc, c);
            Paint(buf.DC());
        }
        EndPaint(HWindow, &ps);
        return 0;
    }
    case WM_SIZE:
    case WM_DPICHANGED_AFTERPARENT:
        Relayout();
        break;
    case WM_MOUSEMOVE:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (!Tracking)
        {
            GcTrackLeave(HWindow);
            Tracking = true;
        }
        int h = HitTest(pt);
        if (h != Hot)
        {
            Hot = h;
            Invalidate();
        }
        break;
    }
    case WM_MOUSELEAVE:
        Tracking = false;
        Hot = -1;
        Invalidate();
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int h = HitTest(pt);
        if (h == -2 || (h >= 0 && Buttons[h].Enabled))
        {
            Press = h;
            SetCapture(HWindow);
            Invalidate();
        }
        return 0;
    }
    case WM_LBUTTONUP:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        int h = HitTest(pt);
        int pressed = Press;
        Press = -1;
        if (GetCapture() == HWindow)
            ReleaseCapture();
        Invalidate();
        if (h == pressed && h == -2)
            PostMessageW(GetParent(HWindow), WM_COMMAND, MAKEWPARAM(MoreId, 0), (LPARAM)HWindow);
        else if (h == pressed && h >= 0 && Buttons[h].Enabled)
            PostMessageW(GetParent(HWindow), WM_COMMAND, MAKEWPARAM(Buttons[h].Id, 0), (LPARAM)HWindow);
        return 0;
    }
    case WM_RBUTTONUP:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ClientToScreen(HWindow, &pt);
        SendMessageW(GetParent(HWindow), WM_CONTEXTMENU, (WPARAM)HWindow, MAKELPARAM(pt.x, pt.y));
        return 0;
    }
    }
    return CGcWnd::WndProc(msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// CGcTabs

HWND CGcTabs::Create(HWND parent, int id)
{
    HWND h = CGcWnd::Create(GC_WIDGET_CLASS, WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, parent, id);
    Tip = GcCreateTooltip(h);
    return h;
}

int CGcTabs::RepoItems() const
{
    int n = (int)Tabs.size();
    return n > 0 && Tabs[n - 1].Page ? n - 1 : n;
}

// 463: the panel tab strip's values (src/tabwnd.cpp: TABSTRIP_ANIM_MS, the 16 ms timer)
#define GC_TAB_GLIDE_MS 150
#define GC_TABS_TIMER 463

// 463: Windows "Animation effects" (the panel strip's AnimationsOn); the Debug build's probe seam
// TC463_GIT_NOANIM forces "off" (specs/463-git-tab-drag-live/probe) - the probe never changes the
// user's setting
static bool GcTabAnimationsOn()
{
#ifdef _DEBUG
    if (GetEnvironmentVariableW(L"TC463_GIT_NOANIM", NULL, 0) != 0)
        return false;
#endif
    BOOL on = TRUE;
    if (!SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0))
        on = TRUE;
    return on != FALSE;
}

// 503: the same setting for the veil's fade (gcveil.h)
bool GcAnimationsOn()
{
    return GcTabAnimationsOn();
}

int CGcTabs::GlideOf(int id) const
{
    for (const CGlide& g : Glides)
        if (g.Id == id)
            return g.Cur;
    return 0;
}

RECT CGcTabs::DrawnRect(int i) const
{
    RECT r = Tabs[i].Rect;
    int dx = (DragOn && i == DragFrom) ? DragLeft - r.left : GlideOf(Tabs[i].Id);
    OffsetRect(&r, dx, 0);
    return r;
}

void CGcTabs::StopGlides()
{
    Glides.clear();
    GlideArmed = false;
    if (TimerOn && !DragOn)
    {
        if (HWindow != NULL)
            KillTimer(HWindow, GC_TABS_TIMER);
        TimerOn = false;
    }
}

bool CGcTabs::StepGlides()
{
    bool changed = false;
    DWORD now = GetTickCount();
    for (size_t k = 0; k < Glides.size();)
    {
        CGlide& g = Glides[k];
        int cur = SalGitGlideOffset(g.From, (int)(now - g.Start), GC_TAB_GLIDE_MS);
        if (cur != g.Cur)
            changed = true;
        g.Cur = cur;
        if (cur == 0)
            Glides.erase(Glides.begin() + k);
        else
            k++;
    }
    return changed;
}

void CGcTabs::EnsureTimer()
{
    if (!TimerOn && HWindow != NULL)
        TimerOn = SetTimer(HWindow, GC_TABS_TIMER, 16, NULL) != 0;
}

void CGcTabs::Relayout()
{
    if (HWindow == NULL)
        return;
    int n = (int)Tabs.size();
    // 463: the same items as the last layout (by id)? Glides follow an item only among the same items
    std::vector<int> idsNow, idsWas;
    for (const CGcTabItem& t : Tabs)
        idsNow.push_back(t.Id);
    for (const auto& p : Placed)
        idsWas.push_back(p.first);
    std::sort(idsNow.begin(), idsNow.end());
    std::sort(idsWas.begin(), idsWas.end());
    bool sameItems = idsNow == idsWas;
    // 462: the items changed under a press or a drag (a tab restored, closed, replaced): the drag
    // ends without a move - its slot was computed for other items (463: and nothing glides)
    if ((Pressed || DragOn) && (!sameItems || n != DragCount || PressItem < 0 || PressItem >= n || Tabs[PressItem].Page ||
                                Tabs[PressItem].Title != DragTitle || Tabs[PressItem].Id != DragId))
    {
        bool tips = DragOn;
        Pressed = DragOn = false;
        SwallowUp = true; // (the button is still down: its release over the strip is not a click - review 462 #2)
        if (GetCapture() == HWindow)
            ReleaseCapture();
        StopGlides();
        if (tips && Tip != NULL)
            SendMessageW(Tip, TTM_ACTIVATE, TRUE, 0);
    }
    // 463: where every item is drawn before this layout - the glides start from there (only while a
    // drag or a glide is on, or a drop / cancel armed it; any other layout places the items at once)
    bool flip = sameItems && (DragOn || GlideArmed || !Glides.empty()) && GcTabAnimationsOn();
    std::vector<std::pair<int, int>> was; // (Id, drawn left)
    if (flip)
        for (const auto& p : Placed)
            was.push_back({p.first, ((DragOn || GlideArmed) && p.first == DragId) ? DragLeft : p.second + GlideOf(p.first)});
    else
        StopGlides();
    bool armed = flip && GlideArmed; // (a drop / cancel: the dragged item glides from its drawn left even to its own place)
    GlideArmed = false;
    RECT c;
    GetClientRect(HWindow, &c);
    HDC dc = GetDC(HWindow);
    const CGcFonts& f = GcFonts(Dpi());
    int x = 0;
    int plusW = Dip(30);
    int avail = c.right - plusW;
    int maxW = TextDip(240), minW = TextDip(90);
    int each = n > 0 ? (std::min)(maxW, (std::max)(minW, avail / n)) : maxW;
    // the order shown: the items' order, the dragged tab at its landing slot (462)
    std::vector<int> order;
    for (int i = 0; i < n; i++)
        order.push_back(i);
    if (DragOn && DragFrom >= 0 && DragFrom < n && DragSlot >= 0 && DragSlot < n)
    {
        order.erase(order.begin() + DragFrom);
        order.insert(order.begin() + DragSlot, DragFrom);
    }
    for (int k = 0; k < n; k++)
    {
        CGcTabItem& t = Tabs[order[k]];
        int w = (std::min)(each, GcTextWidth(dc, t.Title, f.Normal) + Dip(16 + 16 + (t.Page ? 0 : 20) + 8)); // (452: the page: no icon)
        w = (std::max)(w, minW);
        t.Rect = {x, 0, x + w, c.bottom};
        int cs = Dip(16);
        t.CloseRect = {t.Rect.right - Dip(6) - cs, (c.bottom - cs) / 2, t.Rect.right - Dip(6), (c.bottom - cs) / 2 + cs};
        x += w;
    }
    // 463: a layout during a glide that is neither a drag nor a drop / cancel (a key move, a resize)
    // and moves an item ends the glides at once - only the drag animates (spec FR / edge cases,
    // review 463 #2); the drop's own move (InDrop) and a layout that moves nothing let them go on
    if (flip && !DragOn && !armed && !InDrop)
        for (int i = 0; i < n && flip; i++)
            for (const auto& p : Placed)
                if (p.first == Tabs[i].Id && p.second != Tabs[i].Rect.left)
                {
                    flip = false;
                    StopGlides();
                    break;
                }
    // 463: each item whose place changed glides from where it was drawn ("first, last, invert,
    // play"); the dragged item follows the pointer instead
    if (flip)
    {
        DWORD now = GetTickCount();
        for (int i = 0; i < n; i++)
        {
            if (DragOn && i == DragFrom)
                continue;
            int id = Tabs[i].Id;
            int oldLeft = Tabs[i].Rect.left;
            for (const auto& p : Placed)
                if (p.first == id)
                    oldLeft = p.second;
            if (oldLeft == Tabs[i].Rect.left && !(armed && id == DragId))
                continue; // (its place did not change: a glide under way goes on)
            int drawn = Tabs[i].Rect.left;
            for (const auto& w : was)
                if (w.first == id)
                    drawn = w.second;
            int off = drawn - Tabs[i].Rect.left;
            auto g = std::find_if(Glides.begin(), Glides.end(), [id](const CGlide& e)
                                  { return e.Id == id; });
            if (off == 0)
            {
                if (g != Glides.end())
                    Glides.erase(g);
                continue;
            }
            if (g == Glides.end())
            {
                Glides.push_back({id, off, off, now});
                continue;
            }
            g->From = g->Cur = off;
            g->Start = now;
        }
        if (!Glides.empty())
            EnsureTimer();
    }
    Placed.clear();
    for (int i = 0; i < n; i++)
        Placed.push_back({Tabs[i].Id, Tabs[i].Rect.left});
    // 462: the window text names the items in the order shown (what a screen reader gets of the
    // painted strip)
    std::wstring text;
    for (int k = 0; k < n; k++)
        text += (k > 0 ? L" | " : L"") + Tabs[order[k]].Title;
    if (text != ShownText)
    {
        ShownText = text;
        SetWindowTextW(HWindow, text.c_str());
    }
    PlusRect = {x + Dip(2), (c.bottom - Dip(22)) / 2, x + Dip(2) + Dip(24), (c.bottom - Dip(22)) / 2 + Dip(22)};
    ReleaseDC(HWindow, dc);
    if (Tip != NULL)
    {
        for (int i = 0; i < n; i++)
            GcSetTooltip(Tip, HWindow, Tabs[i].Rect, Tabs[i].Tip, i + 1);
        GcSetTooltip(Tip, HWindow, PlusRect, PlusOff ? GcStr(IDS_L_TAB_NEW_OPEN) : GcStr(IDS_L_TAB_NEW) + L" (Ctrl+T)", 1000);
    }
    Invalidate();
}

// one item at 'r' (463: its drawn place); 'moving' - a drag or a glide is on (no separators, no
// hover); 'dragged' - the dragged item, drawn last and opaque over the items under it
void CGcTabs::PaintItem(HDC dc, int i, const RECT& r, bool moving, bool dragged)
{
    const CGcPalette& p = GcPal();
    const CGcFonts& f = GcFonts(Dpi());
    const CGcTabItem& t = Tabs[i];
    bool active = i == Active;
    int dx = r.left - t.Rect.left;
    RECT closeRect = t.CloseRect;
    OffsetRect(&closeRect, dx, 0);
    if (dragged)
    {
        RECT all = {r.left, r.top, r.right, r.bottom - 1};
        GcFill(dc, all, p.BgChrome); // (opaque: the items under it do not show through)
    }
    if (active)
    {
        RECT ar = {r.left, r.top, r.right, r.bottom};
        GcFill(dc, ar, p.BgContent);
        GcVLine(dc, r.left, r.top, r.bottom, p.Line);
        GcVLine(dc, r.right - 1, r.top, r.bottom, p.Line);
        RECT acc = {r.left, r.top, r.right, r.top + Dip(2)};
        GcFill(dc, acc, p.HC() ? p.SelFocusBg : p.Chips[gchHead].Fill);
    }
    else
    {
        if ((dragged || (!moving && i == Hot)) && !p.HC()) // (462: the dragged tab)
        {
            RECT hr = {r.left, r.top, r.right, r.bottom - 1};
            GcFill(dc, hr, p.TbHot);
        }
        if (!moving && i + 1 != Active)
            GcVLine(dc, r.right - 1, r.top + Dip(6), r.bottom - Dip(6), p.Line);
    }
    int ix = r.left + Dip(8);
    if (t.Failed) // 451 M5: a failure not seen yet
        GcDrawIconTinted(dc, IDR_GCI_ERROR, ix, (r.top + r.bottom - Dip(16)) / 2, Dip(16), p.HC() ? p.Text : p.BannerIcon[gbkError]);
    else if (t.Waits) // 461 FR-015: a kept result not seen yet
        GcDrawIconTinted(dc, IDR_GCI_INFO, ix, (r.top + r.bottom - Dip(16)) / 2, Dip(16), p.HC() ? p.Text : p.BannerIcon[gbkInfo]);
    else if (!t.Page) // 452: the "New Tab" page has no icon ("+" is the strip's new-tab button)
        GcDrawIcon(dc, IDR_GCI_REPO, ix, (r.top + r.bottom - Dip(16)) / 2, Dip(16));
    RECT tr = {ix + (t.Page ? 0 : Dip(20)), r.top, closeRect.left - Dip(4), r.bottom};
    GcText(dc, t.Title, tr, active ? p.Text : p.Text2, active ? f.Bold : f.Normal);
    if (active || (!moving && i == Hot))
    {
        if (!moving && i == HotClose && !p.HC())
            GcRoundRect(dc, closeRect, Dip(3), p.TbPressed, p.Line, false);
        int s = Dip(12);
        GcDrawIcon(dc, IDR_GCI_CLOSE, (closeRect.left + closeRect.right - s) / 2, (closeRect.top + closeRect.bottom - s) / 2, s);
    }
    if (t.Busy)
    {
        RECT br = {r.left + Dip(4), r.bottom - Dip(3), r.right - Dip(4), r.bottom - Dip(1)};
        GcFill(dc, br, p.Link);
    }
}

void CGcTabs::Paint(HDC dc)
{
    const CGcPalette& p = GcPal();
    RECT c;
    GetClientRect(HWindow, &c);
    GcFill(dc, c, p.BgChrome);
    GcHLine(dc, 0, c.right, c.bottom - 1, p.Line);
    int n = (int)Tabs.size();
    bool moving = DragOn || !Glides.empty();
    // 463: the lifted item - the dragged one, and after a drop or a cancel the same tab until its
    // glide ends (review 463 SHOULD-1: a cancelled tab gliding back was painted under its neighbour)
    int dragged = DragOn && DragFrom >= 0 && DragFrom < n ? DragFrom : -1;
    if (dragged < 0 && GlideOf(DragId) != 0)
        for (int i = 0; i < n; i++)
            if (Tabs[i].Id == DragId)
                dragged = i;
    // 463: the active item after the plain ones (its frame lines over theirs), the lifted one last
    // (on top of everything, opaque - the panel strip's order)
    for (int i = 0; i < n; i++)
        if (i != Active && i != dragged)
            PaintItem(dc, i, DrawnRect(i), moving, false);
    if (Active >= 0 && Active < n && Active != dragged)
        PaintItem(dc, Active, DrawnRect(Active), moving, false);
    if (dragged >= 0)
        PaintItem(dc, dragged, DrawnRect(dragged), moving, true);
    if (HotPlus && !PlusOff && !p.HC())
        GcRoundRect(dc, PlusRect, Dip(3), p.TbHot, p.Line, false);
    int s = Dip(16);
    // 459: off while the "New Tab" page is active - drawn like a disabled toolbar button
    GcDrawIcon(dc, IDR_GCI_ADD, (PlusRect.left + PlusRect.right - s) / 2, (PlusRect.top + PlusRect.bottom - s) / 2, s, PlusOff);
}

void CGcTabs::Notify(int code, int index)
{
    PostMessageW(GetParent(HWindow), WM_COMMAND, MAKEWPARAM(index, code), (LPARAM)HWindow);
}

// 462: the pointer at 'x' during a drag; 463: the dragged item is drawn at the pointer minus the
// grab offset, clamped to the run of repository tabs (never over the page or "+"), and the landing
// slot follows its left (SalGitDragSlotAt: the panel strip's rule for items of different widths)
void CGcTabs::DragUpdate(int x)
{
    int n = (int)Tabs.size();
    if (!DragOn || DragFrom < 0 || DragFrom >= n || DragSlot < 0 || DragSlot >= n)
        return;
    std::vector<int> widths;
    for (int i = 0; i < n; i++)
        widths.push_back(Tabs[i].Rect.right - Tabs[i].Rect.left);
    int maxSlot = RepoItems() - 1;
    int left = x - GrabDx;
    int hi = SalGitDragLeftMax(widths.data(), n, DragFrom, maxSlot);
    if (left > hi)
        left = hi;
    if (left < 0)
        left = 0;
    DragLeft = left;
    int slot = SalGitDragSlotAt(widths.data(), n, DragFrom, maxSlot, left);
    if (slot != DragSlot)
    {
        DragSlot = slot;
        Relayout(); // (the others glide to their new places)
    }
    else
        Invalidate();
}

void CGcTabs::DragEnd(bool drop)
{
    bool was = DragOn;
    int from = DragFrom, to = DragSlot;
    if (was)
        GlideArmed = true; // 463: the layouts of the drop / cancel glide from where the items are drawn
    Pressed = DragOn = false;
    if (GetCapture() == HWindow)
        ReleaseCapture();
    if (!was)
        return;
    if (Tip != NULL)
        SendMessageW(Tip, TTM_ACTIVATE, TRUE, 0);
    Relayout(); // (the items' own order until the frame moves the tab)
    // sent, not posted: the indices are of the items shown now - a restore queued before a posted
    // move would shift them and another tab would move (review 462 #3); the strip's state is
    // already reset, the frame may lay it out again
    if (drop && to != from && from >= 0 && to >= 0)
    {
        InDrop = true; // (463: the frame's layouts of this move glide - it is the drop's own move)
        SendMessageW(GetParent(HWindow), WM_GC_TABMOVE, (WPARAM)from, (LPARAM)to);
        InDrop = false;
    }
    else if (drop && to == from && from >= 0)
        Notify(GCN_TAB_SELECT, from); // (dropped where it was: a shaky click still selects - review 462 #4)
}

bool CGcTabs::CancelDrag()
{
    bool was = DragOn || Pressed; // (a press not yet a drag: Esc ends it and does nothing else - review 462 #8)
    if (Pressed || DragOn)
        SwallowUp = true; // (the button is still down: its release is not a click)
    DragEnd(false);
    return was;
}

LRESULT CGcTabs::WndProc(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg)
    {
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(HWindow, &ps);
        RECT c;
        GetClientRect(HWindow, &c);
        {
            CGcBuffer buf(HWindow, dc, c);
            Paint(buf.DC());
        }
        EndPaint(HWindow, &ps);
        return 0;
    }
    case WM_SIZE:
    case WM_DPICHANGED_AFTERPARENT:
        Relayout();
        break;
    case WM_TIMER:
    {
        if (wParam != GC_TABS_TIMER)
            break;
        // 463: Esc is read here as well (the panel strip's way: the keyboard may be elsewhere)
        if (DragOn && (GetAsyncKeyState(VK_ESCAPE) & 0x8000))
            CancelDrag();
        if (StepGlides())
            Invalidate();
        if (!DragOn && Glides.empty())
        {
            KillTimer(HWindow, GC_TABS_TIMER);
            TimerOn = false;
            Invalidate(); // (the separators come back)
        }
        return 0;
    }
    case WM_DESTROY:
        if (TimerOn)
            KillTimer(HWindow, GC_TABS_TIMER);
        TimerOn = false;
        Glides.clear();
        break;
    case WM_LBUTTONDOWN:
    {
        // 462: a press on a repository tab (not its close box) may start a drag
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        SwallowUp = false;
        Pressed = DragOn = false;
        if (!Glides.empty())
        {
            StopGlides(); // 463: a new press ends a glide at once (the panel strip)
            Invalidate();
        }
        for (int i = 0; i < (int)Tabs.size(); i++)
            if (PtInRect(&Tabs[i].Rect, pt) && !PtInRect(&Tabs[i].CloseRect, pt) && !Tabs[i].Page)
            {
                Pressed = true;
                PressItem = i;
                PressPt = pt;
                GrabDx = pt.x - Tabs[i].Rect.left; // (463)
                DragId = Tabs[i].Id;               // (463: the pressed tab by id - review 463 SHOULD-2: a tab of the same title moved into its index is another tab)
                DragCount = (int)Tabs.size();
                DragTitle = Tabs[i].Title;
                SetCapture(HWindow);
                break;
            }
        return 0;
    }
    case WM_CAPTURECHANGED:
        if ((HWND)lParam != HWindow && (Pressed || DragOn))
        {
            // (FR-014: the capture went elsewhere - no move; 463: the tabs glide back)
            SwallowUp = true; // (nor a click if the release still comes here; the next press resets it)
            if (DragOn)
                DragEnd(false);
            else
                Pressed = false;
        }
        break;
    case WM_CANCELMODE:
        CancelDrag();
        break;
    case GC_TABS_ITEMRECT: // 462: the probe seam
    {
        int i = (int)wParam;
        if (i < 0 || i >= (int)Tabs.size())
            return -1;
        return MAKELRESULT(Tabs[i].Rect.left, Tabs[i].Rect.right);
    }
    case GC_TABS_DRAWNRECT: // 463: the probe seam
    {
        int i = (int)wParam;
        if (i < 0 || i >= (int)Tabs.size())
            return -1;
        RECT r = DrawnRect(i);
        return MAKELRESULT(r.left, r.right);
    }
    case WM_MOUSEMOVE:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        // 462: a press becomes a drag after the system's drag distance (with two repository tabs
        // at least - one cannot move); then the landing slot follows the pointer
        if (Pressed && !(wParam & MK_LBUTTON))
            DragEnd(false); // (the release was not seen)
        else if (Pressed && !DragOn && RepoItems() >= 2 &&
                 (abs(pt.x - PressPt.x) > GetSystemMetrics(SM_CXDRAG) || abs(pt.y - PressPt.y) > GetSystemMetrics(SM_CYDRAG)))
        {
            DragOn = true;
            DragFrom = DragSlot = PressItem;
            DragLeft = Tabs[PressItem].Rect.left; // (463: from its place; the move below sets it)
            if (Tip != NULL)
                SendMessageW(Tip, TTM_ACTIVATE, FALSE, 0); // (463: no tooltips while tabs move)
            EnsureTimer();                                 // (463: Esc, the glides)
            Invalidate();
        }
        if (DragOn)
            DragUpdate(pt.x);
        if (!Tracking)
        {
            GcTrackLeave(HWindow);
            Tracking = true;
        }
        int hot = -1, hotClose = -1;
        for (int i = 0; i < (int)Tabs.size(); i++)
            if (PtInRect(&Tabs[i].Rect, pt))
            {
                hot = i;
                if (PtInRect(&Tabs[i].CloseRect, pt))
                    hotClose = i;
            }
        bool plus = PtInRect(&PlusRect, pt) != 0 && !PlusOff; // (459: no hover on "+" off)
        if (hot != Hot || hotClose != HotClose || plus != HotPlus)
        {
            Hot = hot;
            HotClose = hotClose;
            HotPlus = plus;
            Invalidate();
        }
        break;
    }
    case WM_MOUSELEAVE:
        Tracking = false;
        Hot = HotClose = -1;
        HotPlus = false;
        Invalidate();
        break;
    case WM_LBUTTONUP:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        // 462: the end of a drag drops the tab; a press without a drag is a click (below)
        if (SwallowUp)
        {
            SwallowUp = false; // (a drag cancelled by Esc: its release does nothing)
            return 0;
        }
        if (DragOn)
        {
            DragEnd(true);
            return 0;
        }
        if (Pressed)
        {
            Pressed = false;
            if (GetCapture() == HWindow)
                ReleaseCapture();
        }
        if (PtInRect(&PlusRect, pt))
        {
            if (!PlusOff) // 459: off - the frame would refuse it too (CmdEnabled)
                Notify(GCN_TAB_NEW, 0);
            return 0;
        }
        for (int i = 0; i < (int)Tabs.size(); i++)
            if (PtInRect(&Tabs[i].Rect, pt))
            {
                if (PtInRect(&Tabs[i].CloseRect, pt))
                    Notify(GCN_TAB_CLOSE, i);
                else
                    Notify(GCN_TAB_SELECT, i);
                return 0;
            }
        return 0;
    }
    case WM_MBUTTONUP:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (Pressed || DragOn)
            return 0; // 463: never close a tab under a left-button gesture (its indices would move - the panel strip)
        for (int i = 0; i < (int)Tabs.size(); i++)
            if (PtInRect(&Tabs[i].Rect, pt))
            {
                Notify(GCN_TAB_CLOSE, i); // (one tab: the strip is laid out again by the close - review 452)
                return 0;
            }
        return 0;
    }
    case WM_RBUTTONDOWN:
        if (Pressed || DragOn)
            CancelDrag(); // 463: the right button cancels a left-button gesture (the panel strip)
        return 0;
    case WM_RBUTTONUP:
    {
        POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        if (Pressed || DragOn)
            return 0; // 463: (the right button never acts under a drag; its press cancelled it - the panel strip)
        for (int i = 0; i < (int)Tabs.size(); i++)
            if (PtInRect(&Tabs[i].Rect, pt))
            {
                Notify(GCN_TAB_SELECT, i);
                Notify(GCN_TAB_CONTEXT, i);
                return 0; // (one tab - review 452)
            }
        return 0;
    }
    }
    return CGcWnd::WndProc(msg, wParam, lParam);
}

void GcCopyText(HWND owner, const std::wstring& text)
{
    SalamanderGeneral->CopyTextToClipboardW(text.c_str(), (int)text.size(), FALSE, owner);
}
