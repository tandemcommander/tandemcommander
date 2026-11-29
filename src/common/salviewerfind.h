// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

//*****************************************************************************
//
// salviewerfind.h (feature 432)
//
// The program keeps one viewer find state (GlobalFindDialog: a UTF-8 term of
// at most FIND_TEXT_LEN - 1 bytes, Case sensitive, Whole words, Hex,
// Regular expression, the direction), shared by the built-in viewer and - from
// plug-in interface 110 - by plug-in viewers (GetViewerFindStateW /
// SetViewerFindStateW). The rules of that exchange, testable without the GUI:
//
//   SalViewerFindPackFlags / Unpack   the flag word of the interface
//   SalViewerFindTermToU8             a plug-in's UTF-16 term -> the state's
//                                     UTF-8 (WTF-8): whole or refused (NULL,
//                                     empty, longer than the buffer)
//   SalViewerFindTermToW              the state's term -> a caller's UTF-16
//                                     buffer: whole or refused (text[0] = 0)
//   SalViewerFindApplyWrite           what a plug-in's write does to the flags
//   SalViewerFindTakeForView          does a new plug-in viewer window take a
//                                     state it read (not Hex, not Regular, a
//                                     term)?
//
// A term is never cut (rule 097): a cut term would search for something else.
// Header-only. The two conversions need SalWToU8 / SalU8ToW (salunicode.h) and
// are compiled only where SAL_VIEWERFIND_CONVERTERS is defined before the
// include (the core, saltests); a plug-in uses the rest.
//
//*****************************************************************************

// the flag values; the interface's SALVIEWERFIND_xxx (spl_gen.h) have the same values (the
// core asserts it where it includes both)
#define SAL_VIEWERFIND_CASESENSITIVE 0x0001
#define SAL_VIEWERFIND_WHOLEWORDS 0x0002
#define SAL_VIEWERFIND_HEXMODE 0x0004
#define SAL_VIEWERFIND_REGULAR 0x0008

inline DWORD SalViewerFindPackFlags(BOOL caseSensitive, BOOL wholeWords, BOOL hexMode, BOOL regular)
{
    return (caseSensitive ? SAL_VIEWERFIND_CASESENSITIVE : 0) | (wholeWords ? SAL_VIEWERFIND_WHOLEWORDS : 0) |
           (hexMode ? SAL_VIEWERFIND_HEXMODE : 0) | (regular ? SAL_VIEWERFIND_REGULAR : 0);
}

inline void SalViewerFindUnpackFlags(DWORD flags, BOOL* caseSensitive, BOOL* wholeWords, BOOL* hexMode, BOOL* regular)
{
    if (caseSensitive != NULL)
        *caseSensitive = (flags & SAL_VIEWERFIND_CASESENSITIVE) != 0;
    if (wholeWords != NULL)
        *wholeWords = (flags & SAL_VIEWERFIND_WHOLEWORDS) != 0;
    if (hexMode != NULL)
        *hexMode = (flags & SAL_VIEWERFIND_HEXMODE) != 0;
    if (regular != NULL)
        *regular = (flags & SAL_VIEWERFIND_REGULAR) != 0;
}

#ifdef SAL_VIEWERFIND_CONVERTERS
// 'term' (UTF-16, terminated) -> 'buf' ('bufSize' bytes with the terminator) as UTF-8 (WTF-8 for a
// lone surrogate); FALSE when 'term' is NULL or empty, 'buf' is NULL or the whole term with its
// terminator needs more than 'bufSize' bytes - 'buf' then holds "" (never a cut term)
inline BOOL SalViewerFindTermToU8(const WCHAR* term, char* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    buf[0] = 0;
    if (term == NULL || term[0] == 0)
        return FALSE;
    int need = SalWToU8(term, -1, NULL, 0); // bytes with the terminator
    if (need <= 1 || need > bufSize || SalWToU8(term, -1, buf, bufSize) != need)
    {
        buf[0] = 0;
        return FALSE;
    }
    return TRUE;
}

// the state's 'term' (UTF-8 / WTF-8, terminated; NULL = "") -> 'buf' ('bufSize' WCHARs with the
// terminator); FALSE when 'buf' is NULL, 'bufSize' too small for the whole term, or the term is
// not decodable - 'buf' then holds "" when it has room for it (never a cut term). An empty term is
// TRUE with buf[0] = 0.
inline BOOL SalViewerFindTermToW(const char* term, WCHAR* buf, int bufSize)
{
    if (buf == NULL || bufSize <= 0)
        return FALSE;
    buf[0] = 0;
    if (term == NULL || term[0] == 0)
        return TRUE;
    int need = SalU8ToW(term, -1, NULL, 0); // units with the terminator
    if (need <= 1 || need > bufSize || SalU8ToW(term, -1, buf, bufSize) != need)
    {
        buf[0] = 0;
        return FALSE;
    }
    return TRUE;
}
#endif // SAL_VIEWERFIND_CONVERTERS

// a plug-in's write (SetViewerFindStateW): Case / Whole words from 'flags', Hex and Regular
// expression switched off (the plug-in's term is plain text - left on, the built-in viewer's next
// search would look for a hex string or a pattern), the direction is not touched
inline void SalViewerFindApplyWrite(DWORD flags, int* caseSensitive, int* wholeWords, int* hexMode, int* regular)
{
    *caseSensitive = (flags & SAL_VIEWERFIND_CASESENSITIVE) != 0;
    *wholeWords = (flags & SAL_VIEWERFIND_WHOLEWORDS) != 0;
    *hexMode = FALSE;
    *regular = FALSE;
}

// a new plug-in viewer window starts with a state it read when the read succeeded, the term is not
// empty and the state is neither Hex nor Regular expression (that term would search for something
// else as plain text) - otherwise it keeps the term it has
inline BOOL SalViewerFindTakeForView(BOOL readOk, const WCHAR* term, DWORD flags)
{
    return readOk && term != NULL && term[0] != 0 &&
           (flags & (SAL_VIEWERFIND_HEXMODE | SAL_VIEWERFIND_REGULAR)) == 0;
}
