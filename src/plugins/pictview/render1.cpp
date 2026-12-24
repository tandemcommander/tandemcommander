// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include <zmouse.h>
#include <shlobj.h>
#include "../../common/salsamefile.h" // feature 103: is an existing target the viewed file itself?
#include "../../common/salnameorder.h" // feature 200: "the same name" by the file system's rule
#include "../../common/salsafereplace.h" // feature 545: Copy To onto an existing file
#include "../../common/salmoveback.h"  // feature 281: the move back of an entry moved aside, retried

#include "lib/pvw32dll.h"
#include "renderer.h"
#include "dialogs.h"
#include "histwnd.h"
#include "pictview.h"
#include "pictview.rh"
#include "pictview.rh2"
#include "lang/lang.rh"
#ifdef ENABLE_WIA
#include "wiawrap.h"
#endif // ENABLE_WIA
#ifdef ENABLE_TWAIN32
#include "twain/twain.h"
#include "pvtwain.h"
#endif // ENABLE_TWAIN32
#include "exif/exif.h"
#include "PixelAccess.h"
#include "wicengine.h"               // feature 111: let the shown file go and take it back
#include "../../common/salimagebuf.h" // feature 537: the ranges of a picture of any claimed size
#include "../../common/salpvpixel.h" // feature 120: the pipette reads the pixel under the cursor
// feature 267: Exif auto-rotation
#include "../../common/salexiforient.h"
#include "splloadstru8.h"            // feature 130: SplLegacyToU8Alloc

inline int sgn(int x)
{
    if (x < 0)
        return -1;
    if (x > 0)
        return 1;
    return 0;
}

void NormalizeRect(RECT* r)
{
    if (r->left > r->right)
    {
        int tmp = r->left;
        r->left = r->right;
        r->right = tmp;
    }
    if (r->top > r->bottom)
    {
        int tmp = r->top;
        r->top = r->bottom;
        r->bottom = tmp;
    }
}

// Path to focus, used by menu File/Focus (feature 150: UTF-8, 3 bytes per character - was MAX_PATH and
// lstrcpyn cut a longer path: the panel went to a cut folder or focused a cut name)
TCHAR Focus_Path[3 * MAX_PATH];

// Used by SaveAs dlg to get the current path in the source(=active) panel
HWND ghSaveAsWindow = NULL;

//****************************************************************************
//
// CRendererWindow
//

CRendererWindow::CRendererWindow(int enumFilesSourceUID, int enumFilesCurrentIndex)
    : CWindow(ooStatic)
{
    Viewer = NULL;
    PVHandle = NULL;
    PVSequence = NULL;
    ImageLoaded = DoNotAttempToLoad = Loading = LoadCanceled = PastePending = FALSE;
    fMirrorHor = fMirrorVert = FALSE;
    fAutoMirrorHor = fAutoMirrorVert = FALSE; // feature 267
    pvii.Width = pvii.Height = (DWORD)CW_USEDEFAULT;
    Comment = NULL;
    XStart = YStart = 0;
    XStretchedRange = YStretchedRange = XRange = YRange = 0;
    ZoomFactor = 0;
    ZoomIndex = 0;
    FileName = NULL;
    PipWindow = NULL;
    CurrTool = RT_HAND;
    HiddenCursor = FALSE;
    CanHideCursor = TRUE;
    Capturing = FALSE;
    HAreaBrush = NULL;
    EnumFilesSourceUID = enumFilesSourceUID;
    EnumFilesCurrentIndex = enumFilesCurrentIndex;
    PageWidth = PageHeight = 0;
    ZeroMemory(&ClientRect, sizeof(ClientRect));
    InvalidateCage(&SelectRect);
    bDrawCageRect = TRUE;
    inWMSizeCnt = 0;
    pPrintDlg = NULL;

    FileReleased = FALSE; // feature 111
    ReleasedHandle = NULL;
    ReleasedSamePath = FALSE;
    ReleasedId = NULL;
    ReleasedOp = 0;
    ImageBusy = 0;

    SavedZoomParams = FALSE;
    SavedZoomType = eZoomGeneral;
    SavedZoomFactor = 0;
    SavedXScrollPos = 0;
    SavedYScrollPos = 0;

    BrushOrg = 0;
    BeginDragDrop = FALSE;
    ShiftKeyDown = FALSE;
    ScrollTimerIsRunning = FALSE;
    bEatSBTextOnce = FALSE;

    InvalidateCage(&TmpCageRect);
}

CRendererWindow::~CRendererWindow()
{
    if (pPrintDlg != NULL)
        delete pPrintDlg;
    if (FileName != NULL)
        SalamanderGeneral->Free(FileName);
    if (HAreaBrush != NULL)
        DeleteObject(HAreaBrush);
    FreeComment();
    free(ReleasedId); // feature 111
}

void CRendererWindow::SetTitle()
{
    // the title carries the name of the viewed file: it is UTF-8 and it may be longer
    // than MAX_PATH -> heap buffer, and it is set through the W API (see below)
    size_t buffSize = (FileName != NULL ? _tcslen(FileName) : 0) + MAX_PATH + 200;
    LPTSTR buff = (LPTSTR)malloc(buffSize * sizeof(TCHAR));
    if (buff == NULL)
        return;

    if (PVHandle != NULL)
    {
        TCHAR colors[100];
        LPCTSTR fname = FileName;
        int width, height, id, nColors;
        ;

        if ((pvii.cbSize >= sizeof(pvii)) && (pvii.Format == PVF_GIF) && pvii.FSI)
        {
            width = pvii.FSI->GIF.ScreenWidth;
            height = pvii.FSI->GIF.ScreenHeight;
        }
        else
        {
            width = pvii.Width;
            height = pvii.Height;
        }

        if (!G.bShowPathInTitle && _tcsrchr(FileName, '\\'))
        {
            fname = (LPTSTR)_tcsrchr(FileName, '\\') + 1;
        }
        // feature 111: the colors of the source file (the engine's rows are always 32-bit, so
        // pvii.Colors said 16777216 for every image)
        PVImageInfo src;
        GetSourceImageInfo(&src);
        id = IDS_NCOLORS;
        nColors = src.Colors; // the defaults
        switch (src.Colors)
        {
        case PV_COLOR_HC15:
            nColors = 32768;
            break;
        case PV_COLOR_HC16:
            nColors = 65536;
            break;
        case PV_COLOR_TC24:
        case PV_COLOR_TC32:
            if (src.ColorModel == PVCM_CMYK)
                id = IDS_NCOLORS_CMYK;
            else if (src.ColorModel == PVCM_CIELAB)
                id = IDS_NCOLORS_LAB;
            else
                nColors = 16777216;
            break;
        }
        // feature 130: the title is one UTF-8 text - the file name is UTF-8, so the template, the
        // colors and the plug-in's name are loaded as UTF-8 too (with the code-page texts a
        // translated word with an accented letter sent the whole title, the name with it,
        // through the code page)
        if (IDS_NCOLORS == id)
        {
            TCHAR fmt[100];
            CQuadWord clrs(nColors, 0);
            SalamanderGeneral->ExpandPluralString(fmt, sizeof(fmt), LoadStrU8(id), 1, &clrs);
            _sntprintf_s(colors, _TRUNCATE, fmt, nColors);
        }
        else
        {
            _sntprintf_s(colors, _TRUNCATE, LoadStrU8(id), nColors);
        }
        SplU8TrimTornTail(colors);
        // "<Clipboard>" and the like are LoadStrU8() texts kept in FileName (compared with LoadStrU8()
        // elsewhere): code page -> UTF-8 here; a real name is UTF-8 and stays as it is
        char* fnameU8 = SplLegacyToU8Alloc(fname);
        if (fnameU8 != NULL)
            fname = fnameU8;
        if (pvii.NumOfImages == 1)
            _sntprintf_s(buff, buffSize, _TRUNCATE, LoadStrU8(IDS_TITLE), fname, width, height,
                         colors, (int)(ZoomFactor / (ZOOM_SCALE_FACTOR / 100)), LoadStrU8(IDS_PLUGINNAME));
        else
            _sntprintf_s(buff, buffSize, _TRUNCATE, LoadStrU8(IDS_TITLE_MULTI), fname, width, height,
                         colors, pvii.CurrentImage + 1, pvii.NumOfImages, (int)(ZoomFactor / (ZOOM_SCALE_FACTOR / 100)), LoadStrU8(IDS_PLUGINNAME));
        SplU8TrimTornTail(buff);
        if (fnameU8 != NULL)
            free(fnameU8);
    }
    else
        _tcscpy(buff, LoadStrU8(IDS_PLUGINNAME));

    // set as UTF-16 so non-ASCII file names survive; the A call is the fallback
    WCHAR* buffW = SplU8ToWAlloc(buff);
    if (buffW != NULL)
        SplSetWindowTitleW(Viewer->HWindow, buffW); // feature 100: exact also on the code-page viewer window
    else
        SalSetWindowTextU8(Viewer->HWindow, buff);
    free(buffW);
    free(buff);
}

BOOL CRendererWindow::OnFileOpen(LPCTSTR defaultDirectory)
{
    // the common dialog runs on the W layer, otherwise the user could not pick a file
    // whose name the ACP cannot express; the picked name may also exceed MAX_PATH
    const int fileSize = 4096;
    LPWSTR file = (LPWSTR)malloc(fileSize * sizeof(WCHAR));
    if (file == NULL)
        return FALSE;
    file[0] = 0;

    OPENFILENAMEW ofn;
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = HWindow;
    // I tried stuffing all extensions into the filter, but the filter stopped working.
    // MSDN mentions no limit. IrfanView handles it like this.
    WCHAR filterStr[1000];
    lstrcpynW(filterStr, LoadStrW(IDS_OPENFILTER), SizeOf(filterStr));
    LPWSTR s = filterStr;
    ofn.lpstrFilter = s;
    while (*s != 0) // create a double-null-terminated list
    {
        if (*s == L'|')
            *s = 0;
        s++;
    }
    // the name is UTF-8; feature 545: the dialog reads a folder "dir." as "dir" - it would offer the files of that
    // other folder, so it opens without an initial folder then
    WCHAR* wDefaultDirectory = defaultDirectory == NULL || SalPathWin32Alters(defaultDirectory) ? NULL : SplU8ToWAlloc(defaultDirectory);
    ofn.lpstrFile = file;
    ofn.nMaxFile = fileSize;
    ofn.nFilterIndex = 1;
    ofn.lpstrInitialDir = wDefaultDirectory;
    ofn.Flags = OFN_HIDEREADONLY | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
    // plain path: a folder or name Windows reads as another one is not offered (above)
    BOOL ok = GetOpenFileNameW(&ofn);
    if (!ok && CommDlgExtendedError() == FNERR_INVALIDFILENAME)
    { // Windows refuses to open the dialog for an invalid initial path -> retry without it
        file[0] = 0;
        ofn.lpstrInitialDir = NULL;
        // plain path: no name and no folder is given
        ok = GetOpenFileNameW(&ofn);
    }
    if (ok)
    {
        char* name = SplWToU8Alloc(file); // inside the plugin the names are UTF-8
        if (name != NULL)
        {
            EnumFilesSourceUID = -1;
            OpenImageFile(name, -1, NULL);
            free(name);
        }
    }
    free(wDefaultDirectory);
    free(file);
    return TRUE;
} /* CRendererWindow::OnFileOpen */

BOOL CRendererWindow::OpenImageFile(LPCTSTR name, int showCmd, HBITMAP hBmp)
{
    CALL_STACK_MESSAGE2(_T("CViewerWindow::OpenImageFile(%s)"), name);

    PVCODE code;
    LPPVHandle OldPVHandle = PVHandle;
    PVOpenImageExInfo oiei;

    if (showCmd != -1)
    {
        ZoomType = G.ZoomType;
    }
    else
    {
        // Opening image in an already open window
        // Don't switch to full screen if currently not in full screen although it's the default
        ZoomType = (G.ZoomType == eZoomFullScreen)
                       ? ((ZoomType == eZoomFullScreen) ? eZoomFullScreen : eShrinkToFit)
                       : G.ZoomType;
    }
    fMirrorHor = fMirrorVert = FALSE;
    fAutoMirrorHor = fAutoMirrorVert = FALSE; // feature 267
    InvalidateCage(&SelectRect);

    memset(&oiei, 0, sizeof(oiei));
    oiei.cbSize = sizeof(oiei);
    if (hBmp)
    {
        oiei.Flags = PVOF_ATTACH_TO_HANDLE;
        oiei.Handle = hBmp;
    }
    else
    {
        // 'name' is UTF-8; the WIC engine opens Unicode/long paths directly (feature 006)
        oiei.FileName = name;
    }
    FreeComment();
    code = PVW32DLL.PVOpenImageEx(&PVHandle, &oiei, &pvii, sizeof(pvii));

    if (code == PVC_OK)
    {
        DuplicateComment();
        if (hBmp)
        {
            // we must be able to delete the bitmap, therefore we read it right here
            CALL_STACK_MESSAGE1("PVW32DLL.PVReadImage");
            code = PVW32DLL.PVReadImage2(PVHandle, 0, NULL, NULL, 0, 0);
            DeleteObject(hBmp);
            if (PVSequence)
            {
                KillTimer(HWindow, IMGSEQ_TIMER_ID);
            }
            PVCurImgInSeq = PVSequence = NULL;
        }

        if ((pvii.Flags & PVFF_IMAGESEQUENCE) && (pvii.Format == PVF_GIF))
        {
            // Patch: Width/Height describe the first frame, but we need total image-screen size
            // to be able init XStretchedRange, XStart, ZoomFactor etc.
            pvii.Width = pvii.FSI->GIF.ScreenWidth;
            pvii.Height = pvii.FSI->GIF.ScreenHeight;
        }
    }
    else
    {
        if (hBmp)
            DeleteObject(hBmp);
    }
    if (showCmd != -1)
    {
        // just opening the window -> must show
        DWORD tmp = pvii.Width;
        LPPVHandle tmp2 = PVHandle;

        pvii.Width = CW_USEDEFAULT; // to prevent WM_SIZE from modifying scrollbars
        PVHandle = NULL;            // to prevent WM_PAINT handler from calling PVReaDImage
        if (code == PVC_OK)
        {
            if (G.WindowPos != WINDOW_POS_SAME)
            {
                RECT r;
                int winWidth, winHeight;

                winWidth = tmp + G.TotalNCWidth;
                winHeight = pvii.Height + G.TotalNCHeight;
                // Rebar always includes the menu and may also include the toolbar (if visible)
                GetWindowRect(Viewer->HRebar, &r);
                winHeight += r.bottom - r.top;

                if (G.StatusbarVisible && Viewer->StatusBar)
                {
                    GetWindowRect(Viewer->StatusBar->HWindow, &r);
                    winHeight += r.bottom - r.top;
                }

                GetWindowRect(Viewer->HWindow, &r); // initially same as Salamander's window

                if (G.WindowPos == WINDOW_POS_LARGER)
                {
                    // do not make window smaller than Salamander's window
                    winWidth = max(winWidth, r.right - r.left);
                    winHeight = max(winHeight, r.bottom - r.top);
                }
                // center image against the Salamander's window
                r.left -= (winWidth - (int)(r.right - r.left)) / 2;
                r.top -= (winHeight - (int)(r.bottom - r.top)) / 2;

                r.right = r.left + winWidth;
                r.bottom = r.top + winHeight;

                SalamanderGeneral->MultiMonEnsureRectVisible(&r, FALSE);

                SetWindowPos(Viewer->HWindow, 0, r.left, r.top, r.right - r.left, r.bottom - r.top,
                             SWP_NOZORDER | SWP_NOREDRAW);
            }
        }
        ShowWindow(Viewer->HWindow, showCmd);
        SetForegroundWindow(Viewer->HWindow);
        UpdateWindow(Viewer->HWindow);
        pvii.Width = tmp;
        PVHandle = tmp2;
    }

    if (code != PVC_OK)
    {
        ShowOpenError(name, code);
        // In case the new file is not recognized, we keep the old one
        if (PVHandle != NULL)
            PVW32DLL.PVCloseImage(PVHandle);
        PVHandle = OldPVHandle;
        //XRange = YRange = 0;
    }
    else
    {
        if (name != FileName)
        {
            if (FileName != NULL)
            {
                SalamanderGeneral->Free(FileName);
            }
            FileName = SalamanderGeneral->DupStr(name);
        }
        if (PVSequence)
        {
            KillTimer(HWindow, IMGSEQ_TIMER_ID);
        }
        PVCurImgInSeq = PVSequence = NULL;
        ForgetRelease(); // feature 111: the image that let its file go is closed here
        CALL_STACK_MESSAGE1("PVW32DLL.PVCloseImage");
        PVW32DLL.PVCloseImage(OldPVHandle);
        SetScrollPos(HWindow, SB_VERT, 0, FALSE);
        SetScrollPos(HWindow, SB_HORZ, 0, FALSE);
        Canceled = DoNotAttempToLoad = Loading = LoadCanceled = FALSE;
        if (hBmp)
        {
            TryEnterHandToolMode();
            ImageLoaded = TRUE;
        }
        else
        {
            ImageLoaded = FALSE;
        }
        XStart = YStart = 0;
        XStretchedRange = XRange = SalImageShownWidth(pvii.Width); // feature 537
        YRange = SalImageShownHeight(pvii.Height, pvii.HorDPI, pvii.VerDPI);
        YStretchedRange = YRange;
        ZoomFactor = ZOOM_SCALE_FACTOR;
    }
    SetTitle();

    if ((code == PVC_OK) && (hBmp == NULL))
    {
        LPTSTR path = _tcsdup(name); // the name may be longer than MAX_PATH
        if (path != NULL)
        {
            // we must not pass 'name' directly to AddToHistory, because it may already come from history
            // and that would lead to a conflict when moving entries
            AddToHistory(TRUE, path);
            LPTSTR s = _tcsrchr(path, '\\');
            if (s != NULL)
            {
                if (s == path + 2) // drives C:\, D:\, ... keep the slash and terminate just after it
                    s++;
                *s = 0;
                if (path[0] != 0)
                {
                    AddToHistory(FALSE, path);
                }
            }
            free(path);
        }
    }

    if (PVHandle)
    {
        CALL_STACK_MESSAGE1("PVW32DLL.PVSetBkHandle");
        PVW32DLL.PVSetBkHandle(PVHandle, GetCOLORREF(G.Colors[Viewer->IsFullScreen() ? vceFSTransparent : vceTransparent]));
    }
    WMSize();
    UpdateInfos();
    InvalidateRect(HWindow, NULL, FALSE);

    return (code == PVC_OK);
} /* CRendererWindow::OpenImageFile */

void CRendererWindow::ShowOpenError(LPCTSTR name, PVCODE code)
{
    // the name may be longer than MAX_PATH -> build the message on the heap
    // feature 130: one UTF-8 text - the name is UTF-8 (the code-page "<Scan>" of a scanned
    // bitmap is converted), the engine's text is ASCII, so the template is loaded as UTF-8
    LPCTSTR errFmt = LoadStrU8(IDS_ERROR_OPENING);
    LPCTSTR pvErr = PVW32DLL.PVGetErrorText(code);
    char* nameU8 = SplLegacyToU8Alloc(name);
    LPCTSTR shownName = nameU8 != NULL ? nameU8 : name;
    size_t errSize = _tcslen(errFmt) + _tcslen(shownName) + _tcslen(pvErr) + 16;
    LPTSTR errText = (LPTSTR)malloc(errSize * sizeof(TCHAR));
    if (errText != NULL)
    {
        _sntprintf_s(errText, errSize, _TRUNCATE, errFmt, shownName, pvErr);
        SalamanderGeneral->SalMessageBox(HWindow, errText, LoadStrU8(IDS_ERRORTITLE), MB_ICONEXCLAMATION);
        free(errText);
    }
    if (nameU8 != NULL)
        free(nameU8);
}

// feature 440: View Bitmap from Clipboard (Ctrl+Shift+B in the panels, PictView's menu) and the
// viewer's Paste. Since feature 006 they called the engine's PVLoadFromClipboard - a stub of the
// WIC engine that always failed, silently: an empty window. The clipboard's bitmap now takes the
// path of a capture or a scan (OpenImageFile with an attached HBITMAP). CF_BITMAP is the format the
// command is enabled for; Windows provides it from a CF_DIB / CF_DIBV5 (Win+Shift+S, Print Screen,
// a browser's Copy image). The clipboard owns its bitmap and OpenImageFile deletes the one it is given,
// so a copy is opened; the clipboard is only read (never emptied or changed).
#ifdef _DEBUG
// feature 440 (review 5): probe seam, Debug builds only (the convention of feature 125's
// TC_PROBE_UNC_*). TC_PROBE_PASTE_BITMAP="<width>x<height>" makes the paste open a bitmap of that
// size filled with one color instead of the clipboard's - a probe on the hidden desktop may not
// write the maintainer's clipboard, and that desktop cannot open it at all. FALSE = not set.
static BOOL ProbePasteBitmap(HBITMAP* out)
{
    *out = NULL;
    char value[32];
    DWORD n = GetEnvironmentVariableA("TC_PROBE_PASTE_BITMAP", value, sizeof(value));
    if (n == 0 || n >= sizeof(value))
        return FALSE;
    int w = 0, h = 0;
    if (sscanf_s(value, "%dx%d", &w, &h) != 2 || w <= 0 || h <= 0 || w > 20000 || h > 20000)
        return TRUE; // set but unusable: the paste fails (PVC_OOM) - visible in the probe
    HDC screen = GetDC(NULL);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
    ReleaseDC(NULL, screen);
    if (mem != NULL && bmp != NULL)
    {
        HGDIOBJ old = SelectObject(mem, bmp);
        HBRUSH brush = CreateSolidBrush(RGB(200, 40, 120));
        RECT r = {0, 0, w, h};
        FillRect(mem, &r, brush);
        DeleteObject(brush);
        SelectObject(mem, old);
        *out = bmp;
    }
    else if (bmp != NULL)
        DeleteObject(bmp);
    if (mem != NULL)
        DeleteDC(mem);
    return TRUE;
}
#endif // _DEBUG

BOOL CRendererWindow::PasteFromClipboard()
{
    CALL_STACK_MESSAGE1("CRendererWindow::PasteFromClipboard()");
    LPCTSTR title = LoadStrU8(IDS_CLIPBOARD_TITLE);

    PVCODE code = PVC_OK;
    HBITMAP hCopy = NULL;
#ifdef _DEBUG
    if (ProbePasteBitmap(&hCopy))
    {
        if (hCopy == NULL)
            code = PVC_OOM;
    }
    else
#endif // _DEBUG
    {
        // another program may hold the clipboard for a moment: a few short attempts (~100 ms)
        BOOL opened = FALSE;
        int attempt;
        for (attempt = 0; attempt < 5; attempt++)
        {
            if (attempt > 0)
                Sleep(20);
            if (OpenClipboard(HWindow))
            {
                opened = TRUE;
                break;
            }
        }
        if (!opened)
            code = PVC_CANNOT_OPEN_FILE;
        else
        {
            HBITMAP hClip = (HBITMAP)GetClipboardData(CF_BITMAP);
            if (hClip == NULL)
                code = PVC_UNSUP_FILE_TYPE; // the picture is gone (replaced since the command was enabled)
            else
            {
                hCopy = (HBITMAP)CopyImage(hClip, IMAGE_BITMAP, 0, 0, 0);
                if (hCopy == NULL)
                    code = PVC_OOM;
            }
            CloseClipboard();
        }
    }

    BOOL ok = FALSE;
    if (code != PVC_OK)
        ShowOpenError(title, code);
    else
    {
        ok = OpenImageFile(title, -1, hCopy) != 0; // takes over hCopy (deleted there, also on a failure)
        if (ok)
            EnumFilesSourceUID = -1; // no panel to walk from a clipboard picture; a failure keeps the old image and its walk
    }
    if (!ok && LoadCanceled && !Loading && PVHandle != NULL)
    {
        // reviews 3 and 4: a paste postponed during a load canceled that load (CMD_PASTE while
        // Loading); when the engine took the cancel (at its start - nothing decoded, no Exif turn
        // posted) OnPaint still marked the image loaded and the window showed only the background.
        // The shown image must stay (FR-004): the next paint loads it again, turn included. Only a
        // canceled load: a decode error or a load finished despite the cancel leaves LoadCanceled
        // FALSE (no retry of an undecodable image, no second turn).
        LoadCanceled = Canceled = ImageLoaded = DoNotAttempToLoad = FALSE;
        InvalidateRect(HWindow, NULL, FALSE);
    }
    Viewer->UpdateEnablers();
    Viewer->UpdateToolBar();
    return ok;
}

BOOL IsCageValid(const RECT* r)
{
    return r->left != 0x80000000;
}

void InvalidateCage(RECT* r)
{
    r->left = 0x80000000;
}

void CRendererWindow::DrawCageRect(HDC hDC, const RECT* cageRect)
{
    if (!IsCageValid(cageRect))
        return;

    RECT r = *cageRect;
    PictureToClient((POINT*)&r.left);
    PictureToClient((POINT*)&r.right);

    NormalizeRect(&r); // normalize the rectangle to avoid GDI-specific rectangle drawing quirks

    // expand the lower-right corner so we stay on the boundary of the point from its inside
    if ((DWORD)XStretchedRange > pvii.Width) // only for zoom > 100%
    {
        r.right += (LONG)((double)XStretchedRange / (double)pvii.Width - 1.0);
        r.bottom += (LONG)((double)YStretchedRange / (double)pvii.Height - 1.0);
    }

    WORD bits[8] = {0x000F, 0x001E, 0x003C, 0x0078, // 45-degree hatching
                    0x00F0, 0x00E1, 0x00C3, 0x0087};
    HBITMAP hBrushBitmap = CreateBitmap(8, 8, 1, 1, &bits);
    HBRUSH hBrush = CreatePatternBrush(hBrushBitmap);
    HDC hDC2 = (hDC != NULL) ? hDC : GetDC(HWindow);
    SetBrushOrgEx(hDC2, 0, BrushOrg, NULL); // BrushOrg changes every 100 ms
    DeleteObject(hBrushBitmap);
    HRGN hRgn = CreateRectRgn(r.left, r.top, r.right + 1, r.bottom + 1);
    int oldROP2 = SetROP2(hDC2, R2_XORPEN);
    FrameRgn(hDC2, hRgn, hBrush, 1, 1);
    SetROP2(hDC2, oldROP2);
    DeleteObject(hRgn);
    DeleteObject(hBrush);
    if (!hDC)
        ReleaseDC(HWindow, hDC2);
}

