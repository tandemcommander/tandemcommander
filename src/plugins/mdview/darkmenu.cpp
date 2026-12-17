// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// darkmenu.cpp - owner-drawn dark rendering for the viewer's native menu bar
// and popups (feature 037). See darkmenu.h for the contract; design decisions
// in specs/037-mdview-dark-polish/research.md (R4). Feature 464: the labels are read, measured and
// drawn wide - the code-page menu functions cut a label under the UTF-8 code page (at most as many
// bytes as the text has UTF-16 units), and GDI's code-page functions decode with a code page of their
// own once the system-wide UTF-8 setting is switched.

#include "precomp.h"
#include "darkmenu.h"
#include "../../common/themes_menu.h" // feature 512: the submenu arrow and separator rules

// paint data attached to each owner-drawn item via dwItemData
struct DarkMenuItemData
{
    std::wstring text; // label incl. '&' mnemonic and optional "\tCtrl+X" accel
    bool isSeparator;
    bool isBarItem;
    bool hasSubmenu; // feature 512 (F-01): recorded at DarkMenuApply; read live as a fallback
};

// One menu font per DPI (feature 424: the viewer windows are per-monitor aware, a window on a
// monitor of another scaling needs the font of that scaling). Every viewer window has its own
// thread, hence the lock. A font is never deleted while the module runs (a menu of another
// thread may be drawing with it); when the table is full the first font serves.
struct DarkMenuFontEntry
{
    UINT dpi;
    HFONT font;
};
static const int DARKMENU_FONT_SLOTS = 8;
static DarkMenuFontEntry DarkMenuFonts[DARKMENU_FONT_SLOTS];
static int DarkMenuFontCount = 0;
static SRWLOCK DarkMenuFontLock = SRWLOCK_INIT;

static UINT DarkMenuDpi(UINT dpi) { return dpi != 0 ? dpi : GetDpiForSystem(); }

static HFONT DarkMenuFont(UINT dpi)
{
    dpi = DarkMenuDpi(dpi);
    HFONT font = NULL;
    AcquireSRWLockExclusive(&DarkMenuFontLock);
    for (int i = 0; i < DarkMenuFontCount && font == NULL; i++)
        if (DarkMenuFonts[i].dpi == dpi)
            font = DarkMenuFonts[i].font;
    if (font == NULL && DarkMenuFontCount < DARKMENU_FONT_SLOTS)
    {
        NONCLIENTMETRICSW ncm;
        memset(&ncm, 0, sizeof(ncm));
        ncm.cbSize = sizeof(ncm);
        if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, dpi))
            font = CreateFontIndirectW(&ncm.lfMenuFont);
        if (font != NULL)
        {
            DarkMenuFonts[DarkMenuFontCount].dpi = dpi;
            DarkMenuFonts[DarkMenuFontCount].font = font;
            DarkMenuFontCount++;
        }
    }
    if (font == NULL && DarkMenuFontCount > 0)
        font = DarkMenuFonts[0].font;
    ReleaseSRWLockExclusive(&DarkMenuFontLock);
    return font != NULL ? font : (HFONT)GetStockObject(DEFAULT_GUI_FONT);
}

void DarkMenuReleaseFont()
{
    AcquireSRWLockExclusive(&DarkMenuFontLock);
    for (int i = 0; i < DarkMenuFontCount; i++)
        DeleteObject(DarkMenuFonts[i].font);
    DarkMenuFontCount = 0;
    ReleaseSRWLockExclusive(&DarkMenuFontLock);
}

static void SplitLabelAccel(const std::wstring& text, std::wstring& label, std::wstring& accel)
{
    size_t tab = text.find(L'\t');
    if (tab == std::wstring::npos)
    {
        label = text;
        accel.clear();
    }
    else
    {
        label = text.substr(0, tab);
        accel = text.substr(tab + 1);
    }
}

// an item's text read whole, wide (feature 464; was a 200-byte code-page read)
static std::wstring DarkMenuItemText(HMENU menu, int i)
{
    MENUITEMINFOW q;
    memset(&q, 0, sizeof(q));
    q.cbSize = sizeof(q);
    q.fMask = MIIM_STRING;
    if (!GetMenuItemInfoW(menu, i, TRUE, &q) || q.cch == 0)
        return std::wstring();
    std::wstring t(q.cch + 1, L'\0');
    q.dwTypeData = &t[0];
    q.cch = (UINT)t.size();
    if (!GetMenuItemInfoW(menu, i, TRUE, &q))
        return std::wstring();
    t.resize(wcsnlen(t.c_str(), t.size()));
    return t;
}

