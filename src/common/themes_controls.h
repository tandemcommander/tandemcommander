// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Feature 512: the pure rules of how the Dark theme draws the core's dialog controls
// (specs/512-dark-program-wide/review/consolidated.md, section 1 - the palette table).
//
// Every rule here is a decision without window state: which treatment a button gets, the geometry
// of the checkbox glyph, the colour index of a border / mark / fill per state, the remap of the
// native push-button ring, the date picker's pixel rule, the DPI scaling of fixed insets. The
// caller (src/themes.cpp, src/gui.cpp) reads the state from the window and draws with
// ThemeSysColor / ThemeSysColorBrush of the returned index. The Default theme (and High Contrast,
// which turns Dark off) gets "native / no change" from every rule: -1, tbkNative, the pixel kept.
// Checked by saltests (TestDarkControls512). Needs only <windows.h>.

#include <windows.h>

// ---------------------------------------------------------------------------------------------
// Which Dark treatment a "Button" control gets (ThemeApplyChildEnumProc)

enum ThemeButtonKind
{
    tbkNative = 0, // the system's own drawing (Default; push-like checkboxes, owner draw, split, ...)
    tbkRadio,      // classic drawing + the dark glyph overlay (049)
    tbkCheckbox,   // DarkMode_Explorer drawing + the dark square glyph overlay (512, F-09); the
                   // label stays native: classic drawing put it 2 px further right and cut the end
                   // of a label that fills the control (round 1 regression, fix-log)
    tbkGroupBox,   // classic drawing + the dark frame (049, 512 F-16)
    tbkPushButton, // DarkMode_Explorer + the ring remap (512, F-18)
};

inline int ThemeDarkButtonKind(bool dark, DWORD style)
{
    if (!dark)
        return tbkNative;
    switch (style & BS_TYPEMASK)
    {
    case BS_GROUPBOX:
        return tbkGroupBox;
    case BS_RADIOBUTTON:
    case BS_AUTORADIOBUTTON:
        return tbkRadio; // 049: also push-like radios (the overlay leaves them alone)
    case BS_CHECKBOX:
    case BS_AUTOCHECKBOX:
    case BS_3STATE:
    case BS_AUTO3STATE:
        return (style & BS_PUSHLIKE) ? tbkNative : tbkCheckbox;
    case BS_PUSHBUTTON:
    case BS_DEFPUSHBUTTON:
        return tbkPushButton;
    }
    return tbkNative; // owner draw, split buttons, command links, user buttons
}

// ---------------------------------------------------------------------------------------------
// The checkbox glyph (the radio family, palette 1.3): a square with a 1-px border, the state carried
// by the mark. 13 px at 96 DPI like the classic glyph; never taller than the control.

inline int ThemeCheckGlyphSize(int dpi, int clientHeight)
{
    int g = MulDiv(13, dpi > 0 ? dpi : 96, 96);
    if (g > clientHeight)
        g = clientHeight;
    return g < 0 ? 0 : g;
}

// the glyph square inside a control of w x h; BS_LEFTTEXT puts it at the right edge
inline RECT ThemeCheckGlyphRect(int w, int h, int g, bool leftText)
{
    RECT r;
    r.left = leftText ? w - g : 0;
    r.top = (h - g) / 2;
    r.right = r.left + g;
    r.bottom = r.top + g;
    return r;
}

// colour indexes of the glyph: inside, border, mark (check or bar)
struct CThemeCheckInk
{
    int Fill;
    int Border;
    int Mark;
};

inline CThemeCheckInk ThemeCheckGlyphInk(bool enabled)
{
    CThemeCheckInk ink;
    ink.Fill = enabled ? COLOR_WINDOW : COLOR_BTNFACE;
    ink.Border = COLOR_GRAYTEXT;
    ink.Mark = enabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT;
    return ink;
}

enum ThemeCheckMark
{
    tcmNone = 0,
    tcmCheck,
    tcmBar, // indeterminate
};

// from BM_GETCHECK
inline int ThemeCheckMarkOf(LRESULT check)
{
    if (check & BST_INDETERMINATE)
        return tcmBar;
    if (check & BST_CHECKED)
        return tcmCheck;
    return tcmNone;
}

