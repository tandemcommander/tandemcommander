// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcui.cpp - palette, fonts, icons and painting helpers of the Git window (research 04 Rec2, F6).

#include "precomp.h"
#include "gcui.h"

#include <gdiplus.h>

#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#pragma warning(push)
#pragma warning(disable : 4244 4456 4701 4702 4100 4189)
#include "nanosvg.h"
#include "nanosvgrast.h"
#include "../../common/salsvgpixels.h"
#pragma warning(pop)

// ---------------------------------------------------------------------------
// palette

static SRWLOCK GcPalLock = SRWLOCK_INIT;
static CGcPalette GcPalette;
static bool GcPaletteValid = false;

static bool GcHighContrastOn()
{
    HIGHCONTRASTW hc = {sizeof(hc)};
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
}

CGcTheme GcCurrentTheme()
{
    if (GcHighContrastOn())
        return gctHighContrast;
    return SalamanderGeneral->IsDarkThemeActive() ? gctDark : gctLight;
}

static void GcBuildPalette(CGcPalette& p)
{
    p.Theme = GcCurrentTheme();
    if (p.Theme == gctHighContrast)
    {
        COLORREF win = GetSysColor(COLOR_WINDOW), txt = GetSysColor(COLOR_WINDOWTEXT);
        COLORREF face = GetSysColor(COLOR_BTNFACE), btnTxt = GetSysColor(COLOR_BTNTEXT);
        COLORREF hl = GetSysColor(COLOR_HIGHLIGHT), hlt = GetSysColor(COLOR_HIGHLIGHTTEXT);
        COLORREF gray = GetSysColor(COLOR_GRAYTEXT);
        p.BgContent = p.BgCode = p.BgSidebar = p.BgInput = win;
        p.BgChrome = face;
        p.Line = txt;
        p.Text = txt;
        p.Text2 = SalGitContrast((uint32_t)gray, (uint32_t)win) >= 4.5 ? gray : txt;
        p.Section = txt;
        p.SelFocusBg = p.SelNoFocusBg = hl;
        p.SelFocusFg = p.SelNoFocusFg = hlt;
        p.Hover = win;
        p.Link = GetSysColor(COLOR_HOTLIGHT);
        p.FocusRing = txt;
        p.TbHot = p.TbPressed = hl;
        p.TbDisabledText = gray;
        p.TbDisabledIcon = gray;
        p.InputBorder = txt;
        p.Accent = hl;
        p.Placeholder = p.Text2;
        for (COLORREF& c : p.Lanes)
            c = txt;
        for (CGcChipColors& c : p.Chips)
            c = {win, txt, txt};
        p.Chips[gchHead] = {hl, hlt, hl};
        for (COLORREF& c : p.Tiles)
            c = txt;
        p.TileGlyph = win;
        p.DiffText = txt;
        p.DiffCtxBg = p.DiffAddBg = p.DiffDelBg = p.DiffNumBg = p.DiffNumAddBg = p.DiffNumDelBg = win;
        p.DiffAddWord = p.DiffDelWord = hl;
        p.DiffWordText = hlt;
        p.DiffHunkFg = txt;
        p.DiffHunkBg = face;
        p.DiffNumFg = txt;
        p.DiffAddMark = p.DiffDelMark = txt;
        for (int i = 0; i < gbkCount; i++)
        {
            p.BannerBg[i] = GetSysColor(COLOR_INFOBK);
            p.BannerIcon[i] = GetSysColor(COLOR_INFOTEXT);
        }
        p.BannerText = GetSysColor(COLOR_INFOTEXT);
        p.Ahead = p.Behind = {win, txt, txt};
        p.Warning = p.Error = txt;
        return;
    }
    if (p.Theme == gctDark)
    {
        p.BgContent = RGB(0x20, 0x20, 0x20);
        p.BgCode = RGB(0x1E, 0x1E, 0x1E);
        p.BgSidebar = RGB(0x26, 0x26, 0x26);
        p.BgChrome = RGB(0x2D, 0x2D, 0x2D);
        p.BgInput = RGB(0x38, 0x38, 0x38);
        p.Line = RGB(0x46, 0x46, 0x46);
        p.Text = RGB(0xF0, 0xF0, 0xF0);
        p.Text2 = RGB(0x96, 0x96, 0x96);
        p.Section = RGB(0xA8, 0xA8, 0xA8);
        p.SelFocusBg = RGB(0x26, 0x4F, 0x78);
        p.SelFocusFg = RGB(0xFF, 0xFF, 0xFF);
        p.SelNoFocusBg = RGB(0x37, 0x37, 0x3D);
        p.SelNoFocusFg = RGB(0xF0, 0xF0, 0xF0);
        p.Hover = RGB(0x30, 0x30, 0x30);
        p.Link = RGB(0x66, 0xB2, 0xFF);
        p.FocusRing = RGB(0xF0, 0xF0, 0xF0);
        p.TbHot = RGB(0x3D, 0x3D, 0x3D);
        p.TbPressed = RGB(0x4A, 0x4A, 0x4A);
        p.TbDisabledText = RGB(0x8C, 0x8C, 0x8C);
        p.TbDisabledIcon = RGB(0x8C, 0x8C, 0x8C);
        p.InputBorder = RGB(0x9B, 0x9B, 0x9B);
        p.Accent = RGB(0x4C, 0xC2, 0xFF);
        p.Placeholder = RGB(0xA0, 0xA0, 0xA0); // 4.6:1 on the input fill 383838
        const COLORREF lanes[10] = {RGB(0x4F, 0xA3, 0xF7), RGB(0xE6, 0x7C, 0xDA), RGB(0x54, 0xC2, 0x4F), RGB(0xF7, 0x89, 0x4A),
                                    RGB(0xB4, 0x9B, 0xF0), RGB(0x3C, 0xC6, 0xC9), RGB(0xFF, 0x6B, 0x6B), RGB(0xD6, 0xAE, 0x2E),
                                    RGB(0x8D, 0xA2, 0xFF), RGB(0xFF, 0x6F, 0xB5)};
        memcpy(p.Lanes, lanes, sizeof(lanes));
        p.Chips[gchLocal] = {RGB(0x1B, 0x3A, 0x5C), RGB(0xA9, 0xD3, 0xFF), RGB(0x4A, 0x90, 0xD9)};
        p.Chips[gchHead] = {RGB(0x1F, 0x6F, 0xBF), RGB(0xFF, 0xFF, 0xFF), RGB(0x1F, 0x6F, 0xBF)};
        p.Chips[gchRemote] = {RGB(0x3A, 0x3A, 0x3A), RGB(0xD6, 0xD6, 0xD6), RGB(0x7A, 0x7A, 0x7A)};
        p.Chips[gchTag] = {RGB(0x3D, 0x35, 0x14), RGB(0xF2, 0xD1, 0x6B), RGB(0xA8, 0x8B, 0x1C)};
        p.Chips[gchStash] = {RGB(0x3A, 0x2E, 0x55), RGB(0xD4, 0xBF, 0xFF), RGB(0x90, 0x70, 0xD8)};
        p.Chips[gchDetached] = {RGB(0x4A, 0x1F, 0x22), RGB(0xFF, 0xA8, 0xAB), RGB(0xD9, 0x52, 0x5A)};
        const COLORREF tiles[gtiCount] = {RGB(0x6C, 0xCB, 0x5F), RGB(0xF7, 0xA3, 0x5C), RGB(0xFF, 0x7A, 0x7A),
                                          RGB(0x62, 0xAB, 0xF5), RGB(0x3C, 0xC6, 0xC9), RGB(0xC3, 0xA3, 0xFF),
                                          RGB(0xA0, 0xA0, 0xA0), RGB(0xFF, 0x8C, 0x5A), RGB(0xD6, 0xAE, 0x2E)};
        memcpy(p.Tiles, tiles, sizeof(tiles));
        p.TileGlyph = RGB(0x1E, 0x1E, 0x1E);
        p.DiffText = RGB(0xD4, 0xD4, 0xD4);
        p.DiffWordText = RGB(0xE8, 0xE8, 0xE8);
        p.DiffCtxBg = RGB(0x1E, 0x1E, 0x1E);
        p.DiffAddBg = RGB(0x1D, 0x33, 0x24);
        p.DiffAddWord = RGB(0x2C, 0x5A, 0x39);
        p.DiffDelBg = RGB(0x3D, 0x21, 0x24);
        p.DiffDelWord = RGB(0x6E, 0x2E, 0x34);
        p.DiffHunkFg = RGB(0x9C, 0xC9, 0xFF);
        p.DiffHunkBg = RGB(0x1D, 0x2D, 0x44);
        p.DiffNumFg = RGB(0x93, 0x93, 0x93);
        p.DiffNumBg = RGB(0x25, 0x25, 0x26);
        p.DiffNumAddBg = RGB(0x1A, 0x2B, 0x1F);
        p.DiffNumDelBg = RGB(0x33, 0x20, 0x1F);
        p.DiffAddMark = RGB(0x7E, 0xE2, 0xA0);
        p.DiffDelMark = RGB(0xFF, 0x94, 0x92);
        p.BannerBg[gbkWarning] = RGB(0x43, 0x35, 0x19);
        p.BannerBg[gbkError] = RGB(0x44, 0x27, 0x26);
        p.BannerBg[gbkSuccess] = RGB(0x39, 0x3D, 0x1B);
        p.BannerBg[gbkInfo] = RGB(0x1F, 0x30, 0x48);
        p.BannerIcon[gbkWarning] = RGB(0xFC, 0xE1, 0x00);
        p.BannerIcon[gbkError] = RGB(0xF1, 0x70, 0x7B);
        p.BannerIcon[gbkSuccess] = RGB(0x6C, 0xCB, 0x5F);
        p.BannerIcon[gbkInfo] = RGB(0x62, 0xAB, 0xF5);
        p.BannerText = RGB(0xF3, 0xF2, 0xF1);
        p.Ahead = {RGB(0x1B, 0x3A, 0x5C), RGB(0xA9, 0xD3, 0xFF), RGB(0x1B, 0x3A, 0x5C)};
        p.Behind = {RGB(0x45, 0x30, 0x0F), RGB(0xF5, 0xC0, 0x7A), RGB(0x45, 0x30, 0x0F)};
        p.Warning = RGB(0xF5, 0xC0, 0x7A);
        p.Error = RGB(0xFF, 0x7A, 0x7A);
        return;
    }
    // Light: system slots where Windows has them (Rec2)
    p.BgContent = SalamanderGeneral->GetThemeSysColor(COLOR_WINDOW);
    p.BgCode = p.BgContent;
    p.BgSidebar = RGB(0xF7, 0xF7, 0xF7);
    p.BgChrome = SalamanderGeneral->GetThemeSysColor(COLOR_BTNFACE);
    p.BgInput = p.BgContent;
    p.Line = RGB(0xD1, 0xD1, 0xD1);
    p.Text = SalamanderGeneral->GetThemeSysColor(COLOR_WINDOWTEXT);
    p.Text2 = RGB(0x6D, 0x6D, 0x6D);
    p.Section = RGB(0x5C, 0x5C, 0x5C);
    p.SelFocusBg = RGB(0x00, 0x78, 0xD7);
    p.SelFocusFg = RGB(0xFF, 0xFF, 0xFF);
    p.SelNoFocusBg = RGB(0xCC, 0xE4, 0xF7);
    p.SelNoFocusFg = RGB(0x00, 0x00, 0x00);
    p.Hover = RGB(0xE5, 0xF3, 0xFF);
    p.Link = RGB(0x00, 0x66, 0xCC);
    p.FocusRing = RGB(0x00, 0x00, 0x00);
    p.TbHot = RGB(0xE1, 0xE1, 0xE1);
    p.TbPressed = RGB(0xD2, 0xD2, 0xD2);
    p.TbDisabledText = RGB(0x6D, 0x6D, 0x6D);
    p.TbDisabledIcon = RGB(0xA0, 0xA0, 0xA0); // the outline alone, clearly lighter than an enabled icon (455)
    p.InputBorder = RGB(0xD1, 0xD1, 0xD1);
    p.Accent = RGB(0x00, 0x67, 0xC0);
    p.Placeholder = RGB(0x6D, 0x6D, 0x6D);
    const COLORREF lanes[10] = {RGB(0x0F, 0x6C, 0xBD), RGB(0xB4, 0x00, 0x9E), RGB(0x0E, 0x7A, 0x0D), RGB(0xC4, 0x3E, 0x00),
                                RGB(0x6B, 0x48, 0xC8), RGB(0x00, 0x77, 0x7A), RGB(0xC5, 0x0F, 0x1F), RGB(0x8A, 0x63, 0x00),
                                RGB(0x3B, 0x57, 0xD4), RGB(0xBF, 0x00, 0x77)};
    memcpy(p.Lanes, lanes, sizeof(lanes));
    p.Chips[gchLocal] = {RGB(0xDC, 0xEB, 0xFA), RGB(0x0F, 0x54, 0x8C), RGB(0x0F, 0x6C, 0xBD)};
    p.Chips[gchHead] = {RGB(0x0F, 0x6C, 0xBD), RGB(0xFF, 0xFF, 0xFF), RGB(0x0F, 0x6C, 0xBD)};
    p.Chips[gchRemote] = {RGB(0xEB, 0xEB, 0xEB), RGB(0x42, 0x42, 0x42), RGB(0x8A, 0x8A, 0x8A)};
    p.Chips[gchTag] = {RGB(0xFF, 0xF4, 0xCE), RGB(0x5C, 0x43, 0x00), RGB(0xB0, 0x8B, 0x00)};
    p.Chips[gchStash] = {RGB(0xEF, 0xE6, 0xFB), RGB(0x5B, 0x2C, 0x9E), RGB(0x7A, 0x3F, 0xC8)};
    p.Chips[gchDetached] = {RGB(0xFD, 0xE7, 0xE9), RGB(0xA4, 0x26, 0x2C), RGB(0xC5, 0x0F, 0x1F)};
    const COLORREF tiles[gtiCount] = {RGB(0x10, 0x7C, 0x10), RGB(0xBC, 0x4B, 0x09), RGB(0xC5, 0x0F, 0x1F),
                                      RGB(0x0F, 0x6C, 0xBD), RGB(0x00, 0x77, 0x7A), RGB(0x7A, 0x3F, 0xC8),
                                      RGB(0x70, 0x70, 0x70), RGB(0xDA, 0x3B, 0x01), RGB(0x8A, 0x63, 0x00)};
    memcpy(p.Tiles, tiles, sizeof(tiles));
    p.TileGlyph = RGB(0xFF, 0xFF, 0xFF);
    p.DiffText = RGB(0x1F, 0x1F, 0x1F);
    p.DiffWordText = RGB(0x1F, 0x1F, 0x1F);
    p.DiffCtxBg = RGB(0xFF, 0xFF, 0xFF);
    p.DiffAddBg = RGB(0xE6, 0xFF, 0xEC);
    p.DiffAddWord = RGB(0xAB, 0xF2, 0xBC);
    p.DiffDelBg = RGB(0xFF, 0xEB, 0xE9);
    p.DiffDelWord = RGB(0xFF, 0xC0, 0xBA);
    p.DiffHunkFg = RGB(0x05, 0x50, 0xAE);
    p.DiffHunkBg = RGB(0xDD, 0xF4, 0xFF);
    p.DiffNumFg = RGB(0x57, 0x60, 0x6A);
    p.DiffNumBg = RGB(0xF6, 0xF8, 0xFA);
    p.DiffNumAddBg = RGB(0xD1, 0xF8, 0xD9);
    p.DiffNumDelBg = RGB(0xFF, 0xD7, 0xD5);
    p.DiffAddMark = RGB(0x11, 0x63, 0x29);
    p.DiffDelMark = RGB(0x82, 0x07, 0x1E);
    p.BannerBg[gbkWarning] = RGB(0xFF, 0xF4, 0xCE);
    p.BannerBg[gbkError] = RGB(0xFD, 0xE7, 0xE9);
    p.BannerBg[gbkSuccess] = RGB(0xDF, 0xF6, 0xDD);
    p.BannerBg[gbkInfo] = RGB(0xEB, 0xF3, 0xFC);
    p.BannerIcon[gbkWarning] = RGB(0x8A, 0x61, 0x00);
    p.BannerIcon[gbkError] = RGB(0xA8, 0x00, 0x00);
    p.BannerIcon[gbkSuccess] = RGB(0x10, 0x7C, 0x10);
    p.BannerIcon[gbkInfo] = RGB(0x0F, 0x6C, 0xBD);
    p.BannerText = RGB(0x1F, 0x1F, 0x1F);
    p.Ahead = {RGB(0xDC, 0xEB, 0xFA), RGB(0x0F, 0x54, 0x8C), RGB(0xDC, 0xEB, 0xFA)};
    p.Behind = {RGB(0xFD, 0xEB, 0xD3), RGB(0x8A, 0x4B, 0x00), RGB(0xFD, 0xEB, 0xD3)};
    p.Warning = RGB(0x8A, 0x4B, 0x00);
    p.Error = RGB(0xC5, 0x0F, 0x1F);
}