int CRendererWindow::VScroll(int ScrollRequest, int ThumbPos)
{
    if (PageHeight > YStretchedRange) // scrollbar is not shown at all, nothing to do here
        return 0;

    int oldYPos, YPos = GetScrollPos(HWindow, SB_VERT);
    oldYPos = YPos;

    switch (ScrollRequest)
    {
    case SB_LINEDOWN:
        YPos += YLine;
        break;
    case SB_LINEUP:
        YPos -= YLine;
        break;
    case SB_PAGEDOWN:
        YPos += PageHeight;
        break;
    case SB_PAGEUP:
        YPos -= PageHeight;
        break;
    case SB_THUMBPOSITION:
    case SB_THUMBTRACK:
        YPos = ThumbPos;
        break;
    }
    // clamp the range
    if (YPos < 0)
        YPos = 0;
    if (YPos > YStretchedRange - PageHeight)
        YPos = YStretchedRange - PageHeight;

    if (YPos != oldYPos)
    {
        DrawCageRect(NULL, &SelectRect);
        DrawCageRect(NULL, &TmpCageRect);
        SetScrollPos(HWindow, SB_VERT, YPos, TRUE);                                        // set the scrollbar position
                                                                                           //    ScrollWindow(HWindow, 0, oldYPos-YPos, NULL, NULL);//some people prefer ScrollWindowEx
        ScrollWindowEx(HWindow, 0, oldYPos - YPos, NULL, NULL, NULL, NULL, SW_INVALIDATE); // scroll the window content
        bDrawCageRect = FALSE;
        UpdateWindow(HWindow);
        bDrawCageRect = TRUE;
        DrawCageRect(NULL, &TmpCageRect);
        DrawCageRect(NULL, &SelectRect);
        Sleep(1);
    }
    return oldYPos - YPos; // return the delta
}

int CRendererWindow::HScroll(int ScrollRequest, int ThumbPos)
{
    if (PageWidth > XStretchedRange) // scrollbar is not shown at all, nothing to do here
        return 0;

    int oldXPos, XPos = GetScrollPos(HWindow, SB_HORZ);
    oldXPos = XPos;

    switch (ScrollRequest)
    {
    case SB_LINERIGHT:
        XPos += XLine;
        break;
    case SB_LINELEFT:
        XPos -= XLine;
        break;
    case SB_PAGERIGHT:
        XPos += PageWidth;
        break;
    case SB_PAGELEFT:
        XPos -= PageWidth;
        break;
    case SB_THUMBPOSITION:
    case SB_THUMBTRACK:
        XPos = ThumbPos;
        break;
    }
    // clamp the range
    if (XPos < 0)
        XPos = 0;
    if (XPos > XStretchedRange - PageWidth)
        XPos = XStretchedRange - PageWidth;

    if (XPos != oldXPos)
    {
        DrawCageRect(NULL, &SelectRect);
        DrawCageRect(NULL, &TmpCageRect);
        SetScrollPos(HWindow, SB_HORZ, XPos, TRUE);                                        // set the scrollbar position
                                                                                           //    ScrollWindow(HWindow, oldXPos-XPos, 0, NULL, NULL);//some people prefer ScrollWindowEx
        ScrollWindowEx(HWindow, oldXPos - XPos, 0, NULL, NULL, NULL, NULL, SW_INVALIDATE); // scroll the window content
        bDrawCageRect = FALSE;
        UpdateWindow(HWindow);
        bDrawCageRect = TRUE;
        Sleep(1);
        DrawCageRect(NULL, &TmpCageRect);
        DrawCageRect(NULL, &SelectRect);
    }
    return oldXPos - XPos; // return the delta
}

void CRendererWindow::WMSize(void)
{
    RECT rect;
    UINT32 pw, oldPW = PageWidth, oldPH = PageHeight;
    int oldRX = XStretchedRange, oldRY = YStretchedRange;
    SCROLLINFO sc;

    GetClientRect(HWindow, &rect);

    CALL_STACK_MESSAGE7(_T("CRendererWindow::WMSize: pg %dx%d, str %dx%d, cl %dx%d"),
                        PageWidth, PageHeight, XStretchedRange, YStretchedRange, rect.right, rect.bottom);

    if (pvii.Width == (DWORD)CW_USEDEFAULT)
        return; // the image has not been scanned yet

    if (IsIconic(Viewer->HWindow) || !rect.right || !rect.bottom)
        return; //we are minimized -> no point of changing size; crash otherwise

    pw = PageWidth = rect.right;
    PageHeight = rect.bottom;

    inWMSizeCnt++;

    switch (ZoomType)
    {
    case eZoomOriginal:
        ZoomFactor = ZOOM_SCALE_FACTOR;
        XStretchedRange = XRange;
        YStretchedRange = YRange;
        DetermineZoomIndex();
        break;

    case eShrinkToFit:
        if (XRange > PageWidth)
            XStretchedRange = PageWidth;
        else
            XStretchedRange = XRange;
        YStretchedRange = (int)min((__int64)YRange * XStretchedRange / XRange, (__int64)INT_MAX); // feature 537: 64 bits
        if (YStretchedRange > PageHeight)
        {
            YStretchedRange = PageHeight;
            XStretchedRange = (int)((__int64)XRange * YStretchedRange / YRange);
        }
        if (!XStretchedRange)
            XStretchedRange = 1;
        if (!YStretchedRange)
            YStretchedRange = 1;
        ZoomFactor = (__int64)ZOOM_SCALE_FACTOR * XStretchedRange / XRange;
        DetermineZoomIndex();
        break;

    case eShrinkToWidth:
        if (!Loading)
        {
            int tmp1, tmp2;

            if (inWMSizeCnt > 5)
            {
                // Looks like we have entered infinite loop
                sc.cbSize = sizeof(sc);
                sc.fMask = SIF_RANGE | SIF_PAGE;
                GetScrollInfo(HWindow, SB_VERT, &sc);
                if (sc.nMax < (int)sc.nPage)
                { // no scroll bar visible
                    GetScrollInfo(HWindow, SB_HORZ, &sc);
                    if (sc.nMax < (int)sc.nPage)
                    { // no scroll bar visible
                        // keep the current settings - prevent stack overflow
                        inWMSizeCnt--;
                        return;
                    }
                }
            }
            XStart = 0;
            YStart = 0;
            if (XRange > PageWidth)
                XStretchedRange = PageWidth;
            else
                XStretchedRange = XRange;
            ZoomFactor = (__int64)ZOOM_SCALE_FACTOR * XStretchedRange / XRange;
            YStretchedRange = (int)(YRange * ZoomFactor / ZOOM_SCALE_FACTOR);
            DetermineZoomIndex();

            sc.cbSize = sizeof(sc);
            sc.fMask = SIF_RANGE | SIF_PAGE;
            GetScrollRange(HWindow, SB_VERT, &tmp1, &tmp2);
            if (tmp2 > tmp1)
            { // max > min
                // obsolete GetScrollRange returns meaningful values unlike GetScrollInfo
                GetScrollInfo(HWindow, SB_VERT, &sc);
                if (sc.nMax >= (int)sc.nPage)
                    pw += GetSystemMetrics(SM_CXVSCROLL);
            }

            tmp1 = (int)min((__int64)YRange * pw / XRange, (__int64)INT_MAX);
            if ((tmp1 <= PageHeight) && (pw <= (UINT32)XRange))
            {
                PageWidth = pw;
                XStretchedRange = pw;
                YStretchedRange = tmp1;
            }
            else
            {
                tmp1 = pw - GetSystemMetrics(SM_CXVSCROLL);
                if (((__int64)YRange * tmp1 / XRange <= PageHeight) && (YRange >= PageHeight))
                {
                    PageWidth = pw;
                    YStretchedRange = PageHeight;
                    XStretchedRange = (int)((__int64)XRange * PageHeight / YRange);
                }
            }
        }
        break;
    case eZoomFullScreen:
        ZoomType = eShrinkToFit;
        if (!Viewer->IsFullScreen())
        {
            Viewer->ToggleFullScreen();
        }
        WMSize();
        inWMSizeCnt--;
        return;

    case eZoomGeneral:
    default:
        XStretchedRange = (int)((ZoomFactor * (__int64)XRange) / ZOOM_SCALE_FACTOR);
        YStretchedRange = (int)((ZoomFactor * (__int64)YRange) / ZOOM_SCALE_FACTOR);
        if (!XStretchedRange)
            XStretchedRange = 1;
        if (!YStretchedRange)
            YStretchedRange = 1;
        break;
    }
    if (!Loading)
    {
        if (CFGCenterImage)
        {
            if (XStretchedRange < PageWidth)
                XStart = (PageWidth - XStretchedRange) / 2;
            else
                XStart = 0;
            if (YStretchedRange < PageHeight)
                YStart = (PageHeight - YStretchedRange) / 2;
            else
                YStart = 0;
        }
    }

    sc.cbSize = sizeof(sc);
    sc.fMask = SIF_RANGE | SIF_PAGE;
    sc.nMin = 0;
    sc.nMax = XStretchedRange - 1;
    // I do not understand these ones - when nMin==nMax, Windows still show the scrollbar
    // and to make it worse with a one-pixel smaller thumb - beats me
    sc.nPage = PageWidth;
    if ((XStretchedRange > PageWidth) && (oldRX != XStretchedRange) && oldRX)
    { // i.e. we had a scrollbar and the window width changes
        sc.fMask |= SIF_POS;
        if (oldPW > (UINT32)oldRX)
        {
            // no scrollbar previously
            sc.nPos = (sc.nMax - PageWidth) / 2;
        }
        else
        {
            sc.nPos = (int)(((__int64)GetScrollPos(HWindow, SB_HORZ) + oldPW / 2) * XStretchedRange / oldRX - PageWidth / 2);
        }
    }
    SetScrollInfo(HWindow, SB_HORZ, &sc, TRUE /*redraw*/);
    sc.nMin = 0;
    sc.nMax = YStretchedRange - 1;
    sc.nPage = PageHeight;
    if ((YStretchedRange > PageHeight) && (oldRY != YStretchedRange) && oldRY && oldPH)
    { // i.e. we had a scrollbar and the window height changes
        sc.fMask |= SIF_POS;
        if (oldPH > (UINT32)oldRY)
        {
            // no scrollbar previously
            sc.nPos = (sc.nMax - PageHeight) / 2;
        }
        else
        {
            sc.nPos = (int)(((__int64)GetScrollPos(HWindow, SB_VERT) + oldPH / 2) * YStretchedRange / oldRY - PageHeight / 2);
        }
    }
    SetScrollInfo(HWindow, SB_VERT, &sc, TRUE /*redraw*/);
    PVW32DLL.PVSetStretchParameters(PVHandle, XStretchedRange * (1 - 2 * fMirrorHor),
                                    YStretchedRange * (1 - 2 * fMirrorVert), /*pvii.Colors == 2 ? BLACKONWHITE : */ COLORONCOLOR);
    SetTitle();
    Viewer->SetupStatusBarItems();
    Viewer->UpdateToolBar();
    inWMSizeCnt--;
}

void CRendererWindow::DetermineZoomIndex(void)
{
    __int64 zf = ZoomFactor;

    ZoomIndex = 0;

    // feature 537: a picture over 100,000 times wider than the window gives 0 - doubling it below
    // never ended and the viewer hung
    if (zf < 1)
        zf = 1;

    if (zf > ZOOM_SCALE_FACTOR)
    {
        for (; zf >= 2 * ZOOM_SCALE_FACTOR; zf /= 2)
        {
            ZoomIndex += 2 * 3;
        }
        while (zf > (ZOOM_SCALE_FACTOR * ZOOM_STEP_FACT) / 1000)
        {
            ZoomIndex += 2;
            zf = (zf * 1000) / ZOOM_STEP_FACT;
        }
        if (zf > ZOOM_SCALE_FACTOR)
        {
            ZoomIndex++;
        }
    }
    else if (zf < ZOOM_SCALE_FACTOR)
    {
        //     ZoomIndex = -1;
        for (; zf <= ZOOM_SCALE_FACTOR / 2; zf *= 2)
        {
            ZoomIndex -= 2 * 3;
        }
        while (zf <= (ZOOM_SCALE_FACTOR * 1000) / ZOOM_STEP_FACT)
        {
            ZoomIndex -= 2;
            zf = (zf * ZOOM_STEP_FACT) / 1000;
        }
        if (zf < ZOOM_SCALE_FACTOR)
        {
            ZoomIndex--;
        }
    }
    /*
   if (zf != ZOOM_SCALE_FACTOR)
   if (zf > ZOOM_SCALE_FACTOR)
   {
     ZoomIndex = 1;
     for ( ; zf >= 2*ZOOM_SCALE_FACTOR; zf /= 2)
       ZoomIndex += 2*3;
     while (zf > (ZOOM_SCALE_FACTOR * ZOOM_STEP_FACT) / 1000)
     {
       ZoomIndex += 2;
       zf = (zf * 1000) / ZOOM_STEP_FACT;
     }
   }
   else
   {
     ZoomIndex = -1;
     for ( ; zf <= ZOOM_SCALE_FACTOR/2; zf *= 2)
       ZoomIndex -= 2*3;
     while (zf < (ZOOM_SCALE_FACTOR * 1000) / ZOOM_STEP_FACT)
     {
       ZoomIndex -= 2;
       zf = (zf * ZOOM_STEP_FACT) / 1000;
     }
   }
 */
}

void CRendererWindow::AdjustZoomFactor(void)
{
    int i = ZoomIndex / 2;

    ZoomFactor = ZOOM_SCALE_FACTOR;

    if (i > 0)
    {
        for (; i > 2; i -= 3)
            ZoomFactor *= 2;
        while (i-- > 0)
            ZoomFactor = (ZoomFactor * ZOOM_STEP_FACT) / 1000; /*Root[2, 3]*/
    }
    else
    {
        for (; i < -2; i += 3)
            ZoomFactor /= 2;
        while (i++ < 0)
            ZoomFactor = (ZoomFactor * 1000) / ZOOM_STEP_FACT; /*Root[2, 3]*/
    }
    if (ZoomFactor > ZOOM_MAX * ZOOM_SCALE_FACTOR)
        ZoomFactor = ZOOM_MAX * ZOOM_SCALE_FACTOR; //max factor 1000%
    if (ZoomFactor < 50)
    {
        ZoomFactor = 50;
        DetermineZoomIndex();
    }
}

void CRendererWindow::ZoomIn(void)
{
    if (!Loading && (ZoomFactor < ZOOM_MAX * ZOOM_SCALE_FACTOR))
    {
        __int64 OldZoomFactor = ZoomFactor;

        ZoomType = eZoomGeneral;
        if (ZoomIndex & 1)
            ZoomIndex++;
        else
            ZoomIndex += 2;
        AdjustZoomFactor();
        if ((ZoomFactor >= (__int64)(0.25 * ZOOM_SCALE_FACTOR)) &&
            (ZoomFactor / (ZOOM_SCALE_FACTOR / 100) == OldZoomFactor / (ZOOM_SCALE_FACTOR / 100)))
        {
            // Users don't like if the initial zoom factor is e.g. 79.375% and when they
            // hit Zoom In, a standard 79.428% zoom is obtained. From their perspective,
            // the window title still says 79% and due to the small difference the image
            // is enlarged by a single line/column or not at all.
            ZoomIndex += 2;
            AdjustZoomFactor();
        }
        WMSize();
        InvalidateRect(HWindow, NULL, FALSE);
    }
}

void CRendererWindow::ZoomOut(void)
{
    if (!Loading)
    {
        __int64 OldZoomFactor = ZoomFactor;

        ZoomType = eZoomGeneral;
        if (ZoomIndex & 1)
            ZoomIndex--;
        else
            ZoomIndex -= 2;
        AdjustZoomFactor();
        if ((ZoomFactor >= (__int64)(0.25 * ZOOM_SCALE_FACTOR)) &&
            (ZoomFactor / (ZOOM_SCALE_FACTOR / 100) == OldZoomFactor / (ZOOM_SCALE_FACTOR / 100)))
        {
            // Users don't like if the initial zoom factor is e.g. 79.499% and when they
            // hit Zoom Out, a standard 79.428% zoom is obtained. From their perspective,
            // the window title still says 79% and due to the small difference the image
            // is shrunk by a single line/column or not at all.
            ZoomIndex -= 2;
            AdjustZoomFactor();
        }
        WMSize();
        InvalidateRect(HWindow, NULL, FALSE);
    }
}

void CRendererWindow::ZoomTo(int zoomPercent)
{
    if (!Loading)
    {
        __int64 OldZoomFactor = ZoomFactor;

        if (zoomPercent < 0)
        { // we should ask via a dialog
            // CZoomDialog works with percentage values scaled with (ZOOM_SCALE_FACTOR / 100)
            // This is to allow 2 decimal digits precision
            zoomPercent = (int)ZoomFactor; //(int)((double)ZoomFactor) / (ZOOM_SCALE_FACTOR / 100);
            CZoomDialog dlg(HWindow, &zoomPercent);
            if (dlg.Execute() != IDOK)
                return;
            ZoomFactor = zoomPercent;
        }
        else
        {
            ZoomFactor = (__int64)(((double)zoomPercent / 100.0) * (ZOOM_SCALE_FACTOR / 100));
        }
        ZoomType = eZoomGeneral;
        if (ZoomFactor > ZOOM_MAX * ZOOM_SCALE_FACTOR)
        {
            ZoomFactor = ZOOM_MAX * ZOOM_SCALE_FACTOR; //max factor 1600%
        }
        if (!ZoomFactor)
        {
            ZoomFactor = 1;
        }
        DetermineZoomIndex();
        WMSize();
        InvalidateRect(HWindow, NULL, FALSE);
    }
}

void CRendererWindow::OnContextMenu(const POINT* p)
{
    CGUIMenuPopupAbstract* popup = SalamanderGUI->CreateMenuPopup();
    if (popup != NULL)
    {
        popup->LoadFromTemplate(HLanguage, PopupMenuTemplate, Viewer->Enablers,
                                Viewer->HGrayToolBarImageList, Viewer->HHotToolBarImageList);
        popup->UpdateItemsState();
        popup->Track(MENU_TRACK_RIGHTBUTTON, p->x, p->y, HWindow, NULL);
        SalamanderGUI->DestroyMenuPopup(popup);
    }
}

BOOL WINAPI ProgressProcedure(int done, void* data)
{
    //   if (GetInputState()) //any mouse/keyboard events in the queue?
    {
        MSG msg;

        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
        {
            if (!TranslateAccelerator(((CRendererWindow*)data)->HWindow, G.HAccel, &msg))
            {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }

            // John, Petr: returning early before draining all messages caused
            // PictView to close under W2K and Salamander would not become active afterwards
            // Patera 2002.08.11: must be conditionally enabled to allow e.g. fast
            // browsing between pages, before the current one is fully loaded
            if (((CRendererWindow*)data)->IsCanceled())
            {
                if (msg.message == WM_COMMAND)
                {
                    WORD cmd = LOWORD(msg.wParam);
                    if (cmd == CMD_PREVPAGE ||
                        cmd == CMD_NEXTPAGE ||
                        cmd == CMD_LASTPAGE ||
                        cmd == CMD_FIRSTPAGE ||
                        cmd == CMD_PAGE_INTERNAL ||
                        cmd == CMD_FILE_FIRST ||
                        cmd == CMD_FILE_PREV ||
                        cmd == CMD_FILE_NEXT ||
                        cmd == CMD_FILE_PREVSELFILE ||
                        cmd == CMD_FILE_NEXTSELFILE ||
                        cmd == CMD_FILE_LAST ||
                        cmd == CMD_RELOAD ||
                        cmd == CMD_PASTE) // feature 440: postponed until the load is canceled
                    {
                        return TRUE;
                    }
                }
            }
        }

        if (((CRendererWindow*)data)->IsCanceled())
            return TRUE;
    }
    return FALSE;
}

BOOL WINAPI ProgressProcedure2(int done, void* data)
{
    ((CRendererWindow*)data)->Viewer->SetProgress(done);
    return ProgressProcedure(done, data);
}

BOOL CRendererWindow::PageAvailable(BOOL next)
{
    if (next)
        return pvii.CurrentImage + 1 < pvii.NumOfImages;
    else
        return pvii.CurrentImage > 0;
}

BOOL CRendererWindow::OnSetCursor(DWORD lParam)
{
    if (HiddenCursor)
    {
        SetCursor(NULL);
        return TRUE;
    }

    if (!Loading && !ImageLoaded)
    {
        SetCursor(LoadCursor(NULL, IDC_ARROW));
        return TRUE;
    }

    WORD nHittest = LOWORD(lParam);
    if (nHittest == HTCLIENT)
    {
        BOOL controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
        BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

        switch (CurrTool)
        {
        case RT_HAND:
        {
            if (controlPressed && !altPressed && !shiftPressed)
                SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_ZOOMIN)));
            else if (!controlPressed && !altPressed && shiftPressed)
                SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_ZOOMOUT)));
            else
                SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_HAND1)));
            return TRUE;
        }

        case RT_ZOOM:
        {
            // background condition: during cage dragging, SHIFT cannot trigger ZOOMOUT
            if (!controlPressed && !altPressed && shiftPressed && (GetCapture() == NULL || BeginDragDrop))
                SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_ZOOMOUT)));
            else
                SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_ZOOMIN)));
            return TRUE;
        }

        case RT_PIPETTE:
        {
            if (controlPressed && !altPressed && !shiftPressed)
                SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_ZOOMIN)));
            else if (!controlPressed && !altPressed && shiftPressed)
                SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_ZOOMOUT)));
            else
                SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_PIPETA)));
            return TRUE;
        }

        case RT_SELECT:
        {
            // the selection cursor is not visible over the gray area surrounding the image
            // so we will show the standard cursor there instead
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(HWindow, &p);
            if (p.x >= XStart && p.x < XStart + XStretchedRange &&
                p.y >= YStart && p.y < YStart + YStretchedRange)
                SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_SELECT)));
            else
                SetCursor(LoadCursor(NULL, IDC_ARROW));
            return TRUE;
        }

        default:
        {
            if (Loading)
            {
                if (!HiddenCursor)
                    SetCursor(LoadCursor(NULL, IDC_WAIT));
                return TRUE;
            }
        }
        }
        /*#ifndef ENABLE_TOOL_TIP
    if (PipWindow)
    {
      SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_PIPETA)));
      return TRUE;
    }
#endif
    if (ImageLoaded)
    {
      if (XStretchedRange > PageWidth || YStretchedRange > PageHeight)
      {
        SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_HAND1)));
        return TRUE;
      }
    }
    if (Loading)
    {
      SetCursor(LoadCursor(NULL, IDC_WAIT));
      return TRUE;
    }*/
    }
    //#ifndef ENABLE_TOOL_TIP
    //  else
    //   if (PipWindow)
    //    ShowWindow(PipWindow, SW_HIDE);
    //#endif
    return FALSE;
}

PVCODE SimplifyImageSequence(LPPVHandle hPVImage, HDC dc, int ScreenWidth, int ScreenHeight, LPPVImageSequence& pSequence, const COLORREF& bgColor)
{
    HDC hMemDC, hMemDC2;
    HBITMAP hMemBmp, hOldBmp, hTargetBmp;
    DWORD PutType;
    RECT rct, rctFull;
    HBRUSH hBr;
    int dispMethod = PVDM_UNDEFINED;
    LPPVImageSequence pSeq = pSequence;

    hMemBmp = CreateCompatibleBitmap(dc, ScreenWidth, ScreenHeight);
    hMemDC = CreateCompatibleDC(dc);
    SelectObject(hMemDC, hMemBmp);

    rct.left = rct.top = 0;
    rct.right = ScreenWidth;
    rct.bottom = ScreenHeight;
    rctFull = rct;

    //   hBr = CreateSolidBrush(pvii.FSI->GIF.BgColor);
    hBr = CreateSolidBrush(bgColor);
    FillRect(hMemDC, &rct, hBr); // image area

    hMemDC2 = CreateCompatibleDC(hMemDC);
    while (pSeq)
    {
        // The GIF89a spec doesn't say anything
        // GIF Construction Set help say dispMethod should be applied AFTER
        // MSIE, NN, Irfan do apply it AFTER
        // XnView (and PictView until 2004.05.24) applies it BEFORE
        // 2009.12.08: odrazka.gif: fill only the area of the subimage
        if ((dispMethod == PVDM_BACKGROUND) || (dispMethod == PVDM_PREVIOUS) /*|| (dispMethod == PVDM_UNDEFINED)*/)
        {
            FillRect(hMemDC, &rct, hBr);
        }
        dispMethod = pSeq->DisposalMethod;
        rct = pSeq->Rect;
        rct.right -= rct.left;
        rct.bottom -= rct.top;
        if (pSeq->TransparentHandle)
        {
            hOldBmp = (HBITMAP)SelectObject(hMemDC2, pSeq->TransparentHandle);
            BitBlt(hMemDC, rct.left, rct.top, rct.right, rct.bottom,
                   hMemDC2, 0, 0, SRCAND);
            SelectObject(hMemDC2, hOldBmp);
            PutType = SRCINVERT;
            DeleteObject(pSeq->TransparentHandle);
            pSeq->TransparentHandle = NULL;
        }
        else
        {
            PutType = SRCCOPY;
        }
        hOldBmp = (HBITMAP)SelectObject(hMemDC2, pSeq->ImgHandle);
        BitBlt(hMemDC, rct.left, rct.top, rct.right, rct.bottom,
               hMemDC2, 0, 0, PutType);

        hTargetBmp = CreateCompatibleBitmap(dc, ScreenWidth, ScreenHeight);
        SelectObject(hMemDC2, hTargetBmp);
        BitBlt(hMemDC2, 0, 0, ScreenWidth, ScreenHeight, hMemDC, 0, 0, SRCCOPY);
        rct = pSeq->Rect;
        pSeq->Rect.left = pSeq->Rect.top = 0;
        pSeq->Rect.right = ScreenWidth;
        pSeq->Rect.bottom = ScreenHeight;
        /*      hTargetBmp = CreateCompatibleBitmap(dc, rct.right, rct.bottom);
      SelectObject(hMemDC2, hTargetBmp);
      BitBlt(hMemDC2, 0, 0, rct.right, rct.bottom, hMemDC, rct.left, rct.top, SRCCOPY);*/
        SelectObject(hMemDC2, hOldBmp);
        DeleteObject(pSeq->ImgHandle);
        pSeq->ImgHandle = hTargetBmp;

        pSeq = pSeq->pNext;
    }
    DeleteDC(hMemDC2);
    DeleteObject(hBr);
    DeleteDC(hMemDC);
    DeleteObject(hMemBmp);
    return PVC_OK;
} /* SimplifyImageSequence */