// the stroke of the mark: 2 px at 13 px (96 DPI), scaled with the glyph
inline int ThemeCheckStroke(int g)
{
    int s = MulDiv(2, g, 13);
    return s < 1 ? 1 : s;
}

// the check mark as a polyline of three points (the top pixel row of the stroke; the caller draws
// it ThemeCheckStroke() times, one row lower each time): from the left middle down to the bottom
// third and up to the top right, inside the border
inline void ThemeCheckMarkPoints(const RECT& box, POINT pts[3])
{
    int g = box.right - box.left;
    pts[0].x = box.left + MulDiv(3, g, 13);
    pts[0].y = box.top + MulDiv(6, g, 13);
    pts[1].x = box.left + MulDiv(5, g, 13);
    pts[1].y = box.top + MulDiv(8, g, 13);
    pts[2].x = box.left + MulDiv(10, g, 13);
    pts[2].y = box.top + MulDiv(3, g, 13);
}

// the indeterminate bar: about half the box wide, the stroke high, centred
inline RECT ThemeCheckBarRect(const RECT& box)
{
    int g = box.right - box.left;
    int s = ThemeCheckStroke(g);
    int bw = (g + 1) / 2;
    RECT r;
    r.left = box.left + (g - bw) / 2;
    r.right = r.left + bw;
    r.top = box.top + (g - s) / 2;
    r.bottom = r.top + s;
    return r;
}

// ---------------------------------------------------------------------------------------------
// Lines (palette 1.2, 1.5, 1.6): one rest line L1, one focus / emphasis line L2, the disabled border

// the border of a text box or a combo box (F-12, F-17): -1 = native (Default)
inline int ThemeFieldBorderIndex(bool dark, bool enabled, bool focused)
{
    if (!dark)
        return -1;
    if (!enabled)
        return COLOR_BTNHIGHLIGHT;
    return focused ? COLOR_GRAYTEXT : COLOR_WINDOWFRAME;
}

// the inner ring of a 2-px field / list edge: the field's own fill (no white line)
inline int ThemeFieldInnerIndex(bool dark, bool enabled)
{
    if (!dark)
        return -1;
    return enabled ? COLOR_WINDOW : COLOR_BTNFACE;
}

// checker iteration 2 (speed): whether the Dark field border alone covers a field's whole
// non-client area, so that the native edge need not be painted under it - 'rings' = the rings the
// border paints (2 for WS_EX_CLIENTEDGE, 1 for WS_BORDER / WS_EX_STATICEDGE, 0 = none), the insets of
// the client area in the window on each side; a field with a scrollbar keeps the native paint
inline bool ThemeFieldRingsCoverEdge(int rings, int left, int top, int right, int bottom, bool scrollbars)
{
    return !scrollbars && rings > 0 && left == rings && top == rings && right == rings && bottom == rings;
}

// checker iteration 2 (found by checker A, present on HEAD0): a disabled edit is painted flat in Dark
// from its own text (GetWindowText returns the real text inside the process), so an ES_PASSWORD
// field showed its password in plain text. The text to draw is masked first: every character
// becomes the edit's password character (EM_GETPASSWORDCHAR); 0 = none set - a bullet then, never
// the text. Returns the number of characters masked.
inline int ThemeMaskPasswordText(WCHAR* text, int len, WCHAR passwordChar)
{
    if (text == NULL || len <= 0)
        return 0;
    WCHAR c = passwordChar != 0 ? passwordChar : (WCHAR)0x25CF; // BLACK CIRCLE, the edit's default
    for (int i = 0; i < len; i++)
        text[i] = c;
    return len;
}

// the frame of a list box / list view / tree in a dialog (F-13): no focus change of the frame
inline int ThemeListBorderIndex(bool dark)
{
    return dark ? COLOR_WINDOWFRAME : -1;
}

// group box frames and dialog separators (F-16): one 1-px structure line
inline int ThemeStructureLineIndex(bool dark)
{
    return dark ? COLOR_WINDOWFRAME : -1;
}

// ---------------------------------------------------------------------------------------------
// Native push buttons (F-18, palette 1.4): Windows' ring remapped to the state's line

