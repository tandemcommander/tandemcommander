// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// panel550_tests.inc - feature 550: the calm panel of the Dark theme (src/common/themes_palette.h,
// src/common/themes_panel.h; values of the backlog item, specs/550-dark-calmer-panel/data-model.md).
// Included by saltests.cpp.

#include "themes_panel.h"
#include "salicondim.h"

// the blending of CIconList::DrawALPHA and AlphaBlend (src/iconlist.cpp): 'tint' CLR_NONE = a hidden item,
// CLR_DEFAULT = no state
static COLORREF Blend550(DWORD original, DWORD argb, COLORREF bk, COLORREF tint)
{
    int a = (int)(argb >> 24);
    if (tint == CLR_NONE)
        a /= 2;
    int c[3] = {(int)(argb >> 16) & 0xFF, (int)(argb >> 8) & 0xFF, (int)argb & 0xFF};
    const int b[3] = {GetRValue(bk), GetGValue(bk), GetBValue(bk)};
    const int t[3] = {GetRValue(tint), GetGValue(tint), GetBValue(tint)};
    for (int i = 0; i < 3; i++)
    {
        c[i] = c[i] * a / 255 + b[i] * (255 - a) / 255;
        if (tint != CLR_NONE && tint != CLR_DEFAULT && (original >> 24) > 127)
            c[i] = c[i] / 2 + t[i] / 2;
    }
    return RGB(c[0], c[1], c[2]);
}