const CGcPalette& GcPal()
{
    AcquireSRWLockShared(&GcPalLock);
    bool valid = GcPaletteValid;
    ReleaseSRWLockShared(&GcPalLock);
    if (!valid)
        GcPaletteRebuild();
    return GcPalette; // rebuilt only on the theme change; windows repaint after it
}

void GcPaletteRebuild()
{
    CGcPalette p;
    GcBuildPalette(p);
    AcquireSRWLockExclusive(&GcPalLock);
    GcPalette = p;
    GcPaletteValid = true;
    ReleaseSRWLockExclusive(&GcPalLock);
}

// ---------------------------------------------------------------------------
// fonts

static CRITICAL_SECTION GcFontsCS;
static bool GcFontsCSReady = false;
static std::map<UINT, CGcFonts*>* GcFontsByDpi = nullptr;

struct CGcUiLife
{
    CGcUiLife()
    {
        InitializeCriticalSection(&GcFontsCS);
        GcFontsCSReady = true;
    }
    ~CGcUiLife()
    {
        if (GcFontsByDpi != nullptr)
        {
            for (auto& e : *GcFontsByDpi)
            {
                HFONT fs[] = {e.second->Normal, e.second->Bold, e.second->Small, e.second->Mono, e.second->MonoBold, e.second->Big};
                for (HFONT f : fs)
                    if (f != NULL)
                        DeleteObject(f);
                delete e.second;
            }
            delete GcFontsByDpi;
            GcFontsByDpi = nullptr;
        }
        GcFontsCSReady = false;
        DeleteCriticalSection(&GcFontsCS);
    }
} GcUiLife;

