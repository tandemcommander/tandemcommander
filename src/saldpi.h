// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saldpi.h
//
// Per-monitor DPI in the core (feature 536, specs/536-per-monitor-dpi/contracts/dpi.md).
//
// The process stays system DPI aware (src/manifest.xml): a thread of a plug-in that knows nothing of
// scaling keeps being scaled by Windows. The threads of the program enter the per-monitor mode with
// SalDpiEnterThread. Sizes come from GetSystemDPI() and the functions built on it, which answer for the
// calling thread: the DPI its only window set with SalDpiSetThreadDpi (Find, internal viewer), else
// the DPI of the main window, in a system-aware thread the system's.
//
//*****************************************************************************

#include <initializer_list>
#include "saldpiscale.h"

class CSVGSprite;

// Called once at the start of the program, before its first window: the main thread enters the
// per-monitor mode; SystemDPI is the scaling of the primary monitor until the main window exists.
void SalDpiInit();

// The calling thread enters the per-monitor v2 mode (before it creates its first window).
void SalDpiEnterThread();

// The DPI of the calling thread's only window (0 = follow the main window).
void SalDpiSetThreadDpi(int dpi);

int SalDpiGetThreadDpi(); // what SalDpiSetThreadDpi set, 0 = follow the main window

// The calling thread works for 'dpi' for the life of the object (one control in another scaling).
class CSalDpiThreadScope
{
public:
    CSalDpiThreadScope(int dpi)
    {
        Old = SalDpiGetThreadDpi();
        SalDpiSetThreadDpi(dpi);
    }
    ~CSalDpiThreadScope() { SalDpiSetThreadDpi(Old); }

private:
    CSalDpiThreadScope(const CSalDpiThreadScope&);
    CSalDpiThreadScope& operator=(const CSalDpiThreadScope&);
    int Old;
};

// The scaling the process started with: the DPI of the stored font heights and of the coordinates a
// system-aware thread works with.
int SalDpiBase();

// The DPI of the window; the calling thread's one when the window is NULL or invalid.
int SalDpiOfWindow(HWND hWindow);

// The size of a small icon (16 x 16 at 100 %) for the window's DPI.
int SalDpiSmallIconOfWindow(HWND hWindow);

// GetSystemMetrics for the DPI of the calling thread (scroll bars, icons, menu marks).
int SalDpiMetric(int index);

// The system's fonts for the DPI of the calling thread.
BOOL SalDpiGetNonClientMetrics(NONCLIENTMETRICS* ncm);
BOOL SalDpiGetIconTitleFont(LOGFONT* lf);

// A font the user chose is stored in pixels of SalDpiBase(): its height for the calling thread's DPI.
void SalDpiScaleStoredFont(LOGFONT* lf);

// A rectangle of a per-monitor thread in the coordinates of a system-aware one (what plug-ins take).
RECT SalDpiRectToSystem(const RECT& r);

// Restores a window's stored place. When that moves the window to a monitor with another scaling,
// Windows changes the size with it; the place is then set once more so that the stored size holds and
// the window does not grow with every start.
void SalDpiSetWindowPlacement(HWND hWindow, const WINDOWPLACEMENT* wp);

//
// Dialogs that lay out their own controls: the dialog manager's scaling is switched off
// (it resizes the dialog before the dialog knows the new DPI) and SalDpiScaleDialog does it.
//

// Called in WM_INITDIALOG.
void SalDpiOwnDialogScaling(HWND hDlg);

// Scales the places and fonts of the direct children of 'hDlg'. Fonts made here are owned by 'fonts',
// which must live as long as the dialog's controls.
class CSalDpiFonts
{
public:
    CSalDpiFonts() { Font = NULL; }
    ~CSalDpiFonts();
    HFONT Font; // font of the dialog and its children, NULL = still the font of the template
};
void SalDpiScaleDialog(HWND hDlg, int from, int to, CSalDpiFonts* fonts);

// The registered message SalDpiScaleDialog sends to every scaled child: wParam = the new DPI.
UINT SalDpiChildScaledMessage();

// Pixel lengths a dialog remembers for its layout.
void SalDpiScaleLengths(int from, int to, std::initializer_list<int*> lengths);

// The columns of a list view in the report view (SalDpiScaleDialog does it for the direct children).
void SalDpiScaleListColumns(HWND hListView, int from, int to);

//
// Graphics of one DPI. The global names (EnvFont, HGrayToolBarImageList, SVGArrowRight, ...) are macros
// for the set of the calling thread's DPI (consts.h, svg.h). A set is built on first use and lives until
// the program ends; its contents are replaced when colours, theme, icon set or system fonts change.
//

struct CSalDpiGfx
{
    int Dpi;

    HFONT EnvFont_;
    HFONT EnvFontUL_;
    int EnvFontCharHeight_;
    int TextEllipsisWidthEnv_;
    HFONT TooltipFont_;

    HIMAGELIST HFindSymbolsImageList_;
    HIMAGELIST HMenuMarkImageList_;
    HIMAGELIST HGrayToolBarImageList_;
    HIMAGELIST HHotToolBarImageList_;

    CSVGSprite* Sprites; // array, see CSalDpiSpriteEnum

    CSalDpiGfx* Next;
};

enum CSalDpiSpriteEnum
{
    sdsArrowRight,
    sdsArrowRightSmall,
    sdsArrowMore,
    sdsArrowLess,
    sdsArrowDropDown,
    sdsCount
};

CSalDpiGfx* SalDpiGfx();

BOOL SalDpiRebuildFonts();       // all sets; FALSE = a font of the calling thread's set is missing
BOOL SalDpiRebuildImages();      // all sets; FALSE = an image list of the calling thread's set is missing
void SalDpiUpdateImagesBkColor(); // all sets, the toolbar face colour changed
void SalDpiReleaseGraphics();    // at the end of the program