// the target of the ring: -1 = native (Default)
inline int ThemePushRingIndex(bool dark, bool enabled, bool defaultOrFocused)
{
    if (!dark)
        return -1;
    if (!enabled)
        return COLOR_BTNHIGHLIGHT;
    return defaultOrFocused ? COLOR_GRAYTEXT : COLOR_WINDOWFRAME;
}

// one ring pixel's new grey: its coverage between the base (the face around and inside the ring)
// and the brightest ring pixel of this rendering, applied between the base and the target; pixels
// not clearly lighter than the base are no ring pixels and are kept
const int THEME_RING_THRESHOLD = 6;

// whether the brightest neutral pixel of the band is an outline at all
inline bool ThemeRingFound(int base, int ringMax)
{
    return ringMax > base + THEME_RING_THRESHOLD;
}

inline int ThemeRingRemapValue(int v, int base, int ringMax, int target)
{
    if (v <= base + THEME_RING_THRESHOLD || !ThemeRingFound(base, ringMax))
        return v;
    if (v > ringMax)
        v = ringMax;
    return base + MulDiv(v - base, target - base, ringMax - base);
}

inline bool ThemeIsNeutralPixel(DWORD p)
{
    int r = (int)((p >> 16) & 0xFF), g = (int)((p >> 8) & 0xFF), b = (int)(p & 0xFF);
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    return mx - mn <= 16;
}

inline int ThemePixelGrey(DWORD p)
{
    return (int)(((p >> 16) & 0xFF) + ((p >> 8) & 0xFF) + (p & 0xFF)) / 3;
}

// whether pixel (x, y) of a w x h image lies in the outer band of 'band' pixels
inline bool ThemeInRingBand(int x, int y, int w, int h, int band)
{
    return x < band || y < band || x >= w - band || y >= h - band;
}

// whether a pixel is a text pixel of a native label: neutral, or a ClearType fringe (a tint of the
// text over the face, chroma up to about 100); a strongly coloured pixel is not text
inline bool ThemeIsLabelTextPixel(DWORD p)
{
    int r = (int)((p >> 16) & 0xFF), g = (int)((p >> 8) & 0xFF), b = (int)(p & 0xFF);
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    return mx - mn <= 128;
}

// A disabled checkbox's native label (F-10): DarkMode_Explorer draws it #CCCCCC, nearly as bright as
// an enabled one. Over its rendering (0x00RRGGBB, top-down, w x h) the text pixels lighter than the
// face, outside 'skip' (the glyph square), are scaled so that the brightest becomes 'target' (the
// grey text) and the face stays; anti-aliased edges keep their coverage. The ClearType fringes become
// grey as well (checker round 1: kept as they were, #B4B482 / #CCCCB4, a third of the label stayed
// brighter than the grey text). Only a disabled control is remapped (painted rarely). Returns the
// number of pixels changed. 'stride' = pixels per row of 'px' (0 = w; checker iteration 2: the
// thread's offscreen DIB only grows, a control uses its top-left w x h part).
inline int ThemeRemapDisabledLabel(DWORD* px, int w, int h, RECT skip, int face, int target, int stride = 0)
{
    if (stride <= 0)
        stride = w;
    if (px == NULL || w <= 0 || h <= 0 || target <= face || stride < w)
        return 0;
    int vmax = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            if (x >= skip.left && x < skip.right && y >= skip.top && y < skip.bottom)
                continue;
            DWORD p = px[y * stride + x];
            if (ThemeIsLabelTextPixel(p) && ThemePixelGrey(p) > vmax)
                vmax = ThemePixelGrey(p);
        }
    if (vmax <= target)
        return 0; // already no brighter than the grey text
    int changed = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            if (x >= skip.left && x < skip.right && y >= skip.top && y < skip.bottom)
                continue;
            DWORD p = px[y * stride + x];
            if (!ThemeIsLabelTextPixel(p))
                continue;
            int v = ThemePixelGrey(p);
            if (v <= face)
                continue;
            if (v > vmax)
                v = vmax;
            int nv = face + MulDiv(v - face, target - face, vmax - face);
            px[y * stride + x] = ((DWORD)nv << 16) | ((DWORD)nv << 8) | (DWORD)nv;
            changed++;
        }
    return changed;
}

// The width of the ring's band in pixels: Windows leaves the first pixel free and draws the outline in
// the second one, one pixel wide at every scaling (measured at 96 to 288 dpi, feature 550) - it is not
// scaled: a wider band recolours the inside of a hot button and reaches for its text.
const int THEME_PUSH_RING_BAND = 2;

