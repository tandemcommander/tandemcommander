// Feature 512, checker iteration 2 preparation: what a Dark checkbox costs per synchronous repaint.
// 14 BS_AUTOCHECKBOX buttons (DarkMode_Explorer, dark parent) are repainted with
// RedrawWindow(INVALIDATE|ERASE|FRAME|ALLCHILDREN|UPDATENOW), median of 40 rounds per button, in modes:
//   native  - no subclass (HEAD0's Dark checkbox)
//   clip    - round 2: BeginPaint, glyph square clipped out, WM_PRINTCLIENT into the window DC, glyph
//   dib     - WM_PRINTCLIENT into a reused 32-bit DIB, glyph, one BitBlt
//   overlay - the native WM_PAINT (DefSubclassProc), then the glyph over its square through GetDC
//   grow    - 'dib' with one kept DIB that only grows (the checkboxes have different widths), the DC
//             reused as the previous control left it (fix round 3 before its DC reset)
//   growrst - 'grow' with the DC's clip / origins reset and SaveDC / RestoreDC around each use
// After the timings each mode's window is saved as chk_<mode>.bmp (window DC) for the eye.
// Run on the hidden desktop (tools\run_on_hidden_desktop.ps1); build: build_chk.cmd
#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <stdio.h>
#include <vector>
#include <algorithm>
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static HBRUSH FaceBrush, FillBrush, BorderBrush;
static int Mode = 0;
static HDC ScratchDc;
static HBITMAP ScratchBmp;
static int ScratchW, ScratchH;

static RECT GlyphRect(int h)
{
    int g = 13;
    RECT r = {0, (h - g) / 2, g, (h - g) / 2 + g};
    return r;
}

static void Glyph(HDC dc, const RECT& gr, BOOL checked)
{
    HGDIOBJ op = SelectObject(dc, GetStockObject(DC_PEN));
    FillRect(dc, &gr, FillBrush);
    FrameRect(dc, &gr, BorderBrush);
    if (checked)
    {
        SetDCPenColor(dc, RGB(0xF0, 0xF0, 0xF0));
        POINT p[3] = {{gr.left + 3, gr.top + 6}, {gr.left + 5, gr.top + 8}, {gr.left + 10, gr.top + 3}};
        for (int i = 0; i < 2; i++)
        {
            Polyline(dc, p, 3);
            SetPixel(dc, p[2].x, p[2].y, RGB(0xF0, 0xF0, 0xF0));
            for (auto& q : p)
                q.y++;
        }
    }
    SelectObject(dc, op);
}

