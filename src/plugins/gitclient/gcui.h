// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcui.h - the Git window's look: the token table of research 04 Rec2 / F6 for Light, Dark and
// High Contrast (contracts/ui-layout.md), fonts per DPI, DIP scaling, the Fluent 2 icons of the
// window (SVG resources rasterized per size and theme) and small painting helpers.

#pragma once

#include "gcicons.h"

enum CGcTheme
{
    gctLight,
    gctDark,
    gctHighContrast,
};

// status tiles and chips (index into the palette tables)
enum CGcTile
{
    gtiAdded,
    gtiModified,
    gtiDeleted,
    gtiRenamed,
    gtiCopied,
    gtiUntracked,
    gtiIgnored,
    gtiConflicted,
    gtiTypeChange,
    gtiCount
};

enum CGcChip
{
    gchLocal,
    gchHead,
    gchRemote,
    gchTag,
    gchStash,
    gchDetached,
    gchCount
};

enum CGcBannerKind
{
    gbkInfo,
    gbkWarning,
    gbkError,
    gbkSuccess,
    gbkCount
};

struct CGcChipColors
{
    COLORREF Fill, Text, Border;
};

struct CGcPalette
{
    CGcTheme Theme = gctLight;
    COLORREF BgContent, BgCode, BgSidebar, BgChrome, BgInput, Line;
    COLORREF Text, Text2, Section, SelFocusBg, SelFocusFg, SelNoFocusBg, SelNoFocusFg, Hover;
    COLORREF Link, FocusRing, TbHot, TbPressed, TbDisabledText;
    COLORREF TbDisabledIcon; // a disabled icon's outline (lighter than the disabled text, 455)
    // text fields (Win11): the frame, the focus line at the bottom, the placeholder text
    COLORREF InputBorder, Accent, Placeholder;
    COLORREF Lanes[10];
    CGcChipColors Chips[gchCount];
    COLORREF Tiles[gtiCount];
    COLORREF TileGlyph;
    // diff (F6)
    COLORREF DiffText, DiffCtxBg, DiffAddBg, DiffAddWord, DiffDelBg, DiffDelWord, DiffHunkFg, DiffHunkBg;
    COLORREF DiffNumFg, DiffNumBg, DiffNumAddBg, DiffNumDelBg, DiffAddMark, DiffDelMark, DiffWordText;
    // banners
    COLORREF BannerBg[gbkCount], BannerText, BannerIcon[gbkCount];
    // ahead / behind chips
    CGcChipColors Ahead, Behind;
    COLORREF Warning, Error;
    bool Dark() const { return Theme == gctDark; }
    bool HC() const { return Theme == gctHighContrast; }
};

// the current palette (rebuilt by GcPaletteRebuild on a theme change); read on the window threads
const CGcPalette& GcPal();
void GcPaletteRebuild();
CGcTheme GcCurrentTheme();

// DIP -> pixels at 'dpi'
// the channels of a COLORREF without the (WORD) casts of GetGValue / GetBValue, which the debug
// build's /RTCc reports as data loss
inline BYTE GcRv(COLORREF c) { return (BYTE)(c & 0xFF); }
inline BYTE GcGv(COLORREF c) { return (BYTE)((c >> 8) & 0xFF); }
inline BYTE GcBv(COLORREF c) { return (BYTE)((c >> 16) & 0xFF); }

// a resource label without its mnemonic marks ("&Commit" -> "Commit", "&&" -> "&") for a band item:
// the bands are not dialogs, so a mark would show as a literal '&' (their keys are the window's own).
// Never for user data (a branch or file name may contain '&').
inline std::wstring GcNoMnemonic(const std::wstring& s)
{
    std::wstring r;
    r.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++)
    {
        if (s[i] == L'&' && i + 1 < s.size())
            i++;
        r += s[i];
    }
    return r;
}

inline int GcDip(int v, UINT dpi) { return MulDiv(v, (int)dpi, 96); }

