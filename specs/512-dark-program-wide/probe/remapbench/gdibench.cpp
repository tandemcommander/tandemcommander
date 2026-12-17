// Feature 512, checker round 1 (S-1, S-2): what one Dark checkbox / push button paint pays for its
// offscreen rendering - a memory DC + a 32-bit DIB section created and deleted per paint, against a
// DIB kept between paints, and the final BitBlt. Build: build.cmd next to this file.
#include <windows.h>
#include <stdio.h>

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
    HDC screen = GetDC(NULL);
    HWND wnd = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 400, 100, NULL, NULL, NULL, NULL);
    HDC wdc = GetDC(wnd);
    struct { int w, h; const char* name; } sizes[] = {{300, 20, "checkbox 96 DPI"}, {75, 23, "push button 96 DPI"}, {600, 40, "checkbox 192 DPI"}};
    const int N = 3000;
    for (auto& s : sizes)
    {
        BITMAPINFO bi = {};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = s.w;
        bi.bmiHeader.biHeight = -s.h;
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        double t0 = Now();
        for (int i = 0; i < N; i++)
        {
            void* bits;
            HDC m = CreateCompatibleDC(wdc);
            HBITMAP b = CreateDIBSection(wdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
            HGDIOBJ o = SelectObject(m, b);
            SelectObject(m, o);
            DeleteObject(b);
            DeleteDC(m);
        }
        double t1 = Now();
        void* bits;
        HDC m = CreateCompatibleDC(wdc);
        HBITMAP b = CreateDIBSection(wdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
        HGDIOBJ o = SelectObject(m, b);
        double t2 = Now();
        for (int i = 0; i < N; i++)
            BitBlt(wdc, 0, 0, s.w, s.h, m, 0, 0, SRCCOPY);
        GdiFlush();
        double t3 = Now();
        RECT rr = {0, 0, s.w, s.h};
        HBRUSH br = CreateSolidBrush(RGB(45, 45, 45));
        for (int i = 0; i < N; i++)
            FillRect(m, &rr, br);
        GdiFlush();
        double t4 = Now();
        DeleteObject(br);
        SelectObject(m, o);
        DeleteObject(b);
        DeleteDC(m);
        printf("%-20s %4dx%-3d create+delete DC and DIB %6.1f us; BitBlt to a window DC %6.1f us; FillRect in the DIB %6.1f us\n",
               s.name, s.w, s.h, (t1 - t0) / N, (t3 - t2) / N, (t4 - t3) / N);
    }
    ReleaseDC(wnd, wdc);
    DestroyWindow(wnd);
    ReleaseDC(NULL, screen);
    return 0;
}