static LRESULT CALLBACK Sub(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR)
{
    if (m == WM_ERASEBKGND && Mode != 3)
        return TRUE;
    if (m == WM_PAINT)
    {
        RECT r;
        GetClientRect(h, &r);
        RECT gr = GlyphRect(r.bottom);
        BOOL checked = SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
        if (Mode == 1)
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            int s = SaveDC(dc);
            ExcludeClipRect(dc, gr.left, gr.top, gr.right, gr.bottom);
            DefSubclassProc(h, WM_PRINTCLIENT, (WPARAM)dc, PRF_CLIENT);
            RestoreDC(dc, s);
            Glyph(dc, gr, checked);
            EndPaint(h, &ps);
            return 0;
        }
        if (Mode == 4 || Mode == 5)
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            if (ScratchW < r.right || ScratchH < r.bottom)
            {
                if (ScratchDc == NULL)
                    ScratchDc = CreateCompatibleDC(dc);
                BITMAPINFO bi = {};
                bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
                bi.bmiHeader.biWidth = ((r.right + 63) / 64) * 64;
                bi.bmiHeader.biHeight = -(((r.bottom + 15) / 16) * 16);
                bi.bmiHeader.biPlanes = 1;
                bi.bmiHeader.biBitCount = 32;
                void* bits;
                HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
                SelectObject(ScratchDc, b);
                if (ScratchBmp)
                    DeleteObject(ScratchBmp);
                ScratchBmp = b;
                ScratchW = bi.bmiHeader.biWidth;
                ScratchH = -bi.bmiHeader.biHeight;
            }
            int saved = 0;
            if (Mode == 5)
            {
                SelectClipRgn(ScratchDc, NULL);
                SetViewportOrgEx(ScratchDc, 0, 0, NULL);
                SetWindowOrgEx(ScratchDc, 0, 0, NULL);
                saved = SaveDC(ScratchDc);
                IntersectClipRect(ScratchDc, 0, 0, r.right, r.bottom);
            }
            FillRect(ScratchDc, &r, FaceBrush);
            DefSubclassProc(h, WM_PRINTCLIENT, (WPARAM)ScratchDc, PRF_CLIENT);
            Glyph(ScratchDc, gr, checked);
            BitBlt(dc, 0, 0, r.right, r.bottom, ScratchDc, 0, 0, SRCCOPY);
            if (saved)
                RestoreDC(ScratchDc, saved);
            EndPaint(h, &ps);
            return 0;
        }
        if (Mode == 2)
        {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(h, &ps);
            if (ScratchW != r.right || ScratchH != r.bottom)
            {
                if (ScratchDc == NULL)
                    ScratchDc = CreateCompatibleDC(dc);
                BITMAPINFO bi = {};
                bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
                bi.bmiHeader.biWidth = r.right;
                bi.bmiHeader.biHeight = -r.bottom;
                bi.bmiHeader.biPlanes = 1;
                bi.bmiHeader.biBitCount = 32;
                void* bits;
                HBITMAP b = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
                SelectObject(ScratchDc, b);
                if (ScratchBmp)
                    DeleteObject(ScratchBmp);
                ScratchBmp = b;
                ScratchW = r.right;
                ScratchH = r.bottom;
            }
            FillRect(ScratchDc, &r, FaceBrush);
            DefSubclassProc(h, WM_PRINTCLIENT, (WPARAM)ScratchDc, PRF_CLIENT);
            Glyph(ScratchDc, gr, checked);
            BitBlt(dc, 0, 0, r.right, r.bottom, ScratchDc, 0, 0, SRCCOPY);
            EndPaint(h, &ps);
            return 0;
        }
        if (Mode == 3)
        {
            LRESULT ret = DefSubclassProc(h, m, w, l);
            HDC dc = GetDC(h);
            Glyph(dc, gr, checked);
            ReleaseDC(h, dc);
            return ret;
        }
    }
    return DefSubclassProc(h, m, w, l);
}

static LRESULT CALLBACK ParentProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m)
    {
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)w, RGB(0xF0, 0xF0, 0xF0));
        SetBkColor((HDC)w, RGB(0x2D, 0x2D, 0x2D));
        return (LRESULT)FaceBrush;
    case WM_ERASEBKGND:
    {
        RECT r;
        GetClientRect(h, &r);
        FillRect((HDC)w, &r, FaceBrush);
        return 1;
    }
    }
    return DefWindowProcW(h, m, w, l);
}

