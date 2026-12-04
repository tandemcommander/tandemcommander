// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// The pixels of the tree's nanosvg rasterizer for a 32-bit DIB (feature 451).
//
// src/common/dep/nanosvg/nanosvgrast.h is Open Salamander's copy with a local patch at the end of
// nsvgRasterize: it leaves the colour PREMULTIPLIED and swaps byte 0 and byte 2 - its output is
// B, G, R, A premultiplied, ready for AlphaBlend. The Git Client (449) read it as straight
// R, G, B, A: every icon was drawn with red and blue swapped (a blue icon orange, the red error
// icon indigo) and its edges premultiplied twice (probe 451). Header-only: the plug-in and
// saltests share it.

#pragma once

// 'px': 'count' pixels as nanosvgrast writes them (B, G, R, A premultiplied); 'out': the DIB's
// pixels (B, G, R, A), premultiplied for AlphaBlend ('premultiplied') or straight alpha (an icon's
// colour bitmap). 'tinted': every shape in one colour (r, g, b), only the coverage kept.
inline void SalSvgPixelsToDib(const unsigned char* px, unsigned char* out, int count, bool premultiplied, bool tinted,
                              unsigned char r, unsigned char g, unsigned char b)
{
    for (int i = 0; i < count; i++)
    {
        const unsigned char* s = px + i * 4;
        unsigned char* d = out + i * 4;
        unsigned a = s[3];
        if (tinted)
        {
            unsigned m = premultiplied ? a : (a != 0 ? 255u : 0u);
            d[0] = (unsigned char)((b * m + 127) / 255);
            d[1] = (unsigned char)((g * m + 127) / 255);
            d[2] = (unsigned char)((r * m + 127) / 255);
        }
        else if (premultiplied || a == 255)
        {
            d[0] = s[0];
            d[1] = s[1];
            d[2] = s[2];
        }
        else if (a == 0)
            d[0] = d[1] = d[2] = 0;
        else
        {
            for (int c = 0; c < 3; c++)
            {
                unsigned v = (s[c] * 255u + a / 2) / a;
                d[c] = (unsigned char)(v > 255 ? 255 : v);
            }
        }
        d[3] = (unsigned char)a;
    }
}
