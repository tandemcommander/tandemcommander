// Feature 512, performance rule 3: the cost of the per-pixel remaps in Dark paint paths, measured on
// the real functions of the headers (themes_menu.h, themes_controls.h) and on a copy of themes.cpp's
// static ThemeRemapGrayscaleField (the hot key field, 511). Build: see build.cmd next to this file.
// Each case: the pixel buffer of one control at 96 and 192 DPI, filled with a light native rendering
// (face, text and etch pixels), remapped N times; prints microseconds per remap.
#include <windows.h>
#include <stdio.h>
#include <vector>
#include "../../../../src/common/themes_menu.h"
#include "../../../../src/common/themes_controls.h"

static void RemapGrayscaleFieldCopy(DWORD* px, int count, int field, int text)
{
    for (int i = 0; i < count; i++)
    {
        DWORD p = px[i];
        int pr = (int)((p >> 16) & 0xFF), pg = (int)((p >> 8) & 0xFF), pb = (int)(p & 0xFF);
        int v = (pr + pg + pb) / 3;
        int nv = text + MulDiv(v, field - text, 255);
        px[i] = ((DWORD)nv << 16) | ((DWORD)nv << 8) | (DWORD)nv;
    }
}

static void Fill(std::vector<DWORD>& b, int w, int h)
{
    // a light rendering: face, some dark text pixels, white / grey etch pixels
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
        {
            DWORD v = 0x2D2D2D;
            int k = (x * 7 + y * 13) % 23;
            if (k == 0) v = 0xFFFFFF;
            else if (k == 1) v = 0xA0A0A0;
            else if (k < 5) v = 0xCCCCCC;
            b[y * w + x] = v;
        }
}

static double Now()
{
    static LARGE_INTEGER f = {};
    if (f.QuadPart == 0) QueryPerformanceFrequency(&f);
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1e6 / (double)f.QuadPart;
}

int main()
{
    struct Case { const char* name; int w, h; } cases[] = {
        {"hot key field 96 DPI", 200, 21}, {"hot key field 192 DPI", 400, 42},
        {"disabled radio label 96 DPI", 300, 20}, {"disabled radio label 192 DPI", 600, 40},
        {"disabled checkbox label 96 DPI", 300, 20}, {"disabled checkbox label 192 DPI", 600, 40},
        {"push button ring 96 DPI", 75, 23}, {"push button ring 192 DPI", 150, 46},
    };
    const int N = 2000;
    volatile DWORD sink = 0;
    for (int ci = 0; ci < (int)(sizeof(cases) / sizeof(cases[0])); ci++)
    {
        const Case& c = cases[ci];
        std::vector<DWORD> buf(c.w * c.h), work(c.w * c.h);
        Fill(buf, c.w, c.h);
        double t0 = Now();
        for (int n = 0; n < N; n++)
        {
            work = buf; // the copy is measured too, then subtracted below
            if (ci < 2)
                RemapGrayscaleFieldCopy(work.data(), c.w * c.h, 0x38, 0xF0);
            else if (ci < 4)
            {
                for (int i = 0; i < c.w * c.h; i++)
                {
                    DWORD p = work[i];
                    COLORREF px = RGB((p >> 16) & 0xFF, (p >> 8) & 0xFF, p & 0xFF);
                    COLORREF m = ThemeDisabledEtchRemap(px, RGB(255, 255, 255), RGB(160, 160, 160), RGB(45, 45, 45), RGB(150, 150, 150));
                    if (m != px)
                        work[i] = ((DWORD)GetRValue(m) << 16) | ((DWORD)GetGValue(m) << 8) | GetBValue(m);
                }
            }
            else if (ci < 6)
            {
                RECT skip = {0, 0, c.h, c.h};
                ThemeRemapDisabledLabel(work.data(), c.w, c.h, skip, 0x2D, 0x96);
            }
            else
                ThemeRemapPushRing(work.data(), c.w, c.h, c.h > 30 ? 4 : 2, 0x55, 0x96);
            sink += work[c.w * c.h / 2];
        }
        double t1 = Now();
        for (int n = 0; n < N; n++)
        {
            work = buf;
            sink += work[c.w * c.h / 2];
        }
        double t2 = Now();
        printf("%-34s %4dx%-3d %8.1f us per remap\n", c.name, c.w, c.h, ((t1 - t0) - (t2 - t1)) / N);
    }
    return (int)(sink & 0);
}