int main()
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    HMODULE ux = LoadLibraryW(L"uxtheme.dll");
    typedef int(WINAPI * SetPreferredAppModeFn)(int);
    auto setMode = (SetPreferredAppModeFn)GetProcAddress(ux, MAKEINTRESOURCEA(135));
    if (setMode)
        setMode(2); // ForceDark
    FaceBrush = CreateSolidBrush(RGB(0x2D, 0x2D, 0x2D));
    FillBrush = CreateSolidBrush(RGB(0x38, 0x38, 0x38));
    BorderBrush = CreateSolidBrush(RGB(0x96, 0x96, 0x96));
    WNDCLASSW wc = {};
    wc.lpfnWndProc = ParentProc;
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpszClassName = L"ChkBench512";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);
    HWND top = CreateWindowExW(0, wc.lpszClassName, L"chkbench", WS_OVERLAPPEDWINDOW | WS_VISIBLE | WS_CLIPCHILDREN, 50, 50, 520, 420,
                               NULL, NULL, wc.hInstance, NULL);
    NONCLIENTMETRICSW ncm = {sizeof(ncm)};
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    HFONT font = CreateFontIndirectW(&ncm.lfMessageFont);
    std::vector<HWND> boxes;
    for (int i = 0; i < 14; i++)
    {
        HWND b = CreateWindowExW(0, L"BUTTON", L"Show the selected item's full name in a tooltip",
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX, 12, 12 + i * 24, 384 - (i % 5) * 37, 20, top, (HMENU)(INT_PTR)(100 + i),
                                 wc.hInstance, NULL);
        SendMessageW(b, WM_SETFONT, (WPARAM)font, 0);
        SetWindowTheme(b, L"DarkMode_Explorer", NULL);
        if (i % 2)
            SendMessageW(b, BM_SETCHECK, BST_CHECKED, 0);
        boxes.push_back(b);
    }
    UpdateWindow(top);
    MSG msg;
    auto pump = [&]() { while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); } };
    DWORD t0 = GetTickCount();
    while (GetTickCount() - t0 < 1000)
    {
        pump();
        Sleep(10);
    }
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    const char* names[] = {"native", "clip", "dib", "overlay", "grow", "growrst"};
    for (int pass = 0; pass < 2; pass++)
        for (int mode = 0; mode < 6; mode++)
        {
            Mode = mode;
            for (HWND b : boxes)
            {
                if (mode == 0)
                    RemoveWindowSubclass(b, Sub, 1);
                else
                    SetWindowSubclass(b, Sub, 1, 0);
            }
            RedrawWindow(top, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
            pump();
            Sleep(300);
            pump();
            std::vector<double> perBox;
            for (HWND b : boxes)
            {
                std::vector<double> t;
                for (int k = 0; k < 40; k++)
                {
                    LARGE_INTEGER a, z;
                    QueryPerformanceCounter(&a);
                    RedrawWindow(b, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
                    QueryPerformanceCounter(&z);
                    t.push_back((z.QuadPart - a.QuadPart) * 1e6 / f.QuadPart);
                }
                std::sort(t.begin(), t.end());
                perBox.push_back(t[t.size() / 2]);
            }
            std::sort(perBox.begin(), perBox.end());
            double sum = 0;
            for (double v : perBox)
                sum += v;
            printf("pass %d %-8s median per checkbox %.1f us, mean %.1f us\n", pass, names[mode], perBox[perBox.size() / 2], sum / perBox.size());
            fflush(stdout);
            if (pass == 1)
            {
                // the window as painted in this mode: a BMP of its client area from the window DC
                RECT cr;
                GetClientRect(top, &cr);
                HDC wdc = GetDC(top);
                HDC mdc = CreateCompatibleDC(wdc);
                BITMAPINFO bi = {};
                bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
                bi.bmiHeader.biWidth = cr.right;
                bi.bmiHeader.biHeight = cr.bottom;
                bi.bmiHeader.biPlanes = 1;
                bi.bmiHeader.biBitCount = 24;
                void* bits;
                HBITMAP bmp = CreateDIBSection(wdc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
                HGDIOBJ old = SelectObject(mdc, bmp);
                BitBlt(mdc, 0, 0, cr.right, cr.bottom, wdc, 0, 0, SRCCOPY);
                GdiFlush();
                int stride = ((cr.right * 3 + 3) / 4) * 4;
                BITMAPFILEHEADER fh = {0x4D42, (DWORD)(sizeof(fh) + sizeof(bi.bmiHeader) + stride * cr.bottom), 0, 0, (DWORD)(sizeof(fh) + sizeof(bi.bmiHeader))};
                char fn[64];
                sprintf_s(fn, "chk_%s.bmp", names[mode]);
                FILE* fp = NULL;
                if (fopen_s(&fp, fn, "wb") == 0 && fp != NULL)
                {
                    fwrite(&fh, sizeof(fh), 1, fp);
                    fwrite(&bi.bmiHeader, sizeof(bi.bmiHeader), 1, fp);
                    fwrite(bits, stride * cr.bottom, 1, fp);
                    fclose(fp);
                }
                SelectObject(mdc, old);
                DeleteObject(bmp);
                DeleteDC(mdc);
                ReleaseDC(top, wdc);
            }
        }
    // a picture of each mode for the eye: saved as BMP of the window DC
    DestroyWindow(top);
    return 0;
}