void CRendererWindow::SimplifyImageSequence(HDC dc)
{
    int ScreenWidth, ScreenHeight;
    COLORREF bgColor(GetCOLORREF(G.Colors[Viewer->IsFullScreen() ? vceFSBackground : vceBackground]));

    if (pvii.Format == PVF_GIF)
    {
        ScreenWidth = pvii.FSI->GIF.ScreenWidth;
        ScreenHeight = pvii.FSI->GIF.ScreenHeight;
    }
    else
    {
        ScreenWidth = pvii.Width;
        ScreenHeight = pvii.Height;
    }
    PVW32DLL.SimplifyImageSequence(PVHandle, dc, ScreenWidth, ScreenHeight, PVSequence, bgColor);
    if (PVSequence && PVSequence->pNext)
    {
        // At least 2 images
        SetTimer(HWindow, IMGSEQ_TIMER_ID, PVSequence->Delay /*milliseconds*/, NULL);
    }
}

void CRendererWindow::PaintImageSequence(PAINTSTRUCT* ps, HDC dc, BOOL bTopLeft)
{
    HDC hMemDC;
    HBITMAP hOldBmp;
    int ScreenWidth, ScreenHeight, x, y, w, h;

    DrawCageRect(dc, &SelectRect);
    DrawCageRect(dc, &TmpCageRect);

    if (pvii.Format == PVF_GIF)
    {
        ScreenWidth = pvii.FSI->GIF.ScreenWidth;
        ScreenHeight = pvii.FSI->GIF.ScreenHeight;
    }
    else
    {
        ScreenWidth = pvii.Width;
        ScreenHeight = pvii.Height;
    }
    if (fMirrorHor)
        ScreenWidth = -ScreenWidth;
    if (fMirrorVert)
        ScreenHeight = -ScreenHeight;

    if (!PVCurImgInSeq)
    {
        return;
    }
    hMemDC = CreateCompatibleDC(dc);

    hOldBmp = (HBITMAP)SelectObject(hMemDC, PVCurImgInSeq->ImgHandle);

    if (bTopLeft)
    {
        x = y = 0;
        w = ScreenWidth;
        h = ScreenHeight;
    }
    else
    {
        x = XStart - GetScrollPos(HWindow, SB_HORZ) +
            PVCurImgInSeq->Rect.left * XStretchedRange / ScreenWidth;
        y = YStart - GetScrollPos(HWindow, SB_VERT) +
            PVCurImgInSeq->Rect.top * YStretchedRange / ScreenHeight;
        w = (PVCurImgInSeq->Rect.right - PVCurImgInSeq->Rect.left) * XStretchedRange / ScreenWidth;
        h = (PVCurImgInSeq->Rect.bottom - PVCurImgInSeq->Rect.top) * YStretchedRange / ScreenHeight;
    }
    if (fMirrorHor)
        x += XStretchedRange;
    if (fMirrorVert)
        y += YStretchedRange;

    StretchBlt(dc, x, y, w, h,
               hMemDC, 0, 0, PVCurImgInSeq->Rect.right - PVCurImgInSeq->Rect.left,
               PVCurImgInSeq->Rect.bottom - PVCurImgInSeq->Rect.top, SRCCOPY);

    if (!bTopLeft)
    {
        DrawCageRect(dc, &TmpCageRect);
        DrawCageRect(dc, &SelectRect);
    }

    SelectObject(hMemDC, hOldBmp);

    DeleteDC(hMemDC);
} /* CRendererWindow::PaintImageSequence */

// (x, y): the shown position in the image (ClientToPicture). Feature 120: the viewer mirrors when it
// draws, the rows stay as decoded - a mirrored image showed the color of the pixel opposite the cursor
bool CRendererWindow::GetRGBAtCursor(int x, int y, RGBQUAD* pRGB, int* pIndex)
{
    int rowX, rowY;
    if (PVHandle == NULL || !SalPvShownToRow(x, y, (int)pvii.Width, (int)pvii.Height, fMirrorHor, fMirrorVert, &rowX, &rowY))
        return false;
    return PVW32DLL.GetRGBAtCursor(PVHandle, pvii.Colors, rowX, rowY, pRGB, pIndex);
}

void CRendererWindow::UpdatePipetteTooltip()
{
    HDC dc;
    SIZE size;
    RGBQUAD rgb;
    POINT pos, pos2, posInImg;
    COLORREF rgbRef;

    if (!PipWindow)
    {
        return;
    }
    dc = GetDC(HWindow);
    SelectObject(dc, GetStockObject(ANSI_VAR_FONT));
    GetCursorPos(&pos);
    ScreenToClient(HWindow, &pos);
    rgbRef = GetPixel(dc, pos.x, pos.y);
    rgb = *(RGBQUAD*)&rgbRef;
    pos2.x = pos.x - XStart + GetScrollPos(HWindow, SB_HORZ);
    pos2.y = pos.y - YStart + GetScrollPos(HWindow, SB_VERT);
    ClientToScreen(HWindow, &pos);
    if ((pos2.x >= 0) && (pos2.x < XStretchedRange) &&
        (pos2.y >= 0) && (pos2.y < YStretchedRange))
    {
        int ind;

        // feature 120: in 64 bits - a large image zoomed in overflowed 32 (another pixel, or none)
        posInImg.x = (int)((__int64)pos2.x * pvii.Width / XStretchedRange);
        posInImg.y = (int)((__int64)pos2.y * pvii.Height / YStretchedRange);

        if (GetRGBAtCursor(posInImg.x, posInImg.y, &rgb, &ind))
        {
            _stprintf(toolTipText, LoadStrU8(G.PipetteInHex ? IDS_RGBXY_HEX : IDS_RGBXY),
                      posInImg.x, posInImg.y, rgb.rgbRed, rgb.rgbGreen, rgb.rgbBlue);

            _ASSERTE(_tcslen(toolTipText) < SizeOf(toolTipText));
            if (pvii.Colors <= 256)
            {
                _stprintf(toolTipText + _tcslen(toolTipText), LoadStrU8(IDS_INDEX), ind);
                _ASSERTE(_tcslen(toolTipText) < SizeOf(toolTipText));
            }
        }
    }
    else
    {
        _stprintf(toolTipText, LoadStrU8(G.PipetteInHex ? IDS_RGB_HEX : IDS_RGB),
                  rgb.rgbBlue, rgb.rgbGreen, rgb.rgbRed);
    }

    // request WM_MOUSELEAVE when the cursor leaves the window
    // this variant also covers quick mouse exits, where
    // the tooltip remained visible with the old handling
    if (!IsWindowVisible(PipWindow))
    {
        TRACKMOUSEEVENT tme;
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = HWindow;
        _TrackMouseEvent(&tme);
    }

    SalGetTextExtentPoint32U8(dc, toolTipText, (int)_tcslen(toolTipText), &size);
    MoveWindow(PipWindow, pos.x + 2, pos.y + 2, size.cx + 7, size.cy + 3, TRUE);
    ShowWindow(PipWindow, SW_SHOW);
    InvalidateRect(PipWindow, NULL, FALSE);
    ReleaseDC(HWindow, dc);
} /* CRendererWindow::UpdatePipetteTooltip */

void CRendererWindow::UpdateInfos()
{
    if (PipWindow)
    {
        UpdatePipetteTooltip();
    }
    Viewer->SetStatusBarTexts();
} /* void CRendererWindow::UpdateInfos */

void CRendererWindow::ClientToPicture(POINT* p)
{
    // j.r. FIXME: Honza, is this OK?
    // please take a look at the rest of the code where these conversions are scattered and convert them to call this one
    if (XStretchedRange == 0 || YStretchedRange == 0)
    {
        p->x = 0;
        p->y = 0;
        return;
    }
    // feature 120: in 64 bits - a large image zoomed in overflowed 32 (e.g. 20000 pixels at 1600 %)
    p->x = (int)((__int64)(p->x - XStart + GetScrollPos(HWindow, SB_HORZ)) * (int)pvii.Width / XStretchedRange);
    p->y = (int)((__int64)(p->y - YStart + GetScrollPos(HWindow, SB_VERT)) * (int)pvii.Height / YStretchedRange);
}

void CRendererWindow::PictureToClient(POINT* p)
{
    // j.r. FIXME: Honza, is this OK?
    // please take a look at the rest of the code where these conversions are scattered and convert them to call this one
    p->x = (int)(p->x * ((double)XStretchedRange / (double)pvii.Width)) + XStart - GetScrollPos(HWindow, SB_HORZ);
    p->y = (int)(p->y * ((double)YStretchedRange / (double)pvii.Height)) + YStart - GetScrollPos(HWindow, SB_VERT);
}

// clip rectangle 'r' with the rectangle defined by left/top/right/bottom
void ClipRect(RECT* r, int left, int top, int right, int bottom)
{
    if (r->left < left)
        r->left = left;
    if (r->right < left)
        r->right = left;
    if (r->top < top)
        r->top = top;
    if (r->bottom < top)
        r->bottom = top;

    if (r->left >= right)
        r->left = right - 1;
    if (r->right >= right)
        r->right = right - 1;
    if (r->top >= bottom)
        r->top = bottom - 1;
    if (r->bottom >= bottom)
        r->bottom = bottom - 1;
}

LRESULT CRendererWindow::OnPaint()
{
    PAINTSTRUCT ps;
    HDC dc;
    HRGN hRgn = NULL;
    struct
    {
        RGNDATAHEADER rdh;
        RECT rects[4];
    } rgnData;

    if ((ImageLoaded || Loading) && !PVSequence /*&& (fMirrorHor || fMirrorVert || (XStretchedRange > 4000) || (YStretchedRange > 4000))*/)
    {
        // Optimize only if having loaded mirrored or huge still image
        hRgn = CreateRectRgn(0, 0, 1, 1);
        if (hRgn)
        {
            int size;

            // GetRegionData must be called before BeginPaint
            GetUpdateRgn(HWindow, hRgn, FALSE);
            size = GetRegionData(hRgn, 0, NULL);
            if (size <= sizeof(rgnData))
            {
                GetRegionData(hRgn, sizeof(rgnData), (LPRGNDATA)&rgnData);
#if defined(DEBUG) || defined(_DEBUG)
                char s[256];
                sprintf(s, "UpdateRgn: #: %u, bnd: (%d,%d)-(%d,%d), 1st: (%d,%d)-(%d,%d), 2nd: (%d,%d)-(%d,%d)\n",
                        rgnData.rdh.nCount, rgnData.rdh.rcBound.left, rgnData.rdh.rcBound.top, rgnData.rdh.rcBound.right, rgnData.rdh.rcBound.bottom,
                        rgnData.rects[0].left, rgnData.rects[0].top, rgnData.rects[0].right, rgnData.rects[0].bottom,
                        rgnData.rects[1].left, rgnData.rects[1].top, rgnData.rects[1].right, rgnData.rects[1].bottom);
                OutputDebugStringA(s);
#endif
            }
            else
            {
                DeleteObject(hRgn);
                hRgn = NULL;
            }
        }
    }

    if (hRgn)
    {
        GetUpdateRect(HWindow, &rgnData.rdh.rcBound, FALSE);
    }
    dc = BeginPaint(HWindow, &ps);
    if (hRgn)
    {
        // NT4: ps.rcPaint seems to be empty if GetUpdateRgn or GetUpdateRect was called!!!
        ps.rcPaint = rgnData.rdh.rcBound;
    }
    //   TRACE_I("paint left="<<ps.rcPaint.left<<" top="<<ps.rcPaint.top<<" right="<<ps.rcPaint.right<<" bottom="<<ps.rcPaint.bottom);

    if (HAreaBrush == NULL)
    {
        HAreaBrush = CreateSolidBrush(GetCOLORREF(G.Colors[Viewer->IsFullScreen() ? vceFSBackground : vceBackground]));
    }

    if (ImageLoaded || Loading)
    {
        if (PVSequence)
        {
            FillRect(dc, &ps.rcPaint, HAreaBrush); // entire window

            PaintImageSequence(&ps, dc, FALSE);
        }
        else
        {
            if (CFGCenterImage)
            {
                RECT r;
                r.left = r.top = 0;
                r.right = ps.rcPaint.right;
                r.bottom = YStart;
                FillRect(dc, &r, HAreaBrush);
                r.top = YStart;
                r.right = XStart;
                r.bottom = ps.rcPaint.bottom;
                FillRect(dc, &r, HAreaBrush);
                r.left = XStart + XStretchedRange;
                r.right = ps.rcPaint.right;
                FillRect(dc, &r, HAreaBrush);
                r.top = YStart + YStretchedRange;
                r.right = r.left;
                r.left = XStart;
                FillRect(dc, &r, HAreaBrush);
            }

            if (!hRgn)
            {
                rgnData.rdh.nCount = 1;
                rgnData.rects[0] = ps.rcPaint;
            }
            DWORD i;
            for (i = 0; i < rgnData.rdh.nCount; i++)
            {
                int X = XStart - GetScrollPos(HWindow, SB_HORZ);
                int Y = YStart - GetScrollPos(HWindow, SB_VERT);
                // Help optimize drawing, needed only when using the PVEXEWrapper
                if (X + XStretchedRange < rgnData.rects[i].right)
                {
                    rgnData.rects[i].right = X + XStretchedRange;
                }
                if (Y + YStretchedRange < rgnData.rects[i].bottom)
                {
                    rgnData.rects[i].bottom = Y + YStretchedRange;
                }
                if (X > rgnData.rects[i].left)
                {
                    rgnData.rects[i].left = X;
                }
                if (Y > rgnData.rects[i].top)
                {
                    rgnData.rects[i].top = Y;
                }
                PVW32DLL.PVDrawImage(PVHandle, dc, X, Y, &rgnData.rects[i]);
            }
        }
        if (bDrawCageRect)
        {
            // Selection rectangle is not painted now if we're just scrolling
            DrawCageRect(dc, &SelectRect);
            DrawCageRect(dc, &TmpCageRect);
        }
    }
    else
    {
        FillRect(dc, &ps.rcPaint, HAreaBrush);

        if ((PVHandle != NULL) && !DoNotAttempToLoad)
        {
            PVCODE code;
            BOOL turnSkipped = FALSE; // feature 440 (review 5)
            HCURSOR oldCursor = NULL;
            if (!HiddenCursor)
            {
                oldCursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
            }

            DoNotAttempToLoad = TRUE;
            Canceled = FALSE;
            LoadCanceled = FALSE;
            Loading = TRUE;
            Viewer->UpdateEnablers(); // after setting the Loading variable the Fullscreen enabler changes
            Viewer->UpdateToolBar();
            LoadingDC = dc;
            XStartLoading = XStart;
            YStartLoading = YStart;
            if (pvii.Flags & PVFF_IMAGESEQUENCE)
            {
                code = PVW32DLL.PVReadImageSequence(PVHandle, &PVSequence);
                if (code == PVC_OK)
                {
                    SimplifyImageSequence(dc);
                    PVCurImgInSeq = PVSequence;
                    PaintImageSequence(&ps, dc, FALSE);
                }
            }
            else
            {
                BOOL bAlreadyLoaded = FALSE;
                RECT drect;

                GetClientRect(HWindow, &drect);
                drect.left = XStart;
                drect.top = YStart;
                drect.right = min(drect.right, XStart + XStretchedRange);
                drect.bottom = min(drect.bottom, YStart + YStretchedRange);

                // feature 267: a JPEG with an Exif block (the engine reports PVFF_EXIF since 267; the
                // old engine did too - the WIC engine of 006 did not, so this never ran). The
                // orientation is read by the engine through WIC from the open file - EXIF.DLL's
                // EXIFGetOrientationInfo took a code-page name (the viewer's name is UTF-8) and let
                // the thumbnail's IFD win. Turned by the tag alone, as the panel thumbnails are (064):
                // the old exception "the pixel size recorded in the block is portrait or differs -
                // do not turn" showed half of the standard orientation samples wrong. Other formats
                // (TIFF, camera raw files) are left as they were.
                if (FileName != NULL && pvii.Format == PVF_JPG && (pvii.Flags & PVFF_EXIF) && G.AutoRotate)
                {
                    CSalExifTurn turn = SalExifOrientTurn(WicGetExifOrientation(PVHandle));
                    if (turn.Quarter != 0 || turn.MirrorHor || turn.MirrorVert)
                    {
                        Viewer->InitProgressBar();
                        code = PVW32DLL.PVReadImage2(PVHandle, NULL, NULL, ProgressProcedure2 /*NULL*/, this, pvii.CurrentImage);
                        Viewer->KillProgressBar();
                        Viewer->SetStatusBarTexts(IDS_SB_AUTOROTATING);
                        bAlreadyLoaded = TRUE;
                        if (PVC_OK == code && PastePending)
                        {
                            // feature 440 (review 5): Ctrl+V during this decode postponed a paste; the
                            // engine finished the decode anyway (it takes a cancel only at its start).
                            // The turn posted now would run after the paste and turn the pasted
                            // picture - not posted; the load counts as canceled, so a paste that fails
                            // loads the image again, turn included (PasteFromClipboard)
                            turnSkipped = TRUE;
                        }
                        else if (PVC_OK == code)
                        {
                            // the turn first: CMD_ROTATE_* turns the picture the other way while a
                            // mirror is on - a mirror the user kept over a reopen (ReopenKeepingView)
                            // is on here, so the command is chosen for the picture to turn as the tag
                            // says; the mirrors of the tag are applied after it, on top of the user's
                            if (turn.Quarter != 0)
                                PostMessage(HWindow, WM_COMMAND, ((turn.Quarter > 0) != (!fMirrorHor != !fMirrorVert)) ? CMD_ROTATE_RIGHT : CMD_ROTATE_LEFT, 0);
                            fAutoMirrorHor = turn.MirrorHor;
                            fAutoMirrorVert = turn.MirrorVert;
                            if (turn.MirrorHor && turn.MirrorVert)
                                PostMessage(HWindow, WM_COMMAND, CMD_ROTATE180, 0); // = both mirrors
                            else if (turn.MirrorHor)
                                PostMessage(HWindow, WM_COMMAND, CMD_MIRROR_HOR, 0);
                            else if (turn.MirrorVert)
                                PostMessage(HWindow, WM_COMMAND, CMD_MIRROR_VERT, 0);
                        }
                    }
                }
                if (!bAlreadyLoaded)
                {
                    code = PVW32DLL.PVReadImage2(PVHandle, dc, &drect, ProgressProcedure /*NULL*/, this, pvii.CurrentImage);
                }
            }

            // we received a crash when accessing the uninitialized variable oldCursor, so HiddenCursor had to change while reading the image
            // better to initialize and verify oldCursor now
            if (!HiddenCursor && oldCursor != NULL)
            {
                SetCursor(oldCursor);
            }

            // PictView STRESS TEST (after one image loads, start loading the next one)
            // PostMessage(HWindow, WM_COMMAND, CMD_FILE_NEXT, 0);

            Loading = FALSE; // signal that loading finished so Esc will close the window
            // feature 440: a failed postponed paste decodes it again
            LoadCanceled = code == PVC_CANCELED || turnSkipped;
            if ((code != PVC_OK) && (code != PVC_CANCELED))
            {
                SalamanderGeneral->SalMessageBox(HWindow, PVW32DLL.PVGetErrorText(code),
                                                 LoadStrU8(IDS_ERROR_CALLING_PVW32_DLL), MB_ICONEXCLAMATION);
                if (code == PVC_OUT_OF_MEMORY)
                { /* Image decompressed partially, let's display it */
                    ImageLoaded = TRUE;
                    TryEnterHandToolMode();
                    // enable toolbar buttons
                    PostMessage(GetParent(HWindow), WM_USER_INITMENUPOPUP, 0, 0);
                }
                else
                {
                    if (PipWindow)
                    { // quit the pipette tool, active from previous page
                        ShutdownTool();
                        SelectTool(RT_HAND);
                    }
                }
            }
            else
            {
                ImageLoaded = TRUE; // if this fails, is it worth trying again????
                TryEnterHandToolMode();
                // enable toolbar buttons
                PostMessage(GetParent(HWindow), WM_USER_INITMENUPOPUP, 0, 0);
            }
            // The file stays open the entire time, nobody can change it on us....
        }
    }
    EndPaint(HWindow, &ps);
    if (hRgn)
    {
        DeleteObject(hRgn);
    }
    return 0;
} /* CRendererWindow::OnPaint */

#define WM_MOUSEHWHEEL 0x020E

LRESULT CRendererWindow::WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE4("CViewerWindow::WindowProc(0x%X, 0x%IX, 0x%IX)", uMsg, wParam, lParam);

#ifdef ENABLE_TWAIN32
    if (Viewer->Twain != NULL && Viewer->Twain->GetModalUI())
    {
        // if the scanner UI is active, suppress our functionality
        if (uMsg != WM_SIZE && uMsg != WM_PAINT)
            return CWindow::WindowProc(uMsg, wParam, lParam);
    }
