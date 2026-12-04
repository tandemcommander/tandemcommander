// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcdarkmenu.h - (feature 449: copied from codeview/darkmenu.h, 037) owner-drawn dark rendering for the viewer's native menu bar
// and its popups (feature 037). The main application's menus are dark because
// they are owner-drawn (core CMenuPopup/CMenuBar); native menus cannot follow
// the Dark theme with documented APIs, so mdview applies the same technique
// locally. Colors come exclusively from the engine palette exported in
// feature 036 (CSalamanderGeneralAbstract::GetThemeSysColor/-Brush); the
// engine owns those brushes - never DeleteObject them here. Activate only
// when IsDarkThemeActive() was TRUE at window creation; in Default theme the
// menu must stay untouched native.

#pragma once

// Converts every item of 'bar' (and, recursively, of all submenus) to
// MFT_OWNERDRAW with attached paint data, and sets the dark background brush
// via MENUINFO. Call once after the menu is fully built (SetMenu done).
void GcDarkMenuApply(HMENU bar);

// the same for a context menu (TrackPopupMenu): its items are popup items, not bar items;
// GcDarkMenuRelease frees the data before the menu is destroyed (feature 449)
void GcDarkMenuApplyPopup(HMENU popup);

// Light: the bar's items drawn by the program on 'bg' (the chrome colour, as the main window's menu
// bar); the popups stay the system's. GcDarkMenuRelease frees it too.
void GcLightMenuBarApply(HMENU bar, HBRUSH bg, COLORREF bgColor, COLORREF hot, COLORREF text, COLORREF gray);

// Frees the paint data attached by GcDarkMenuApply. Call before the menu is
// destroyed (WM_DESTROY); the HMENU itself is destroyed with the window.
void GcDarkMenuRelease(HMENU bar);

// Sets the text of an owner-drawn item (by command id) and has the menu measure it again;
// FALSE when the item is not one of these (the caller sets the item's string).
BOOL GcDarkMenuSetItemText(HMENU menu, UINT id, const std::wstring& text);

// WM_MEASUREITEM / WM_DRAWITEM handlers; return FALSE if the item is not one
// of ours (caller falls through to default handling). 'dpi' is the window's
// (GetDpiForWindow; the viewer windows are per-monitor aware, feature 424).
BOOL GcDarkMenuMeasureItem(MEASUREITEMSTRUCT* mis, UINT dpi);
BOOL GcDarkMenuDrawItem(const DRAWITEMSTRUCT* dis, UINT dpi);

// WM_DPICHANGED (feature 424): makes every item of 'bar' and its submenus be
// measured again at the new DPI; then DrawMenuBar.
void GcDarkMenuRemeasure(HMENU bar);

// Owner-drawn items lose automatic '&' mnemonic matching; call on WM_MENUCHAR
// (lParam is the HMENU). Returns MAKELRESULT(index, MNC_EXECUTE/MNC_SELECT)
// or MAKELRESULT(0, MNC_IGNORE) when no item matches.
LRESULT GcDarkMenuHandleMenuChar(HMENU menu, WPARAM wParam);

// Releases the cached menu font (module cleanup; call from ReleaseViewer).
void GcDarkMenuReleaseFont();