static UINT GcFontsGeneration = 0; // under GcFontsCS, as the size the fonts were made for (at 96 DPI)
static LONG GcFontsSize = 0;

static LONG GcFontsWindowsSize()
{
    NONCLIENTMETRICSW ncm;
    return SalUiGetNonClientMetricsW(&ncm, 96) ? ncm.lfMessageFont.lfHeight : 0;
}

UINT GcFontsRefresh()
{
    LONG size = GcFontsWindowsSize();
    EnterCriticalSection(&GcFontsCS);
    if (GcFontsSize != 0 && size != 0 && size != GcFontsSize)
    {
        GcFontsGeneration++;
        GcFontsSize = size;
    }
    UINT ret = GcFontsGeneration;
    LeaveCriticalSection(&GcFontsCS);
    return ret;
}

const CGcFonts& GcFonts(UINT dpi, int points)
{
    if (dpi < 48)
        dpi = 96;
    EnterCriticalSection(&GcFontsCS);
    if (GcFontsByDpi == nullptr)
    {
        GcFontsByDpi = new std::map<UINT, CGcFonts*>;
        GcFontsSize = GcFontsWindowsSize();
    }
    // feature 570: a change of the text size of Windows makes new fonts; the former ones stay, a window may draw with them
    const UINT key = dpi % 0x1000 + points * 0x1000 + GcFontsGeneration * 0x10000; // (points: at most SAL_UI_POINTS_MAX)
    auto it = GcFontsByDpi->find(key);
    if (it != GcFontsByDpi->end())
    {
        const CGcFonts& f = *it->second;
        LeaveCriticalSection(&GcFontsCS);
        return f;
    }
    CGcFonts* f = new CGcFonts;
    f->Dpi = dpi;
    NONCLIENTMETRICSW ncm;
    LOGFONTW lf = points == 0 && SalUiGetNonClientMetricsW(&ncm, (int)dpi) ? ncm.lfMessageFont
                                                                             : SalUiLogFont(points != 0 ? points : SAL_UI_POINTS_NORMAL, (int)dpi);
    lf.lfQuality = CLEARTYPE_QUALITY;
    f->Normal = CreateFontIndirectW(&lf);
    LOGFONTW b = lf;
    b.lfWeight = FW_BOLD;
    f->Bold = CreateFontIndirectW(&b);
    LOGFONTW s = lf;
    s.lfWeight = FW_SEMIBOLD;
    s.lfHeight = lf.lfHeight < 0 ? lf.lfHeight + MulDiv(1, (int)dpi, 96) : lf.lfHeight;
    f->Small = CreateFontIndirectW(&s);
    LOGFONTW big = lf;
    big.lfHeight = lf.lfHeight * 3 / 2;
    big.lfWeight = FW_SEMIBOLD;
    f->Big = CreateFontIndirectW(&big);
    LOGFONTW m;
    memset(&m, 0, sizeof(m));
    m.lfHeight = lf.lfHeight < 0 ? MulDiv(lf.lfHeight, 10, 9) : -MulDiv(10, (int)dpi, 72); // follows the text size too
    m.lfCharSet = DEFAULT_CHARSET;
    m.lfQuality = CLEARTYPE_QUALITY;
    m.lfPitchAndFamily = FIXED_PITCH | FF_MODERN;
    wcscpy_s(m.lfFaceName, L"Consolas");
    f->Mono = CreateFontIndirectW(&m);
    m.lfWeight = FW_BOLD;
    f->MonoBold = CreateFontIndirectW(&m);
    HDC dc = GetDC(NULL);
    TEXTMETRICW tm;
    HFONT old = (HFONT)SelectObject(dc, f->Normal);
    GetTextMetricsW(dc, &tm);
    f->NormalH = tm.tmHeight;
    SelectObject(dc, f->Mono);
    GetTextMetricsW(dc, &tm);
    f->MonoH = tm.tmHeight;
    f->MonoW = tm.tmAveCharWidth;
    LOGFONTW lf100 = SalUiLogFont(SAL_UI_POINTS_NORMAL, (int)dpi);
    f->Size = abs(lf.lfHeight), f->Size100 = abs(lf100.lfHeight);
    HFONT font100 = CreateFontIndirectW(&lf100);
    if (font100 != NULL)
    {
        SelectObject(dc, font100);
        GetTextMetricsW(dc, &tm);
        f->Grow = (std::max)(0, f->NormalH - (int)tm.tmHeight);
    }
    SelectObject(dc, old);
    if (font100 != NULL)
        DeleteObject(font100);
    ReleaseDC(NULL, dc);
    (*GcFontsByDpi)[key] = f;
    LeaveCriticalSection(&GcFontsCS);
    return *f;
}