#endif // ENABLE_TWAIN32

    if (uMsg == WM_NCPAINT)
    {
        // feature 511: the client edge in the Dark palette (the system draws it light)
        LRESULT ret = CWindow::WindowProc(uMsg, wParam, lParam);
        PaintDarkNCEdge(HWindow);
        return ret;
    }

    if (uMsg == WM_MOUSEWHEEL)
    {
        int cnt = (signed short int)HIWORD(wParam);
        DWORD scrollLines = (wParam & MK_SHIFT) ? SalamanderGeneral->GetMouseWheelScrollChars() : SalamanderGeneral->GetMouseWheelScrollLines(); // 'scrollLines' may be as large as WHEEL_PAGESCROLL(0xffffffff)
        scrollLines = (wParam & MK_SHIFT) ? min(scrollLines, (DWORD)(PageHeight / YLine)) : min(scrollLines, (DWORD)(PageWidth / XLine));
        cnt *= scrollLines;
        BOOL bUpdateSB = FALSE;
        if (cnt < 0)
        {
            if (wParam & MK_SHIFT)
            {
                while (cnt < 0)
                {
                    SendMessage(HWindow, WM_HSCROLL, SB_LINEDOWN, 0);
                    cnt += WHEEL_DELTA;
                }
                bUpdateSB = TRUE;
            }
            else if (wParam & MK_CONTROL)
            {
                ZoomOut();
                bUpdateSB = TRUE;
            }
            else
            {
                if (G.PageDnUpScrolls)
                {
                    while (cnt < 0)
                    {
                        SendMessage(HWindow, WM_VSCROLL, SB_LINEDOWN, 0);
                        cnt += WHEEL_DELTA;
                    }
                    bUpdateSB = TRUE;
                }
                else
                {
                    SendMessage(HWindow, WM_COMMAND, CMD_FILE_NEXT, 0);
                }
            }
        }
        else
        {
            if (wParam & MK_SHIFT)
            {
                while (cnt > 0)
                {
                    SendMessage(HWindow, WM_HSCROLL, SB_LINEUP, 0);
                    cnt -= WHEEL_DELTA;
                }
                bUpdateSB = TRUE;
            }
            else if (wParam & MK_CONTROL)
            {
                ZoomIn();
                bUpdateSB = TRUE;
            }
            else
            {
                if (G.PageDnUpScrolls)
                {
                    while (cnt > 0)
                    {
                        SendMessage(HWindow, WM_VSCROLL, SB_LINEUP, 0);
                        cnt -= WHEEL_DELTA;
                    }
                    bUpdateSB = TRUE;
                }
                else
                {
                    SendMessage(HWindow, WM_COMMAND, CMD_FILE_PREV, 0);
                }
            }
        }
        if (bUpdateSB)
        {
            PostMessage(HWindow, WM_MOUSEMOVE, 0, 0); // update SB
        }
        return 0;
    }

    if (uMsg == WM_MOUSEHWHEEL) // horizontall scroll, supported from Windows Vista
    {
        short zDelta = (short)HIWORD(wParam);
        DWORD scrollChars = SalamanderGeneral->GetMouseWheelScrollChars(); // can be also WHEEL_PAGESCROLL (0xffffffff) for page scroll
        if (scrollChars >= (DWORD)(PageWidth / XLine))
        {
            SendMessage(HWindow, WM_HSCROLL, zDelta < 0 ? SB_PAGEUP : SB_PAGEDOWN, 0);
        }
        else
        {
            DWORD i;
            for (i = 0; i < scrollChars; i++)
                SendMessage(HWindow, WM_HSCROLL, zDelta < 0 ? SB_LINEUP : SB_LINEDOWN, 0);
        }
        PostMessage(HWindow, WM_MOUSEMOVE, 0, 0); // update SB
        return 0;
    }

    if (uMsg == WM_MOUSEMOVE ||
        uMsg == WM_LBUTTONDOWN ||
        uMsg == WM_MBUTTONDOWN ||
        uMsg == WM_RBUTTONDOWN ||
        uMsg == WM_NCMOUSEMOVE ||
        uMsg == WM_NCLBUTTONDOWN ||
        uMsg == WM_NCMBUTTONDOWN ||
        uMsg == WM_NCRBUTTONDOWN)
    {
        if (HiddenCursor)
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }
        else if (Viewer->IsFullScreen())
            LastMoveTickCount = GetTickCount();
    }

    switch (uMsg)
    {
    case WM_ERASEBKGND:
    {
        return TRUE;
    }

    case WM_PAINT:
    {
        return OnPaint();
    }

    case WM_SYSCOLORCHANGE:
    {
        // color remapping should take place here
        //      TRACE_I("CViewerWindow::WindowProc - WM_SYSCOLORCHANGE");
        break;
    }

    case WM_USER_INITMENUPOPUP:
    {
        return SendMessage(Viewer->HWindow, uMsg, wParam, lParam);
    }

    case WM_USER_VIEWERCFGCHNG:
    {
        // plugin configuration changes should take effect here
        //      TRACE_I("CViewerWindow::WindowProc - config has changed");
        //      SalamanderGeneral->SalMessageBox(HWindow, "Viewer cfg changed","What's going on??",0);
        if (HAreaBrush != NULL)
        {
            DeleteObject(HAreaBrush);
            HAreaBrush = NULL;
        }
        if (PVHandle)
        {
            PVW32DLL.PVSetBkHandle(PVHandle, GetCOLORREF(G.Colors[Viewer->FullScreen ? vceFSTransparent : vceTransparent]));
            SetTitle(); // add/remove full path from title
        }
        InvalidateRect(HWindow, NULL, TRUE);
        return 0;
    }

    case WM_USER_SAVEAS_INTERNAL:
    {
        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        if (!Loading && ImageLoaded)
        {
            OnFileSaveAs((LPTSTR)lParam);
        }
        if (lParam)
            free((LPTSTR)lParam);
        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case WM_USER_ZOOM:
    {
        ZoomTo((int)wParam);
        return 0;
    }

    case WM_CREATE:
    {
        LastMoveTickCount = GetTickCount();
        SetTimer(HWindow, CURSOR_TIMER_ID, 200, NULL);
        SetTimer(HWindow, BRUSH_TIMER_ID, 100, NULL);
        DragAcceptFiles(HWindow, TRUE);
        break;
    }

    case WM_DESTROY:
    {
        KillTimer(HWindow, BRUSH_TIMER_ID);
        KillTimer(HWindow, CURSOR_TIMER_ID);
        KillTimer(HWindow, SAVEAS_TIMER_ID);
        if (PVSequence)
        {
            KillTimer(HWindow, IMGSEQ_TIMER_ID);
        }
        DragAcceptFiles(HWindow, FALSE);
        if (Loading) //Ooops. Soneone is closing our window, but we are still decompresing!
        {
            Canceled = TRUE;
            break; // j.r. verify this path
        }
        if (PVHandle != NULL)
        {
            PVW32DLL.PVCloseImage(PVHandle);
            PVHandle = NULL;
            PVSequence = NULL;
        }
        break;
    }

    case WM_SIZE:
    {
        GetClientRect(HWindow, &ClientRect);
        if (Capturing) // a minimized window was clicked in capture mode
        {
            CancelCapture();
            PostMessage(HWindow, WM_COMMAND, CMD_CAPTURE_CANCELED, 0);
        }
        WMSize();
        if (Loading)
        {
            SetViewportOrgEx(LoadingDC, XStart - XStartLoading - GetScrollPos(HWindow, SB_HORZ),
                             YStart - YStartLoading - GetScrollPos(HWindow, SB_VERT), NULL);
            InvalidateRect(HWindow, NULL, TRUE);
        }
        else
            InvalidateRect(HWindow, NULL, FALSE);
        break;
    }

    case WM_VSCROLL:
    {
        if ((YStretchedRange > 65535) && ((LOWORD(wParam) == SB_THUMBPOSITION) || (LOWORD(wParam) == SB_THUMBTRACK)))
        {
            // We need 32-bit accurary
            SCROLLINFO si;

            si.fMask = SIF_TRACKPOS;
            si.cbSize = sizeof(SCROLLINFO);
            GetScrollInfo(HWindow, SB_VERT, &si);
            VScroll(LOWORD(wParam), si.nTrackPos /*intermediate position*/);
        }
        else
        {
            VScroll(LOWORD(wParam), HIWORD(wParam));
        }
        /*      if ((VScroll(LOWORD(wParam), HIWORD(wParam)) != 0) && Loading)
      {
        SetViewportOrgEx(LoadingDC, XStart-XStartLoading-GetScrollPos(HWindow, SB_HORZ),
         YStart-YStartLoading-GetScrollPos(HWindow, SB_VERT), NULL);
        InvalidateRect(HWindow, NULL, TRUE);
      }*/
        break;
    }

    case WM_HSCROLL:
    {
        if ((XStretchedRange > 65535) && ((LOWORD(wParam) == SB_THUMBPOSITION) || (LOWORD(wParam) == SB_THUMBTRACK)))
        {
            // We need 32-bit accurary
            SCROLLINFO si;

            si.fMask = SIF_TRACKPOS;
            si.cbSize = sizeof(SCROLLINFO);
            GetScrollInfo(HWindow, SB_HORZ, &si);
            HScroll(LOWORD(wParam), si.nTrackPos /*intermediate position*/);
        }
        else
        {
            HScroll(LOWORD(wParam), HIWORD(wParam));
        }
        /*      if ((HScroll(LOWORD(wParam), HIWORD(wParam)) !=0) && Loading)
      {
        SetViewportOrgEx(LoadingDC, XStart-XStartLoading-GetScrollPos(HWindow, SB_HORZ),
         YStart-YStartLoading-GetScrollPos(HWindow, SB_VERT), NULL);
        InvalidateRect(HWindow, NULL, TRUE);
      }*/
        break;
    }

    case WM_DROPFILES:
    {
        UINT drag;

        drag = DragQueryFileW((HDROP)wParam, 0xFFFFFFFF, NULL, 0); // how many files were dropped on us
        // this code opens all files - it comes from the text editor
        // that Petr and I wrote
        // for PictView we should probably pick the first file and open only that one
        // and ignore the rest
        if (drag > 0)
        {
            // the dropped name arrives in UTF-16 and may be longer than MAX_PATH; inside the
            // plugin (and towards Salamander) the names are UTF-8
            UINT wLen = DragQueryFileW((HDROP)wParam, 0, NULL, 0);
            WCHAR* wPath = wLen > 0 ? (WCHAR*)malloc((wLen + 1) * sizeof(WCHAR)) : NULL;
            char* path = NULL;
            if (wPath != NULL && DragQueryFileW((HDROP)wParam, 0, wPath, wLen + 1) > 0)
                path = SplWToU8Alloc(wPath);
            free(wPath);
            if (path != NULL)
            {
                EnumFilesSourceUID = -1;
                // If the original image is still loading we are now called from ProgressProcedure
                // and therefore cannot start a new load
                // first we must cancel the existing one and postpone the new request
                if (Loading)
                {
                    Canceled = TRUE;
                    SalamanderGeneral->Free(FileName);
                    FileName = SalamanderGeneral->DupStr(path);
                    PostMessage(HWindow, WM_COMMAND, CMD_RELOAD, 0);
                }
                else
                {
                    OpenImageFile(path, -1, NULL);
                }
                free(path);
            }
        }
        DragFinish((HDROP)wParam);
        break;
    }

    case WM_COMMAND:
    {
        if (GetCapture() != NULL) // if a drag operation is in progress, do not run commands
            return 0;
        BOOL closingViewer = FALSE;
        LRESULT res = OnCommand(wParam, lParam, &closingViewer);
        if (!closingViewer && // if we are about to close the window (WM_CLOSE already posted), skip enabling
            HWindow != NULL)  // when closing from another thread (shutdown / Salamander main window) the window may no longer exist
        {
            Viewer->UpdateEnablers();
            Viewer->UpdateToolBar();
        }
        return res;
    }

    case WM_HOTKEY:
    {
        if (wParam == G.CaptureAtomID)
        {
            ScreenCapture();
        }
        return 0;
    }

    case WM_TIMER:
    {
        switch (wParam)
        {
        case CURSOR_TIMER_ID:
            if (Viewer->IsFullScreen() && CanHideCursor)
            {
                DWORD tickCount = GetTickCount();
                if (tickCount - LastMoveTickCount > 3000)
                {
                    // 3000 corresponds to three seconds after which we fade the cursor
                    HiddenCursor = TRUE;
                    SetCursor(NULL);
                }
            }
            break;
        case CAPTURE_TIMER_ID:
            ScreenCapture();
            break;
        case RETAKE_TIMER_ID: // feature 111
            OnRetakeTimer();
            break;
        case BRUSH_TIMER_ID:
            DrawCageRect(NULL, &TmpCageRect);
            DrawCageRect(NULL, &SelectRect);
            BrushOrg++;
            if (BrushOrg >= 8)
                BrushOrg = 0;
            DrawCageRect(NULL, &TmpCageRect);
            DrawCageRect(NULL, &SelectRect);
            break;
        case SCROLL_TIMER_ID:
        {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(HWindow, &pt);
            BOOL dirty = FALSE;
            if (pt.y < 0)
            {
                PostMessage(HWindow, WM_VSCROLL, SB_LINEUP, 0);
                dirty = TRUE;
            }
            if (pt.y > ClientRect.bottom)
            {
                PostMessage(HWindow, WM_VSCROLL, SB_LINEDOWN, 0);
                dirty = TRUE;
            }
            if (pt.x < 0)
            {
                PostMessage(HWindow, WM_HSCROLL, SB_LINEUP, 0);
                dirty = TRUE;
            }
            if (pt.x > ClientRect.right)
            {
                PostMessage(HWindow, WM_HSCROLL, SB_LINEDOWN, 0);
                dirty = TRUE;
            }
            if (dirty)
            {
                // update the cage
                POINT p;
                GetCursorPos(&p);
                ScreenToClient(HWindow, &p);
                PostMessage(HWindow, WM_MOUSEMOVE, 0, MAKELPARAM(p.x, p.y));
            }
            break;
        }
        case IMGSEQ_TIMER_ID:
        {
            KillTimer(HWindow, IMGSEQ_TIMER_ID);
            // redraw image sequence
            HDC hDC = GetDC(HWindow);

            PVCurImgInSeq = PVCurImgInSeq->pNext;
            if (!PVCurImgInSeq)
            {
                PVCurImgInSeq = PVSequence;
            }
            PaintImageSequence(NULL, hDC, FALSE);
            ReleaseDC(HWindow, hDC);
            SetTimer(HWindow, IMGSEQ_TIMER_ID, PVCurImgInSeq->Delay /*milliseconds*/, NULL);
            break;
        }
        case SAVEAS_TIMER_ID:
        {
            // Salamander is busy and doesn't tell us what the current directory is
            KillTimer(HWindow, SAVEAS_TIMER_ID);
            if (ghSaveAsWindow && (ghSaveAsWindow == HWindow))
            {
                TRACE_E("SAVEAS_TIMER_ID fired - Salamander busy?");
                // Still waiting in our window...
                PostMessage(HWindow, WM_USER_SAVEAS_INTERNAL, 0, 0);
            }
            ghSaveAsWindow = NULL;
            break;
        }
        break;
        }
        return 0;
    }

    case WM_RBUTTONDOWN:
    {
        POINT p;
        GetCursorPos(&p);
        OnContextMenu(&p);
        break;
    }

    case WM_SYSKEYDOWN:
    case WM_KEYDOWN:
    {
        BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        BOOL controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        BOOL firstDown = (lParam & 0x40000000) == 0; // bit 30: Specifies the previous key state.
        // The value is 1 if the key is down before the message is sent, or it is zero if the key is up.
        if (shiftPressed && !ShiftKeyDown && (GetCapture() == HWindow) && (CurrTool == RT_SELECT))
        {
            // if SHIFT is pressed (or released on KEYUP), repaint the selection
            ShiftKeyDown = TRUE;
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(HWindow, &p);
            PostMessage(HWindow, WM_MOUSEMOVE, 0, MAKELPARAM(p.x, p.y));
        }
        if ((wParam == VK_F10) && shiftPressed || (wParam == VK_APPS))
        {
            POINT p;
            p.x = 0;
            p.y = 0;
            ClientToScreen(HWindow, &p);
            OnContextMenu(&p);
            return 0;
        }

        if (wParam == VK_SPACE)
        {
            // if SPACE is still held from when we were dragging the cage, firstDown==FALSE
            // and switching to the next image will not happen
            // !IsCageValid(&TmpCageRect) needed fow fast-forward while the spacebar is kept down
            if (!GetCapture() && (firstDown || !IsCageValid(&TmpCageRect)))
            {
                int cmd = CMD_FILE_NEXT;
                if (controlPressed && !shiftPressed)
                    cmd = CMD_FILE_NEXTSELFILE;
                if (!controlPressed && shiftPressed)
                    cmd = CMD_FILE_LAST;
                PostMessage(Viewer->HWindow, WM_COMMAND, MAKEWPARAM(cmd, 0), 0);
            }
        }

        if (wParam == VK_ESCAPE)
        {
            if (GetCapture() == NULL)
            {
                PostMessage(Viewer->HWindow, WM_COMMAND, MAKEWPARAM(CMD_CLOSE, 0), 0);
            }
            else
            {
                ReleaseCapture();
                PostMessage(HWindow, WM_CANCELMODE, 0, 0);
            }
        }

        // if the cursor is over the window, update it
        POINT p;
        GetCursorPos(&p);
        ScreenToClient(HWindow, &p);
        if (PtInRect(&ClientRect, p))
            OnSetCursor(HTCLIENT);
        break;
    }

    case WM_SYSKEYUP:
    case WM_KEYUP:
    {
        BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        if (!shiftPressed && ShiftKeyDown && GetCapture() == HWindow)
        {
            // if SHIFT is pressed (or released on KEYUP), repaint the selection
            ShiftKeyDown = FALSE;
            POINT p;
            GetCursorPos(&p);
            ScreenToClient(HWindow, &p);
            PostMessage(HWindow, WM_MOUSEMOVE, 0, MAKELPARAM(p.x, p.y));
        }
        // if the cursor is over the window, update it
        POINT p;
        GetCursorPos(&p);
        ScreenToClient(HWindow, &p);
        if (PtInRect(&ClientRect, p))
            OnSetCursor(HTCLIENT);
        break;
    }

    case WM_LBUTTONDBLCLK:
        if (ImageLoaded && ((CurrTool == RT_HAND) || (CurrTool == RT_PIPETTE)) && !(wParam & (MK_CONTROL | MK_SHIFT)))
        {
            Viewer->ToggleFullScreen();
        }
        break;

    case WM_LBUTTONDOWN:
    {
        if (ImageLoaded)
        {
            BOOL controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            BOOL altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
            BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

            switch (CurrTool)
            {
            case RT_HAND:
            {
                if (!altPressed && (controlPressed ^ shiftPressed))
                {
                    ZoomOnTheSpot(lParam, controlPressed);
                    break;
                }
                if (((XStretchedRange > PageWidth) || (YStretchedRange > PageHeight)))
                {
                    OldMousePos = GetMessagePos();
                    SetCapture(HWindow);
                    HOldCursor = SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_HAND2)));
                }
                break;
            }

            case RT_PIPETTE:
                if (!altPressed && (controlPressed ^ shiftPressed))
                {
                    ZoomOnTheSpot(lParam, controlPressed);
                    break;
                }
                break;

            case RT_ZOOM:
            {
                if (controlPressed && !altPressed && !shiftPressed)
                {
                    ZoomIn();
                    break;
                }
                if (!controlPressed && !altPressed && shiftPressed)
                {
                    ZoomOut();
                    break;
                }
                // fall through to RT_SELECT to handle cage selection
            }
            case RT_SELECT:
            {
                if (CurrTool == RT_SELECT)
                {
                    // if a selection already existed, clear it
                    DrawCageRect(NULL, &SelectRect);
                    InvalidateCage(&SelectRect);
                }

                // start the selection only after exceeding the drag&drop threshold
                LButtonDown.x = LOWORD(lParam);
                LButtonDown.y = HIWORD(lParam);
                BeginDragDrop = TRUE;

                // store the anchor of the selection cage
                CageAnchor = LButtonDown;
                ClientToPicture(&CageAnchor);
                CageCursor = CageAnchor;

                // enable window scrolling when the cursor hits the window edges
                SetTimer(HWindow, SCROLL_TIMER_ID, 25, NULL);
                ScrollTimerIsRunning = TRUE;

                // we want to receive all messages
                SetCapture(HWindow);
                break;
            }
            } // switch (CurrTool)

            /*
        if (GetAsyncKeyState(VK_CONTROL) & 0x8000) ZoomIn();
        else
        if (GetAsyncKeyState(VK_MENU) & 0x8000) ZoomOut();
        else
        {
          if (CurrTool == RT_HAND &&
              ((XStretchedRange > PageWidth) || (YStretchedRange > PageHeight)))
          {
            OldMousePos = GetMessagePos();
            SetCapture(HWindow);
            HOldCursor = SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_HAND2)));
          }
        }
        */
        }
        break;
    }

    case WM_CANCELMODE:
    case WM_LBUTTONUP:
    {
        BOOL canceled = (uMsg != WM_LBUTTONUP);
        if (GetCapture() == HWindow)
            ReleaseCapture();
        if (ScrollTimerIsRunning)
        {
            KillTimer(HWindow, SCROLL_TIMER_ID);
            ScrollTimerIsRunning = FALSE;
        }
        if (CurrTool == RT_SELECT)
        {
            if (canceled)
                DrawCageRect(NULL, &TmpCageRect); // hide the working cage
            else
            {
                NormalizeRect(&TmpCageRect); // we want SelectRect properly oriented for further transforms (rotation, flipping)
                SelectRect = TmpCageRect;    // convert the working cage into the final selection
            }
            InvalidateCage(&TmpCageRect);
        }
        if ((CurrTool == RT_ZOOM) && ImageLoaded)
        {
            BOOL shiftPressed = (GetKeyState(VK_SHIFT) & 0x8000) != 0;

            DrawCageRect(NULL, &TmpCageRect); // hide the working cage
            NormalizeRect(&TmpCageRect);

            // Ignore if SHIFT: already handled in WM_LBUTTONDOWN
            if (!canceled && !shiftPressed)
            {
                POINT pt;
                RECT r;

                if (BeginDragDrop || !IsCageValid(&TmpCageRect))
                {
                    // the cage was not stretched, perform a classic zoom
                    // 2 fast click at the same pt: BeginDragDrop is false & TmpCageRect is invalid
                    ZoomOnTheSpot(lParam, TRUE /*bZoomIn*/);
                }
                else
                {
                    double zoom, zoom2;

                    pt.x = (TmpCageRect.left + TmpCageRect.right) / 2;
                    pt.y = (TmpCageRect.top + TmpCageRect.bottom) / 2;
                    GetClientRect(HWindow, &r);
                    zoom = (double)r.right / (TmpCageRect.right - TmpCageRect.left + 1);
                    zoom2 = (double)r.bottom / (TmpCageRect.bottom - TmpCageRect.top + 1);
                    if (zoom2 < zoom)
                        zoom = zoom2;
                    LockWindowUpdate(HWindow);
                    // zoom times 100 percent times our precision (100 - 2 dec. digits)
                    ZoomTo((int)(zoom * 100 * 100));
                    PictureToClient(&pt);
                    // prevent still unscaled image from scrolling before being
                    // scaled & painted
                    HScroll(SB_THUMBPOSITION, GetScrollPos(HWindow, SB_HORZ) + pt.x - r.right / 2);
                    VScroll(SB_THUMBPOSITION, GetScrollPos(HWindow, SB_VERT) + pt.y - r.bottom / 2);
                    // NT4: Desktop icons may get repainted as a response to this
                    // LockWindowUpdate(NULL) if a zoomed image is cached by PVW32Cnv.dll
                    LockWindowUpdate(NULL);
                }
            }
            InvalidateCage(&TmpCageRect);
        }
        BeginDragDrop = FALSE;
        Viewer->UpdateEnablers();
        break;
    }

        // j.r. I had to remove this because the hand cursor flickered during zooming (if it had been used before)
        // what was it doing here???
        //    case WM_CAPTURECHANGED:
        //    {
        //      SetCursor(HOldCursor);
        //      break;
        //    }

    case WM_SETCURSOR:
    {
        if (OnSetCursor((DWORD)lParam))
            return TRUE;
        break;
    }

#ifndef ENABLE_TOOL_TIP
    case WM_MOUSELEAVE:
    {
        if (PipWindow)
            ShowWindow(PipWindow, SW_HIDE);
        break;
    }
#endif

    case WM_MOUSEMOVE:
    {
        if ((CurrTool == RT_HAND) && GetCapture() == HWindow)
        {
            DWORD newMousePos = GetMessagePos();
            int deltaX = GET_X_LPARAM(newMousePos) - GET_X_LPARAM(OldMousePos);
            int deltaY = GET_Y_LPARAM(newMousePos) - GET_Y_LPARAM(OldMousePos);
            OldMousePos = newMousePos;

            int scrollDeltaX = 0;
            int scrollDeltaY = 0;

            // if the corresponding scrollbar is visible, compute the scroll delta
            if (XStretchedRange > PageWidth)
            {
                int xPos, oldXPos;
                xPos = oldXPos = GetScrollPos(HWindow, SB_HORZ);
                xPos -= deltaX;
                if (xPos < 0)
                    xPos = 0;
                if (xPos > XStretchedRange - PageWidth)
                    xPos = XStretchedRange - PageWidth;
                if (xPos != oldXPos)
                {
                    DrawCageRect(NULL, &SelectRect);
                    SetScrollPos(HWindow, SB_HORZ, xPos, TRUE); // set the scrollbar position
                    scrollDeltaX = oldXPos - xPos;
                }
            }

            if (YStretchedRange > PageHeight)
            {
                int yPos, oldYPos;
                yPos = oldYPos = GetScrollPos(HWindow, SB_VERT);
                yPos -= deltaY;
                if (yPos < 0)
                    yPos = 0;
                if (yPos > YStretchedRange - PageHeight)
                    yPos = YStretchedRange - PageHeight;
                if (yPos != oldYPos)
                {
                    if (!scrollDeltaX)
                    {
                        // not yet called because there is no horizontal scroll needed
                        DrawCageRect(NULL, &SelectRect);
                    }
                    SetScrollPos(HWindow, SB_VERT, yPos, TRUE); // set the scrollbar position
                    scrollDeltaY = oldYPos - yPos;
                }
            }

            if (scrollDeltaX != 0 || scrollDeltaY != 0)
            {
                //          ScrollWindow(HWindow, scrollDeltaX, scrollDeltaY, NULL, NULL);//Some people prefer ScrollWindowEx
                ScrollWindowEx(HWindow, scrollDeltaX, scrollDeltaY, NULL, NULL, NULL, NULL, SW_INVALIDATE); // scroll the window content
                bDrawCageRect = FALSE;
                UpdateWindow(HWindow);
                bDrawCageRect = TRUE;
                DrawCageRect(NULL, &SelectRect);
                Sleep(1);
            }
            break;
        }
        UpdatePipetteTooltip();

        int statusBarID = 0;
        if (((CurrTool == RT_SELECT) || (CurrTool == RT_ZOOM)) && GetCapture() == HWindow)
        {
            BOOL shiftPressed = IsCageValid(&TmpCageRect) && (GetKeyState(VK_SHIFT) & 0x8000) != 0; // SHIFT = square selection
            BOOL spacePressed = IsCageValid(&TmpCageRect) && (GetKeyState(VK_SPACE) & 0x8000) != 0; // SPACE = move selection

            POINT pt;
            pt.x = (short)LOWORD(lParam);
            pt.y = (short)HIWORD(lParam);
            ClientToPicture(&pt); // convert pt into image coordinates

            if (BeginDragDrop /*&& (wParam & (MK_LBUTTON | MK_RBUTTON))*/) // "tearing" for drag&drop
            {
                int x = abs(LButtonDown.x - (short)LOWORD(lParam));
                int y = abs(LButtonDown.y - (short)HIWORD(lParam));
                if (x <= GetSystemMetrics(SM_CXDRAG) && y <= GetSystemMetrics(SM_CYDRAG)) // move
                    break;                                                                // the cursor did not move far enough from the drag start -- bail out
                BeginDragDrop = FALSE;
            }
            else
                DrawCageRect(NULL, &TmpCageRect); // hide the previous cage

            int selWidth;
            int selHeight;

            if (spacePressed)
            {
                // keep the selection size, move the origin
                selWidth = CageCursor.x - CageAnchor.x;
                selHeight = CageCursor.y - CageAnchor.y;
                // snap the position to the cursor so the selection corner aligns with the crosshair
                CageAnchor.x = pt.x - selWidth;
                CageAnchor.y = pt.y - selHeight;
            }
            else
            {
                // modify the selection size
                selWidth = pt.x - CageAnchor.x;
                selHeight = pt.y - CageAnchor.y;
            }

            TmpCageRect.left = CageAnchor.x;
            TmpCageRect.top = CageAnchor.y;
            TmpCageRect.right = TmpCageRect.left + selWidth;
            TmpCageRect.bottom = TmpCageRect.top + selHeight;

            // the cage must not extend beyond the image boundary
            ClipRect(&TmpCageRect, 0, 0, pvii.Width, pvii.Height);

            if (shiftPressed && (CurrTool == RT_SELECT))
            {
                // SHIFT modifier: draw an inscribed square
                selWidth = TmpCageRect.right - TmpCageRect.left;
                selHeight = TmpCageRect.bottom - TmpCageRect.top;
                int width = abs(selWidth), height = abs(selHeight);

                if (width * G.SelectRatioY / G.SelectRatioX < height)
                {
                    TmpCageRect.right = TmpCageRect.left + width * sgn(selWidth);
                    TmpCageRect.bottom = TmpCageRect.top + (int)((((width + 1) * G.SelectRatioY) / (int)G.SelectRatioX) - 1) * sgn(selHeight);
                }
                else
                {
                    TmpCageRect.right = TmpCageRect.left + (int)((((height + 1) * G.SelectRatioX) / (int)G.SelectRatioY) - 1) * sgn(selWidth);
                    TmpCageRect.bottom = TmpCageRect.top + height * sgn(selHeight);
                }
                if (G.SelectRatioY == G.SelectRatioX)
                {
                    statusBarID = IDS_SB_TIP_SELECT_SQUARE;
                }
            }

            DrawCageRect(NULL, &TmpCageRect); // draw the cage
            CageCursor = pt;
        }
        if (!bEatSBTextOnce)
        {
            Viewer->SetStatusBarTexts(statusBarID);
        }
        else
        {
            bEatSBTextOnce = FALSE;
        }
        break;
    }
    }
    return CWindow::WindowProc(uMsg, wParam, lParam);
} /* CRendererWindow::WindowProc */

LRESULT CALLBACK ToolTipWindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    CALL_STACK_MESSAGE5("ToolTipWindowProc(0x%p, 0x%X, 0x%IX, 0x%IX)", hwnd, uMsg, wParam, lParam);
    switch (uMsg)
    {
    case WM_CREATE:
    {
        SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)((LPCREATESTRUCT)lParam)->lpCreateParams);
        break;
    }
    case WM_PAINT: // first message - attach the object to the window
    {
        PAINTSTRUCT ps;
        RECT rc;
        HBRUSH brush, oldBrush;
        HPEN pen, oldPen;
        HDC dc = BeginPaint(hwnd, &ps);
        DWORD color = GetSysColor(COLOR_INFOBK),
              color2 = GetSysColor(COLOR_INFOTEXT);
        LPTSTR toolTipText = (LPTSTR)GetWindowLongPtr(hwnd, GWLP_USERDATA);

        SetBkColor(dc, color);
        SelectObject(dc, GetStockObject(ANSI_VAR_FONT));
        brush = CreateSolidBrush(color);
        pen = CreatePen(PS_SOLID, 1, color2);
        GetClientRect(hwnd, &rc);
        //      FillRect(dc, &rc, brush);
        oldBrush = (HBRUSH)SelectObject(dc, brush); //keep the old one
        oldPen = (HPEN)SelectObject(dc, pen);       //keep the old one
        Rectangle(dc, rc.left, rc.top, rc.right, rc.bottom);
        SelectObject(dc, oldPen);   //set the old one
        SelectObject(dc, oldBrush); //set the old one
        DeleteObject(pen);
        DeleteObject(brush);
        SetTextColor(dc, color2);
        if (toolTipText)
            SalTextOutU8(dc, /*ttr.left+1, ttr.top+*/ 3, 1, toolTipText, (int)_tcslen(toolTipText));

        EndPaint(hwnd, &ps);
        SetFocus(GetParent(hwnd));
        return 0;
    }
    case WM_MOUSEMOVE:
    {
        ShowWindow(hwnd, SW_HIDE);
        break;
    }
    }

    return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