struct CGcFonts
{
    UINT Dpi = 96;
    HFONT Normal = NULL; // the message font of Windows
    HFONT Bold = NULL;
    HFONT Small = NULL; // section headers (semibold, smaller)
    HFONT Mono = NULL;  // Consolas (diff)
    HFONT MonoBold = NULL;
    HFONT Big = NULL; // empty states
    int NormalH = 16; // text height in pixels
    // feature 570: the text against that of a text size of 100 % (the sizes in DIP are made for it)
    int Grow = 0;               // how much higher a line is
    int Size = 12, Size100 = 12; // the sizes of both
    int MonoH = 15;
    int MonoW = 8; // average character width of Mono
};

// fonts for a DPI (cached for the process lifetime, any thread); 'points' 0 = the text size of Windows, else that of a
// dialog that would not fit its screen with it
const CGcFonts& GcFonts(UINT dpi, int points = 0);
UINT GcFontsRefresh(); // feature 570: called when the settings of Windows change; another number = the text has another size

// feature 570: the height of a strip, a row or a button 'v' DIP high at a text size of 100 %, with 'lines' lines of text
inline int GcRowDip(int v, UINT dpi, int lines = 1) { return GcDip(v, dpi) + lines * GcFonts(dpi).Grow; }
// ... and a width made for a text
inline int GcTextDip(int v, UINT dpi)
{
    const CGcFonts& f = GcFonts(dpi);
    return MulDiv(GcDip(v, dpi), f.Size, f.Size100);
}

// --- icons: IDR_GCI_<name> ids of gcicons.h ---
// draws the icon 'id' (light id) at 'size' pixels at (x, y) for the current theme; 'disabled'
// draws it faded
void GcDrawIcon(HDC dc, int id, int x, int y, int size, bool disabled = false);
void GcDrawIconTinted(HDC dc, int id, int x, int y, int size, COLORREF tint); // every shape in 'tint' (CLR_INVALID = as drawn)
// an icon from an SVG resource (the window icon); the caller destroys it
HICON GcCreateSvgIcon(int resId, int size);

// --- painting helpers ---
void GcFill(HDC dc, const RECT& r, COLORREF c);
void GcFrame(HDC dc, const RECT& r, COLORREF c);
void GcHLine(HDC dc, int x1, int x2, int y, COLORREF c);
void GcVLine(HDC dc, int x, int y1, int y2, COLORREF c);
// text at a whole character, ellipsized (DT_END_ELLIPSIS never cuts a surrogate pair)
void GcText(HDC dc, const std::wstring& s, RECT r, COLORREF c, HFONT f, UINT fmt = DT_LEFT);
int GcTextWidth(HDC dc, const std::wstring& s, HFONT f);
// a rounded chip with text and an optional icon; returns its width
int GcDrawChip(HDC dc, int x, int y, int h, const std::wstring& text, const CGcChipColors& c, HFONT f, int iconId, UINT dpi,
               bool measureOnly = false);
// the status tile of a file (filled rounded square with a glyph letter)
void GcDrawTile(HDC dc, int x, int y, int size, CGcTile kind, bool onFocusSelection);
// the initials avatar
void GcDrawAvatar(HDC dc, int x, int y, int size, const std::wstring& name, const std::string& email);
// rounded rectangle helpers (GDI+ anti-aliased)
void GcRoundRect(HDC dc, const RECT& r, int radius, COLORREF fill, COLORREF border, bool hasBorder);

// a memory DC for flicker-free painting of a window
class CGcBuffer
{
public:
    CGcBuffer(HWND hwnd, HDC target, const RECT& rc);
    ~CGcBuffer();
    HDC DC() const { return Mem; }

private:
    HDC Target, Mem;
    HBITMAP Bmp, OldBmp;
    RECT Rc;
};

// GDI+ for the process (started in SalamanderPluginEntry, stopped at Release)
void GcGdiplusStart();
void GcGdiplusStop();

// the tile of a status letter
CGcTile GcTileOf(char status);
const wchar_t* GcTileLetter(CGcTile t);
