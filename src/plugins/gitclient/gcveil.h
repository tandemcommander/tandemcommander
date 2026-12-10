// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later
//
// gcveil.h - feature 461: the veil over the views of a repository whose operation runs or whose
// result is shown (specs/461-git-progress-autoclose, research R5): a child window with
// WS_EX_LAYERED (Windows 8+, the executable's manifest declares Windows 10 / 11), filled with the
// theme's colour at a constant alpha - the views beneath paint as always and show through, dimmed
// (Dark) or lightened (Light). It eats the mouse; it never takes the focus; it shows no text.

#pragma once

class CGcVeil : public CGcWnd
{
public:
    // creates it hidden, a child of 'parent' (the Git window or a diff window)
    bool CreateVeil(HWND parent);
    // shown over 'r' (the parent's client coordinates) at the top of its siblings; empty: hidden
    void Place(const RECT& r, bool show);
    void Hide();
    bool IsShown() const { return HWindow != NULL && IsWindowVisible(HWindow); }
    // the theme changed: the colour and the alpha again
    void OnThemeChanged();
    LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;

private:
    COLORREF Color() const;
    RECT Where = {0, 0, 0, 0};
};