void GetInfo(TCHAR (&buffer)[101], HANDLE file)
{
    FILETIME lastWrite;
    GetFileTime(file, NULL, NULL, &lastWrite);
    SYSTEMTIME st;
    FILETIME ft;
    FileTimeToLocalFileTime(&lastWrite, &ft);
    FileTimeToSystemTime(&ft, &st);

    TCHAR date[50], time[50];
    if (SalGetTimeFormatU8(LOCALE_USER_DEFAULT, 0, &st, NULL, time, 50) == 0)
        _stprintf(time, _T("%u:%02u:%02u"), st.wHour, st.wMinute, st.wSecond);
    if (SalGetDateFormatU8(LOCALE_USER_DEFAULT, DATE_SHORTDATE, &st, NULL, date, 50) == 0)
        _stprintf(date, _T("%u.%u.%u"), st.wDay, st.wMonth, st.wYear);

    TCHAR number[50];
    CQuadWord size;
    DWORD err;
    if (SalamanderGeneral->SalGetFileSize(file, size, err))
        SalamanderGeneral->NumberToStr(number, size);
    else
        number[0] = 0; // error - size unknown

    _sntprintf_s(buffer, _TRUNCATE, _T("%s, %s, %s"), number, date, time); // 545: the user's date format may be long
}

void MakeValidFileName(TCHAR* path)
{
    // trim spaces at the beginning and spaces/dots at the end of the name; Explorer does it this way
    // and users pushed for the same behaviour, see https://forum.altap.cz/viewtopic.php?f=16&t=5891
    // and https://forum.altap.cz/viewtopic.php?f=2&t=4210
    TCHAR* n = path;
    while (*n != 0 && *n <= ' ')
        n++;
    if (n > path)
        memmove(path, n, (_tcslen(n) + 1) * sizeof(TCHAR));
    n = path + _tcslen(path);
    while (n > path && (*(n - 1) <= ' ' || *(n - 1) == '.'))
        n--;
    *n = 0;
}

// feature 202: does 'target' exist only under ANOTHER entry's name - the short (8.3) name of
// "longfilename.png" for "LONGFI~1.PNG"? (fail closed: the entry found under the target name has
// another long name, whether or not a short name is reported; the 092 name rule - as the Renamer, 199)
// pvscNo = the entry has the target's own name (or none was found); pvscClash = 'longName' is the
// other entry's long name; pvscUnknown = it cannot be told (a folder that cannot be listed), *why
// says why - the caller refuses rather than offering the entry for overwriting
enum CPvShortNameClash
{
    pvscNo,
    pvscClash,
    pvscUnknown
};

static CPvShortNameClash PvTargetIsOnlyShortNameOfOther(const char* target, char* longName, int longNameSize,
                                                        DWORD* why)
{
    *why = ERROR_NOT_ENOUGH_MEMORY;
    WCHAR* w = SplU8ToWExtAlloc(target);
    if (w == NULL)
        return pvscUnknown;
    WIN32_FIND_DATAW fd;
    HANDLE find = FindFirstFileW(w, &fd);
    *why = GetLastError();
    free(w);
    if (find == INVALID_HANDLE_VALUE)
        return *why == ERROR_FILE_NOT_FOUND || *why == ERROR_PATH_NOT_FOUND ? pvscNo : pvscUnknown;
    FindClose(find);
    *why = ERROR_FILENAME_EXCED_RANGE;
    if (SplWToU8(fd.cFileName, longName, longNameSize) == 0)
        return pvscUnknown;
    return SalNameOrderEqualCI(SalamanderGeneral->SalPathFindFileName(target), -1, longName, -1) ? pvscNo : pvscClash;
}

// feature 202: that entry is renamed aside to a temporary 8.3 name, 'source' to 'target', the entry
// back to its long name (a new short name). Never deletes anything. TRUE = renamed; FALSE: *err
// says why, and *leftAt (malloc'd) names the temporary name when the entry could not get its name
// back (the caller reports it and frees it).
static BOOL PvMoveAsideShortNameClash(const char* source, const char* target, const char* longName,
                                      DWORD* err, char** leftAt)
{
    *err = ERROR_NOT_ENOUGH_MEMORY;
    *leftAt = NULL;
    const char* tgtPart = SalamanderGeneral->SalPathFindFileName(target);
    size_t dirLen = tgtPart - target;
    char* entry = (char*)malloc(dirLen + strlen(longName) + 1);
    char* tmp = (char*)malloc(dirLen + 16);
    BOOL done = FALSE;
    if (entry != NULL && tmp != NULL)
    {
        memcpy(entry, target, dirLen);
        strcpy(entry + dirLen, longName);
        memcpy(tmp, target, dirLen);
        DWORD num = (GetTickCount() / 10) % 0xFFF;
        BOOL aside = FALSE;
        *err = ERROR_ALREADY_EXISTS;
        for (int i = 0; i < 0x1000 && !aside; i++)
        {
            sprintf(tmp + dirLen, "sal%03X", (unsigned)(num++ & 0xFFF));
            DWORD e = 0;
            if (SalamanderGeneral->SalMoveFile(entry, tmp, &e))
                aside = TRUE;
            else
            {
                *err = e;
                if (e != ERROR_FILE_EXISTS && e != ERROR_ALREADY_EXISTS)
                    break;
            }
        }
        if (aside)
        {
            DWORD e = 0;
            done = SalamanderGeneral->SalMoveFile(source, target, &e);
            if (!done)
                *err = e;
            DWORD backErr = 0;
            // feature 281: the move back is tried for about a second (another program may hold the entry)
            auto moveBack = [tmp, entry](DWORD* moveErr)
            { return SalamanderGeneral->SalMoveFile(tmp, entry, moveErr); };
            if (!SalMoveBackRetry(moveBack, &backErr)) // its long name back
            {
                // Windows may have made the new name the entry's long name: undo the rename and retry
                if (done && SalamanderGeneral->SalMoveFile(target, source, &e))
                {
                    done = FALSE;
                    *err = backErr;
                }
                if (!SalMoveBackRetry(moveBack, &backErr))
                {
                    TRACE_E("PvMoveAsideShortNameClash(): the entry stays under the temporary name " << tmp);
                    *leftAt = tmp;
                    tmp = NULL;
                    *err = backErr;
                }
            }
        }
    }
    free(entry);
    free(tmp);
    return done;
}

BOOL CRendererWindow::RenameFileInternal(LPCTSTR oldPath, LPCTSTR oldName, TCHAR (&newName)[3 * MAX_PATH], BOOL* tryAgain)
{
    BOOL renamed = FALSE;
    *tryAgain = TRUE;
    LPCTSTR s = newName;
    // feature 005: bytes >= 0x80 are UTF-8 lead/trail bytes, always legal
    while (*s != 0 && *s != '\\' && *s != '/' && *s != ':' &&
           (unsigned char)*s >= 32 && *s != '<' && *s != '>' && *s != '|' && *s != '"')
        s++;
    if (newName[0] != 0 && *s == 0)
    {
        TCHAR myOldName[3 * MAX_PATH]; // UTF-8 name component
        lstrcpyn(myOldName, oldName, SizeOf(myOldName));
        TCHAR finalName[3 * MAX_PATH];
        SalamanderGeneral->MaskName(finalName, SizeOf(finalName), myOldName, newName);
        // feature 141: the service does not tell a cut result - a buffer filled to its last byte
        // is taken for one and refused (the check below could never be true)
        BOOL nameCut = _tcslen(finalName) >= SizeOf(finalName) - 1;

        // strip unwanted characters from the beginning and end of the name
        MakeValidFileName(finalName);
        // the name component must fit 'newName'; the path itself may be of any length
        if (nameCut || _tcslen(finalName) >= SizeOf(newName))
        {
            SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGNAME),
                                             LoadStrU8(IDS_ERRORRENAMINGFILE),
                                             MB_OK | MB_ICONEXCLAMATION);
            return FALSE;
        }
        // update 'newName' with the new file name
        _tcscpy(newName, finalName);

        // the paths are built on the heap: the viewed file may live deeper than MAX_PATH
        size_t l = _tcslen(oldPath);
        size_t pathsSize = l + 2 + max(_tcslen(finalName), _tcslen(oldName)) + 1;
        LPTSTR tgtPath = (LPTSTR)malloc(pathsSize * sizeof(TCHAR));
        LPTSTR path = (LPTSTR)malloc(pathsSize * sizeof(TCHAR));
        if (tgtPath != NULL && path != NULL)
        {
            memcpy(tgtPath, oldPath, l * sizeof(TCHAR));
            if (oldPath[l - 1] != '\\')
                tgtPath[l++] = '\\';
            _tcscpy(tgtPath + l, finalName);
            memcpy(path, oldPath, l * sizeof(TCHAR));
            path[l - 1] = '\\';
            _tcscpy(path + l, oldName);

            BOOL ret = FALSE;

            // try renaming first using the long name and if that fails
            // fall back to the DOS name (handles files/directories reachable only via Unicode or DOS names)
            DWORD err = 0;
            BOOL moveRet = SalamanderGeneral->SalMoveFile(path, tgtPath, &err);
            if (!moveRet)
            {
                //err = GetLastError();
                /*
        if ((err == ERROR_FILE_NOT_FOUND || err == ERROR_INVALID_NAME) &&
            f->DosName != NULL)
        {
          strcpy(path + l, f->DosName);
          moveRet = SalMoveFile(path, tgtPath);
          if (!moveRet) err = GetLastError();
          strcpy(path + l, f->Name);
        }
        */
            }

            // report the change on the path (renamed file)
            LPTSTR changedPath = _tcsdup(path); // the path may be longer than MAX_PATH
            if (changedPath != NULL)
            {
                SalamanderGeneral->CutDirectory(changedPath);
                SalamanderGeneral->PostChangeOnPathNotification(changedPath, FALSE);
            }

            if (moveRet)
            {
                renamed = TRUE;
                ret = TRUE;
            }
            else
            {
                // feature 103: "already exists" may name the viewed file itself (another spelling of
                // its name on a server that folds more than Windows); the names below cannot tell, the
                // file system's identity can. Such a target is never deleted: the rename goes through
                // a temporary name, which also tells the two apart (a target that outlives the file's
                // name is another file and the overwrite below follows unchanged)
                BOOL keepTarget = FALSE;
                // feature 200: TRUE when the temporary name proves the existing target ANOTHER file - in a
                // case-sensitive folder "a.png" -> existing "A.png" is then an ordinary overwrite (it was
                // refused "already exists"; the core: 158 / 198, the Renamer: 196)
                BOOL provenOther = FALSE;
                if (err == ERROR_ALREADY_EXISTS || err == ERROR_FILE_EXISTS)
                {
                    CSalFileIdentity srcId, tgtId;
                    WCHAR* wSrc = SplU8ToWExtAlloc(path);
                    WCHAR* wTgt = SplU8ToWExtAlloc(tgtPath);
                    SalGetFileIdentityW(wSrc, TRUE, &srcId);
                    SalGetFileIdentityW(wTgt, TRUE, &tgtId);
                    // a symbolic link renamed onto the file it points at: the overwrite below would delete
                    // that file and leave a link to itself (second review of 103) - refused, reported as
                    // "already exists" (no new string)
                    CSalFileIdentity srcThrough;
                    SalFileIdentityClear(&srcThrough);
                    if (srcId.Valid && (srcId.Attr & FILE_ATTRIBUTE_REPARSE_POINT))
                        SalGetFileIdentityW(wSrc, FALSE, &srcThrough);
                    free(wSrc);
                    free(wTgt);
                    if (SalLinkPointsAtTarget(srcId, srcThrough, tgtId))
                        keepTarget = TRUE; // 'err' (already exists) is reported below
                    else if (SalDecideExistingTarget(FALSE, err, srcId, tgtId) == setaViaTempName ||
                             SalNameOrderEqualCI(path, -1, tgtPath, -1)) // feature 200: always for two spellings of one name
                    {
                        int tmpSize = (int)strlen(path) + 16;
                        char* tmp = (char*)malloc(tmpSize);
                        DWORD tmpErr = ERROR_NOT_ENOUGH_MEMORY;
                        CSalViaTempResult res = svtFailed;
                        if (tmp != NULL)
                        {
                            auto move = [](const char* from, const char* to, DWORD* e) -> BOOL
                            { return SalamanderGeneral->SalMoveFile(from, to, e); };
                            res = SalRenameViaTempName(path, tgtPath, move, tmp, tmpSize, GetTickCount() / 10, &tmpErr);
                        }
                        if (res == svtDone)
                        {
                            renamed = TRUE;
                            ret = TRUE;
                            err = ERROR_SUCCESS;
                            if (changedPath != NULL)
                                SalamanderGeneral->PostChangeOnPathNotification(changedPath, FALSE);
                        }
                        else if (res != svtTargetIsOther) // not renamed: reported below, the target is never touched
                        {
                            err = tmpErr;
                            if (res == svtLeftAtTemp) // the file is under the temporary name: say where
                            {
                                TRACE_E("RenameFileInternal: the file could not be renamed back from " << tmp);
                                const char* errText = SalamanderGeneral->GetErrorText(err);
                                size_t msgSize = strlen(errText) + strlen(tmp) + 4;
                                char* msg = (char*)malloc(msgSize);
                                if (msg != NULL)
                                    sprintf_s(msg, msgSize, "%s\n\n%s", errText, tmp);
                                SalamanderGeneral->SalMessageBox(HWindow, msg != NULL ? msg : tmp, LoadStrU8(IDS_ERRORRENAMINGFILE),
                                                                 MB_OK | MB_ICONEXCLAMATION);
                                free(msg);
                                err = ERROR_SUCCESS; // reported
                                ret = TRUE;          // the viewed file's old name is gone: do not offer the rename again
                            }
                        }
                        if (res != svtTargetIsOther)
                            keepTarget = TRUE;
                        else
                            provenOther = TRUE; // the target outlived the file's name
                        // feature 200 (review): the file went to the temporary name and (except svtDone,
                        // posted above) back or not - once more, so that a panel without its own watcher
                        // does not keep the temporary name
                        if (res != svtDone && changedPath != NULL)
                            SalamanderGeneral->PostChangeOnPathNotification(changedPath, FALSE);
                        free(tmp);
                    }
                }
                // feature 202: the new name is only another file's short (8.3) name - that file is moved
                // aside for the rename, never offered for overwriting (Yes replaced "longfilename.png")
                char clashLong[3 * MAX_PATH];
                DWORD clashWhy = ERROR_SUCCESS;
                CPvShortNameClash clash = pvscNo;
                if (!keepTarget && (err == ERROR_ALREADY_EXISTS || err == ERROR_FILE_EXISTS) &&
                    !SalNameOrderEqualCI(path, -1, tgtPath, -1))
                {
                    clash = PvTargetIsOnlyShortNameOfOther(tgtPath, clashLong, sizeof(clashLong), &clashWhy);
                }
                if (clash == pvscUnknown) // whose name it is cannot be told: refused, reported below
                {
                    keepTarget = TRUE;
                    err = clashWhy;
                }
                if (clash == pvscClash)
                {
                    keepTarget = TRUE; // the branch below never runs for it
                    char* leftAt = NULL;
                    DWORD clashErr = ERROR_SUCCESS;
                    if (PvMoveAsideShortNameClash(path, tgtPath, clashLong, &clashErr, &leftAt))
                    {
                        renamed = TRUE;
                        ret = TRUE;
                        err = ERROR_SUCCESS;
                    }
                    else
                        err = clashErr; // reported below
                    if (leftAt != NULL) // the other file is under the temporary name: say where
                    {
                        const char* errText = SalamanderGeneral->GetErrorText(clashErr);
                        size_t msgSize = strlen(errText) + strlen(leftAt) + 4;
                        char* msg = (char*)malloc(msgSize);
                        if (msg != NULL)
                            sprintf_s(msg, msgSize, "%s\n\n%s", errText, leftAt);
                        SalamanderGeneral->SalMessageBox(HWindow, msg != NULL ? msg : leftAt, LoadStrU8(IDS_ERRORRENAMINGFILE),
                                                         MB_OK | MB_ICONEXCLAMATION);
                        free(msg);
                        free(leftAt);
                        err = ERROR_SUCCESS; // reported
                        ret = TRUE;
                    }
                    if (changedPath != NULL)
                        SalamanderGeneral->PostChangeOnPathNotification(changedPath, FALSE);
                }
                // feature 200: the name rule of the file system (092; the code-page StrICmp folded no letter
                // outside the code page), and a proven other file in a case-sensitive folder
                if (!keepTarget && // feature 103
                    (err == ERROR_ALREADY_EXISTS ||
                     err == ERROR_FILE_EXISTS) &&
                    (!SalNameOrderEqualCI(path, -1, tgtPath, -1) || provenOther)) // overwrite the file?
                {
                    DWORD inAttr = SalamanderGeneral->SalGetFileAttributes(path);
                    DWORD outAttr = SalamanderGeneral->SalGetFileAttributes(tgtPath);

                    if ((inAttr & FILE_ATTRIBUTE_DIRECTORY) == 0 &&
                        (outAttr & FILE_ATTRIBUTE_DIRECTORY) == 0)
                    { // only if both files are present
                        // the paths are UTF-8 -> open through the W API (Unicode + long paths)
                        WCHAR* wPath = SplU8ToWExtAlloc(path);
                        WCHAR* wTgtPath = SplU8ToWExtAlloc(tgtPath);
                        HANDLE in = wPath == NULL ? INVALID_HANDLE_VALUE : CreateFileW(wPath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                                                                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                                                                                       NULL);
                        HANDLE out = wTgtPath == NULL ? INVALID_HANDLE_VALUE : CreateFileW(wTgtPath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                                                                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                                                                                           NULL);
                        if (in != INVALID_HANDLE_VALUE && out != INVALID_HANDLE_VALUE)
                        {
                            TCHAR iAttr[101], oAttr[101];
                            GetInfo(iAttr, in);
                            GetInfo(oAttr, out);
                            CloseHandle(in);
                            CloseHandle(out);

                            COverwriteDlg dlg(HWindow, tgtPath, oAttr, path, iAttr);
                            int res = (int)dlg.Execute();

                            switch (res)
                            {
                            case IDCANCEL:
                                ret = TRUE;
                            case IDNO:
                                err = ERROR_SUCCESS;
                                break;

                            case IDYES:
                            {
                                // feature 105: one replacing rename. The target used to be DELETED first and the
                                // rename tried afterwards - a rename failing then lost the other file. A failed
                                // replacing rename leaves the target as it was (read-only put back)
                                DWORD tgtAttr = wTgtPath != NULL ? GetFileAttributesW(wTgtPath) : INVALID_FILE_ATTRIBUTES;
                                SalamanderGeneral->ClearReadOnlyAttr(tgtPath); // to allow it to be replaced ...
                                // feature 120: another PictView window showing the TARGET held it open (its decoder
                                // does not share delete), so the replace failed "access denied" (5) - only the windows of
                                // the renamed file let go (111). Now they let the target go too, after the answer
                                // Yes and only for the replace; afterwards each shows what its name holds (111's
                                // operation ids keep the two releases apart). A window that is loading, encoding or
                                // printing keeps the file: the replace fails "in use" as before, nothing changes
                                CShownFileRelease tgtRel;
                                ReleaseShownFile(wTgtPath, FALSE, &tgtRel);
                                BOOL replaced = wPath != NULL && wTgtPath != NULL && MoveFileExW(wPath, wTgtPath, MOVEFILE_REPLACE_EXISTING);
                                DWORD moveErr = replaced ? ERROR_SUCCESS : GetLastError();
                                RetakeShownFile(&tgtRel, replaced ? sfaReplaced : sfaSame, NULL);
                                if (replaced)
                                {
                                    renamed = TRUE;
                                    err = ERROR_SUCCESS;
                                    ret = TRUE;
                                }
                                else
                                {
                                    err = (wPath == NULL || wTgtPath == NULL) ? ERROR_INVALID_NAME : moveErr;
                                    if (tgtAttr != INVALID_FILE_ATTRIBUTES && (tgtAttr & FILE_ATTRIBUTE_READONLY))
                                        SetFileAttributesW(wTgtPath, tgtAttr);
                                }
                                // report the change on the path (renamed file)
                                if (changedPath != NULL)
                                    SalamanderGeneral->PostChangeOnPathNotification(changedPath, FALSE);
                                break;
                            }
                            }
                        }
                        else
                        {
                            if (in == INVALID_HANDLE_VALUE)
                                TRACE_E("Nepodarilo se otevrit soubor " << path);
                            else
                                CloseHandle(in);
                            if (out == INVALID_HANDLE_VALUE)
                                TRACE_E("Nepodarilo se otevrit soubor " << tgtPath);
                            else
                                CloseHandle(out);
                        }
                        free(wPath);
                        free(wTgtPath);
                    }
                }

                if (err != ERROR_SUCCESS)
                    SalamanderGeneral->SalMessageBox(HWindow, SalamanderGeneral->GetErrorText(err),
                                                     LoadStrU8(IDS_ERRORRENAMINGFILE),
                                                     MB_OK | MB_ICONEXCLAMATION);
            }
            free(changedPath);
            *tryAgain = !ret;
        }
        free(tgtPath);
        free(path);
    }
    else
        SalamanderGeneral->SalMessageBox(HWindow, SalamanderGeneral->GetErrorText(ERROR_INVALID_NAME),
                                         LoadStrU8(IDS_ERRORRENAMINGFILE),
                                         MB_OK | MB_ICONEXCLAMATION);
    return renamed;
}

// feature 111: an operation on the file a viewer shows. The WIC decoder keeps the shown file open
// without FILE_SHARE_DELETE, so renaming, deleting or replacing it failed with "in use" (32) - in
// every release since feature 006, also when only ANOTHER PictView window showed the file. Every
// window showing it now lets its decoder go first (WicDetachSource: the image stays in memory and
// is still drawn) and takes the file back afterwards: the same content is re-attached without a
// reload (zoom, mirror and rotation stay), a rewritten file is opened again, a deleted one keeps
// its image titled <Deleted>.

// The operations in progress (any viewer thread): a release is accepted only for an operation that
// is still going on, and a window whose retake message got lost (a time-out) notices that its
// operation is over and takes the file back itself (RETAKE_TIMER_ID) - review B1's late-release NIT.
static struct CShownFileOps
{
    CRITICAL_SECTION CS;
    int Next;
    int Active[64];
    int Count;

    CShownFileOps()
    {
        InitializeCriticalSection(&CS);
        Next = 0;
        Count = 0;
    }
    ~CShownFileOps() { DeleteCriticalSection(&CS); }

    int Begin()
    {
        EnterCriticalSection(&CS);
        int op = ++Next;
        if (op <= 0) // wrapped around
            op = Next = 1;
        if (Count < _countof(Active))
            Active[Count++] = op; // when full the operation is not tracked: windows take the file back early
        LeaveCriticalSection(&CS);
        return op;
    }
    void End(int op)
    {
        EnterCriticalSection(&CS);
        for (int i = 0; i < Count; i++)
            if (Active[i] == op)
            {
                Active[i] = Active[--Count];
                break;
            }
        LeaveCriticalSection(&CS);
    }
    BOOL IsActive(int op)
    {
        EnterCriticalSection(&CS);
        BOOL found = FALSE;
        for (int i = 0; i < Count && !found; i++)
            found = Active[i] == op;
        LeaveCriticalSection(&CS);
        return found;
    }
} ShownFileOps;

// TRUE when the UTF-8 'name' and the wide '\\?\' path name the same path (not just the same file)
static BOOL SameShownPath(const char* name, const WCHAR* wPath)
{
    WCHAR* w = name != NULL ? SplU8ToWExtAlloc(name) : NULL;
    BOOL same = w != NULL && wPath != NULL && _wcsicmp(w, wPath) == 0;
    free(w);
    return same;
}

void CRendererWindow::DropReleasedState()
{
    FileReleased = FALSE;
    ReleasedHandle = NULL;
    free(ReleasedId);
    ReleasedId = NULL;
    if (HWindow != NULL)
        KillTimer(HWindow, RETAKE_TIMER_ID);
}

// WM_USER_RELEASEFILE: 0 = this window does not show 'wPath' (or the operation is over already),
// 1 = it let the file go, 2 = it shows the file but cannot let it go now (the image is being loaded,
// encoded or printed - the decoder or the image is in use up the stack). 'own': the window's own
// operation - if the file is already let go for another window's operation, it is now held for this
// one (that operation's take-back is then ignored; this one's decides - re-review NIT: it re-attached
// in the middle of the window's own rename, which then failed "in use")
LRESULT CRendererWindow::OnReleaseFileRequest(const WCHAR* wPath, int op, BOOL own)
{
    if (own && FileReleased && PVHandle != NULL && PVHandle == ReleasedHandle && WicIsDetached(PVHandle) &&
        IsShownFile(wPath))
    {
        ReleasedOp = op;
        ReleasedSamePath = SameShownPath(FileName, wPath);
        return 1;
    }
    if (wPath == NULL || FileReleased || PVHandle == NULL || !IsShownFile(wPath))
        return 0;
    if (Loading || ImageBusy > 0)
        return 2;
    if (!ShownFileOps.IsActive(op))
        return 0; // a request handled after its sender gave up waiting: nothing to let go for
    CSalFileIdentity* id = (CSalFileIdentity*)malloc(sizeof(CSalFileIdentity));
    WCHAR* wShown = SplU8ToWExtAlloc(FileName);
    if (id != NULL && (wShown == NULL || !SalGetFileIdentityW(wShown, FALSE, id) || !id->Valid))
    {
        free(id);
        id = NULL;
    }
    free(wShown);
    if (WicDetachSource(PVHandle) != PVC_OK)
    {
        free(id);
        return 2;
    }
    FileReleased = TRUE;
    ReleasedHandle = PVHandle;
    ReleasedSamePath = SameShownPath(FileName, wPath);
    free(ReleasedId);
    ReleasedId = id;
    ReleasedOp = op;
    SetTimer(HWindow, RETAKE_TIMER_ID, 1000, NULL);
    return 1;
}