static void ApplyToMenu(HMENU menu, bool barLevel)
{
    int count = GetMenuItemCount(menu);
    int i;
    for (i = 0; i < count; i++)
    {
        MENUITEMINFOW mii;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_SUBMENU;
        if (!GetMenuItemInfoW(menu, i, TRUE, &mii))
            continue;

        DarkMenuItemData* d = new DarkMenuItemData;
        d->text = DarkMenuItemText(menu, i);
        d->isSeparator = (mii.fType & MFT_SEPARATOR) != 0;
        d->isBarItem = barLevel;
        d->hasSubmenu = mii.hSubMenu != NULL;

        MENUITEMINFOW set;
        memset(&set, 0, sizeof(set));
        set.cbSize = sizeof(set);
        set.fMask = MIIM_FTYPE | MIIM_DATA;
        set.fType = mii.fType | MFT_OWNERDRAW;
        set.dwItemData = (ULONG_PTR)d;
        if (!SetMenuItemInfoW(menu, i, TRUE, &set))
        {
            delete d;
            continue;
        }

        if (mii.hSubMenu != NULL)
            ApplyToMenu(mii.hSubMenu, false);
    }

    // dark background for the menu surface itself (gutter, margins, bar strip);
    // engine-owned brush - never deleted here
    MENUINFO mi;
    memset(&mi, 0, sizeof(mi));
    mi.cbSize = sizeof(mi);
    mi.fMask = MIM_BACKGROUND;
    mi.hbrBack = SalamanderGeneral->GetThemeSysColorBrush(barLevel ? COLOR_MENUBAR : COLOR_MENU);
    SetMenuInfo(menu, &mi);
}

void DarkMenuApply(HMENU bar)
{
    if (bar != NULL)
        ApplyToMenu(bar, true);
}

static void ReleaseMenu(HMENU menu)
{
    int count = GetMenuItemCount(menu);
    int i;
    for (i = 0; i < count; i++)
    {
        MENUITEMINFOW mii;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_SUBMENU | MIIM_DATA;
        if (!GetMenuItemInfoW(menu, i, TRUE, &mii))
            continue;
        if ((mii.fType & MFT_OWNERDRAW) != 0 && mii.dwItemData != 0)
        {
            delete (DarkMenuItemData*)mii.dwItemData;
            MENUITEMINFOW clr;
            memset(&clr, 0, sizeof(clr));
            clr.cbSize = sizeof(clr);
            clr.fMask = MIIM_DATA;
            SetMenuItemInfoW(menu, i, TRUE, &clr);
        }
        if (mii.hSubMenu != NULL)
            ReleaseMenu(mii.hSubMenu);
    }
}

// feature 424: owner-drawn items keep the size measured at the DPI they were first shown at.
// Re-setting an item's bitmap (its own value back; the viewers' items have none) makes
// Windows measure it again (WM_MEASUREITEM) the next time the bar is drawn or the popup
// shown; re-setting the unchanged type, its data, or toggling MFT_OWNERDRAW does NOT, nor
// does this for an item with a real bitmap (measured by the 424 reviews 2 and 3 on Windows 11,
// specs/424-webview-dpi-awareness/probe/menutest; undocumented - at worst a dark menu keeps
// the old DPI's sizes).
static void RemeasureMenu(HMENU menu)
{
    int count = GetMenuItemCount(menu);
    for (int i = 0; i < count; i++)
    {
        MENUITEMINFOW mii;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_SUBMENU | MIIM_BITMAP;
        if (!GetMenuItemInfoW(menu, i, TRUE, &mii))
            continue;
        if ((mii.fType & MFT_OWNERDRAW) != 0)
        {
            MENUITEMINFOW set;
            memset(&set, 0, sizeof(set));
            set.cbSize = sizeof(set);
            set.fMask = MIIM_BITMAP;
            set.hbmpItem = mii.hbmpItem;
            SetMenuItemInfoW(menu, i, TRUE, &set);
        }
        if (mii.hSubMenu != NULL)
            RemeasureMenu(mii.hSubMenu);
    }
}