// ---------------------------------------------------------------------------
// icons

struct CGcIconKey
{
    int Id, Size;
    bool Dark;
    COLORREF Tint;    // CLR_INVALID = the icon's own colours
    bool OutlineOnly; // a disabled icon: the underlay layer is not drawn (455)
    bool operator<(const CGcIconKey& o) const
    {
        if (Id != o.Id)
            return Id < o.Id;
        if (Size != o.Size)
            return Size < o.Size;
        if (Dark != o.Dark)
            return Dark < o.Dark;
        if (OutlineOnly != o.OutlineOnly)
            return OutlineOnly < o.OutlineOnly;
        return Tint < o.Tint;
    }
};

static CRITICAL_SECTION GcIconCS;
static std::map<CGcIconKey, HBITMAP>* GcIconCache = nullptr;

struct CGcIconLife
{
    CGcIconLife() { InitializeCriticalSection(&GcIconCS); }
    ~CGcIconLife()
    {
        if (GcIconCache != nullptr)
        {
            for (auto& e : *GcIconCache)
                if (e.second != NULL)
                    DeleteObject(e.second);
            delete GcIconCache;
        }
        DeleteCriticalSection(&GcIconCS);
    }
} GcIconLife;

static HBITMAP GcRasterizeIcon(int resId, int size, COLORREF tint, bool premultiply = true, bool outlineOnly = false)
{
    HRSRC r = FindResourceW(DLLInstance, MAKEINTRESOURCEW(resId), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    if (r == NULL)
        return NULL;
    HGLOBAL g = LoadResource(DLLInstance, r);
    DWORD len = SizeofResource(DLLInstance, r);
    const char* data = g != NULL ? (const char*)LockResource(g) : NULL;
    if (data == NULL || len == 0)
        return NULL;
    std::string svg(data, len); // nsvgParse changes the text
    NSVGimage* img = nsvgParse(&svg[0], "px", 96.0f);
    if (img == NULL)
        return NULL;
    if (outlineOnly) // a disabled icon: its outline alone, thin - no blob of the underlay (salsvgpixels.h)
        SalSvgKeepOutlineOnly(img->shapes, NSVG_FLAGS_VISIBLE);
    NSVGrasterizer* rast = nsvgCreateRasterizer();
    std::vector<unsigned char> px((size_t)size * size * 4, 0);
    if (rast != NULL && img->width > 0)
        nsvgRasterize(rast, img, 0, 0, (float)size / img->width, px.data(), size, size, size * 4);
    if (rast != NULL)
        nsvgDeleteRasterizer(rast);
    nsvgDelete(img);
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = size;
    bi.bmiHeader.biHeight = -size;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = NULL;
    HBITMAP bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (bmp == NULL)
        return NULL;
    // nanosvgrast (Open Salamander's patched copy) writes premultiplied B, G, R, A: read as straight
    // R, G, B, A it swapped red and blue in every icon (salsvgpixels.h, probe 451); a one-colour icon
    // (a disabled one: its outline alone in the theme's disabled icon colour, Rec5 - not a faded
    // colour icon, 455; a chip's glyph in the chip's text colour) keeps only the coverage
    SalSvgPixelsToDib(px.data(), (unsigned char*)bits, size * size, premultiply, tint != CLR_INVALID, GcRv(tint), GcGv(tint), GcBv(tint));
    return bmp;
}

HICON GcCreateSvgIcon(int resId, int size)
{
    HBITMAP color = GcRasterizeIcon(resId, size, CLR_INVALID, false); // icons take straight alpha
    if (color == NULL)
        return NULL;
    HBITMAP mask = CreateBitmap(size, size, 1, 1, NULL);
    ICONINFO ii = {TRUE, 0, 0, mask, color};
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(mask);
    DeleteObject(color);
    return icon;
}

static void GcDrawIconEx(HDC dc, int id, int x, int y, int size, COLORREF tint, bool outlineOnly);

void GcDrawIcon(HDC dc, int id, int x, int y, int size, bool disabled)
{
    // a disabled icon: only its outline, in the theme's disabled icon colour (455: tinting the
    // underlay too drew a bold blob that lost the icon's shape)
    if (disabled)
        GcDrawIconEx(dc, id, x, y, size, GcPal().TbDisabledIcon, true);
    else
        GcDrawIconEx(dc, id, x, y, size, CLR_INVALID, false);
}

void GcDrawIconTinted(HDC dc, int id, int x, int y, int size, COLORREF tint)
{
    GcDrawIconEx(dc, id, x, y, size, tint, false);
}

static void GcDrawIconEx(HDC dc, int id, int x, int y, int size, COLORREF tint, bool outlineOnly)
{
    if (size <= 0)
        return;
    bool dark = GcPal().Theme == gctDark;
    CGcIconKey key = {id, size, dark, tint, outlineOnly};
    EnterCriticalSection(&GcIconCS);
    if (GcIconCache == nullptr)
        GcIconCache = new std::map<CGcIconKey, HBITMAP>;
    HBITMAP bmp;
    auto it = GcIconCache->find(key);
    if (it != GcIconCache->end())
        bmp = it->second;
    else
    {
        bmp = GcRasterizeIcon(dark ? id + GCI_DARK_OFFSET : id, size, tint, true, outlineOnly);
        (*GcIconCache)[key] = bmp;
    }
    if (bmp != NULL)
    {
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP old = (HBITMAP)SelectObject(mem, bmp);
        BLENDFUNCTION bf = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        AlphaBlend(dc, x, y, size, size, mem, 0, 0, size, size, bf);
        SelectObject(mem, old);
        DeleteDC(mem);
    }
    LeaveCriticalSection(&GcIconCS);
}

// ---------------------------------------------------------------------------
// painting helpers

void GcFill(HDC dc, const RECT& r, COLORREF c)
{
    COLORREF old = SetBkColor(dc, c);
    ExtTextOutW(dc, 0, 0, ETO_OPAQUE, &r, NULL, 0, NULL);
    SetBkColor(dc, old);
}

void GcFrame(HDC dc, const RECT& r, COLORREF c)
{
    GcHLine(dc, r.left, r.right, r.top, c);
    GcHLine(dc, r.left, r.right, r.bottom - 1, c);
    GcVLine(dc, r.left, r.top, r.bottom, c);
    GcVLine(dc, r.right - 1, r.top, r.bottom, c);
}

void GcHLine(HDC dc, int x1, int x2, int y, COLORREF c)
{
    RECT r = {x1, y, x2, y + 1};
    GcFill(dc, r, c);
}

void GcVLine(HDC dc, int x, int y1, int y2, COLORREF c)
{
    RECT r = {x, y1, x + 1, y2};
    GcFill(dc, r, c);
}

void GcText(HDC dc, const std::wstring& s, RECT r, COLORREF c, HFONT f, UINT fmt)
{
    if (r.right <= r.left)
        return;
    HFONT old = (HFONT)SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    if ((fmt & DT_WORDBREAK) == 0)
    {
        fmt |= DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS;
        // 462: DrawText's own ellipsis test is stricter than its measure (DT_CALCRECT, equal to
        // GetTextExtentPoint32W - GcTextWidth, the measure every layout of the window uses): a bold
        // "ř" at 9 pt / 120 DPI needs 1 px more, so a label laid out at its measured width came out
        // as "Připravené soubory (...". Text that fits by DrawText's own measure (the same shaping as
        // the drawing, also for complex scripts - review 462 #9) is drawn whole, still clipped to its
        // rectangle (at most a glyph's overhang pixel is lost); only text that does not fit is
        // shortened.
        const UINT ellipses = DT_END_ELLIPSIS | DT_PATH_ELLIPSIS | DT_WORD_ELLIPSIS;
        RECT m = {0, 0, 0, 0};
        if ((fmt & ellipses) != 0 && DrawTextW(dc, s.c_str(), (int)s.size(), &m, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX) != 0 &&
            m.right - m.left <= r.right - r.left)
            fmt &= ~ellipses;
    }
    DrawTextW(dc, s.c_str(), (int)s.size(), &r, fmt | DT_NOPREFIX);
    SelectObject(dc, old);
}

int GcTextWidth(HDC dc, const std::wstring& s, HFONT f)
{
    HFONT old = (HFONT)SelectObject(dc, f);
    SIZE sz = {0, 0};
    GetTextExtentPoint32W(dc, s.c_str(), (int)s.size(), &sz);
    SelectObject(dc, old);
    return sz.cx;
}

static ULONG_PTR GcGdipToken = 0;

void GcGdiplusStart()
{
    if (GcGdipToken == 0)
    {
        Gdiplus::GdiplusStartupInput in;
        Gdiplus::GdiplusStartup(&GcGdipToken, &in, NULL);
    }
}

void GcGdiplusStop()
{
    if (GcGdipToken != 0)
    {
        Gdiplus::GdiplusShutdown(GcGdipToken);
        GcGdipToken = 0;
    }
}

static Gdiplus::Color GcColor(COLORREF c, BYTE a = 255)
{
    return Gdiplus::Color(a, GcRv(c), GcGv(c), GcBv(c));
}

static void GcRoundPath(Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float r)
{
    float d = r * 2;
    if (d > h)
        d = h;
    if (d > w)
        d = w;
    if (d <= 0)
    {
        path.AddRectangle(Gdiplus::RectF(x, y, w, h));
        return;
    }
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
}

void GcRoundRect(HDC dc, const RECT& r, int radius, COLORREF fill, COLORREF border, bool hasBorder)
{
    Gdiplus::Graphics g(dc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::GraphicsPath path;
    float inset = hasBorder ? 0.5f : 0.0f;
    GcRoundPath(path, r.left + inset, r.top + inset, (float)(r.right - r.left) - 2 * inset, (float)(r.bottom - r.top) - 2 * inset,
                (float)radius);
    Gdiplus::SolidBrush b(GcColor(fill));
    g.FillPath(&b, &path);
    if (hasBorder)
    {
        Gdiplus::Pen p(GcColor(border), 1.0f);
        g.DrawPath(&p, &path);
    }
}

int GcDrawChip(HDC dc, int x, int y, int h, const std::wstring& text, const CGcChipColors& c, HFONT f, int iconId, UINT dpi,
               bool measureOnly)
{
    int pad = GcDip(4, dpi);
    int icon = iconId != 0 ? GcDip(12, dpi) : 0;
    int gap = iconId != 0 ? GcDip(3, dpi) : 0;
    int tw = GcTextWidth(dc, text, f);
    int w = pad + icon + gap + tw + pad;
    if (measureOnly)
        return w;
    RECT r = {x, y, x + w, y + h};
    GcRoundRect(dc, r, GcDip(3, dpi), c.Fill, c.Border, true);
    int cx = x + pad;
    if (iconId != 0)
    {
        GcDrawIconTinted(dc, iconId, cx, y + (h - icon) / 2, icon, c.Text); // the glyph in the chip's text colour
        cx += icon + gap;
    }
    RECT tr = {cx, y, x + w - pad + 1, y + h};
    GcText(dc, text, tr, c.Text, f);
    return w;
}

CGcTile GcTileOf(char status)
{
    switch (status)
    {
    case 'A':
        return gtiAdded;
    case 'D':
        return gtiDeleted;
    case 'R':
        return gtiRenamed;
    case 'C':
        return gtiCopied;
    case '?':
        return gtiUntracked;
    case '!':
        return gtiIgnored;
    case 'U':
        return gtiConflicted;
    case 'T':
        return gtiTypeChange;
    default:
        return gtiModified;
    }
}

const wchar_t* GcTileLetter(CGcTile t)
{
    static const wchar_t* letters[gtiCount] = {L"+", L"M", L"\x2212", L"R", L"C", L"?", L"!", L"!", L"T"};
    return letters[t];
}

void GcDrawTile(HDC dc, int x, int y, int size, CGcTile kind, bool onFocusSelection)
{
    const CGcPalette& p = GcPal();
    RECT r = {x, y, x + size, y + size};
    UINT dpi = (UINT)MulDiv(size, 96, 16);
    if (p.HC())
    {
        GcRoundRect(dc, r, MulDiv(3, size, 16), p.BgContent, p.Text, true);
        GcText(dc, GcTileLetter(kind), r, p.Text, GcFonts(dpi, SAL_UI_POINTS_NORMAL).Bold, DT_CENTER); // feature 570: a mark, as large as its tile
        return;
    }
    COLORREF tile = p.Tiles[kind];
    GcRoundRect(dc, r, MulDiv(3, size, 16), tile, onFocusSelection && !p.Dark() ? RGB(255, 255, 255) : tile,
                onFocusSelection && !p.Dark());
    GcText(dc, GcTileLetter(kind), r, p.TileGlyph, GcFonts(dpi, SAL_UI_POINTS_NORMAL).Bold, DT_CENTER);
}

void GcDrawAvatar(HDC dc, int x, int y, int size, const std::wstring& name, const std::string& email)
{
    const CGcPalette& p = GcPal();
    int idx = SalGitAvatarColorIndex(email.empty() ? GcU8(name) : email, 10);
    COLORREF fill = p.HC() ? p.Text : p.Lanes[idx];
    {
        Gdiplus::Graphics g(dc);
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::SolidBrush b(GcColor(fill));
        g.FillEllipse(&b, (float)x, (float)y, (float)size - 1, (float)size - 1);
    }
    std::wstring ini = GcW(SalGitInitials(GcU8(name)));
    RECT r = {x, y, x + size, y + size};
    // white or the content background on the lane colour: whichever reads better
    COLORREF txt = SalGitContrast((uint32_t)RGB(255, 255, 255), (uint32_t)fill) >= SalGitContrast((uint32_t)p.BgContent, (uint32_t)fill)
                       ? RGB(255, 255, 255)
                       : p.BgContent;
    GcText(dc, ini, r, txt, GcFonts((UINT)MulDiv(size, 96, 28), SAL_UI_POINTS_NORMAL).Bold, DT_CENTER);
}

// ---------------------------------------------------------------------------

CGcBuffer::CGcBuffer(HWND hwnd, HDC target, const RECT& rc)
{
    Target = target;
    Rc = rc;
    Mem = CreateCompatibleDC(target);
    Bmp = CreateCompatibleBitmap(target, rc.right - rc.left > 0 ? rc.right - rc.left : 1, rc.bottom - rc.top > 0 ? rc.bottom - rc.top : 1);
    OldBmp = (HBITMAP)SelectObject(Mem, Bmp);
    SetWindowOrgEx(Mem, rc.left, rc.top, NULL);
}

CGcBuffer::~CGcBuffer()
{
    SetWindowOrgEx(Mem, 0, 0, NULL);
    BitBlt(Target, Rc.left, Rc.top, Rc.right - Rc.left, Rc.bottom - Rc.top, Mem, 0, 0, SRCCOPY);
    SelectObject(Mem, OldBmp);
    DeleteObject(Bmp);
    DeleteDC(Mem);
}
