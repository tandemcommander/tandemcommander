// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// saltextlayout.h (feature 530)
//
// The one place that decides where a character of UTF-8 / UTF-16 content stands on a line of the
// internal viewer. Painting, scrolling back and the way between an offset and a column all use it, so
// they can never disagree.
//
//   SalTextPlace   cells of the character 'c' at the column 'col', or -1 when a wrapped line of
//                  'columns' cells ends before it. columns = 0: lines are not wrapped. At least one
//                  character stands on every line ('first'), a character without a cell never starts
//                  a line; a tab is cut at the edge of a wrapped line.
//
//*****************************************************************************

#include "saltextenc.h"

inline int SalTextPlace(uint32_t c, int64_t col, int columns, int tabSize, bool first)
{
    int cells;
    if (c == '\t')
    {
        cells = tabSize - (int)(col % tabSize);
        if (columns > 0 && col < columns && cells > columns - col)
            cells = (int)(columns - col);
    }
    else
        cells = SalTextCells(c);
    if (columns > 0 && !first && cells > 0 && col + cells > columns)
        return -1;
    return cells;
}
