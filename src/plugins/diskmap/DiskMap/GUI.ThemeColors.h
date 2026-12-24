// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// The colours of the program's theme for the windows of the plug-in (moved here from
// GUI.DirectoryLine.h by feature 550: the tooltip and the log window use them too)

#ifdef SALAMANDER
extern CSalamanderGeneralAbstract* SalamanderGeneral; // defined in DiskMapPlugin.cpp
#endif

// feature 512 (F-27): the path bar's colours follow the program's theme - the system colour in
// the Default theme, the Dark palette's entry of the same index in Dark (the panels' directory
// line rule: active COLOR_ACTIVECAPTION, inactive COLOR_INACTIVECAPTION, ...)
inline COLORREF DirLineSysColor(int index)
{
#ifdef SALAMANDER
    if (SalamanderGeneral != NULL)
        return SalamanderGeneral->GetThemeSysColor(index);
#endif
    return GetSysColor(index);
}

inline HBRUSH DirLineSysColorBrush(int index)
{
#ifdef SALAMANDER
    if (SalamanderGeneral != NULL)
        return SalamanderGeneral->GetThemeSysColorBrush(index); // owned by the core
#endif
    return GetSysColorBrush(index);
}
