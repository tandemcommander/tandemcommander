// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saluitext.h (feature 570)
//
// The rule of the interface font, without a call of Windows: how high a text of the interface may be, which size
// a dialog gets, and where a dialog template keeps its font. Contract: specs/570-segoe-ui-text-size/contracts/ui-font.md.
// C and C++ (the self-extractor of 7-Zip is C); its use in a running program is saluifont.h; saltests checks it.
//
// Windows puts the text size of the user (Settings, Accessibility, 100 to 225 %) into its own fonts, so the size is
// read from them. The program follows it up to 150 %.
//
//*****************************************************************************

#include <windows.h>
#include <string.h>

#define SAL_UI_FACE L"Segoe UI"
#define SAL_UI_POINTS_NORMAL 9 // the text of a dialog at a text size of 100 %, also what the templates say
#define SAL_UI_POINTS_MAX 13   // at 150 % (13.5): a template takes whole points
#define SAL_UI_POINTS_MIN 7    // for a dialog that does not fit its screen with more
#define SAL_UI_EIGHT_POINTS_DPI 144 // below it 8 points have letters too wide for their dialog units: every third text would be cut
#define SAL_UI_MAX_PIXELS 18   // the highest font at 96 DPI: 150 % of 12 pixels

// 'value' * 'num' / 'den' rounded to the nearest, a half up; 'value' is not negative
static __inline int SalUiScale(int value, int num, int den)
{
    return den > 0 ? (int)(((__int64)value * num * 2 + den) / ((__int64)den * 2)) : value;
}

// the height of a LOGFONT (negative = of the letters, positive = of the line, 4/3 of it) not above the maximum
static __inline int SalUiLimitHeight(int height, int dpi)
{
    int max = SalUiScale(SAL_UI_MAX_PIXELS, dpi > 0 ? dpi : 96, 96);
    if (height < 0)
        return -height > max ? -max : height;
    return height > max * 4 / 3 ? max * 4 / 3 : height;
}

// the points a dialog should have when the message font of Windows is 'height' high at 'dpi': the nearest whole ones, a
// half down (23 pixels at 144 DPI are 11.5; 125 % gives 11 points in every scaling)
static __inline int SalUiDialogPointsOf(int height, int dpi)
{
    int points, d = dpi > 0 ? dpi : 96;
    height = height < 0 ? -height : height * 3 / 4;
    points = (height * 72 * 2 + d - 1) / (d * 2);
    return points < SAL_UI_POINTS_NORMAL ? SAL_UI_POINTS_NORMAL : points > SAL_UI_POINTS_MAX ? SAL_UI_POINTS_MAX
                                                                                              : points;
}

// the next smaller points for a dialog that does not fit its screen (tools/translate/fit.py measures the same sizes)
static __inline int SalUiNextPoints(int points, int dpi)
{
    points--;
    return points == 8 && dpi < SAL_UI_EIGHT_POINTS_DPI ? 7 : points;
}

// the height of the letters Windows gives a template of 'points' points
static __inline int SalUiPointsToPixels(int points, int dpi)
{
    return SalUiScale(points, dpi > 0 ? dpi : 96, 72);
}

// what a dialog template says about its font and size
typedef struct
{
    DWORD Style, ExStyle;
    int Items;        // number of controls
    int Cx, Cy;       // dialog units
    int Extended;     // DLGTEMPLATEEX
    size_t PointsPos; // where the points are, in WORDs; 0 = the template sets no font
    size_t FacePos;   // the name of the font
    size_t FaceLen;   // its length without the terminator
} CSalUiTemplateInfo;

// the position behind a menu, class or title that starts at 'i'; 0 = beyond the end
static __inline size_t SalUiTemplateField(const WORD* w, size_t count, size_t i, int mayBeID)
{
    if (i >= count)
        return 0;
    if (mayBeID && w[i] == 0xFFFF)
        return i + 2 <= count ? i + 2 : 0;
    while (i < count && w[i] != 0)
        i++;
    return i < count ? i + 1 : 0;
}