void DarkMenuRemeasure(HMENU bar)
{
    if (bar != NULL)
        RemeasureMenu(bar);
}

void DarkMenuRelease(HMENU bar)
{
    if (bar != NULL)
        ReleaseMenu(bar);
}

BOOL DarkMenuMeasureItem(MEASUREITEMSTRUCT* mis, UINT dpi)
{
    if (mis->CtlType != ODT_MENU || mis->itemData == 0)
        return FALSE;
    DarkMenuItemData* d = (DarkMenuItemData*)mis->itemData;

    if (d->isSeparator)
    {
        mis->itemWidth = 40;
        mis->itemHeight = 5;
        return TRUE;
    }

    std::wstring label, accel;
    SplitLabelAccel(d->text, label, accel);

    HDC dc = GetDC(NULL);
    HFONT old = (HFONT)SelectObject(dc, DarkMenuFont(dpi));
    SIZE szLabel = {0, 0};
    SIZE szAccel = {0, 0};
    GetTextExtentPoint32W(dc, label.c_str(), (int)label.size(), &szLabel);
    if (!accel.empty())
        GetTextExtentPoint32W(dc, accel.c_str(), (int)accel.size(), &szAccel);
    SelectObject(dc, old);
    ReleaseDC(NULL, dc);

    if (d->isBarItem)
    {
        mis->itemWidth = szLabel.cx;
        mis->itemHeight = GetSystemMetricsForDpi(SM_CYMENU, DarkMenuDpi(dpi));
    }
    else
    {
        int gutter = GetSystemMetricsForDpi(SM_CXMENUCHECK, DarkMenuDpi(dpi)) + 6;
        mis->itemWidth = gutter + szLabel.cx + (accel.empty() ? 0 : 24 + szAccel.cx) + 14;
        int h = szLabel.cy + 8;
        int minH = GetSystemMetricsForDpi(SM_CYMENU, DarkMenuDpi(dpi));
        mis->itemHeight = h > minH ? h : minH;
    }
    return TRUE;
}

// Draws a check/radio glyph: DrawFrameControl renders black-on-white into a
// mono bitmap; the mono->color BitBlt maps black to the DC text color and
// white to the DC background color.
static void DrawMenuGlyph(HDC dc, int x, int y, UINT dfcs, COLORREF fg, COLORREF bk, UINT dpi)
{
    int cx = GetSystemMetricsForDpi(SM_CXMENUCHECK, DarkMenuDpi(dpi));
    int cy = GetSystemMetricsForDpi(SM_CYMENUCHECK, DarkMenuDpi(dpi));
    HDC mem = CreateCompatibleDC(dc);
    if (mem == NULL)
        return;
    HBITMAP bmp = CreateBitmap(cx, cy, 1, 1, NULL);
    if (bmp != NULL)
    {
        HBITMAP oldBmp = (HBITMAP)SelectObject(mem, bmp);
        RECT r = {0, 0, cx, cy};
        DrawFrameControl(mem, &r, DFC_MENU, dfcs);
        COLORREF oldTxt = SetTextColor(dc, fg);
        COLORREF oldBk = SetBkColor(dc, bk);
        BitBlt(dc, x, y, cx, cy, mem, 0, 0, SRCCOPY);
        SetTextColor(dc, oldTxt);
        SetBkColor(dc, oldBk);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
    }
    DeleteDC(mem);
}

// feature 512 (F-01): whether the item opens a submenu - recorded at DarkMenuApply, read live from the
// menu as well (an item given a submenu later)
static bool DarkMenuItemHasSubmenu(const DRAWITEMSTRUCT* dis, const DarkMenuItemData* d)
{
    if (d->isBarItem || d->isSeparator)
        return false;
    if (d->hasSubmenu)
        return true;
    MENUITEMINFOW mii;
    memset(&mii, 0, sizeof(mii));
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_SUBMENU;
    return GetMenuItemInfoW((HMENU)dis->hwndItem, dis->itemID, FALSE, &mii) && mii.hSubMenu != NULL;
}

