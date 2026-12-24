// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// Feature 550: which colour the text of a column other than Name takes in the Detailed view of the Dark
// theme - the name is read first, the other columns step back. Pure rule, asked for each column (the
// separate column Ext belongs to the name); the colours themselves stand in themes_palette.h. Consumed by
// CFilesWindow::DrawBriefDetailedItem (src/fileswn4.cpp) and src/saltests.

enum CPanelColumnInk
{
    pciAsName,        // the colour of the name (FullRowSelect: the whole row is one)
    pciNormal,        // ITEM_FG_NORMAL, or NormalFg of the highlighting mask
    pciHighlight,     // ITEM_FG_HIGHLIGHT, or HighlightFg of the highlighting mask
    pciHighlightBase, // ITEM_FG_HIGHLIGHT, also under a highlighting mask (both its colours are the default)
    pciDim,           // THEME_DARK_PANEL_COLUMN
    pciDimTinted      // THEME_DARK_PANEL_COLUMN_TINTED
};

struct CPanelColumnRow
{
    bool Dimmed;               // the Dark theme is active and this is a row of the panel (no picture of a dragged item)
    bool FullRowSelect;        // Configuration.FullRowSelect
    bool Highlighted;          // the row of the cursor, Configuration.FullRowHighlight is on
    bool NameIsPlain;          // the name has the colour of an ordinary item: no cursor, not selected, not hot
    bool Tinted;               // quick search tints the panel
    bool MaskOwnNormalFg;      // a highlighting mask applies and its NormalFg is a colour of its own
    bool MaskOwnHighlightFg;   // ... its HighlightFg is
};

inline CPanelColumnInk PanelColumnInk(const CPanelColumnRow& row, bool extension)
{
    CPanelColumnInk dim = row.Tinted ? pciDimTinted : pciDim;
    if (row.FullRowSelect)
        return !row.Dimmed || extension || !row.NameIsPlain || row.MaskOwnNormalFg ? pciAsName : dim;
    if (!row.Dimmed)
        return row.Highlighted ? pciHighlight : pciNormal;
    if (row.Highlighted)
    {
        if (row.MaskOwnNormalFg || row.MaskOwnHighlightFg)
            return pciHighlight; // a default HighlightFg of a mask is its NormalFg (UpdateDefaultColors)
        return extension ? pciNormal : pciHighlightBase;
    }
    return extension || row.MaskOwnNormalFg ? pciNormal : dim;
}