// reads the head of a template of at most 'size' bytes; FALSE = damaged
static __inline BOOL SalUiReadTemplate(const void* data, size_t size, CSalUiTemplateInfo* info)
{
    const WORD* w = (const WORD*)data;
    size_t count = size / sizeof(WORD), i;
    int field;
    memset(info, 0, sizeof(*info));
    if (w == NULL || count < 9)
        return FALSE;
    info->Extended = w[0] == 1 && w[1] == 0xFFFF;
    if (info->Extended && count < 13)
        return FALSE;
    memcpy(info->Extended ? &info->ExStyle : &info->Style, w + (info->Extended ? 4 : 0), sizeof(DWORD));
    memcpy(info->Extended ? &info->Style : &info->ExStyle, w + (info->Extended ? 6 : 2), sizeof(DWORD));
    i = info->Extended ? 8 : 4;
    info->Items = w[i];
    info->Cx = (short)w[i + 3];
    info->Cy = (short)w[i + 4];
    i += 5;
    for (field = 0; field < 3; field++) // menu, class, title
    {
        i = SalUiTemplateField(w, count, i, field < 2);
        if (i == 0)
            return FALSE;
    }
    if ((info->Style & DS_SETFONT) == 0)
        return TRUE;
    info->PointsPos = i;
    info->FacePos = i + (info->Extended ? 3 : 1);
    i = SalUiTemplateField(w, count, info->FacePos, 0);
    if (i == 0)
        return FALSE;
    info->FaceLen = i - 1 - info->FacePos;
    return TRUE;
}

// TRUE = the template is written in the interface font: only such a one is made larger or smaller, a template of
// somebody else keeps what it says
static __inline BOOL SalUiTemplateIsOurs(const void* data, const CSalUiTemplateInfo* info)
{
    return info->PointsPos != 0 && info->FaceLen == sizeof(SAL_UI_FACE) / sizeof(WCHAR) - 1 &&
           _wcsnicmp((const WCHAR*)data + info->FacePos, SAL_UI_FACE, info->FaceLen) == 0;
}

// the bytes of a whole template with its controls, 0 = damaged, longer than 'size', or a control with creation data
static __inline size_t SalUiTemplateBytes(const void* data, size_t size)
{
    const WORD* w = (const WORD*)data;
    size_t count = size / sizeof(WORD), i;
    CSalUiTemplateInfo info;
    int item;
    if (!SalUiReadTemplate(data, size, &info) || info.PointsPos == 0)
        return 0;
    i = info.FacePos + info.FaceLen + 1;
    for (item = 0; item < info.Items; item++)
    {
        i = (i + 1) & ~(size_t)1;        // a control starts at a DWORD
        i += info.Extended ? 12 : 9;     // its fixed part
        i = SalUiTemplateField(w, count, i, 1); // class
        i = i != 0 ? SalUiTemplateField(w, count, i, 1) : 0; // text
        if (i == 0 || i >= count || w[i] != 0)
            return 0;
        i++;
    }
    return i * sizeof(WORD);
}

// writes the interface font of 'points' points into a template in memory; for one of Windows (the frame of a property
// sheet), whose font has a name at least as long, so that nothing grows. FALSE = left as it was
static __inline BOOL SalUiTemplateSetFont(void* data, size_t size, int points)
{
    WORD* w = (WORD*)data;
    const size_t faceLen = sizeof(SAL_UI_FACE) / sizeof(WCHAR) - 1;
    size_t bytes = SalUiTemplateBytes(data, size), from, to;
    CSalUiTemplateInfo info;
    if (bytes == 0 || !SalUiReadTemplate(data, size, &info) || info.FaceLen < faceLen)
        return FALSE;
    from = (info.FacePos + info.FaceLen + 1 + 1) & ~(size_t)1;
    to = (info.FacePos + faceLen + 1 + 1) & ~(size_t)1;
    w[info.PointsPos] = (WORD)points;
    memcpy(w + info.FacePos, SAL_UI_FACE, (faceLen + 1) * sizeof(WCHAR));
    if (info.Items > 0 && to != from)
    {
        w[to - 1] = 0; // the padding, or the end of the name
        memmove(w + to, w + from, bytes - from * sizeof(WORD));
    }
    return TRUE;
}