// re-attaches the decoder when 'nameU8' is the file that was let go and its content is unchanged
// (the same file id - or, without ids, the same metadata - and the same size and last write time);
// FALSE when not (the caller decides: open it again, or keep the image in memory)
BOOL CRendererWindow::TakeBackIfSame(const char* nameU8)
{
    if (nameU8 == NULL || ReleasedId == NULL || PVHandle == NULL)
        return FALSE;
    WCHAR* w = SplU8ToWExtAlloc(nameU8);
    CSalFileIdentity now;
    BOOL same = w != NULL && SalGetFileIdentityW(w, FALSE, &now) && now.Valid;
    free(w);
    if (same)
    {
        int m = SalFileIdMatch(*ReleasedId, now);
        same = (m == simEqual || (m == simUnknown && SalFileMetaEqual(*ReleasedId, now))) &&
               ReleasedId->Size == now.Size && CompareFileTime(&ReleasedId->MTime, &now.MTime) == 0;
    }
    return same && WicReattachSource(PVHandle, nameU8) == PVC_OK;
}

// opens FileName again at the same zoom; the mirror is kept when 'keepMirror' and always when the
// file cannot be opened (the image in memory is still what was shown)
BOOL CRendererWindow::ReopenKeepingView(BOOL keepMirror)
{
    eZoomType zoomType = ZoomType;
    __int64 zoomFactor = ZoomFactor;
    BOOL mirrorHor = fMirrorHor, mirrorVert = fMirrorVert;
    BOOL autoHor = fAutoMirrorHor, autoVert = fAutoMirrorVert;
    BOOL opened = FileName != NULL && !Loading && OpenImageFile(FileName, -1, NULL);
    if (!opened)
    {
        fMirrorHor = mirrorHor; // OpenImageFile clears them before it knows whether it succeeds
        fMirrorVert = mirrorVert;
        fAutoMirrorHor = autoHor;
        fAutoMirrorVert = autoVert;
    }
    else if (keepMirror)
    {
        // feature 267: only the user's mirror is kept - the part the Exif auto-rotation set
        // belongs to the old picture; the reopened one is turned by its own tag when it loads
        fMirrorHor = mirrorHor ^ autoHor;
        fMirrorVert = mirrorVert ^ autoVert;
    }
    if (opened)
    {
        if (zoomType == eZoomGeneral)
        {
            ZoomType = eZoomGeneral;
            ZoomFactor = zoomFactor;
            DetermineZoomIndex();
        }
        else if (zoomType != eZoomFullScreen)
            ZoomType = zoomType;
        WMSize();
        SetTitle();
    }
    InvalidateRect(HWindow, NULL, FALSE);
    return opened;
}

// WM_USER_RETAKEFILE: operation 'op' is over ('newNameU8': the file's name now, NULL = unchanged;
// 'saver': this window wrote the file - its mirrored view went into the file)
void CRendererWindow::OnRetakeFile(int op, CShownFileAfter after, const char* newNameU8, BOOL saver)
{
    if (!FileReleased || op != ReleasedOp)
        return; // not let go, or let go for another operation: that one's take-back decides
    // only the image that let go, and only while it is still detached: a window that opened another
    // image meanwhile (it is free while the operation asks its questions) is not touched (review B1)
    BOOL mine = PVHandle != NULL && PVHandle == ReleasedHandle && WicIsDetached(PVHandle);
    BOOL samePath = ReleasedSamePath;
    if (!mine)
    {
        DropReleasedState();
        return;
    }
    switch (after)
    {
    case sfaSame: // renamed, or the operation failed or was declined
    {
        // the operation's path is this window's path: it takes the new name; a window that shows the
        // file under another path (a hard link, an alias) keeps its own, unless that is gone
        if (newNameU8 != NULL && samePath && newNameU8 != FileName &&
            (FileName == NULL || strcmp(FileName, newNameU8) != 0))
        {
            if (FileName != NULL)
                SalamanderGeneral->Free(FileName);
            FileName = SalamanderGeneral->DupStr(newNameU8);
            SetTitle();
        }
        BOOL taken = TakeBackIfSame(FileName);
        if (!taken && newNameU8 != NULL && !samePath && TakeBackIfSame(newNameU8))
        {
            SalamanderGeneral->Free(FileName); // this window's path is gone, the file lives on under the new name
            FileName = SalamanderGeneral->DupStr(newNameU8);
            SetTitle();
            taken = TRUE;
        }
        if (!taken && FileName != NULL && SalamanderGeneral->FileExists(FileName))
        {
            DropReleasedState();
            ReopenKeepingView(TRUE); // the name now holds other content: show it
            return;
        }
        if (!taken)
            TRACE_I("PictView: the shown file could not be taken back, the image stays in memory");
        break;
    }

    case sfaChanged: // the file was rewritten: open it again
        DropReleasedState();
        ReopenKeepingView(!saver);
        return;

    case sfaGone:
        // deleted through this window's path; a window that shows the file under another path keeps
        // it (a hard link survives) - re-attached if it is still there
        if (!samePath && TakeBackIfSame(FileName))
            break;
        SalamanderGeneral->Free(FileName);
        FileName = SalamanderGeneral->DupStr(LoadStrU8(IDS_DELETED_TITLE));
        SetTitle();
        break;

    case sfaUnknown:
    case sfaReplaced: // feature 120: the same rule - this window's path decides what it shows
        if (!TakeBackIfSame(FileName) && FileName != NULL && SalamanderGeneral->FileExists(FileName))
        {
            DropReleasedState();
            ReopenKeepingView(TRUE);
            return;
        }
        break;
    }
    DropReleasedState();
}

// RETAKE_TIMER_ID: the operation that asked is over but its retake message never came (it timed out,
// or the request was handled after the sender gave up): take the file back now
void CRendererWindow::OnRetakeTimer()
{
    if (!FileReleased)
    {
        KillTimer(HWindow, RETAKE_TIMER_ID);
        return;
    }
    if (!ShownFileOps.IsActive(ReleasedOp))
        OnRetakeFile(ReleasedOp, sfaUnknown, NULL, FALSE);
}

// the data of a WM_USER_RELEASEFILE / _RETAKEFILE message: a copy per window, freed when the window
// answered or no longer exists; after a time-out the message may still be handled later, so its copy
// is left alone (never freed - a rare, small leak instead of a dangling pointer)
static BOOL SendToViewer(HWND hWnd, UINT msg, WPARAM wParam, const void* data, size_t dataSize, LRESULT* result)
{
    void* copy = NULL;
    if (data != NULL)
    {
        copy = malloc(dataSize);
        if (copy == NULL)
            return FALSE;
        memcpy(copy, data, dataSize);
    }
    DWORD_PTR res = 0;
    if (!SendMessageTimeoutW(hWnd, msg, wParam, (LPARAM)copy, SMTO_NORMAL | SMTO_ABORTIFHUNG, 5000, &res))
    {
        if (GetLastError() == ERROR_INVALID_WINDOW_HANDLE) // the window closed meanwhile: nothing was sent
            free(copy);
        else
            TRACE_E("PictView: a viewer window did not answer a file release message"); // 'copy' may still be read
        return FALSE;
    }
    free(copy);
    if (result != NULL)
        *result = (LRESULT)res;
    return TRUE;
}

void CRendererWindow::ReleaseShownFile(const WCHAR* wPath, BOOL own, CShownFileRelease* rel)
{
    rel->Own = FALSE;
    rel->OthersCount = 0;
    rel->Op = ShownFileOps.Begin(); // RetakeShownFile ends it, also when nothing was let go
    if (wPath == NULL)
        return;
    if (own && OnReleaseFileRequest(wPath, rel->Op, TRUE) == 1)
        rel->Own = TRUE;
    // the other viewer windows (each in its own thread); a window that does not answer keeps the
    // file - the operation then fails with "in use" as before, nothing is lost
    size_t len = wcslen(wPath);
    size_t size = sizeof(CShownFileRequest) + len * sizeof(WCHAR);
    CShownFileRequest* req = (CShownFileRequest*)malloc(size);
    if (req == NULL)
        return;
    req->Op = rel->Op;
    memcpy(req->Path, wPath, (len + 1) * sizeof(WCHAR));
    HWND wins[_countof(rel->Others)];
    int n = ViewerWindowQueue.GetWindows(wins, _countof(wins));
    if (n > (int)_countof(wins))
        n = (int)_countof(wins);
    for (int i = 0; i < n; i++)
    {
        LRESULT res = 0;
        if (Viewer != NULL && wins[i] == Viewer->HWindow)
            continue;
        if (SendToViewer(wins[i], WM_USER_RELEASEFILE, 0, req, size, &res) && res == 1)
            rel->Others[rel->OthersCount++] = wins[i];
    }
    free(req);
}

void CRendererWindow::RetakeShownFile(CShownFileRelease* rel, CShownFileAfter after, const char* newNameU8)
{
    if (rel->OthersCount > 0)
    {
        size_t len = newNameU8 != NULL ? strlen(newNameU8) : 0;
        size_t size = sizeof(CShownFileRetake) + len;
        CShownFileRetake* r = (CShownFileRetake*)malloc(size);
        if (r != NULL)
        {
            r->Op = rel->Op;
            r->After = (int)after;
            memcpy(r->NewName, newNameU8 != NULL ? newNameU8 : "", len + 1);
            for (int i = 0; i < rel->OthersCount; i++)
                if (IsWindow(rel->Others[i])) // their own views stay (OnRetakeFile's 'saver' FALSE)
                    SendToViewer(rel->Others[i], WM_USER_RETAKEFILE, 0, r, size, NULL);
            free(r);
        } // no memory: the windows take the file back on their timers when the operation ends
    }
    rel->OthersCount = 0;
    if (rel->Own)
    {
        rel->Own = FALSE;
        OnRetakeFile(rel->Op, after, newNameU8, after == sfaChanged);
    }
    ShownFileOps.End(rel->Op); // a window whose retake message got lost takes the file back on its timer
}

void CRendererWindow::GetSourceImageInfo(PVImageInfo* out)
{
    *out = pvii;
    CWicSourceFormat sf;
    if (PVHandle != NULL && WicGetSourceFormat(PVHandle, &sf))
    {
        out->Colors = sf.Colors;
        out->ColorModel = sf.ColorModel;
        // Image Information shows "TrueColor nBit" / "GrayScale nBit" for a bit depth, else the
        // number of colors or "HiColor 15/16Bit"
        BOOL counted = (sf.Colors <= 256 && sf.ColorModel != PVCM_GRAYS) || sf.Colors == PV_COLOR_HC15 ||
                       sf.Colors == PV_COLOR_HC16;
        out->TotalBitDepth = counted ? 0 : sf.BitsPerPixel;
    }
}

// UTF-8 path -> double-NULL terminated UTF-16 list for SHFileOperationW; free() the result
static WCHAR* MakeSHFileOpListW(LPCTSTR path)
{
    WCHAR* w = SplU8ToWAlloc(path); // no "\\?\": the shell API does not accept it
    if (w == NULL)
        return NULL;
    size_t len = wcslen(w);
    WCHAR* list = (WCHAR*)malloc((len + 2) * sizeof(WCHAR));
    if (list != NULL)
    {
        memcpy(list, w, (len + 1) * sizeof(WCHAR));
        list[len + 1] = 0; // the list is terminated by a second NULL
    }
    free(w);
    return list;
}

// feature 545: TRUE when the shell must not be given 'path' (UTF-8): it reads "photo.png." and "dir.\\a.png" as
// "photo.png" and "dir\\a.png" - another file - and it does not take a path of MAX_PATH characters or more. PictView
// works with such a file itself, through the exact form of its path (SplU8ToWExtAlloc)
static BOOL ShellCannotTake(const char* path)
{
    if (SalPathWin32Alters(path))
        return TRUE;
    WCHAR* w = SplU8ToWAlloc(path);
    BOOL ret = w == NULL || wcslen(w) >= MAX_PATH;
    free(w);
    return ret;
}

// the text 'fmt' (UTF-8, one %s) with 'path' (UTF-8) of any length; free() it, NULL = no memory
static char* FormatPathAlloc(const char* fmt, const char* path)
{
    size_t size = strlen(fmt) + strlen(path) + 1;
    char* text = (char*)malloc(size);
    if (text != NULL)
        _snprintf_s(text, size, _TRUNCATE, fmt, path);
    return text;
}

void CRendererWindow::ShowFileOpError(DWORD err, const char* pathU8, int captionID)
{
    char errText[1000];
    SalamanderGeneral->GetErrorText(err, errText, _countof(errText)); // UTF-8
    size_t size = strlen(errText) + strlen(pathU8) + 3;
    char* text = (char*)malloc(size);
    if (text != NULL)
        sprintf_s(text, size, "%s\n\n%s", errText, pathU8);
    SalamanderGeneral->SalMessageBox(HWindow, text != NULL ? text : errText, LoadStrU8(captionID), MB_OK | MB_ICONEXCLAMATION);
    free(text);
}

// reports a change in the folder of 'path' (UTF-8, any length)
static void PostChangeInFolderOf(const char* path)
{
    char* changedPath = _strdup(path); // the path may be longer than MAX_PATH
    if (changedPath != NULL)
    {
        SalamanderGeneral->CutDirectory(changedPath);
        SalamanderGeneral->PostChangeOnPathNotification(changedPath, FALSE);
        free(changedPath);
    }
}

// feature 545: copies the shown file to 'dstNameU8' (a full name) when the shell cannot be given one of the two names
void CRendererWindow::CopyExactFile(const char* dstNameU8)
{
    CALL_STACK_MESSAGE1("CRendererWindow::CopyExactFile()");
    WCHAR* wSrc = SplU8ToWExtAlloc(FileName);
    WCHAR* wDst = SplU8ToWExtAlloc(dstNameU8);
    if (wSrc == NULL || wDst == NULL)
    {
        free(wSrc);
        free(wDst);
        ShowFileOpError(ERROR_INVALID_NAME, dstNameU8, IDS_ERRORCOPYINGFILE);
        return;
    }

    DWORD err = ERROR_SUCCESS;
    BOOL copied = FALSE;
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(wDst, GetFileExInfoStandard, &fad))
    {
        err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND) // the usual case: a new file; one that appears meanwhile is not overwritten
        {
            HCURSOR hOldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
            copied = CopyFileExW(wSrc, wDst, NULL, NULL, NULL, COPY_FILE_FAIL_IF_EXISTS);
            err = copied ? ERROR_SUCCESS : GetLastError();
            SetCursor(hOldCur);
        }
    }
    else if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) // a folder of that name is never replaced
        err = ERROR_ALREADY_EXISTS;
    else
    {
        CSalFileIdentity a, b;
        int match = SalGetFileIdentityW(wSrc, FALSE, &a) && SalGetFileIdentityW(wDst, FALSE, &b) ? SalFileIdMatch(a, b) : simUnknown;
        if (match == simEqual || match == simUnknown && SalNameOrderEqualCI(FileName, -1, dstNameU8, -1))
        {
            SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_COPYTO_ITSELF), LoadStrU8(IDS_ERRORCOPYINGFILE),
                                             MB_OK | MB_ICONEXCLAMATION);
            free(wSrc);
            free(wDst);
            return;
        }

        TCHAR iAttr[101] = "", oAttr[101] = "";
        HANDLE in = CreateFileW(wSrc, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (in != INVALID_HANDLE_VALUE)
        {
            GetInfo(iAttr, in);
            CloseHandle(in);
        }
        HANDLE out = CreateFileW(wDst, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
        if (out != INVALID_HANDLE_VALUE)
        {
            GetInfo(oAttr, out);
            CloseHandle(out);
        }
        COverwriteDlg dlg(HWindow, dstNameU8, oAttr, FileName, iAttr);
        if (dlg.Execute() == IDYES)
        {
            // the copy is made in full next to the target and only then takes its place (feature 105)
            WCHAR* wTemp = NULL;
            HANDLE hTemp = INVALID_HANDLE_VALUE;
            if (SalCreateTempNextToW(wDst, L"pv", &wTemp, &hTemp, &err))
            {
                CloseHandle(hTemp);
                HCURSOR hOldCur = SetCursor(LoadCursor(NULL, IDC_WAIT));
                BOOL keepTemp = FALSE;
                err = ERROR_SUCCESS;
                CSalFileIdentity now;
                if (!CopyFileExW(wSrc, wTemp, NULL, NULL, NULL, 0))
                    err = GetLastError();
                else if (match == simDifferent && SalGetFileIdentityW(wDst, FALSE, &now) && SalFileIdMatch(b, now) == simDifferent)
                    err = ERROR_FILE_EXISTS; // another file than the one asked about lies there now
                else
                {
                    SetFileAttributesW(wTemp, FILE_ATTRIBUTE_NORMAL); // the target keeps its attributes
                    // the windows showing the target let it go for the replace (as Rename and Save As do)
                    CShownFileRelease rel;
                    ReleaseShownFile(wDst, FALSE, &rel);
                    CSalReplaceResult res = SalReplaceWithTempW(wDst, wTemp, TRUE, TRUE, &err);
                    copied = res == srrDone;
                    keepTemp = res == srrLeftAtTemp; // the target is gone meanwhile: the copy is never deleted
                    if (keepTemp)                    // say where it is
                    {
                        WCHAR* wTempPlain = SalExactPathPlainWAlloc(wTemp);
                        char* tempU8 = SplWToU8Alloc(wTempPlain != NULL ? wTempPlain : wTemp);
                        ShowFileOpError(err, tempU8 != NULL ? tempU8 : dstNameU8, IDS_ERRORCOPYINGFILE);
                        err = ERROR_SUCCESS; // reported
                        free(tempU8);
                        free(wTempPlain);
                    }
                    RetakeShownFile(&rel, copied ? sfaReplaced : sfaSame, NULL);
                }
                SetCursor(hOldCur);
                if (!copied && !keepTemp)
                {
                    SetFileAttributesW(wTemp, FILE_ATTRIBUTE_NORMAL);
                    DeleteFileW(wTemp);
                }
                free(wTemp);
            }
        }
        else
            err = ERROR_SUCCESS; // No, Cancel
    }
    if (copied)
        PostChangeInFolderOf(dstNameU8);
    else if (err != ERROR_SUCCESS)
        ShowFileOpError(err, dstNameU8, IDS_ERRORCOPYINGFILE);
    free(wSrc);
    free(wDst);
}

void CRendererWindow::OnCopyTo()
{
    CALL_STACK_MESSAGE1("CRendererWindow::OnCopyTo()");
    if (FileName == NULL || FileName[0] == '<') // <Clipboard>, <Deleted>, ...: no file
        return;
    CSalMaxPathBuffer dstName; // feature 545: of any length (a path over MAX_PATH bytes was cut: another folder)
    if (dstName.Get() == NULL)
        return;
    CCopyToDlg dlg(HWindow, FileName, dstName.Get(), dstName.Size());
    if (dlg.Execute() == IDOK)
    {
        // feature 545: the shell reads "photo.png." as "photo.png" and would copy (or overwrite) that other file
        if (ShellCannotTake(FileName) || ShellCannotTake(dstName.Get()))
        {
            CopyExactFile(dstName.Get());
            return;
        }

        // SHFileOperation works with multiple paths which must be NULL-separated
        // Thus extra terminating NULL is needed
        // the names are UTF-8 -> the W variant of the shell API

        WCHAR* srcList = MakeSHFileOpListW(FileName);
        if (srcList == NULL)
            return;

        WCHAR* dstList = MakeSHFileOpListW(dstName.Get());
        if (dstList == NULL)
        {
            free(srcList);
            return;
        }

        SHFILEOPSTRUCTW fo;
        fo.hwnd = HWindow;
        fo.wFunc = FO_COPY;
        fo.pFrom = srcList;
        fo.pTo = dstList;
        fo.fFlags = 0;
        fo.fAnyOperationsAborted = FALSE;
        fo.hNameMappings = NULL;
        fo.lpszProgressTitle = L"";
        // perform the actual deletion - wonderfully simple, unfortunately it occasionally crashes for them ;-)
        CALL_STACK_MESSAGE1("CRendererWindow::OnCopyTo::SHFileOperationW");
        // plain path: names Windows reads as other ones went to CopyExactFile above
        if (SHFileOperationW(&fo) == 0)
            PostChangeInFolderOf(dstName.Get()); // the file appeared there (before 545 the source's folder was reported)

        free(srcList);
        free(dstList);
    }
}

// feature 545: deletes the shown file when the shell cannot be given its name. The Recycle Bin is the shell's, so the
// file can only be deleted permanently - and only when the user says so ("No" is the default)
void CRendererWindow::DeleteExactFile(BOOL toRecycle)
{
    CALL_STACK_MESSAGE2("CRendererWindow::DeleteExactFile(%d)", toRecycle);
    char* name = _strdup(FileName);
    WCHAR* wName = SplU8ToWExtAlloc(FileName);
    char* question = FormatPathAlloc(LoadStrU8(toRecycle ? IDS_DELETE_NOTRECYCLED : IDS_DELETE_PERMANENTLY), FileName);
    if (name != NULL && wName != NULL && question != NULL &&
        SalamanderGeneral->SalMessageBox(HWindow, question, LoadStrU8(IDS_PLUGINNAME),
                                         MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES)
    {
        CShownFileRelease rel; // feature 111: every viewer window showing the file lets it go
        ReleaseShownFile(wName, TRUE, &rel);
        DWORD err = ERROR_SUCCESS;
        BOOL gone = DeleteFileW(wName);
        if (!gone)
        {
            err = GetLastError();
            DWORD attr = GetFileAttributesW(wName);
            if (err == ERROR_ACCESS_DENIED && attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_READONLY) &&
                SetFileAttributesW(wName, attr & ~FILE_ATTRIBUTE_READONLY)) // a read-only file: the user agreed above
            {
                gone = DeleteFileW(wName);
                if (!gone)
                {
                    err = GetLastError();
                    SetFileAttributesW(wName, attr);
                }
            }
        }
        RetakeShownFile(&rel, gone ? sfaGone : sfaSame, NULL);
        if (gone)
        {
            SetDeletedTitle();
            PostChangeInFolderOf(name);
        }
        else
            ShowFileOpError(err, name, IDS_ERRORDELETINGFILE);
    }
    free(name);
    free(wName);
    free(question);
}

void CRendererWindow::SetDeletedTitle()
{
    if (_tcscmp(FileName, LoadStrU8(IDS_DELETED_TITLE)) != 0) // this window had no decoder to let go
    {
        SalamanderGeneral->Free(FileName);
        FileName = SalamanderGeneral->DupStr(LoadStrU8(IDS_DELETED_TITLE));
        SetTitle();
    }
}

void CRendererWindow::OnDelete(BOOL toRecycle)
{
    CALL_STACK_MESSAGE2("CRendererWindow::OnDelete(%d)", toRecycle);
    if (FileName == NULL || FileName[0] == '<') // <Clipboard>, <Deleted>, ...: no file
        return;
    if (ShellCannotTake(FileName)) // feature 545: the shell would delete "photo.png" for "photo.png."
    {
        DeleteExactFile(toRecycle);
        return;
    }

    // SHFileOperation works with multiple paths which must be NULL-separated
    // Thus extra terminating NULL is needed
    // the name is UTF-8 -> the W variant of the shell API

    WCHAR* list = MakeSHFileOpListW(FileName);
    if (list == NULL)
        return;

    SHFILEOPSTRUCTW fo;
    fo.hwnd = HWindow;
    fo.wFunc = FO_DELETE;
    fo.pFrom = list;
    fo.pTo = NULL;
    fo.fFlags = toRecycle ? FOF_ALLOWUNDO : 0;
    fo.fAnyOperationsAborted = FALSE;
    fo.hNameMappings = NULL;
    fo.lpszProgressTitle = L"";
    // feature 111: every viewer window showing the file lets it go (before: "File in use")
    WCHAR* wShown = SplU8ToWExtAlloc(FileName);
    CShownFileRelease rel;
    ReleaseShownFile(wShown, TRUE, &rel);
    // perform the actual deletion - wonderfully simple, unfortunately it occasionally crashes for them ;-)
    CALL_STACK_MESSAGE1("CRendererWindow::OnDelete::SHFileOperationW");
    LPTSTR changedPath = _tcsdup(FileName); // the path may be longer than MAX_PATH
    // from the return values we cannot tell whether the file was deleted or
    // the user merely pressed Cancel in the confirmation dialog
    // plain path: names Windows reads as other ones went to DeleteExactFile above
    BOOL gone = SHFileOperationW(&fo) == 0 && !SalamanderGeneral->FileExists(FileName);
    RetakeShownFile(&rel, gone ? sfaGone : sfaSame, NULL);
    free(wShown);
    if (gone)
        SetDeletedTitle();
    // report the change on the path (renamed file)
    if (changedPath != NULL)
        PostChangeInFolderOf(changedPath);

    free(changedPath);
    free(list);
}