// Feature 550: the arc of the outline's rounded corner continues in the third pixel, outside the band.
// The offsets from a corner of the pixels it can touch; the next one, (3, 3), is the inside. A label
// starts three pixels from an edge at the earliest (measured, also in a button smaller than its text),
// so a pixel in the third row or column is never a pixel of the text.
const POINT ThemePushRingArc[] = {{2, 2}, {3, 2}, {2, 3}, {4, 2}, {2, 4}};

// a corner pixel brighter than the outline takes the outline's colour, a darker one is kept
inline int ThemePushRingLimitCorners(DWORD* px, int w, int h, int target, int stride)
{
    int changed = 0;
    for (const POINT& a : ThemePushRingArc)
    {
        // in a button too small for four corners the corners would meet: each pixel is asked only by
        // the nearest one
        if (2 * a.x >= w || 2 * a.y >= h)
            continue;
        for (int corner = 0; corner < 4; corner++)
        {
            int x = (corner & 1) ? w - 1 - a.x : a.x;
            int y = (corner & 2) ? h - 1 - a.y : a.y;
            DWORD* p = px + y * stride + x;
            if (ThemeIsNeutralPixel(*p) && ThemePixelGrey(*p) > target)
            {
                *p = ((DWORD)target << 16) | ((DWORD)target << 8) | (DWORD)target;
                changed++;
            }
        }
    }
    return changed;
}

// the remap over a native rendering (0x00RRGGBB, top-down, w x h): the neutral pixels of the outer
// band lighter than the base take the target's brightness by their coverage; the pixels of the corners'
// arcs inside the band are limited to the target (feature 550); the rest is kept.
// Returns the number of pixels changed. 'stride' as in ThemeRemapDisabledLabel.
inline int ThemeRemapPushRing(DWORD* px, int w, int h, int band, int base, int target, int stride = 0)
{
    if (stride <= 0)
        stride = w;
    if (px == NULL || w <= 0 || h <= 0 || band <= 0 || stride < w)
        return 0;
    // only the band's pixels are visited (a row inside the band: its left and right ends) - the
    // remap runs on every paint of a push button (the maintainer's rule: no per-pixel work over a
    // whole control in a hot paint path)
    int ringMax = 0;
    for (int y = 0; y < h; y++)
    {
        bool fullRow = y < band || y >= h - band;
        for (int x = 0; x < w; x = (fullRow || x < band - 1 || x >= w - band) ? x + 1 : w - band)
        {
            if (!ThemeInRingBand(x, y, w, h, band))
                continue;
            DWORD p = px[y * stride + x];
            if (ThemeIsNeutralPixel(p) && ThemePixelGrey(p) > ringMax)
                ringMax = ThemePixelGrey(p);
        }
    }
    if (!ThemeRingFound(base, ringMax))
        return 0; // no ring in this rendering (its corners are no arcs either)
    int changed = 0;
    for (int y = 0; y < h; y++)
    {
        bool fullRow = y < band || y >= h - band;
        for (int x = 0; x < w; x = (fullRow || x < band - 1 || x >= w - band) ? x + 1 : w - band)
        {
            if (!ThemeInRingBand(x, y, w, h, band))
                continue;
            DWORD p = px[y * stride + x];
            if (!ThemeIsNeutralPixel(p))
                continue;
            int v = ThemePixelGrey(p);
            int nv = ThemeRingRemapValue(v, base, ringMax, target);
            if (nv != v)
            {
                px[y * stride + x] = ((DWORD)nv << 16) | ((DWORD)nv << 8) | (DWORD)nv;
                changed++;
            }
        }
    }
    return changed + ThemePushRingLimitCorners(px, w, h, target, stride);
}

// ---------------------------------------------------------------------------------------------
// The core's owner-drawn buttons (CButton, F-19): flat in Dark

struct CThemeOwnerButtonInk
{
    int Face;  // fill
    int Frame; // the 1-px outline
    int Text;  // label and glyph
};

