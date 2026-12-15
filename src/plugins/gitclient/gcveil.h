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
    // 503 (FR-009): its opacity comes in (150 ms) and goes out (200 ms) when the system animates
    // the client area; at once when it does not
    void Place(const RECT& r, bool show);
    void Hide();
    // shown, or coming in (503: the logical state - a veil going out is not shown any more)
    bool IsShown() const { return HWindow != NULL && Target; }
    // 503: a veil held after the lock ended (its minimum time) lets the mouse through to the views
    void SetBlocking(bool blocking) { Blocking = blocking; }
    // the theme changed: the colour and the alpha again
    void OnThemeChanged();
    LRESULT WndProc(UINT msg, WPARAM wParam, LPARAM lParam) override;

private:
    COLORREF Color() const;
    int FullAlpha() const;
    void FadeTo(int to);
    void StepFade();
    RECT Where = {0, 0, 0, 0};
    bool Target = false;  // 503: shown or coming in
    bool Blocking = true; // 503: eats the mouse (the repository is locked)
    int Alpha = 0;        // 503: the opacity now
    int FadeFrom = 0, FadeGoal = 0;
    unsigned long long FadeStart = 0, FadeMs = 0; // FadeMs 0 = no fade running
};

// 503: the system animates the client area (SPI_GETCLIENTAREAANIMATION; gcwidgets.cpp)
bool GcAnimationsOn();