LRESULT CRendererWindow::OnCommand(WPARAM wParam, LPARAM lParam, BOOL* closingViewer)
{
    CALL_STACK_MESSAGE3("CRendererWindow::OnCommand(0x%IX, 0x%IX,)", wParam, lParam);
    // files history
    if (LOWORD(wParam) >= CMD_RECENTFILES_FIRST && LOWORD(wParam) <= CMD_RECENTFILES_LAST)
    {
        int index = LOWORD(wParam) - CMD_RECENTFILES_FIRST;
        if (index < FILES_HISTORY_SIZE && G.FilesHistory[index] != NULL)
        {
            EnumFilesSourceUID = -1;
            if (!OpenImageFile(G.FilesHistory[index], -1, NULL))
                RemoveFromHistory(TRUE, index);
        }
        return 0;
    }
    // dirs history
    if (LOWORD(wParam) >= CMD_RECENRDIRS_FIRST && LOWORD(wParam) <= CMD_RECENTDIRS_LAST)
    {
        int index = LOWORD(wParam) - CMD_RECENRDIRS_FIRST;
        if (index < DIRS_HISTORY_SIZE && G.DirsHistory[index] != NULL)
            if (!OnFileOpen(G.DirsHistory[index]))
                RemoveFromHistory(FALSE, index);
        return 0;
    }

    switch (LOWORD(wParam))
    {
    case CMD_OPEN:
    {
        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        if (!Loading)
        {
            char* path = NULL; // feature 545: of any length (it was cut at MAX_PATH bytes: another folder)
            if (FileName && (*FileName != '<'))
            {
                // not clipboard, capture, scanned image
                LPTSTR s = _tcsrchr(FileName, '\\');
                if (s)
                {
                    if (s > FileName && s[-1] == ':')
                    {
                        s++; // root dir -> keep the backslash
                    }
                    path = (char*)malloc(s - FileName + 1);
                    if (path != NULL)
                    {
                        memcpy(path, FileName, s - FileName);
                        path[s - FileName] = 0;
                    }
                }
            }
            OnFileOpen(path != NULL ? path : "");
            free(path);
        }
        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case CMD_SAVEAS:
    {
        if ((FileName[0] == '<') && !G.Save.RememberPath)
        {
            ghSaveAsWindow = HWindow;
            // Allow CMD_INTERNAL_SAVEAS 500 ms before we give up
            SetTimer(HWindow, SAVEAS_TIMER_ID, 500, NULL);
            SalamanderGeneral->PostMenuExtCommand(CMD_INTERNAL_SAVEAS, FALSE);
        }
        else
        {
            PostMessage(HWindow, WM_USER_SAVEAS_INTERNAL, 0, 0);
        }
        return 0;
    }

    case CMD_RELOAD:
    {
        if (!Viewer->Enablers[vweFileOpened2])
            return 0;

        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        if (Loading)
        {
            Canceled = TRUE; //postpone
            PostMessage(HWindow, WM_COMMAND, CMD_RELOAD, 0);
        }
        else
            OpenImageFile(FileName, -1, NULL);

        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case CMD_FILE_FIRST:
    case CMD_FILE_PREV:
    case CMD_FILE_NEXT:
    case CMD_FILE_PREVSELFILE:
    case CMD_FILE_NEXTSELFILE:
    case CMD_FILE_LAST:
    {
        if (FileName == NULL || *FileName != '<' || _tcscmp(FileName, LoadStrU8(IDS_DELETED_TITLE)) == 0)
        {
            BOOL ok = FALSE;
            BOOL srcBusy = FALSE;
            BOOL noMoreFiles = FALSE;
            CSalMaxPathBuffer fileName; // feature 088: a full name can be as long as SAL_MAX_PATH_UTF8 - never a MAX_PATH stack array
            LPCTSTR reallyOpenedFileName, openedFileName = FileName;
            BOOL deletedFile = FileName != NULL && _tcscmp(FileName, LoadStrU8(IDS_DELETED_TITLE)) == 0;
            if (deletedFile)
                openedFileName = NULL;
            int enumFilesCurrentIndex = EnumFilesCurrentIndex;
            int what = LOWORD(wParam);
            reallyOpenedFileName = openedFileName;
            do
            {
                if ((what == CMD_FILE_PREV) || (what == CMD_FILE_LAST) || (what == CMD_FILE_PREVSELFILE))
                {
                    if (what == CMD_FILE_LAST)
                        enumFilesCurrentIndex = -1;
                    ok = SalamanderGeneral->GetPreviousFileNameForViewer(EnumFilesSourceUID,
                                                                         &enumFilesCurrentIndex,
                                                                         reallyOpenedFileName,
                                                                         what == CMD_FILE_PREVSELFILE,
                                                                         TRUE, fileName,
                                                                         &noMoreFiles, &srcBusy);
                    if (ok && (what == CMD_FILE_PREVSELFILE)) // process only selected files
                    {
                        BOOL isSrcFileSel = FALSE;
                        ok = SalamanderGeneral->IsFileNameForViewerSelected(EnumFilesSourceUID,
                                                                            enumFilesCurrentIndex,
                                                                            fileName, &isSrcFileSel,
                                                                            &srcBusy);
                        if (ok && !isSrcFileSel)
                            ok = FALSE;
                    }
                }
                else
                {
                    if (what == CMD_FILE_FIRST)
                    {
                        enumFilesCurrentIndex = -1;
                    }
                    else
                    {
                        if (deletedFile && enumFilesCurrentIndex >= 0)
                            enumFilesCurrentIndex--; // ensure that after deleting a file with Space (next-file) we do not skip the next file due to panel shifts
                    }
                    ok = SalamanderGeneral->GetNextFileNameForViewer(EnumFilesSourceUID,
                                                                     &enumFilesCurrentIndex,
                                                                     reallyOpenedFileName,
                                                                     what == CMD_FILE_NEXTSELFILE,
                                                                     TRUE, fileName,
                                                                     &noMoreFiles, &srcBusy);
                    if (ok && (what == CMD_FILE_NEXTSELFILE)) // process only selected files
                    {
                        BOOL isSrcFileSel = FALSE;
                        ok = SalamanderGeneral->IsFileNameForViewerSelected(EnumFilesSourceUID,
                                                                            enumFilesCurrentIndex,
                                                                            fileName, &isSrcFileSel,
                                                                            &srcBusy);
                        if (ok && !isSrcFileSel)
                            ok = FALSE;
                    }
                }
                // repeat the search file if the found one is not supported by us
                reallyOpenedFileName = fileName;
            } while (ok && (!Loading && !InterfaceForViewer.CanViewFile(fileName)) && (what != CMD_FILE_FIRST) && (what != CMD_FILE_LAST));

            if (ok) // we have a new name
            {
                if (openedFileName == NULL || SalamanderGeneral->StrICmp(fileName, openedFileName) != 0)
                {
                    if (Loading)
                    {
                        // if loading is in progress, interrupt it and finish the operation afterwards
                        Canceled = TRUE;
                        PostMessage(HWindow, WM_COMMAND, wParam, lParam);
                        return 0;
                    }

                    if (Viewer->Lock != NULL)
                    {
                        SetEvent(Viewer->Lock);
                        Viewer->Lock = NULL; // from now on only the disk cache handles it
                    }
                    if (!OpenImageFile(fileName, -1, NULL))
                    {
                        // the image is corrupted, close the current one
                        if (PVHandle != NULL)
                        {
                            if (PVSequence)
                            {
                                KillTimer(HWindow, IMGSEQ_TIMER_ID);
                            }
                            PVCurImgInSeq = PVSequence = NULL;
                            PVW32DLL.PVCloseImage(PVHandle);
                            PVHandle = NULL;
                        }
                        ImageLoaded = FALSE;
                        SetTitle();
                        // Viewer->UpdateEnablers();   // unnecessary, it runs right after this method finishes
                        if (FileName != NULL)
                        {
                            SalamanderGeneral->Free(FileName);
                            FileName = NULL;
                        }
                    }

                    // set the index even if we fail so the user can move to the next/previous image
                    EnumFilesCurrentIndex = enumFilesCurrentIndex;
                }
            }
            else
            {
                Viewer->SetStatusBarTexts(IDS_NO_MORE_IMAGES);
                bEatSBTextOnce = TRUE;
            }
        }
        return 0;
    }

    case CMD_IMG_FOCUS:
    {
        if (!Viewer->Enablers[vweFileOpened2])
            return 0;
        if (SalamanderGeneral->SalamanderIsNotBusy(NULL))
        {
            // we cannot stay in full screen, otherwise we could not bring up Salamander's main window
            if (Viewer->IsFullScreen())
                Viewer->ToggleFullScreen();

            if (strlen(FileName) >= SizeOf(Focus_Path)) // feature 150: refused, never cut
                SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_TOOLONGNAME), LoadStrU8(IDS_PLUGINNAME), MB_ICONINFORMATION);
            else
            {
                lstrcpyn(Focus_Path, FileName, SizeOf(Focus_Path));
                SalamanderGeneral->PostMenuExtCommand(CMD_INTERNAL_FOCUS, TRUE);
                Sleep(500);        // switching to another window occurs, so in theory this Sleep should not hurt anything
                Focus_Path[0] = 0; // after 0.5 seconds we no longer want the focus (handles hitting the beginning of Salamander's BUSY mode)
            }
        }
        else
            SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_SAL_IS_BUSY), LoadStrU8(IDS_PLUGINNAME), MB_ICONINFORMATION);
        return 0;
    }

    case CMD_IMG_RENAME:
    {
        if (!Viewer->Enablers[vweFileOpened2])
            return 0;
        LPCTSTR s = _tcsrchr(FileName, '\\');
        if (s == NULL)
            return 0;

        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        // the path of the viewed file may be longer than MAX_PATH -> the directory part on the heap,
        // the name component fits into 3 * MAX_PATH bytes of UTF-8
        LPTSTR oldPath = (LPTSTR)malloc((s - FileName + 1) * sizeof(TCHAR));
        if (oldPath == NULL)
            return 0;
        memcpy(oldPath, FileName, (s - FileName) * sizeof(TCHAR));
        oldPath[s - FileName] = 0;
        TCHAR oldName[3 * MAX_PATH];
        lstrcpyn(oldName, s + 1, SizeOf(oldName));

        TCHAR newName[3 * MAX_PATH];
        lstrcpyn(newName, s + 1, SizeOf(newName));
        CRenameDialog dlg(HWindow, newName, SizeOf(newName));
        while (1)
        {
            if (dlg.Execute() == IDOK)
            {
                BOOL tryAgain;
                // feature 111: every viewer window showing the file lets it go for the rename (before:
                // error 32 in every release since 006) and takes it back below
                WCHAR* wShown = SplU8ToWExtAlloc(FileName);
                CShownFileRelease rel;
                ReleaseShownFile(wShown, TRUE, &rel);
                free(wShown);
                BOOL renamed = RenameFileInternal(oldPath, oldName, newName, &tryAgain);
                /*  // Petr: I commented out this heavy refresh because it is obsolete - refresh happens even in Salamander's inactive main window
          int sourcePanel;

          if (SalamanderGeneral->IsFileEnumSourcePanel(EnumFilesSourceUID, &sourcePanel))
            SalamanderGeneral->PostMenuExtCommand(sourcePanel == PANEL_LEFT ? CMD_INTERNAL_REFRESHLPANEL : CMD_INTERNAL_REFRESHRPANEL, TRUE);  // trigger a refresh even in the inactive panel to keep Next/Previous file navigation from the source working correctly
*/
                if (renamed)
                {
                    if (FileName != NULL)
                    {
                        SalamanderGeneral->Free(FileName);
                        FileName = NULL;
                    }

                    size_t l = _tcslen(oldPath);
                    LPTSTR newFileName = (LPTSTR)malloc((l + 2 + _tcslen(newName)) * sizeof(TCHAR));
                    if (newFileName != NULL)
                    {
                        memcpy(newFileName, oldPath, l * sizeof(TCHAR));
                        if (oldPath[l - 1] != '\\')
                            newFileName[l++] = '\\';
                        _tcscpy(newFileName + l, newName);
                        FileName = SalamanderGeneral->DupStr(newFileName);
                        free(newFileName);
                    }
                    SetTitle();
                    // the same content under the new name: re-attached here and in the other windows
                    RetakeShownFile(&rel, sfaSame, FileName);
                    break;
                }
                RetakeShownFile(&rel, sfaSame, NULL); // not renamed: the original name
                if (!tryAgain)
                    break;
            }
            else
                break;
        }
        free(oldPath);
        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case CMD_IMG_COPYTO:
    {
        if (!Viewer->Enablers[vweFileOpened2])
            return 0;
        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        OnCopyTo();

        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case CMD_IMG_DELETE:
    {
        if (!Viewer->Enablers[vweFileOpened2])
            return 0;

        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        OnDelete((GetKeyState(VK_SHIFT) & 0x8000) == 0);
        /*  // Petr: I commented out this heavy refresh because it is obsolete - refresh happens even in Salamander's inactive main window
      int sourcePanel;

      if (SalamanderGeneral->IsFileEnumSourcePanel(EnumFilesSourceUID, &sourcePanel))
        SalamanderGeneral->PostMenuExtCommand(sourcePanel == PANEL_LEFT ? CMD_INTERNAL_REFRESHLPANEL : CMD_INTERNAL_REFRESHRPANEL, TRUE);  // trigger a refresh even in the inactive panel to keep Next/Previous file navigation from the source working correctly
*/
        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case CMD_PRINT:
    {
        if (!Viewer->Enablers[vweFileOpened])
            return 0;
        // feature 111 (review S1): the print dialog and the printing keep this image's handle across
        // message loops - meanwhile another window's operation must not make this one reopen it
        struct CImageBusyScope
        {
            int& Busy;
            CImageBusyScope(int& busy) : Busy(busy) { Busy++; }
            ~CImageBusyScope() { Busy--; }
        } busyScope(ImageBusy);

        CPrintParams params;
        params.pPVII = &pvii;
        params.PVHandle = PVHandle;
        params.ImageCage = IsCageValid(&SelectRect) ? &SelectRect : NULL;
        params.bMirrorHor = fMirrorHor;
        params.bMirrorVert = fMirrorVert;
        // feature 152: what the preview gives back after drawing through the engine's stretch (the
        // same values the print restores below)
        params.DisplayStretchX = XStretchedRange * (1 - 2 * fMirrorHor);
        params.DisplayStretchY = YStretchedRange * (1 - 2 * fMirrorVert);

        CALL_STACK_MESSAGE1("CMD_PRINT 1");

        // the dialog carries printer, paper, etc. settings, so we allocate it
        // to preserve the settings for another print from this window
        if (pPrintDlg == NULL)
        {
            pPrintDlg = new CPrintDlg(HWindow, &params);
            if (!pPrintDlg->MyGetDefaultPrinter())
            {
                delete pPrintDlg;
                pPrintDlg = NULL;
            }
        }
        else
        {
            pPrintDlg->UpdateImageParams(&params);
        }

        if (pPrintDlg != NULL)
        {
            INT_PTR printRes = pPrintDlg->Execute();
            // feature 152 (review): the preview gives back the stretch of the dialog's start; a resize
            // meanwhile (a maximized viewer at a display change) set another one - the live one again
            PVW32DLL.PVSetStretchParameters(PVHandle, XStretchedRange * (1 - 2 * fMirrorHor),
                                            YStretchedRange * (1 - 2 * fMirrorVert), COLORONCOLOR);
            if (printRes == IDOK)
            {
                DOCINFO docInfo;
                HDC HPrinterDC = pPrintDlg->HPrinterDC;
                int horDPI = GetDeviceCaps(HPrinterDC, LOGPIXELSX);
                int vertDPI = GetDeviceCaps(HPrinterDC, LOGPIXELSY);
                int h = GetDeviceCaps(HPrinterDC, HORZRES);
                int v = GetDeviceCaps(HPrinterDC, VERTRES);
                int prevWidth, prevHeight, prevLeft, prevTop;
                RECT r, *pR = NULL;
                double scaleX = (double)horDPI / 72;
                double scaleY = (double)vertDPI / 72;
                bool bSuccess;
                DWORD LastError;
                //           int      OldMapMode = -1;

                /*           if ((pvii.Width*2 < h) && (pvii.Height*2 < v) && (pvii.Colors > 256)) {
              // optimization to make print data smaller
              // better solution would be to use StretchBlt instead -> wait for next version
              // Doesn't work on HP LJ 5L on NT4  :-(
              SIZE     vwPort;

              OldMapMode = SetMapMode(HPrinterDC, MM_ANISOTROPIC);
              SetWindowExtEx(HPrinterDC, h, v, NULL);
              SetWindowOrgEx(HPrinterDC, 0, 0, NULL);
              SetViewportExtEx(HPrinterDC, 2*h, 2*v, NULL);
              SetViewportOrgEx(HPrinterDC, 0, 0, NULL);
              GetMapMode(HPrinterDC);
              GetViewportExtEx(HPrinterDC, &vwPort);
              if ((vwPort.cx == 2*h) && (vwPort.cy == 2*v)) {
                 // success
                 h /= 2; v /= 2;
              }
           }*/

                CALL_STACK_MESSAGE1("CMD_PRINT 2");

                // get the printed image size in pixels
                if (pPrintDlg->Params.bFit)
                {
                    prevWidth = h;
                    prevHeight = v;
                    if (pPrintDlg->Params.bKeepAspect)
                    {
                        double ratioX, ratioY;

                        ratioX = h / (pPrintDlg->origImgWidth * scaleX);
                        ratioY = v / (pPrintDlg->origImgHeight * scaleY);
                        ratioX /= ratioY;
                        if (ratioX > 1)
                        {
                            prevWidth = (int)(prevWidth / ratioX);
                        }
                        else
                        {
                            prevHeight = (int)(prevHeight * ratioX);
                        }
                    }
                }
                else
                {
                    // from points to pixels
                    prevWidth = abs((int)(pPrintDlg->Params.Width * scaleX));
                    prevHeight = abs((int)(pPrintDlg->Params.Height * scaleY));
                }
                prevLeft = prevTop = 0;
                // feature 179: a negative printed width / height mirrors only when it is the size
                // printed - with "Fit" the stored size is not used, and the dialog and the preview
                // (print.cpp, CreatePreview) show the picture upright; the print mirrored it
                const BOOL negW = !pPrintDlg->Params.bFit && pPrintDlg->Params.Width < 0;
                const BOOL negH = !pPrintDlg->Params.bFit && pPrintDlg->Params.Height < 0;
                // get top-left coordinates
                if (!pPrintDlg->Params.bFit || pPrintDlg->Params.bKeepAspect)
                {
                    if (pPrintDlg->Params.bCenter)
                    {
                        prevLeft = (h - prevWidth) / 2;
                        prevTop = (v - prevHeight) / 2;
                    }
                    else
                    {
                        prevLeft = (int)(pPrintDlg->Params.Left * scaleX);
                        prevTop = (int)(pPrintDlg->Params.Top * scaleY);
                    }
                }
                // printing selection -> update total size, specify printed region
                if (pPrintDlg->Params.ImageCage && pPrintDlg->Params.bSelection)
                {
                    int selWidth, selHeight;

                    // printed region (=clipping area)
                    pR = &r;
                    r.left = prevLeft;
                    r.top = prevTop;
                    r.right = prevLeft + prevWidth;
                    r.bottom = prevTop + prevHeight;
                    // get real image size for scaling
                    selWidth = params.ImageCage->right - params.ImageCage->left + 1;
                    selHeight = params.ImageCage->bottom - params.ImageCage->top + 1;
                    // feature 179: a 64-bit intermediate, as the preview (an unsigned 32-bit product wrapped at
                    // a large scale of a big image)
                    prevWidth = MulDiv(prevWidth, (int)pvii.Width, selWidth);
                    prevHeight = MulDiv(prevHeight, (int)pvii.Height, selHeight);
                    scaleX = (double)prevWidth / pvii.Width;
                    scaleY = (double)prevHeight / pvii.Height;
                    // get the top left corner of the full image
                    if (negW)
                    {
                        prevLeft -= (int)((pvii.Width - params.ImageCage->right - 1) * scaleX);
                    }
                    else
                    {
                        prevLeft -= (int)(params.ImageCage->left * scaleX);
                    }
                    if (negH)
                    {
                        prevTop -= (int)((pvii.Height - params.ImageCage->bottom - 1) * scaleY);
                    }
                    else
                    {
                        prevTop -= (int)(params.ImageCage->top * scaleY);
                    }
                }

                memset(&docInfo, 0, sizeof(docInfo));
                docInfo.cbSize = sizeof(docInfo);
                docInfo.lpszDocName = FileName;
                Viewer->SetStatusBarTexts(IDS_PRINTING);
                bSuccess = FALSE;
                LastError = 0;
                if (StartDoc(HPrinterDC, &docInfo) > 0)
                {
                    if (StartPage(HPrinterDC) > 0)
                    {
                        DWORD stretchedWidth = prevWidth * (1 - 2 * ((pPrintDlg->Params.bMirrorHor ? 1 : 0) ^ (negW ? 1 : 0)));
                        DWORD stretchedHeight = prevHeight * (1 - 2 * ((pPrintDlg->Params.bMirrorVert ? 1 : 0) ^ (negH ? 1 : 0)));

                        CALL_STACK_MESSAGE4("CMD_PRINT 3: %ux%u, %u", stretchedWidth, stretchedHeight, pvii.Colors);
                        PVW32DLL.PVSetStretchParameters(PVHandle, stretchedWidth, stretchedHeight, COLORONCOLOR);

                        if (!pR)
                        {
                            // don't print outside paper -> optimize scaling
                            r.left = max(0, prevLeft);
                            r.top = max(0, prevTop);
                            r.right = min(h, prevLeft + prevWidth);
                            r.bottom = min(v, prevTop + prevHeight);
                            pR = &r;
                        }
                        CALL_STACK_MESSAGE1("CMD_PRINT 4");
                        if (PVC_OK == PVW32DLL.PVDrawImage(PVHandle, HPrinterDC, prevLeft, prevTop, pR))
                        {
                            bSuccess = TRUE;
                        }
                        else
                        {
                            LastError = GetLastError();
                        }
                        CALL_STACK_MESSAGE1("CMD_PRINT 5");
                        // restore scaling for display
                        PVW32DLL.PVSetStretchParameters(PVHandle, XStretchedRange * (1 - 2 * fMirrorHor),
                                                        YStretchedRange * (1 - 2 * fMirrorVert), /*pvii.Colors == 2 ? BLACKONWHITE : */ COLORONCOLOR);
                        EndPage(HPrinterDC); // resets value returned by GetLastError()
                    }
                    else
                    {
                        LastError = GetLastError();
                    }
                    EndDoc(HPrinterDC); // resets value returned by GetLastError()
                }
                else
                {
                    LastError = GetLastError();
                }
                /*           if (OldMapMode >= 0) {
              // Restore previous: FinePrint driver for WNT 4.7x seems to remember all HDC changes
              SetViewportExtEx(HPrinterDC, GetDeviceCaps(HPrinterDC, HORZRES), 
                GetDeviceCaps(HPrinterDC, VERTRES), NULL);
              SetMapMode(HPrinterDC, OldMapMode);
           }*/
                // remove Printing... from Status bar
                Viewer->SetStatusBarTexts();
                if (!bSuccess)
                {
                    // feature 130: GetErrorText() is UTF-8, so the template and the two texts of the
                    // other branch are loaded as UTF-8; bounded (the 164 bytes of 'errBuff' were
                    // fewer than 'errTmp' can hold)
                    TCHAR errTmp[1000];
                    TCHAR errBuff[1200];

                    if (LastError)
                    {
                        SalamanderGeneral->GetErrorText(LastError, errTmp, SizeOf(errTmp));
                    }
                    else
                    {
                        _sntprintf_s(errTmp, _TRUNCATE, "%s%s", LoadStrU8(IDS_UNKNOWN_ERROR), LoadStrU8(IDS_CHECK_EVENTLOG));
                    }
                    _sntprintf_s(errBuff, _TRUNCATE, LoadStrU8(IDS_PRINTING_FAILED), errTmp);
                    SplU8TrimTornTail(errBuff);
                    SalamanderGeneral->SalMessageBox(HWindow, errBuff, LoadStrU8(IDS_ERRORTITLE), MB_ICONSTOP);
                }
            }
        }
        return 0;
    }

    case CMD_ABOUT:
    {
        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        CAboutDialog dlg(HWindow);
        dlg.Execute();

        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case CMD_HELP_CONTENTS:
    case CMD_HELP_INDEX:
    case CMD_HELP_SEARCH:
    {
        CHtmlHelpCommand command;
        DWORD_PTR dwData = 0;
        switch (LOWORD(wParam))
        {
        case CMD_HELP_CONTENTS:
        {
            SalamanderGeneral->OpenHtmlHelp(HWindow, HHCDisplayContext, IDH_INTRODUCTION, TRUE); // we do not want two message boxes in a row
            command = HHCDisplayTOC;
            break;
        }

        case CMD_HELP_INDEX:
        {
            command = HHCDisplayIndex;
            break;
        }

        case CMD_HELP_SEARCH:
        {
            command = HHCDisplaySearch;
            break;
        }
        }

        SalamanderGeneral->OpenHtmlHelp(HWindow, command, dwData, FALSE);
        break;
    }

    case CMD_IMG_PROP:
    {
        if (pvii.Width != CW_USEDEFAULT)
        {
            int nFrames = 0;
            LPPVImageSequence pSeq = PVSequence;

            while (pSeq)
            {
                nFrames++;
                pSeq = pSeq->pNext;
            }

            if (HiddenCursor) // to make the mouse cursor visible in the dialog
            {
                HiddenCursor = FALSE;
                POINT p;
                GetCursorPos(&p);
                SetCursorPos(p.x, p.y);
            }

            BOOL oldCanHideCursor = CanHideCursor;
            CanHideCursor = FALSE;

            PVImageInfo src; // feature 111: the colors and bit depth of the source file
            GetSourceImageInfo(&src);
            CImgPropDialog dlg(HWindow, &src, Comment, nFrames);
            dlg.Execute();

            CanHideCursor = oldCanHideCursor;
        }
        return 0;
    }

    case CMD_IMG_EXIF:
    {
        if (ImageLoaded && (pvii.Flags & PVFF_EXIF) && InitEXIF(HWindow, FALSE))
        {
            if (HiddenCursor) // to make the mouse cursor visible in the dialog
            {
                HiddenCursor = FALSE;
                POINT p;
                GetCursorPos(&p);
                SetCursorPos(p.x, p.y);
            }

            BOOL oldCanHideCursor = CanHideCursor;
            CanHideCursor = FALSE;

            // Digital camera RAWs are multipage TIFFs but may be marked as JPEG
            CExifDialog dlg(HWindow, FileName, ((PVF_JPG == pvii.Format) && (1 < pvii.NumOfImages)) ? PVF_TIFF : pvii.Format);
            dlg.Execute();

            CanHideCursor = oldCanHideCursor;
        }
        return 0;
    }

    case CMD_IMG_HISTOGRAM:
    {
        if (ImageLoaded)
        {
            DWORD luminosity[256], red[256], green[256], blue[256], rgb[256];
            LPDWORD data[5];

            if (!HiddenCursor)
                SetCursor(LoadCursor(NULL, IDC_WAIT));

            GetHistogramData(luminosity, red, green, blue, rgb);
            data[CHistogramControl::Luminosity] = luminosity;
            data[CHistogramControl::Red] = red;
            data[CHistogramControl::Green] = green;
            data[CHistogramControl::Blue] = blue;
            data[CHistogramControl::RGBSum] = rgb;

            if (HiddenCursor) // to make the mouse cursor visible in the dialog
            {
                HiddenCursor = FALSE;
                POINT p;
                GetCursorPos(&p);
                SetCursorPos(p.x, p.y);
            }

            BOOL oldCanHideCursor = CanHideCursor;
            CanHideCursor = FALSE;

            SetCursor(LoadCursor(NULL, IDC_ARROW));

            CHistogramWindow(Viewer, data).Show();

            CanHideCursor = oldCanHideCursor;
        }
        return 0;
    }

    case CMD_CFG:
    {
        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        OnConfiguration(HWindow);

        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case CMD_COPY:
    {
        if (OpenClipboard(NULL))
        {
            if (EmptyClipboard())
            {
                RECT r; // 'r' is in image coordinates 1=1 px; origin [0,0]

                if (IsCageValid(&SelectRect))
                {
                    r = SelectRect;
                    NormalizeRect(&r);
                    r.right++;
                    r.bottom++;
                }
                else
                {
                    r.left = 0;
                    r.top = 0;
                    r.right = pvii.Width;
                    r.bottom = pvii.Height;
                }

                HDC hDC = GetDC(NULL);
                HDC hMemDC = CreateCompatibleDC(hDC);
                HBITMAP hBmp = CreateCompatibleBitmap(hDC, r.right - r.left, r.bottom - r.top);
                ReleaseDC(NULL, hDC);
                HBITMAP hOldBmp = (HBITMAP)SelectObject(hMemDC, hBmp);

                // j.r. FIXME: we now need to convince the engine to render the rectangle defined by 'r'
                // at coordinates 0,0 into the bitmap selected into hMemDC at a 1:1 scale
                // Would we need to temporarily change the parameters via PVSetStretchParameters and then restore them?
                // Would a set of PUSH/POP methods be useful for this?
                // How do I specify that only that rectangle should be painted?
                if (PVSequence)
                {
                    SetWindowOrgEx(hMemDC, r.left, r.top, NULL);
                    PaintImageSequence(NULL, hMemDC, TRUE);
                }
                else
                {
                    // Patera 2004.10.26: Rysavy wants 1:1 copy to clipboard; I have always preferred current zoom
                    RECT paintRect;

                    paintRect.left = paintRect.top = 0;
                    paintRect.right = pvii.Width;
                    paintRect.bottom = pvii.Height;
                    PVW32DLL.PVSetStretchParameters(PVHandle, pvii.Width * (1 - 2 * fMirrorHor),
                                                    pvii.Height * (1 - 2 * fMirrorVert), /*pvii.Colors == 2 ? BLACKONWHITE : */ COLORONCOLOR);
                    PVW32DLL.PVDrawImage(PVHandle, hMemDC, -r.left, -r.top, &paintRect);
                    PVW32DLL.PVSetStretchParameters(PVHandle, XStretchedRange * (1 - 2 * fMirrorHor),
                                                    YStretchedRange * (1 - 2 * fMirrorVert), /*pvii.Colors == 2 ? BLACKONWHITE : */ COLORONCOLOR);
                }

                SelectObject(hMemDC, hOldBmp);
                DeleteDC(hMemDC);

                SetClipboardData(CF_BITMAP, hBmp);
                // !attention! the clipboard took ownership of the bitmap, do not destroy it
            }
            CloseClipboard();
        }
        return 0;
    }

        /*
    case CMD_COPY:
          if (OpenClipboard(NULL))
          {
            if (EmptyClipboard())
            {
               HDC     dc1, dc2;
               HBITMAP bmp;
               RECT    r;//, r2;

//               r2.top = 0; r2.bottom = YStretchedRange; r2.left = 0; r2.right = XStretchedRange;
               if (ISSELECTION) {
                  r.left = (int)SelectRect.left;
                  r.top = (int)SelectRect.top;
                  r.right = (int)SelectRect.right;
                  r.bottom = (int)SelectRect.bottom;
                  if (r.left > r.right) {
                     register int tmp = r.left;
                     r.left = r.right;
                     r.right = tmp;
                  }
                  if (r.top > r.bottom) {
                     register int tmp = r.top;
                     r.top = r.bottom;
                     r.bottom = tmp;
                  }
//                  if ((r.left > 0) || (XStart > 0)) {
                  if (r.left != GetScrollPos(HWindow, SB_HORZ)) { // can be -1
                     r.left++;
                  }
//                  if ((r.top > 0)) {
                  if (r.top != GetScrollPos(HWindow, SB_VERT)) { // can be -1
                     r.top++;
                  }
//                  if ((r.right <= XStretchedRange) || (XStart > 0)) {
//                  if (r.right != XStretchedRange) {
                     r.right--;
//                  }
//                  if ((r.bottom <= YStretchedRange) || (YStart > 0)) {
//                  if (r.bottom != YStretchedRange) {
                     r.bottom--;
//                  }
               } else {
                  r.top = 0; r.bottom = YStretchedRange; r.left = 0; r.right = XStretchedRange;
//                  r = r2;
               }

               dc1 = GetWindowDC(HWindow);
               dc2 = CreateCompatibleDC(dc1);
               bmp = CreateCompatibleBitmap(dc1, r.right-r.left, r.bottom-r.top);//XStretchedRange, YStretchedRange);
               bmp = (HBITMAP) SelectObject(dc2, bmp);

               //FillRect(dc2, &r2, (HBRUSH)(COLOR_WINDOW+1));
               if (PVSequence) {
                  PaintImageSequence(NULL, dc2, TRUE);
               } else {
                  PVW32DLL.PVDrawImage(PVHandle, dc2, -r.left, -r.top, NULL);//&r);
               }
               bmp = (HBITMAP) SelectObject(dc2, bmp);
               SetClipboardData(CF_BITMAP, bmp);
               DeleteDC(dc2);
               ReleaseDC(HWindow, dc1);
            }
            CloseClipboard();
          }
          break;
*/
    case CMD_PASTE:
        // feature 440: was PVW32DLL.PVLoadFromClipboard - a stub of the WIC engine since 006
        if (Loading)
        {
            // Ctrl+V / Shift+Ins reach here from ProgressProcedure's message loop while an image
            // is decoded: OpenImageFile would close the image being decoded (review 1) - cancel the
            // load and paste after it, as CMD_RELOAD does
            Canceled = TRUE;     // postpone
            PastePending = TRUE; // review 5: OnPaint posts no Exif turn that would run after the paste
            PostMessage(HWindow, WM_COMMAND, CMD_PASTE, 0);
            return 0;
        }
        PastePending = FALSE;
        if (PasteFromClipboard())
            PostMessage(HWindow, WM_MOUSEMOVE, 0, 0); // update SB
        break;

    case CMD_PREVPAGE:
    case CMD_FIRSTPAGE:
    {
        if (Viewer->Enablers[vwePrevPage])
        {
            if (Loading)
            {
                Canceled = TRUE;
                PostMessage(HWindow, WM_COMMAND, wParam, lParam);
            }
            else
            {
                if (LOWORD(wParam) == CMD_PREVPAGE)
                    pvii.CurrentImage--;
                else
                    pvii.CurrentImage = 0;
                InitiatePageLoad();
            }
        }
        return 0;
    }

    case CMD_NEXTPAGE:
    case CMD_LASTPAGE:
    {
        if (Viewer->Enablers[vweNextPage])
        {
            if (Loading)
            {
                Canceled = TRUE;
                PostMessage(HWindow, WM_COMMAND, wParam, lParam);
            }
            else
            {
                if (LOWORD(wParam) == CMD_NEXTPAGE)
                    pvii.CurrentImage++;
                else
                    pvii.CurrentImage = pvii.NumOfImages - 1;
                InitiatePageLoad();
            }
        }
        return 0;
    }

    case CMD_PAGE_INTERNAL:
    {
        // numbering: 0 ... pvii.NumOfImages-1
        if ((DWORD)lParam < pvii.NumOfImages)
        {
            if (Loading)
            {
                Canceled = TRUE;
                PostMessage(HWindow, WM_COMMAND, wParam, lParam);
            }
            else
            {
                pvii.CurrentImage = (DWORD)lParam; // FIXME_X64 - temporary cast to DWORD, it is not a pointer?
                InitiatePageLoad();
            }
        }
        return 0;
    }

    case CMD_PAGE:
    {
        if (Viewer->Enablers[vweMorePages])
        {
            DWORD currImg = pvii.CurrentImage;
            CPageDialog dlg(HWindow, &pvii.CurrentImage, pvii.NumOfImages);
            if ((dlg.Execute() == IDOK) && (currImg != pvii.CurrentImage))
            {
                if (Loading)
                {
                    // must postpone because we are now called from ProgressProcedure
                    Canceled = TRUE;
                    PostMessage(HWindow, WM_COMMAND, CMD_PAGE_INTERNAL, pvii.CurrentImage);
                    pvii.CurrentImage = currImg;
                }
                else
                {
                    if (PVC_OK != InitiatePageLoad())
                    {
                        // unsupported page? Can happen in Digital Camera Raw TIFFs
                        pvii.CurrentImage = currImg;
                    }
                }
            }
        }
        return 0;
    }

    case CMD_ZOOM_TO:
        if (ImageLoaded)
        {
            if (HiddenCursor) // to make the mouse cursor visible in the dialog
            {
                HiddenCursor = FALSE;
                POINT p;
                GetCursorPos(&p);
                SetCursorPos(p.x, p.y);
            }

            BOOL oldCanHideCursor = CanHideCursor;
            CanHideCursor = FALSE;

            ZoomTo(-1);

            CanHideCursor = oldCanHideCursor;
        }
        return 0;

    case CMD_ZOOM_IN:
        if (ImageLoaded)
        {
            ZoomIn();
            UpdateInfos();
        }
        return 0;

    case CMD_ZOOM_INMAX:
        if (ImageLoaded)
        {
            // maximum zoom times 100 percent times our precision (100 - 2 dec. digits)
            ZoomTo(ZOOM_MAX * 100 * 100);
        }
        return 0;

    case CMD_ZOOM_OUT:
        if (ImageLoaded)
        {
            ZoomOut();
            UpdateInfos();
        }
        return 0;

    case CMD_ZOOMWIDTH:
        if (ImageLoaded)
        {
            ZoomType = eShrinkToWidth;
            WMSize();
            InvalidateRect(HWindow, NULL, FALSE);
        }
        return 0;

    case CMD_ZOOMWHOLE:
        if (ImageLoaded)
        {
            ZoomType = eShrinkToFit;
            WMSize();
            InvalidateRect(HWindow, NULL, FALSE);
        }
        return 0;

    case CMD_ZOOMACTUAL:
        if (ImageLoaded)
        {
            ZoomType = eZoomOriginal;
            WMSize();
            InvalidateRect(HWindow, NULL, FALSE);
        }
        return 0;

    case CMD_CAPTURE:
    {
        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        CCaptureDialog dlg(HWindow);
        if (dlg.Execute() == IDOK)
            PostMessage(HWindow, WM_COMMAND, CMD_CAPTURE_INTERNAL, 0);

        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case CMD_CAPTURE_INTERNAL:
    {
        if (G.CaptureTrigger == CAPTURE_TRIGGER_HOTKEY)
        {
            if (RegisterHotKey(HWindow, G.CaptureAtomID, HIBYTE(G.CaptureHotKey), LOBYTE(G.CaptureHotKey)) == 0)
                return 0;
        }
        else
        {
            if (SetTimer(HWindow, CAPTURE_TIMER_ID, 1000 * G.CaptureTimer, NULL) == 0)
                return 0;
        }

        ShowWindow(Viewer->HWindow, SW_MINIMIZE);
        SetWindowTextW(Viewer->HWindow, LoadStrW(IDS_CAPTURING)); // W: the string is UTF-8 since interface 104
        Capturing = TRUE;

        return 0;
    }

    case CMD_CAPTURE_CANCELED:
    {
        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        SalamanderGeneral->SalMessageBox(HWindow,
                                         LoadStrU8(IDS_CAPTURECANCELED), LoadStrU8(IDS_PLUGINNAME),
                                         MB_ICONINFORMATION | MB_OK);

        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case CMD_WALLPAPER_CENTER:
    case CMD_WALLPAPER_TILE:
    case CMD_WALLPAPER_STRETCH:
    case CMD_WALLPAPER_RESTORE:
    case CMD_WALLPAPER_NONE:
    {
        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        SetAsWallpaper(LOWORD(wParam));

        CanHideCursor = oldCanHideCursor;
        return 0;
    }

    case CMD_EXIT:
    {
        SendMessage(Viewer->HWindow, WM_CLOSE, 0, 0);
        return 0;
    }

    case CMD_TOOLBAR:
    {
        Viewer->ToggleToolBar();
        return 0;
    }

    case CMD_STATUSBAR:
    {
        Viewer->ToggleStatusBar();
        Viewer->OnSize();
        return 0;
    }

    case CMD_FULLSCREEN:
    {
        if (ImageLoaded)
        {
            Viewer->ToggleFullScreen();
        }
        return 0;
    }

        /*
    case CMD_TOOLS_HAND:
    {
      ShutdownTool();
      CurrTool = RT_HAND;
      PostMessage(HWindow, WM_SETCURSOR, 0, HTCLIENT);
      Viewer->UpdateToolBar();
      return 0;
    }
    */

    case CMD_H_PAGEUP:
        SendMessage(HWindow, WM_HSCROLL, SB_PAGEUP, 0);
        return 0;

    case CMD_H_PAGEDOWN:
        SendMessage(HWindow, WM_HSCROLL, SB_PAGEDOWN, 0);
        return 0;

    case CMD_H_HOME:
        HScroll(SB_THUMBPOSITION, 0);
        return 0;

    case CMD_H_END:
        HScroll(SB_THUMBPOSITION, XStretchedRange - 1);
        return 0;

    case CMD_V_PAGEUP:
        if (G.PageDnUpScrolls)
        {
            SendMessage(HWindow, WM_VSCROLL, SB_PAGEUP, 0);
        }
        else
        {
            SendMessage(HWindow, WM_COMMAND, CMD_FILE_PREV, 0);
        }
        return 0;

    case CMD_V_PAGEDOWN:
        if (G.PageDnUpScrolls)
        {
            SendMessage(HWindow, WM_VSCROLL, SB_PAGEDOWN, 0);
        }
        else
        {
            SendMessage(HWindow, WM_COMMAND, CMD_FILE_NEXT, 0);
        }
        return 0;

    case CMD_V_HOME:
        VScroll(SB_THUMBPOSITION, 0);
        return 0;

    case CMD_V_END:
        VScroll(SB_THUMBPOSITION, YStretchedRange - 1);
        return 0;

    case CMD_UP:
        SendMessage(HWindow, WM_VSCROLL, SB_LINEUP, 0);
        return 0;

    case CMD_DOWN:
        SendMessage(HWindow, WM_VSCROLL, SB_LINEDOWN, 0);
        return 0;

    case CMD_LEFT:
        SendMessage(HWindow, WM_HSCROLL, SB_LINEUP, 0);
        return 0;

    case CMD_RIGHT:
        SendMessage(HWindow, WM_HSCROLL, SB_LINEDOWN, 0);
        return 0;

    case CMD_CLOSE:
    {
        if (PipWindow)
        {
            ShutdownTool();
            SelectTool(RT_HAND);
        }
        else if (Loading)
            Canceled = TRUE;
        else
            PostMessage(Viewer->HWindow, WM_CLOSE, 0, 0);
        return 0;
    }

    case CMD_TOOLS_HAND:
        ShutdownTool();
        SelectTool(RT_HAND);
        return 0;

    case CMD_TOOLS_ZOOM:
        ShutdownTool();
        SelectTool(RT_ZOOM);
        return 0;

    case CMD_TOOLS_SELECT:
        ShutdownTool();
        SelectTool(RT_SELECT);
        return 0;

    case CMD_TOOLS_PIPETTE:
    {
        if (PipWindow)
        {
            ShutdownTool();
            SelectTool(RT_HAND);
            return 0;
        }
        if (!ImageLoaded)
        {
            return 0;
        }
        ShutdownTool();
        SelectTool(RT_PIPETTE);
        SetCursor(LoadCursor(DLLInstance, MAKEINTRESOURCE(IDC_PIPETA)));

        //          HDC    dc = GetDC(HWindow);
        //          SIZE   size;
        //          int    rgb;
        POINT pos;
        //          RECT   rc;
        //          int    show;

        //          SelectObject(dc, GetStockObject(ANSI_VAR_FONT));
        GetCursorPos(&pos);
        //          ScreenToClient(HWindow, &pos);
        //          GetClientRect(HWindow, &rc);
        //          rgb = GetPixel(dc, pos.x, pos.y);
        //          _stprintf(toolTipText, LoadStrU8(G.PipetteInHex ? IDS_RGB_HEX : IDS_RGB),
        //           GetRValue(rgb), GetGValue(rgb), GetBValue(rgb));
        //          show = PtInRect(&rc, pos) ? SW_SHOW : SW_HIDE;
        //          ClientToScreen(HWindow, &pos);
        toolTipText[0] = 0;
        //          GetTextExtentPoint32(dc, toolTipText, _tcslen(toolTipText), &size);
        //          ReleaseDC(HWindow, dc);

        PipWindow = SalCreateWindowExU8(0, TIP_WINDOW_CLASSNAME, "", WS_POPUP,
                                 pos.x + 2, pos.y + 2, /*size.cx+*/ 7, /*size.cy+*/ 3,
                                 HWindow, NULL, DLLInstance, (LPVOID)toolTipText); //lParam
        ShowWindow(PipWindow, SW_SHOW /*show*/);
        SetFocus(HWindow);
        UpdateWindow(PipWindow);
        return 0;
    } // CMD_TOOLS_PIPETTE

    case CMD_MIRROR_HOR:
    case CMD_MIRROR_VERT:
    case CMD_ROTATE180:
    {
        if (ImageLoaded)
        {
            HCURSOR hOldCursor;
            if (!HiddenCursor)
                hOldCursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
            if (LOWORD(wParam) == CMD_MIRROR_HOR || LOWORD(wParam) == CMD_ROTATE180)
            {
                fMirrorHor = !fMirrorHor;
                if (IsCageValid(&SelectRect))
                {
                    int tmp = SelectRect.left;
                    SelectRect.left = (pvii.Width - 1) - SelectRect.right;
                    SelectRect.right = (pvii.Width - 1) - tmp;
                }
            }
            if (LOWORD(wParam) == CMD_MIRROR_VERT || LOWORD(wParam) == CMD_ROTATE180)
            {
                fMirrorVert = !fMirrorVert;
                if (IsCageValid(&SelectRect))
                {
                    int tmp = SelectRect.top;
                    SelectRect.top = (pvii.Height - 1) - SelectRect.bottom;
                    SelectRect.bottom = (pvii.Height - 1) - tmp;
                }
            }
            WMSize();
            InvalidateRect(HWindow, NULL, FALSE);
            PostMessage(HWindow, WM_MOUSEMOVE, 0, 0); // update SB
            if (!HiddenCursor)
                SetCursor(hOldCursor);
        }
        return 0;
    }

    case CMD_DESELECT:
        if (IsCageValid(&SelectRect))
        {
            DrawCageRect(NULL, &SelectRect);
            InvalidateCage(&SelectRect);
            Viewer->SetStatusBarTexts();
        }
        break;

    case CMD_SELECTALL:
    {
        if (IsCageValid(&SelectRect))
            DrawCageRect(NULL, &SelectRect);
        SelectRect.left = 0;
        SelectRect.top = 0;
        SelectRect.right = pvii.Width - 1;
        SelectRect.bottom = pvii.Height - 1;
        DrawCageRect(NULL, &SelectRect);
        Viewer->SetStatusBarTexts();
        return 0;
    }

    case CMD_CROP:
    {
        if (ImageLoaded && !PVSequence)
        {
            if (IsCageValid(&SelectRect))
            {
                RECT r = SelectRect;
                NormalizeRect(&r);
                int width = r.right - r.left + 1;
                int height = r.bottom - r.top + 1;
                PVCODE code = PVW32DLL.PVCropImage(PVHandle,
                                                   fMirrorHor ? (pvii.Width - 1) - r.right : r.left,
                                                   fMirrorVert ? (pvii.Height - 1) - r.bottom : r.top, width, height);
                if (code != PVC_OK)
                {
                    SalamanderGeneral->SalMessageBox(HWindow, PVW32DLL.PVGetErrorText(code),
                                                     LoadStrU8(IDS_ERROR_CALLING_PVW32_DLL), MB_ICONEXCLAMATION);
                }
                InvalidateCage(&SelectRect);
                FreeComment();
                PVW32DLL.PVGetImageInfo(PVHandle, &pvii, sizeof(pvii), pvii.CurrentImage);
                DuplicateComment();
                XRange = XStretchedRange = pvii.Width;
                YRange = YStretchedRange = pvii.Height;
                WMSize();
                InvalidateRect(HWindow, NULL, FALSE);
                UpdateInfos();
            }
            else
            {
                SalamanderGeneral->SalMessageBox(HWindow, LoadStrU8(IDS_SELECT_REGION),
                                                 LoadStrU8(IDS_PLUGINNAME), MB_ICONSTOP);
            }
        }
        return 0;
    }

    case CMD_ROTATE_LEFT:
    case CMD_ROTATE_RIGHT:
    {
        if (ImageLoaded && !PVSequence)
        {
            HCURSOR hOldCursor;
            if (!HiddenCursor)
                hOldCursor = SetCursor(LoadCursor(NULL, IDC_WAIT));
            Viewer->SetStatusBarTexts(IDS_SB_AUTOROTATING);
            if (PVC_OK == PVW32DLL.PVChangeImage(PVHandle,
                                                 ((LOWORD(wParam) == CMD_ROTATE_RIGHT) ^ (fMirrorVert ^ fMirrorHor)) ? PVCF_ROTATE90CW : PVCF_ROTATE90CCW))
            {
                DWORD tmp;

                FreeComment();
                PVW32DLL.PVGetImageInfo(PVHandle, &pvii, sizeof(pvii), pvii.CurrentImage);
                DuplicateComment();
                // flip image extents that we keep internally
                tmp = XStretchedRange;
                XStretchedRange = YStretchedRange;
                YStretchedRange = tmp;
                tmp = XRange;
                XRange = YRange;
                YRange = tmp;
                if (IsCageValid(&SelectRect))
                {
                    if (LOWORD(wParam) == CMD_ROTATE_RIGHT)
                    {
                        int tmp2;

                        tmp2 = SelectRect.top;
                        SelectRect.top = SelectRect.left;
                        SelectRect.left = (pvii.Width - 1) - SelectRect.bottom;
                        SelectRect.bottom = SelectRect.right;
                        SelectRect.right = (pvii.Width - 1) - tmp2;
                    }
                    else
                    {
                        int tmp2;

                        tmp2 = SelectRect.left;
                        SelectRect.left = SelectRect.top;
                        SelectRect.top = (pvii.Height - 1) - SelectRect.right;
                        SelectRect.right = SelectRect.bottom;
                        SelectRect.bottom = (pvii.Height - 1) - tmp2;
                    }
                }

                WMSize();
                InvalidateRect(HWindow, NULL, FALSE);
                PostMessage(HWindow, WM_MOUSEMOVE, 0, 0); // update SB
            }
            if (!HiddenCursor)
                SetCursor(hOldCursor);
        }
        return 0;
    }

    case CMD_SCAN:
    {
        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

#if defined(ENABLE_TWAIN32) && defined(ENABLE_WIA)
        You_must_split_this_command_to_two_commands_one_for_TWAIN_and_second_for_WIA();
#endif // defined(ENABLE_TWAIN32) && defined(ENABLE_WIA)

        Viewer->ReleaseExtraScanImages(); // used for both WIA and TWAIN scanning

#ifdef ENABLE_WIA
        if (Viewer->InitWiaWrap())
        {
            BOOL closeParent = FALSE;
            HBITMAP bmp = Viewer->WiaWrap->AcquireImage(HWindow, &Viewer->ExtraScanImages, &closeParent);
            if (closeParent)
            {
                if (bmp != NULL)
                    DeleteObject(bmp);
                if (closingViewer != NULL)
                    *closingViewer = TRUE;
                PostMessage(Viewer->HWindow, WM_CLOSE, 0, 0);
            }
            else
            {
                if (bmp != NULL)
                    Viewer->OpenScannedImage(bmp);
                if (Viewer->ExtraScanImages != NULL)
                    PostMessage(Viewer->HWindow, WM_USER_SCAN_EXTRA_IMAGES, 0, 0);
            }
        }
#endif // ENABLE_WIA

#ifdef ENABLE_TWAIN32
        if (Viewer->InitTwain())
        {
            if (Viewer->Twain->Acquire())
            {
            }
        }
#endif // ENABLE_TWAIN32

        CanHideCursor = oldCanHideCursor;
        return 0;
    }

#ifdef ENABLE_TWAIN32
    case CMD_SCAN_SOURCE:
    {
#ifdef ENABLE_WIA
        This_command_may_seem_to_select_scanner_also_for_WIA__Add_TWAIN_to_command_name();
#endif // ENABLE_WIA

        if (HiddenCursor) // to make the mouse cursor visible in the dialog
        {
            HiddenCursor = FALSE;
            POINT p;
            GetCursorPos(&p);
            SetCursorPos(p.x, p.y);
        }

        BOOL oldCanHideCursor = CanHideCursor;
        CanHideCursor = FALSE;

        if (Viewer->InitTwain())
            Viewer->Twain->SelectSource(closingViewer);

        CanHideCursor = oldCanHideCursor;
        return 0;
    }
#endif // ENABLE_TWAIN32

    case CMD_FILE_TOGGLESELECT:
    {
        if (FileName != NULL && *FileName != '<')
        {
            BOOL isFileSelected, srcBusy;
            BOOL ok = SalamanderGeneral->IsFileNameForViewerSelected(EnumFilesSourceUID,
                                                                     EnumFilesCurrentIndex,
                                                                     FileName, &isFileSelected,
                                                                     &srcBusy);
            if (ok)
            {
                ok = SalamanderGeneral->SetSelectionOnFileNameForViewer(EnumFilesSourceUID,
                                                                        EnumFilesCurrentIndex,
                                                                        FileName, !isFileSelected,
                                                                        &srcBusy);
                //          if (ok) TRACE_I("CMD_FILE_TOGGLESELECT: success: file is now " << (!isFileSelected ? "selected" : "unselected"));
                //          else TRACE_I("CMD_FILE_TOGGLESELECT: error: " << (srcBusy ? "panel or Find is busy" : "file not found or connection was broken"));
            }
            //        else TRACE_I("CMD_FILE_TOGGLESELECT: error: " << (srcBusy ? "panel or Find is busy" : "file not found or connection was broken"));
        }
        return 0;
    }
    }
    return CWindow::WindowProc(WM_COMMAND, wParam, lParam);
} /* CRendererWindow::OnCommand */

PVCODE CRendererWindow::GetHistogramData(LPDWORD luminosity, LPDWORD red, LPDWORD green, LPDWORD blue, LPDWORD rgb)
{
    return PVW32DLL.CalculateHistogram(PVHandle, &pvii, luminosity, red, green, blue, rgb);
} /* CRendererWindow::GetHistogramData */

void CRendererWindow::ZoomOnTheSpot(LPARAM dwMousePos, BOOL bZoomIn)
{
    POINT pt;
    RECT r;

    pt.x = LOWORD(dwMousePos);
    pt.y = HIWORD(dwMousePos);
    ClientToPicture(&pt);
    if (bZoomIn)
    {
        ZoomIn();
    }
    else
    {
        ZoomOut();
    }
    PictureToClient(&pt);
    GetClientRect(HWindow, &r);
    // prevent still unscaled image from scrolling before being
    // scaled & painted
    LockWindowUpdate(HWindow);
    HScroll(SB_THUMBPOSITION, GetScrollPos(HWindow, SB_HORZ) + pt.x - r.right / 2);
    VScroll(SB_THUMBPOSITION, GetScrollPos(HWindow, SB_VERT) + pt.y - r.bottom / 2);
    LockWindowUpdate(NULL);
} /* CRendererWindow::ZoomOnTheSpot */
