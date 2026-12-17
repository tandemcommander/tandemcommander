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