BOOL DarkMenuDrawItem(const DRAWITEMSTRUCT* dis, UINT dpi)
{
    if (dis->CtlType != ODT_MENU || dis->itemData == 0)
        return FALSE;
    DarkMenuItemData* d = (DarkMenuItemData*)dis->itemData;
    HDC dc = dis->hDC;
    RECT rc = dis->rcItem;
    BOOL selected = (dis->itemState & (ODS_SELECTED | ODS_HOTLIGHT)) != 0 &&
                    (dis->itemState & (ODS_GRAYED | ODS_DISABLED)) == 0;

    int bkIndex;
    if (selected)
        bkIndex = d->isBarItem ? COLOR_MENUHILIGHT : COLOR_HIGHLIGHT;
    else
        bkIndex = d->isBarItem ? COLOR_MENUBAR : COLOR_MENU;
    COLORREF bkColor = SalamanderGeneral->GetThemeSysColor(bkIndex);
    FillRect(dc, &rc, SalamanderGeneral->GetThemeSysColorBrush(bkIndex));

    if (d->isSeparator)
    {
        // feature 512 (F-04): the core's etched pair, dark row over light row
        int y = ThemeMenuSeparatorTop(rc.top, rc.bottom);
        for (int row = 0; row < 2; row++)
        {
            RECT line = {rc.left + 8, y + row, rc.right - 8, y + row + 1};
            FillRect(dc, &line, SalamanderGeneral->GetThemeSysColorBrush(ThemeMenuSeparatorInkIndex(row)));
        }
        return TRUE;
    }

    COLORREF txtColor;
    if ((dis->itemState & (ODS_GRAYED | ODS_DISABLED)) != 0)
        txtColor = SalamanderGeneral->GetThemeSysColor(COLOR_GRAYTEXT);
    else if (selected)
        txtColor = SalamanderGeneral->GetThemeSysColor(COLOR_HIGHLIGHTTEXT);
    else
        txtColor = SalamanderGeneral->GetThemeSysColor(COLOR_MENUTEXT);

    std::wstring label, accel;
    SplitLabelAccel(d->text, label, accel);

    SetTextColor(dc, txtColor);
    SetBkMode(dc, TRANSPARENT);
    HFONT oldFont = (HFONT)SelectObject(dc, DarkMenuFont(dpi));
    UINT dt = DT_SINGLELINE | DT_VCENTER | DT_NOCLIP;
    if ((dis->itemState & ODS_NOACCEL) != 0)
        dt |= DT_HIDEPREFIX;

    if (d->isBarItem)
    {
        DrawTextW(dc, label.c_str(), (int)label.size(), &rc, dt | DT_CENTER);
    }
    else
    {
        int gutter = GetSystemMetricsForDpi(SM_CXMENUCHECK, DarkMenuDpi(dpi)) + 6;
        RECT tr = rc;
        tr.left += gutter + 2;
        DrawTextW(dc, label.c_str(), (int)label.size(), &tr, dt | DT_LEFT);
        if (!accel.empty())
        {
            RECT ar = rc;
            ar.right -= 10;
            DrawTextW(dc, accel.c_str(), (int)accel.size(), &ar, dt | DT_RIGHT);
        }
        if ((dis->itemState & ODS_CHECKED) != 0)
        {
            // radio vs check read live from the menu (CheckMenuRadioItem sets
            // MFT_RADIOCHECK after DarkMenuApply converted the items)
            UINT dfcs = DFCS_MENUCHECK;
            MENUITEMINFOW mii;
            memset(&mii, 0, sizeof(mii));
            mii.cbSize = sizeof(mii);
            mii.fMask = MIIM_FTYPE;
            if (GetMenuItemInfoW((HMENU)dis->hwndItem, dis->itemID, FALSE, &mii) &&
                (mii.fType & MFT_RADIOCHECK) != 0)
                dfcs = DFCS_MENUBULLET;
            int gy = rc.top + ((rc.bottom - rc.top) - GetSystemMetricsForDpi(SM_CYMENUCHECK, DarkMenuDpi(dpi))) / 2;
            DrawMenuGlyph(dc, rc.left + 3, gy, dfcs, txtColor, bkColor, dpi);
        }
        if (DarkMenuItemHasSubmenu(dis, d))
        {
            // feature 512 (F-01): the arrow in the row's text ink; the system's own (black) arrow,
            // drawn into this DC after WM_DRAWITEM, is clipped away
            bool disabled = (dis->itemState & (ODS_GRAYED | ODS_DISABLED)) != 0;
            COLORREF ink = SalamanderGeneral->GetThemeSysColor(ThemeMenuArrowInkIndex(disabled, selected != FALSE));
            int glyph = GetSystemMetricsForDpi(SM_CXMENUCHECK, DarkMenuDpi(dpi));
            RECT box = ThemeMenuArrowBox(rc, glyph, MulDiv(2, (int)DarkMenuDpi(dpi), 96));
            DrawMenuGlyph(dc, box.left, box.top, DFCS_MENUARROW, ink, bkColor, dpi);
            SelectObject(dc, oldFont);
            ExcludeClipRect(dc, rc.left, rc.top, rc.right, rc.bottom);
            return TRUE;
        }
    }
    SelectObject(dc, oldFont);
    return TRUE;
}