inline CThemeOwnerButtonInk ThemeOwnerButtonInk(bool enabled, bool focusedOrDefault, bool pressedOrChecked)
{
    CThemeOwnerButtonInk ink;
    ink.Face = (enabled && pressedOrChecked) ? COLOR_3DLIGHT : COLOR_BTNFACE;
    if (!enabled)
        ink.Frame = COLOR_BTNHIGHLIGHT;
    else
        ink.Frame = (focusedOrDefault || pressedOrChecked) ? COLOR_GRAYTEXT : COLOR_WINDOWFRAME;
    ink.Text = enabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT;
    return ink;
}

// ---------------------------------------------------------------------------------------------
// The spin / up-down control (F-14, palette 1.5): own paint

struct CThemeSpinInk
{
    int Fill;
    int Line; // outline and divider
    int Arrow;
};

inline CThemeSpinInk ThemeSpinInk(bool enabled, bool hotOrPressed)
{
    CThemeSpinInk ink;
    ink.Fill = (enabled && hotOrPressed) ? COLOR_BTNHIGHLIGHT : COLOR_WINDOW;
    ink.Line = COLOR_WINDOWFRAME;
    ink.Arrow = enabled ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT;
    return ink;
}

enum ThemeArrowDir
{
    tadUp = 0,
    tadDown,
    tadLeft,
    tadRight,
};

// a filled triangle centred in r: its base 2 * half + 1 px, its height half + 1 px, half = 3 px at
// 96 DPI (scaled), smaller when the part is small - never outside r
inline void ThemeSpinArrowPoints(const RECT& r, int dir, int dpi, POINT pts[3])
{
    bool vert = dir == tadUp || dir == tadDown;
    int w = r.right - r.left;
    int h = r.bottom - r.top;
    int along = vert ? h : w;  // the direction the arrow points in
    int across = vert ? w : h; // the direction of its base
    int half = MulDiv(3, dpi > 0 ? dpi : 96, 96);
    int lim = (across - 1) / 2 < along - 1 ? (across - 1) / 2 : along - 1;
    if (half > lim)
        half = lim;
    if (half < 0)
        half = 0;
    int c = (vert ? r.left : r.top) + across / 2;                 // the centre across
    int a0 = (vert ? r.top : r.left) + (along - half - 1) / 2;    // the first row / column
    int tip = (dir == tadUp || dir == tadLeft) ? a0 : a0 + half;  // the apex
    int base = (dir == tadUp || dir == tadLeft) ? a0 + half : a0; // the base
    if (vert)
    {
        pts[0].x = c - half, pts[0].y = base;
        pts[1].x = c + half, pts[1].y = base;
        pts[2].x = c, pts[2].y = tip;
    }
    else
    {
        pts[0].x = base, pts[0].y = c - half;
        pts[1].x = base, pts[1].y = c + half;
        pts[2].x = tip, pts[2].y = c;
    }
}

// the drop-down chevron of a combo box drawn by the program (a disabled combo, F-17): a "v" of
// two 1-px strokes, 4 px half-wide at 96 DPI (scaled), centred in r
inline void ThemeChevronPoints(const RECT& r, int dpi, POINT pts[3])
{
    int a = MulDiv(4, dpi > 0 ? dpi : 96, 96);
    int lim = (r.right - r.left) / 2 - 1;
    if (a > lim)
        a = lim;
    if (a < 1)
        a = 1;
    int cx = r.left + (r.right - r.left) / 2;
    int cy = r.top + (r.bottom - r.top) / 2;
    pts[0].x = cx - a, pts[0].y = cy - a / 2;
    pts[1].x = cx, pts[1].y = cy - a / 2 + a;
    pts[2].x = cx + a, pts[2].y = cy - a / 2;
}

// ---------------------------------------------------------------------------------------------
// The date / time picker (F-15, palette 1.5): the native light rendering remapped

inline DWORD ThemeRgbPixel(COLORREF c)
{
    return ((DWORD)GetRValue(c) << 16) | ((DWORD)GetGValue(c) << 8) | (DWORD)GetBValue(c);
}

// a pixel is "the real highlight" when every channel lies within 40 of it
inline bool ThemeNearColor(DWORD p, COLORREF c, int tol)
{
    int dr = (int)((p >> 16) & 0xFF) - GetRValue(c);
    int dg = (int)((p >> 8) & 0xFF) - GetGValue(c);
    int db = (int)(p & 0xFF) - GetBValue(c);
    return dr >= -tol && dr <= tol && dg >= -tol && dg <= tol && db >= -tol && db <= tol;
}

