// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <emmintrin.h> // SSE2, part of every x64 processor

#include "themes_palette.h" // ThemeDarkDimIconPixel

// Feature 550: draws one row of an icon (0xAARRGGBB, colours not multiplied by alpha) on the colour 'bkColor'
// the way the Dark panel shows it: every pixel is ThemeDarkDimIconPixel(), blended with the background as
// CIconList::DrawALPHA blends. Four pixels at a time, because a panel full of large icons would be painted
// measurably slower otherwise; saltests compares the results with the plain calculation (they are the same).

inline DWORD SalDimIconPixelOnBk(DWORD argb, COLORREF bkColor)
{
    argb = ThemeDarkDimIconPixel(argb);
    DWORD a = argb >> 24;
    DWORD r = ((argb >> 16) & 0xFF) * a / 255 + GetRValue(bkColor) * (255 - a) / 255;
    DWORD g = ((argb >> 8) & 0xFF) * a / 255 + GetGValue(bkColor) * (255 - a) / 255;
    DWORD b = (argb & 0xFF) * a / 255 + GetBValue(bkColor) * (255 - a) / 255;
    return r << 16 | g << 8 | b;
}

inline void SalDrawDimmedIconRow(DWORD* dst, const DWORD* src, int count, COLORREF bkColor)
{
    // every value stays below 65536, so the lower half of each 32-bit lane is calculated as an unsigned 16-bit number
    const __m128i byteMask = _mm_set1_epi32(0xFF);
    const __m128i by255 = _mm_set1_epi32(0x8081); // x / 255 == (x * 0x8081) >> 23 for every 16-bit x
    const __m128i saturation = _mm_set1_epi32(THEME_DARK_ICON_SATURATION);
    auto div255 = [&](__m128i x) { return _mm_srli_epi16(_mm_mulhi_epu16(x, by255), 7); };
    auto mul = [](__m128i x, __m128i y) { return _mm_mullo_epi16(x, y); };
    int i = 0;
    for (; i + 4 <= count; i += 4)
    {
        __m128i px = _mm_loadu_si128((const __m128i*)(src + i));
        __m128i r = _mm_and_si128(_mm_srli_epi32(px, 16), byteMask);
        __m128i g = _mm_and_si128(_mm_srli_epi32(px, 8), byteMask);
        __m128i b = _mm_and_si128(px, byteMask);
        __m128i a = _mm_srli_epi32(px, 24);
        a = _mm_srli_epi16(_mm_add_epi16(mul(a, _mm_set1_epi32(THEME_DARK_ICON_OPACITY)), _mm_set1_epi32(128)), 8);
        // GetGrayscaleFromRGB()
        __m128i gray = _mm_add_epi16(_mm_add_epi16(mul(r, _mm_set1_epi32(55)), mul(g, _mm_set1_epi32(183))), mul(b, _mm_set1_epi32(19)));
        gray = _mm_min_epi16(div255(gray), byteMask);
        __m128i rest = _mm_sub_epi16(byteMask, a);
        auto channel = [&](__m128i c, int bk)
        {
            // gray + (c - gray) * saturation / 256, rounded towards zero: calculated without the sign
            __m128i diff = _mm_sub_epi16(c, gray);
            __m128i sign = _mm_srai_epi16(diff, 15);
            diff = _mm_sub_epi16(_mm_xor_si128(diff, sign), sign);
            diff = _mm_srli_epi16(mul(diff, saturation), 8);
            diff = _mm_sub_epi16(_mm_xor_si128(diff, sign), sign);
            c = _mm_add_epi16(gray, diff);
            return _mm_add_epi16(div255(mul(c, a)), div255(mul(_mm_set1_epi32(bk), rest)));
        };
        r = channel(r, GetRValue(bkColor));
        g = channel(g, GetGValue(bkColor));
        b = channel(b, GetBValue(bkColor));
        _mm_storeu_si128((__m128i*)(dst + i), _mm_or_si128(_mm_or_si128(_mm_slli_epi32(r, 16), _mm_slli_epi32(g, 8)), b));
    }
    for (; i < count; i++)
        dst[i] = SalDimIconPixelOnBk(src[i], bkColor);
}
