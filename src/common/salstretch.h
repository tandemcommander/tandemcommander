// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salstretch.h
//
// How a control of a dialog page follows the width of the page (feature 569).
// Header-only, no globals; saltests checks it (TestStretchRules569).
//
//*****************************************************************************

struct CSalStretchRow
{
    int DlgID;
    int CtrlID;
    int Left;  // how far the left edge goes with the right edge of the page: 0 = stays, 1 = half, 2 = whole
    int Right; // the same for the right edge
    int Fill;  // a list view: the column that takes the width the other ones leave; -1 = none
};

// 'edge' of a page of the design width, for a page wider by 'delta'
inline int SalStretchEdge(int edge, int halves, int delta)
{
    if (delta <= 0 || halves <= 0)
        return edge;
    return halves == 1 ? edge + delta / 2 : edge + delta;
}