void DarkMenuPaintBarLine(HWND hwnd)
{
    if (hwnd == NULL || GetMenu(hwnd) == NULL || IsIconic(hwnd))
        return;
    RECT client, window;
    GetClientRect(hwnd, &client);
    MapWindowPoints(hwnd, NULL, (POINT*)&client, 2);
    GetWindowRect(hwnd, &window);
    OffsetRect(&client, -window.left, -window.top);
    RECT line = {client.left, client.top - 1, client.right, client.top};
    line.right = ThemeMenuBarLineRight(client.left, client.right, window.right - window.left); // F-03: over the scrollbar column too
    HDC dc = GetWindowDC(hwnd);
    if (dc != NULL)
    {
        FillRect(dc, &line, SalamanderGeneral->GetThemeSysColorBrush(COLOR_MENUBAR));
        ReleaseDC(hwnd, dc);
    }
}

LRESULT DarkMenuHandleMenuChar(HWND hwnd, HMENU menu, WPARAM wParam)
{
    if (menu == NULL)
        return MAKELRESULT(0, MNC_IGNORE);
    // feature 464: the typed character as UTF-16 - a window of a code-page class gets it in the
    // process code page (a DBCS character with its lead byte in the high byte)
    WCHAR typed = (WCHAR)LOWORD(wParam);
    if (hwnd == NULL || !IsWindowUnicode(hwnd))
    {
        char mb[2];
        int mbLen = 0;
        if (HIBYTE(LOWORD(wParam)) != 0)
            mb[mbLen++] = (char)HIBYTE(LOWORD(wParam));
        mb[mbLen++] = (char)LOBYTE(LOWORD(wParam));
        WCHAR w[2];
        if (MultiByteToWideChar(CP_ACP, 0, mb, mbLen, w, 2) != 1)
            return MAKELRESULT(0, MNC_IGNORE);
        typed = w[0];
    }
    WCHAR ch = (WCHAR)(ULONG_PTR)CharLowerW((LPWSTR)(ULONG_PTR)typed);
    int count = GetMenuItemCount(menu);
    int first = -1;
    int matches = 0;
    int i;
    for (i = 0; i < count; i++)
    {
        MENUITEMINFOW mii;
        memset(&mii, 0, sizeof(mii));
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_FTYPE | MIIM_DATA | MIIM_STATE;
        if (!GetMenuItemInfoW(menu, i, TRUE, &mii))
            continue;
        if ((mii.fType & MFT_OWNERDRAW) == 0 || mii.dwItemData == 0)
            continue;
        if ((mii.fState & (MFS_GRAYED | MFS_DISABLED)) != 0)
            continue;
        DarkMenuItemData* d = (DarkMenuItemData*)mii.dwItemData;
        size_t amp = d->text.find(L'&');
        while (amp != std::wstring::npos && amp + 1 < d->text.size() && d->text[amp + 1] == L'&')
            amp = d->text.find(L'&', amp + 2); // skip literal "&&"
        if (amp == std::wstring::npos || amp + 1 >= d->text.size())
            continue;
        if ((WCHAR)(ULONG_PTR)CharLowerW((LPWSTR)(ULONG_PTR)d->text[amp + 1]) == ch)
        {
            if (first < 0)
                first = i;
            matches++;
        }
    }
    if (matches == 1)
        return MAKELRESULT(first, MNC_EXECUTE);
    if (matches > 1)
        return MAKELRESULT(first, MNC_SELECT);
    return MAKELRESULT(0, MNC_IGNORE);
}
