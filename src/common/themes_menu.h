// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Feature 511: how the core's shared popup menu (CMenuPopup, src/menu3.cpp) draws a DISABLED item.
//
// The classic look is etched: the text (and an icon's mask, the submenu arrow) once in the 3D
// highlight colour shifted by one pixel, then in the 3D shadow colour on top. With the Dark
// palette both colours lie next to the menu background (70 / 26 on 45) - 1.46:1, unreadable. In
// Dark a disabled item is therefore drawn flat, once, in the palette's grey text colour - the
// same as the plug-ins' own dark menus (Markdown Viewer, Code Viewer, Git Client) - and on the
// selected row in the lighter inactive-caption text colour, readable on the selection colour.
// The Default theme (and High Contrast, which turns Dark off) keeps the etched code unchanged.
//
// Pure rules (no window state): the caller passes whether Dark is active and whether the item is
// the selected row; the result is an index into the theme's system colours (ThemeSysColor /
// ThemeSysColorBrush). Checked by saltests (TestDarkMenuDisabledLook511).

#include <windows.h>

// (the label remap at the end of this file is checked by TestDarkDisabledRadioLabel511)

// true: draw a disabled item flat in ThemeMenuDisabledInkIndex(); false: the classic etched look
inline bool ThemeMenuDisabledIsFlat(bool dark)
{
    return dark;
}

// the colour index of a flat disabled item's text, icon silhouette and submenu arrow
inline int ThemeMenuDisabledInkIndex(bool selected)
{
    return selected ? COLOR_INACTIVECAPTIONTEXT : COLOR_GRAYTEXT;
}

// Feature 511 (verification): a disabled classic radio button's label. Dark strips radio buttons to
// classic drawing (049), whose disabled label is etched with the REAL system colours: the text in
// COLOR_3DHILIGHT (white) shifted by one pixel, then in COLOR_3DSHADOW (#A0A0A0) - brighter than
// the enabled labels, so a disabled choice read as enabled. The etched text is drawn through a
// monochrome mask (DrawState DSS_DISABLED), so it consists of exactly those two colours; the
// remap turns the highlight copy into the face (it disappears) and the shadow copy into the grey
// text colour - the same flat look as a disabled menu item. Any other pixel is kept.
//   px, realHilight, realShadow: COLORREF values compared exactly; face, ink: the Dark colours.
inline COLORREF ThemeDisabledEtchRemap(COLORREF px, COLORREF realHilight, COLORREF realShadow,
                                       COLORREF face, COLORREF ink)
{
    if (realHilight == realShadow)
        return px; // degenerate system palette: cannot tell the two copies apart - keep
    if (px == realHilight)
        return face;
    if (px == realShadow)
        return ink;
    return px;
}

// Feature 512 (F-01): the submenu arrow of the plug-ins' and the viewers' own dark menus (owner-drawn
// items of native menus: Code View, MD View, Git Client, the core's internal viewer, File Comparator,
// Disk Map). The system draws its arrow after WM_DRAWITEM in black (1.52:1 on the dark face), so the
// owner draw paints the arrow itself in the row's text ink and clips the system's away. The ink is
// the ink of the row's text: normal COLOR_MENUTEXT, selected COLOR_HIGHLIGHTTEXT, disabled
// COLOR_GRAYTEXT and - where a menu highlights a disabled row - ThemeMenuDisabledInkIndex(true).
inline int ThemeMenuArrowInkIndex(bool disabled, bool selected)
{
    if (disabled)
        return ThemeMenuDisabledInkIndex(selected);
    return selected ? COLOR_HIGHLIGHTTEXT : COLOR_MENUTEXT;
}

// The arrow's box inside the item rectangle: a square of 'glyph' pixels (SM_CXMENUCHECK at the
// window's DPI - the size of the system's own arrow) at the right edge, 'rightPad' pixels in from it,
// centred vertically. An item narrower than the glyph gets a box clamped to the item's left edge.
inline RECT ThemeMenuArrowBox(const RECT& item, int glyph, int rightPad)
{
    RECT r;
    if (glyph < 0)
        glyph = 0;
    if (rightPad < 0)
        rightPad = 0;
    r.right = item.right - rightPad;
    r.left = r.right - glyph;
    if (r.left < item.left)
    {
        r.left = item.left;
        r.right = r.left + glyph;
    }
    int h = item.bottom - item.top;
    r.top = item.top + (h - glyph) / 2;
    r.bottom = r.top + glyph;
    return r;
}

// Feature 512 (F-04): a popup separator is the core's etched pair (src/menu3.cpp): one row
// COLOR_BTNSHADOW over one row COLOR_BTNHIGHLIGHT, the upper row one pixel above the item's middle.
// row 0 = the upper row, 1 = the lower row.
inline int ThemeMenuSeparatorInkIndex(int row)
{
    return row == 0 ? COLOR_BTNSHADOW : COLOR_BTNHIGHLIGHT;
}

// the y of the upper separator row in an item spanning [top, bottom)
inline int ThemeMenuSeparatorTop(int top, int bottom)
{
    int y = (top + bottom) / 2 - 1;
    return y < top ? top : y;
}

// Feature 512 (F-03, checker iteration 2): the right end of the 1-px row under a dark menu bar, in
// window coordinates. The row runs across the whole width inside the frame - a vertical scrollbar is
// non-client and lies outside the client rectangle, so a row cut at the client's right edge left a
// light 17-px segment over the scrollbar column. The frame is symmetric: the right border is as wide
// as the left one (clientLeft); a client wider than that (no border) keeps its own right edge.
inline int ThemeMenuBarLineRight(int clientLeft, int clientRight, int windowWidth)
{
    int right = windowWidth - clientLeft;
    return right > clientRight ? right : clientRight;
}