static void TestCalmPanel550()
{
    COLORREF panel[DP_COUNT];
#define TP_FILL550(name, r, g, b) panel[DP_##name] = RGB(r, g, b);
    THEME_DARK_PANEL_COLORS(TP_FILL550)
#undef TP_FILL550
    COLORREF face = CLR_INVALID, btnText = CLR_INVALID;
#define TC_FILL550(idx, r, g, b) \
    if (idx == COLOR_BTNFACE) \
        face = RGB(r, g, b); \
    if (idx == COLOR_BTNTEXT) \
        btnText = RGB(r, g, b);
    THEME_DARK_SYSCOLORS(TC_FILL550)
#undef TC_FILL550

    // --- the palette: the number of entries and the values of the look
    CHECK(DP_COUNT == 34);
    const struct
    {
        int Index;
        COLORREF Color;
    } values[] = {
        {DP_ITEM_FG_NORMAL, RGB(200, 200, 200)}, {DP_ITEM_FG_FOCUSED, RGB(232, 232, 232)}, {DP_ITEM_FG_HIGHLIGHT, RGB(158, 158, 158)}, {DP_ITEM_FG_SELECTED, RGB(232, 108, 108)}, {DP_ITEM_FG_FOCSEL, RGB(244, 136, 136)}, {DP_FOCUS_ACTIVE_NORMAL, RGB(219, 219, 219)}, {DP_FOCUS_ACTIVE_SELECTED, RGB(232, 148, 148)}, {DP_ICON_BLEND_SELECTED, RGB(216, 104, 104)}, {DP_ICON_BLEND_FOCSEL, RGB(216, 80, 80)}, {DP_THUMBNAIL_FRAME_FOCUSED, RGB(219, 219, 219)}, {DP_THUMBNAIL_FRAME_SELECTED, RGB(232, 108, 108)},
        // unchanged
        {DP_ICON_BLEND_FOCUSED, RGB(128, 128, 128)}, {DP_ITEM_BK_NORMAL, RGB(32, 32, 32)}, {DP_ITEM_BK_SELECTED, RGB(32, 32, 32)}, {DP_ITEM_BK_FOCUSED, RGB(58, 58, 58)}, {DP_ITEM_BK_FOCSEL, RGB(58, 58, 58)}, {DP_ITEM_BK_HIGHLIGHT, RGB(48, 48, 48)}, {DP_HOT_PANEL, RGB(102, 178, 255)}, {DP_THUMBNAIL_FRAME_NORMAL, RGB(96, 96, 96)}, {DP_THUMBNAIL_FRAME_FOCSEL, RGB(200, 80, 80)}};
    for (const auto& v : values)
        CHECK(panel[v.Index] == v.Color);
    CHECK(btnText == RGB(240, 240, 240)); // shared by the whole program: not changed by the panel

    // --- contrast
    COLORREF avoid[3] = {panel[DP_ITEM_BK_SELECTED], panel[DP_ITEM_BK_FOCUSED], panel[DP_ITEM_BK_FOCSEL]};
    COLORREF tint = SalQFTint(panel[DP_ITEM_BK_NORMAL], panel[DP_ACTIVE_CAPTION_BK], panel[DP_ITEM_FG_NORMAL], avoid, 3);
    CHECK(tint == SalQFTint(panel[DP_ITEM_BK_NORMAL], panel[DP_ACTIVE_CAPTION_BK], RGB(240, 240, 240), avoid, 3)); // the tint did not move
    CHECK(ContrastRatio(THEME_DARK_PANEL_COLUMN, panel[DP_ITEM_BK_NORMAL]) >= 4.5);
    CHECK(ContrastRatio(panel[DP_ITEM_FG_HIGHLIGHT], panel[DP_ITEM_BK_HIGHLIGHT]) >= 4.5);
    CHECK(ContrastRatio(THEME_DARK_PANEL_COLUMN_TINTED, tint) >= 4.5);
    CHECK(ContrastRatio(panel[DP_ITEM_FG_NORMAL], tint) >= 4.5);
    CHECK(ContrastRatio(THEME_DARK_PANEL_CHROME, face) >= 4.5);
    CHECK(ContrastRatio(THEME_DARK_SORT_ARROW, face) >= 3.0);
    // the name is always read before the other columns
    CHECK(ContrastRatio(panel[DP_ITEM_FG_NORMAL], panel[DP_ITEM_BK_NORMAL]) > 1.5 * ContrastRatio(THEME_DARK_PANEL_COLUMN, panel[DP_ITEM_BK_NORMAL]));

    // --- one pixel of an icon: the check values of the item
    CHECK(THEME_DARK_ICON_SATURATION == 205 && THEME_DARK_ICON_OPACITY == 210);
    const struct
    {
        DWORD In, Out;
        COLORREF OnBk;
    } px[] = {
#define ARGB550(r, g, b, a) ((DWORD)(a) << 24 | (DWORD)(r) << 16 | (DWORD)(g) << 8 | (DWORD)(b))
        {ARGB550(255, 217, 110, 255), ARGB550(247, 218, 132, 209), RGB(207, 183, 113)},
        {ARGB550(244, 178, 8, 255), ARGB550(231, 179, 43, 209), RGB(194, 151, 40)},
        {ARGB550(250, 250, 250, 255), ARGB550(251, 251, 251, 209), RGB(210, 210, 210)},
        {ARGB550(98, 171, 245, 255), ARGB550(111, 169, 228, 209), RGB(95, 143, 191)},
        {ARGB550(0, 0, 0, 255), ARGB550(0, 0, 0, 209), RGB(5, 5, 5)},
        {ARGB550(255, 217, 110, 128), ARGB550(247, 218, 132, 105), RGB(119, 107, 72)},
        {ARGB550(255, 255, 255, 0), ARGB550(255, 255, 255, 0), RGB(32, 32, 32)}};
#undef ARGB550
    COLORREF bk = panel[DP_ITEM_BK_NORMAL];
    for (const auto& p : px)
    {
        CHECK(ThemeDarkDimIconPixel(p.In) == p.Out);
        CHECK(Blend550(p.In, ThemeDarkDimIconPixel(p.In), bk, CLR_DEFAULT) == p.OnBk);
    }
    DWORD folder = px[0].In, dim = ThemeDarkDimIconPixel(folder);
    CHECK(Blend550(folder, dim, bk, panel[DP_ICON_BLEND_FOCUSED]) == RGB(167, 155, 120));
    CHECK(Blend550(folder, dim, bk, panel[DP_ICON_BLEND_SELECTED]) == RGB(211, 143, 108));
    CHECK(Blend550(folder, dim, bk, panel[DP_ICON_BLEND_FOCSEL]) == RGB(211, 131, 96));
    CHECK(Blend550(folder, dim, bk, CLR_NONE) == RGB(118, 106, 71));
    // half transparent: dimming takes alpha 128 below 128, the item is tinted all the same
    CHECK((ThemeDarkDimIconPixel(px[5].In) >> 24) < 128);
    CHECK(Blend550(px[5].In, ThemeDarkDimIconPixel(px[5].In), bk, RGB(128, 128, 128)) != px[5].OnBk);
    for (int a = 0; a <= 255; a++) // never more opaque than before, never lost
    {
        int out = (int)(ThemeDarkDimIconPixel((DWORD)a << 24 | 0x808080) >> 24);
        CHECK(out <= a && (a < 2 || out > 0));
    }

    // --- the drawing of four pixels at a time gives what the plain calculation gives: every colour whose channels
    // are of a grid with both ends, every alpha, several backgrounds; then every length of a row
    {
        static DWORD in[256], out[257];
        const COLORREF bks[] = {bk, tint, RGB(0, 0, 0), RGB(255, 255, 255), RGB(1, 254, 127)};
        long long wrong = 0;
        for (COLORREF rowBk : bks)
            for (int r = 0; r <= 255; r += 15)
                for (int g = 0; g <= 255; g += 15)
                    for (int b = 0; b <= 255; b += 15)
                    {
                        for (int a = 0; a < 256; a++) // neighbours differ also in colour
                            in[a] = (DWORD)a << 24 | (DWORD)r << 16 | (DWORD)(g ^ (a & 3)) << 8 | (DWORD)b;
                        SalDrawDimmedIconRow(out, in, 256, rowBk);
                        for (int a = 0; a < 256; a++)
                            if (out[a] != (DWORD)SalDimIconPixelOnBk(in[a], rowBk))
                                wrong++;
                    }
        CHECK(wrong == 0);
        for (const auto& p : px)
        {
            DWORD c = SalDimIconPixelOnBk(p.In, bk);
            CHECK(RGB((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF) == p.OnBk && (c >> 24) == 0);
        }
        for (int count = 0; count <= 33; count++) // nothing behind the row is written
        {
            for (int i = 0; i < 257; i++)
                out[i] = 0x12345678;
            SalDrawDimmedIconRow(out, in + 200, count, bk);
            for (int i = 0; i < count; i++)
                CHECK(out[i] == SalDimIconPixelOnBk(in[200 + i], bk));
            CHECK(out[count] == 0x12345678);
        }
    }

    // --- the colour of a column: every row of the rules, without and with Ext
    // Dimmed, FullRowSelect, Highlighted, NameIsPlain, Tinted, MaskOwnNormalFg, MaskOwnHighlightFg
    const struct
    {
        CPanelColumnRow Row;
        CPanelColumnInk Column, Ext;
    } rows[] = {
        // Dark, FullRowSelect off
        {{true, false, false, true, false, false, false}, pciDim, pciNormal},            // ordinary
        {{true, false, false, false, false, false, false}, pciDim, pciNormal},           // selected; the cursor with FullRowHighlight off
        {{true, false, true, false, false, false, false}, pciHighlightBase, pciNormal},  // the cursor
        {{true, false, false, true, true, false, false}, pciDimTinted, pciNormal},       // quick search
        {{true, false, true, false, true, false, false}, pciHighlightBase, pciNormal},   // quick search, the cursor
        {{true, false, false, true, false, true, false}, pciNormal, pciNormal},          // a mask with its own colour
        {{true, false, true, false, false, true, false}, pciHighlight, pciHighlight},    // ... under the cursor
        {{true, false, true, false, false, false, true}, pciHighlight, pciHighlight},    // a mask with its own HighlightFg
        {{true, false, false, true, false, false, true}, pciDim, pciNormal},             // ... away from the cursor
        {{true, false, false, true, true, true, false}, pciNormal, pciNormal},           // a mask wins over the tint
        // Dark, FullRowSelect on
        {{true, true, false, true, false, false, false}, pciDim, pciAsName},             // ordinary
        {{true, true, false, false, false, false, false}, pciAsName, pciAsName},         // cursor, selected or hot
        {{true, true, true, false, false, false, false}, pciAsName, pciAsName},          // the cursor with FullRowHighlight on
        {{true, true, false, true, true, false, false}, pciDimTinted, pciAsName},        // quick search
        {{true, true, false, true, false, true, false}, pciAsName, pciAsName},           // a mask with its own colour
        // the Default theme, High Contrast, a dragged item: as before the feature
        {{false, false, false, true, false, false, false}, pciNormal, pciNormal},
        {{false, false, true, false, false, false, false}, pciHighlight, pciHighlight},
        {{false, false, true, false, true, true, true}, pciHighlight, pciHighlight},
        {{false, false, false, true, true, true, false}, pciNormal, pciNormal},
        {{false, true, false, true, false, false, false}, pciAsName, pciAsName},
        {{false, true, true, false, true, false, false}, pciAsName, pciAsName},
    };
    for (const auto& r : rows)
    {
        CHECK(PanelColumnInk(r.Row, false) == r.Column);
        CHECK(PanelColumnInk(r.Row, true) == r.Ext);
    }
}