inline DWORD ThemeLerpPixel(COLORREF a, COLORREF b, int num, int den)
{
    if (den <= 0)
        return ThemeRgbPixel(a);
    if (num < 0)
        num = 0;
    if (num > den)
        num = den;
    int r = GetRValue(a) + MulDiv(GetRValue(b) - GetRValue(a), num, den);
    int g = GetGValue(a) + MulDiv(GetGValue(b) - GetGValue(a), num, den);
    int bl = GetBValue(a) + MulDiv(GetBValue(b) - GetBValue(a), num, den);
    return ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)bl;
}

struct CThemeDatePickerColors
{
    COLORREF RealHighlight; // GetSysColor(COLOR_HIGHLIGHT): the edited segment's block
    COLORREF RealGrayText;  // GetSysColor(COLOR_GRAYTEXT): the native disabled text
    COLORREF Field;         // Dark COLOR_WINDOW (enabled) or COLOR_BTNFACE (disabled)
    COLORREF Text;          // Dark COLOR_WINDOWTEXT
    COLORREF Ink;           // Dark COLOR_GRAYTEXT: disabled text, flat
    COLORREF Highlight;     // Dark COLOR_HIGHLIGHT
    COLORREF HighlightText; // Dark COLOR_HIGHLIGHTTEXT
};

// one pixel outside the segment block: by brightness, white (the native field) -> Field, black (the
// native text) -> Text; disabled: the native grey text (and anything darker) -> Ink, flat. Colour
// fringes are remapped by their brightness too (they must not survive as coloured columns)
inline DWORD ThemeDatePickerFieldPixel(DWORD p, const CThemeDatePickerColors& c, bool disabled)
{
    int v = ThemePixelGrey(p);
    if (!disabled)
        return ThemeLerpPixel(c.Text, c.Field, v, 255);
    int g = (GetRValue(c.RealGrayText) + GetGValue(c.RealGrayText) + GetBValue(c.RealGrayText)) / 3;
    if (g >= 250)
        g = 128; // degenerate system grey: treat as mid grey
    if (v <= g)
        return ThemeRgbPixel(c.Ink);
    return ThemeLerpPixel(c.Ink, c.Field, v - g, 255 - g);
}

// the remap of a whole native rendering (0x00RRGGBB, top-down, w x h). The pixels near the real
// highlight are the segment block (an enabled picker only); inside the block's bounding rectangle
// the block becomes Highlight and the white text on it HighlightText (by brightness); everything
// else follows ThemeDatePickerFieldPixel
inline void ThemeRemapDatePicker(DWORD* px, int w, int h, const CThemeDatePickerColors& c, bool disabled)
{
    if (px == NULL || w <= 0 || h <= 0)
        return;
    const int tol = 40;
    int bl = w, bt = h, br = -1, bb = -1;
    if (!disabled)
    {
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                if (ThemeNearColor(px[y * w + x], c.RealHighlight, tol))
                {
                    if (x < bl)
                        bl = x;
                    if (x > br)
                        br = x;
                    if (y < bt)
                        bt = y;
                    if (y > bb)
                        bb = y;
                }
    }
    int hv = (GetRValue(c.RealHighlight) + GetGValue(c.RealHighlight) + GetBValue(c.RealHighlight)) / 3;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            DWORD p = px[y * w + x];
            if (x >= bl && x <= br && y >= bt && y <= bb)
            {
                if (ThemeNearColor(p, c.RealHighlight, tol))
                    px[y * w + x] = ThemeRgbPixel(c.Highlight);
                else
                    px[y * w + x] = ThemeLerpPixel(c.Highlight, c.HighlightText, ThemePixelGrey(p) - hv, 255 - hv);
            }
            else
                px[y * w + x] = ThemeDatePickerFieldPixel(p, c, disabled);
        }
}

// ---------------------------------------------------------------------------------------------
// DPI scaling of a fixed inset defined at 96 DPI (F-20: the sheet tab strip)

inline int ThemeScaleInset(int px96, int dpi)
{
    return MulDiv(px96, dpi > 0 ? dpi : 96, 96);
}
