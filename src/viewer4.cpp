// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

// feature 530: the internal viewer's UTF-8 and UTF-16 content (ContentEncoding != VCE_LEGACY).
//
// The viewer's positions stay byte offsets in the file. What is different from code page content is
// everything that turns bytes into characters and characters into cells of a line; it is here, and
// every place asks SalTextPlace (saltextlayout.h), so painting, scrolling back, the mouse and the
// selection agree on where a line wraps and where a character stands. Code page content never gets
// here.

#include "precomp.h"

#include "viewer.h"
#include "cfgdlg.h"
#include "saltextlayout.h"
#include "saltextsearch.h"
#include "salregexu.h"

static_assert(VCE_LEGACY == STE_LEGACY && VCE_UTF8 == STE_UTF8 && VCE_UTF16LE == STE_UTF16LE && VCE_UTF16BE == STE_UTF16BE,
              "the viewer's encodings are those of saltextenc.h");
static_assert(2 * FIND_LINE_LEN <= VIEW_BUFFER_SIZE / 2, "a line of UTF-16 fits Prepare()");

//
// ****************************************************************************
// CViewerCharReader
//

// makes sure 'bytes' bytes at Pos are in the buffer (fewer at the end of the file)
BOOL CViewerCharReader::Need(int bytes)
{
    if (Avail >= bytes || Pos + Avail >= Viewer->FileSize && P != NULL)
        return TRUE;
    BOOL fatalErr;
    __int64 len = Viewer->Prepare(HFile, Pos, APROX_LINE_LEN, fatalErr);
    if (fatalErr)
    {
        FatalErr = TRUE;
        Avail = 0;
        return FALSE;
    }
    P = Viewer->Buffer + (Pos - Viewer->Seek);
    Avail = (int)len;
    return TRUE;
}

BOOL CViewerCharReader::Peek(uint32_t* c, int* len)
{
    if (!Need(4) || Avail <= 0)
        return FALSE;
    *c = SalTextDecode(P, Avail, Viewer->ContentEncoding, false, len);
    return TRUE;
}

int CViewerCharReader::GetEOL()
{
    const int unit = SalTextUnit(Viewer->ContentEncoding);
    if (!Need(2 * unit) || Avail < unit)
        return 0;
    uint32_t c = unit == 2 ? SalTextUnit16(P, Viewer->ContentEncoding) : *P;
    if (c > '\r')
        return 0;
    if (c == '\r')
    {
        if (Configuration.EOL_CRLF && Avail >= 2 * unit &&
            (unit == 2 ? SalTextUnit16(P + 2, Viewer->ContentEncoding) : P[1]) == '\n')
        {
            return 2 * unit;
        }
        return Configuration.EOL_CR ? unit : 0;
    }
    if (c == '\n')
        return Configuration.EOL_LF ? unit : 0;
    return c == 0 && Configuration.EOL_NULL ? unit : 0;
}

//
// ****************************************************************************
// CViewerWindow - characters
//

int CViewerWindow::GetWrapColumns()
{
    return WrapText && Width > 0 && Height > 0 ? max(1, (Width - BORDER_WIDTH) / CharWidth) : 0;
}

// the unit (a byte of UTF-8, 16 bits of UTF-16) at 'offset', -1 = outside the file or a read error
int CViewerWindow::GetUnitAt(HANDLE* hFile, __int64 offset, BOOL& fatalErr)
{
    fatalErr = FALSE;
    const int unit = SalTextUnit(ContentEncoding);
    if (offset < 0 || offset + unit > FileSize)
        return -1;
    if (Prepare(hFile, offset, unit, fatalErr) < unit || fatalErr)
        return -1;
    const unsigned char* p = Buffer + (offset - Seek);
    return unit == 2 ? (int)SalTextUnit16(p, ContentEncoding) : *p;
}

__int64 CViewerWindow::AlignToChar(HANDLE* hFile, __int64 offset, BOOL& fatalErr)
{
    fatalErr = FALSE;
    if (offset <= 0 || offset >= FileSize || ContentEncoding == VCE_LEGACY)
        return offset;
    if (SalTextIsUtf16(ContentEncoding))
        offset &= ~(__int64)1;
    __int64 begin = max(0, offset - 4);
    __int64 len = Prepare(hFile, begin, min(FileSize, offset + 4) - begin, fatalErr);
    if (fatalErr || len < offset - begin)
        return offset;
    const unsigned char* b = Buffer + (begin - Seek);
    return begin + (SalTextAlign(b, b + (offset - begin), b + len, ContentEncoding) - b);
}

// the character that ends at 'offset' (> 0); returns its start
__int64 CViewerWindow::GetCharBefore(__int64 offset, uint32_t* c, BOOL& fatalErr)
{
    *c = 0;
    __int64 begin = max(0, offset - 8);
    __int64 len = Prepare(NULL, begin, offset - begin, fatalErr);
    if (fatalErr || len < offset - begin || len == 0)
        return offset;
    const unsigned char* b = Buffer + (begin - Seek);
    const unsigned char* e = b + len;
    const unsigned char* p = SalTextIsUtf16(ContentEncoding) && (offset & 1) != 0 ? e - 1 // the odd last byte of the file
                                                                                  : SalTextPrev(b, e, ContentEncoding);
    int l;
    *c = SalTextDecode(p, e - p, ContentEncoding, false, &l);
    return begin + (p - b);
}

// one position to the left (at least 'min'): over a character with a cell and the marks behind it
__int64 CViewerWindow::GetPrevPosition(__int64 offset, __int64 minOffset, BOOL& fatalErr)
{
    fatalErr = FALSE;
    while (offset > minOffset)
    {
        uint32_t c;
        __int64 prev = GetCharBefore(offset, &c, fatalErr);
        if (fatalErr || prev >= offset)
            break;
        offset = prev;
        if (SalTextCells(c) > 0)
            break;
    }
    // the mark of the file has no cell: the position behind it is the one before it
    if (offset > 0 && offset <= 3 && !fatalErr)
    {
        uint32_t c;
        if (GetCharBefore(offset, &c, fatalErr) == 0 && c == 0xFEFF)
            offset = 0;
    }
    return max(offset, minOffset);
}

// one position to the right (at most 'maxOffset')
__int64 CViewerWindow::GetNextPosition(__int64 offset, __int64 maxOffset, BOOL& fatalErr)
{
    CViewerCharReader r(this, NULL, offset);
    BOOL done = FALSE;
    uint32_t c;
    int len;
    while (r.Pos < maxOffset && r.Peek(&c, &len))
    {
        if (SalTextCells(c) > 0)
        {
            if (done)
                break;
            done = TRUE;
        }
        r.Skip(len);
    }
    fatalErr = r.FatalErr;
    return min(r.Pos, maxOffset);
}

// moves '*offset' (inside a line, not over 'limit') one position left ('dir' -1) or right; FALSE = a
// read error, the viewer is being refreshed
BOOL CViewerWindow::MovePosition(__int64* offset, int dir, __int64 limit)
{
    if (ContentEncoding == VCE_LEGACY)
    {
        *offset += dir;
        return TRUE;
    }
    BOOL fatalErr;
    *offset = dir < 0 ? GetPrevPosition(*offset, limit, fatalErr) : GetNextPosition(*offset, limit, fatalErr);
    if (fatalErr)
        FatalFileErrorOccured();
    return !fatalErr;
}

// the selection goes out as text; hex mode copies the bytes of UTF-16 content as it always did
BOOL CViewerWindow::IsSelectionUnicode()
{
    return ContentEncoding == VCE_UTF8 || ContentEncoding != VCE_LEGACY && Type == vtText;
}

BOOL CViewerWindow::IsEOLBefore(__int64 offset, BOOL& fatalErr)
{
    const int unit = SalTextUnit(ContentEncoding);
    int c = GetUnitAt(NULL, offset - unit, fatalErr);
    if (fatalErr || c < 0)
        return FALSE;
    if (c == '\n')
    {
        return Configuration.EOL_LF ||
               Configuration.EOL_CRLF && GetUnitAt(NULL, offset - 2 * unit, fatalErr) == '\r';
    }
    return c == '\r' && Configuration.EOL_CR || c == 0 && Configuration.EOL_NULL;
}

// the word or the line (not wrapped, with its EOL) at 'offset'
void CViewerWindow::GetWordOrLine(__int64 offset, BOOL wholeLine, __int64* begin, __int64* end, BOOL& fatalErr)
{
    fatalErr = FALSE;
    *begin = *end = offset;
    if (!wholeLine)
    {
        while (*begin > 0)
        {
            uint32_t c;
            __int64 prev = GetCharBefore(*begin, &c, fatalErr);
            if (fatalErr)
                return;
            if (prev >= *begin || c != '_' && !SalTextIsWordChar(c))
                break;
            *begin = prev;
        }
        CViewerCharReader r(this, NULL, offset);
        uint32_t c;
        int len;
        while (r.Peek(&c, &len) && (c == '_' || SalTextIsWordChar(c)))
            r.Skip(len);
        *end = r.Pos;
        fatalErr = r.FatalErr;
        return;
    }
    const int unit = SalTextUnit(ContentEncoding);
    if (unit == 2 && (*begin & 1) != 0)
        (*begin)--; // the odd last byte
    while (*begin > 0)
    {
        if (IsEOLBefore(*begin, fatalErr) &&
            // between '\r' and '\n' of one EOL is no line
            !(Configuration.EOL_CRLF && GetUnitAt(NULL, *begin, fatalErr) == '\n' && GetUnitAt(NULL, *begin - unit, fatalErr) == '\r'))
        {
            break;
        }
        if (fatalErr)
            return;
        *begin -= unit;
    }
    CViewerCharReader r(this, NULL, offset);
    uint32_t c;
    int len;
    while (r.Peek(&c, &len))
    {
        int eol = r.GetEOL();
        r.Skip(eol != 0 ? eol : len);
        if (eol != 0)
            break;
    }
    *end = r.Pos;
    fatalErr = r.FatalErr;
}

//
// ****************************************************************************
// CViewerWindow - lines
//

// FindNextEOL() for UTF-16 (UTF-8 has its line ends in single bytes: the common code)
BOOL CViewerWindow::FindNextEOLW(HANDLE* hFile, __int64 seek, __int64 maxSeek, __int64& lineEnd, __int64& nextLineBegin, BOOL& fatalErr)
{
    fatalErr = FALSE;
    lineEnd = seek;
    nextLineBegin = -1;
    if (seek >= 2 && Configuration.EOL_CRLF)
    { // inside '\r\n'
        if (GetUnitAt(hFile, seek - 2, fatalErr) == '\r' && GetUnitAt(hFile, seek, fatalErr) == '\n')
        {
            lineEnd = seek - 2;
            nextLineBegin = seek + 2;
        }
        if (fatalErr || nextLineBegin != -1)
            return !fatalErr;
    }
    CViewerCharReader r(this, hFile, seek);
    while (r.Pos <= maxSeek)
    {
        lineEnd = r.Pos;
        if (!r.Need(4))
            break;
        if (r.Avail <= 0)
        {
            nextLineBegin = r.Pos; // the end of the file
            break;
        }
        int eol = r.GetEOL();
        if (r.FatalErr)
            break;
        if (eol != 0)
        {
            nextLineBegin = r.Pos + eol;
            break;
        }
        r.Skip(min(2, r.Avail));
    }
    fatalErr = r.FatalErr;
    return !fatalErr && nextLineBegin != -1;
}

// FindPreviousEOL() for UTF-8 and UTF-16, the same contract. The beginning of the line of the file is
// looked for backwards by units, then the line is laid out from there up to 'seek'.
BOOL CViewerWindow::FindPreviousEOLW(HANDLE* hFile, __int64 seek, __int64 minSeek, __int64& lineBegin,
                                     __int64& previousLineEnd, BOOL allowWrap, BOOL takeLineBegin,
                                     BOOL& fatalErr, int* lines, __int64* firstLineEndOff,
                                     __int64* firstLineCharLen, BOOL addLineIfSeekIsWrap)
{
    if (firstLineEndOff != NULL)
        *firstLineEndOff = -1;
    if (firstLineCharLen != NULL)
        *firstLineCharLen = -1;
    lineBegin = seek;
    previousLineEnd = -1;
    seek = AlignToChar(hFile, seek, fatalErr);
    if (fatalErr)
        return FALSE;

    const int unit = SalTextUnit(ContentEncoding);
    lineBegin = seek;
    if (unit == 2 && (lineBegin & 1) != 0)
        lineBegin--;                                                             // the odd last byte is no EOL
    __int64 lf = GetUnitAt(hFile, lineBegin, fatalErr) == '\n' ? lineBegin : -2; // offset of the last '\n'
    if (fatalErr)
        return FALSE;
    while (lineBegin >= minSeek)
    {
        if (!FindingSoDonotSwitchToHex && CanSwitchToHex && minSeek == 0 && !ForceTextMode &&
            seek - lineBegin > TEXT_MAX_LINE_LEN * unit)
        {
            if (!CanSwitchQuietlyToHex)
                CanSwitchToHex = FALSE;
            if (CanSwitchQuietlyToHex ||
                SalMessageBoxViewerPaintBlocked(HWindow, LoadStrU8(IDS_VIEWER_BINFILE), LoadStrU8(IDS_VIEWERTITLE),
                                                MB_YESNO | MB_ICONQUESTION) == IDYES)
            {
                CanSwitchQuietlyToHex = FALSE;
                ExitTextMode = TRUE;
                PostMessage(HWindow, WM_COMMAND, CM_TO_HEX, 0);
                return FALSE;
            }
            else
                ForceTextMode = TRUE;
        }

        __int64 len = min(APROX_LINE_LEN, lineBegin);
        if (len == 0)
        {
            previousLineEnd = 0; // start of the file
            break;
        }
        const __int64 blockBegin = lineBegin - len;
        if (Prepare(hFile, blockBegin, len, fatalErr) < len || fatalErr)
        {
            if (!fatalErr) // the block lies before a position in the file: cannot be short
            {
                TRACE_E("CViewerWindow::FindPreviousEOLW(): unexpected end of data");
                previousLineEnd = lineBegin = 0;
            }
            break;
        }
        const unsigned char* block = Buffer + (blockBegin - Seek);
        BOOL crlf = FALSE;
        int c = 0;
        int i = (int)len - unit;
        for (; i >= 0; i -= unit)
        {
            c = unit == 2 ? (int)SalTextUnit16(block + i, ContentEncoding) : block[i];
            if (c > '\r')
                continue;
            if (c == '\n')
            {
                if (Configuration.EOL_LF)
                    break;
                lf = blockBegin + i;
            }
            else if (c == '\r')
            {
                if (Configuration.EOL_CRLF && lf - unit == blockBegin + i)
                {
                    crlf = TRUE;
                    break;
                }
                if (Configuration.EOL_CR)
                    break;
            }
            else if (c == 0 && Configuration.EOL_NULL)
                break;
        }
        if (i >= 0) // EOL found
        {
            const __int64 eol = blockBegin + i;
            lineBegin = eol + (crlf ? 2 * unit : unit);
            if (lineBegin < minSeek)
                break;
            previousLineEnd = eol;
            if (c == '\n' && Configuration.EOL_CRLF && GetUnitAt(hFile, eol - unit, fatalErr) == '\r')
                previousLineEnd -= unit;
            break;
        }
        lineBegin = blockBegin;
    }
    if (fatalErr)
        return FALSE;

    if (lineBegin > 0 && firstLineEndOff != NULL)
        *firstLineEndOff = previousLineEnd;

    const int columns = allowWrap ? GetWrapColumns() : 0;
    if (lineBegin <= seek && (columns > 0 || !takeLineBegin && firstLineCharLen != NULL))
    {
        TDirectArray<__int64> begins(1000, 5000); // beginnings of the wrapped lines up to 'seek' ...
        TDirectArray<__int64> cells(1000, 5000);  // ... and the lengths of the complete ones
        begins.Add(lineBegin);
        __int64 col = 0;
        BOOL first = TRUE;
        CViewerCharReader r(this, hFile, lineBegin);
        uint32_t c;
        int len;
        while (r.Pos <= seek && r.Peek(&c, &len))
        {
            // the character at 'seek' only says whether 'seek' is the beginning of a wrapped line
            if (r.Pos == seek && (!takeLineBegin || columns == 0 || r.GetEOL() != 0))
                break;
            int w = SalTextPlace(c, col, columns, Configuration.TabSize, first != FALSE);
            if (w < 0)
            {
                begins.Add(r.Pos);
                cells.Add(col);
                if (!begins.IsGood() || !cells.IsGood())
                {
                    begins.ResetState();
                    cells.ResetState();
                    TRACE_E(LOW_MEMORY);
                    fatalErr = TRUE;
                    return FALSE;
                }
                col = 0;
                first = TRUE;
                continue;
            }
            if (r.Pos == seek)
                break;
            col += w;
            first = FALSE;
            r.Skip(len);
        }
        if (r.FatalErr)
        {
            fatalErr = TRUE;
            return FALSE;
        }

        int line = begins.Count - 1;
        if (takeLineBegin && addLineIfSeekIsWrap && line > 0 && begins[line] == seek && lines != NULL)
            (*lines)++; // 'seek' is the end of the previous wrapped line, this one is one more
        if (!takeLineBegin && firstLineCharLen != NULL)
        {
            *firstLineCharLen = col;
            firstLineCharLen = NULL;
        }
        if (firstLineEndOff != NULL && line > 0)
            *firstLineEndOff = begins[line];
        while (line > 0 && lines != NULL && *lines > 0)
        { // the line before is a part of the same line of the file
            (*lines)--;
            line--;
            if (firstLineCharLen != NULL)
            {
                *firstLineCharLen = cells[line];
                firstLineCharLen = NULL;
            }
        }
        lineBegin = begins[line];
        if (line > 0)
            previousLineEnd = lineBegin;
    }
    return previousLineEnd != -1;
}

// GetOffsetOrXAbs() for a text view of UTF-8 and UTF-16 content; the ends of the line are already solved
BOOL CViewerWindow::GetOffsetOrXAbsW(__int64 x, __int64* offset, __int64* offsetX, __int64 lineBegOff,
                                     __int64 lineEndOff, BOOL& fatalErr, BOOL getXFromOffset,
                                     __int64 findOffset, __int64* foundX)
{
    const int columns = GetWrapColumns();
    CViewerCharReader r(this, NULL, lineBegOff);
    __int64 col = 0;
    uint32_t c;
    int len;
    while (r.Pos < lineEndOff && r.Peek(&c, &len))
    {
        int w = SalTextPlace(c, col, columns, Configuration.TabSize, true);
        if (getXFromOffset)
        {
            if (findOffset < r.Pos + len)
                break;
        }
        else if (w > 0) // never a position between a letter and its mark
        {
            if (x <= col + w / 2)
                break;
            if (x < col + w)
                x = col + w; // the nearer edge of a wide character or a tab
        }
        col += w;
        r.Skip(len);
    }
    fatalErr = r.FatalErr;
    if (fatalErr)
        return FALSE;
    if (offset != NULL)
        *offset = r.Pos;
    if (offsetX != NULL)
        *offsetX = col;
    if (foundX != NULL)
        *foundX = col;
    return TRUE;
}

//
// ****************************************************************************
// CViewerWindow - painting
//

BOOL CViewerWindow::LayoutLineForPaint(__int64 lineOffset, int columns, __int64& startSel, __int64& endSel,
                                       TDirectArray<CViewerCell>& visible, __int64& lineLen, __int64& fullLineLen,
                                       int& lineEOLSize, BOOL& lineEndIsWrapped, BOOL& fatalErr)
{
    visible.DestroyMembers();
    lineEOLSize = 0;
    lineEndIsWrapped = FALSE;
    const int unit = SalTextUnit(ContentEncoding);
    const int wrap = WrapText ? max(1, columns) : 0;
    const __int64 endX = OriginX + columns + 1; // the screen edge
    __int64 col = 0;
    __int64 baseCol = 0; // where the last character with a cell stands (its marks belong to it)
    __int64 startX = -1, endSelX = -1;
    __int64 nextTest = lineOffset + APROX_LINE_LEN;
    CViewerCharReader r(this, NULL, lineOffset);
    uint32_t c;
    int len;
    while (r.Peek(&c, &len))
    {
        if ((lineEOLSize = r.GetEOL()) != 0)
            break;
        int w = SalTextPlace(c, col, wrap, Configuration.TabSize, r.Pos == lineOffset);
        if (w < 0)
        {
            lineEndIsWrapped = TRUE;
            break;
        }
        if (startX < 0 && startSel < r.Pos + len)
            startX = col;
        if (endSelX < 0 && endSel <= r.Pos)
            endSelX = col;
        if (w > 0)
            baseCol = col;
        if (c != '\t' && baseCol < endX && (w > 0 ? col + w > OriginX : baseCol >= OriginX) &&
            (w > 0 || SalTextIsDrawnMark(c)) && visible.Count < 20000)
        {
            CViewerCell cell;
            cell.Char = c;
            cell.Col = (int)(baseCol - OriginX);
            cell.Cells = w;
            visible.Add(cell);
        }
        col += w;
        r.Skip(len);

        // the length of the line: over 10000 characters HEX mode is offered
        if (r.Pos >= nextTest)
        {
            nextTest += APROX_LINE_LEN;
            if (CanSwitchToHex && !ForceTextMode && r.Pos - lineOffset > TEXT_MAX_LINE_LEN * unit)
            {
                if (!CanSwitchQuietlyToHex)
                    CanSwitchToHex = FALSE;
                if (CanSwitchQuietlyToHex ||
                    SalMessageBox(HWindow, LoadStrU8(IDS_VIEWER_BINFILE), LoadStrU8(IDS_VIEWERTITLE),
                                  MB_YESNO | MB_ICONQUESTION) == IDYES)
                {
                    CanSwitchQuietlyToHex = FALSE;
                    ExitTextMode = TRUE;
                    PostMessage(HWindow, WM_COMMAND, CM_TO_HEX, 0);
                    return FALSE;
                }
                ForceTextMode = TRUE;
                r.Forget(); // the buffer may have moved while the box was open
            }
        }
    }
    fatalErr = r.FatalErr;
    if (fatalErr)
        return FALSE;
    if (!visible.IsGood())
    {
        visible.ResetState(); // low memory: the characters that fit are drawn
        TRACE_E(LOW_MEMORY);
    }
    lineLen = col;
    fullLineLen = r.Pos + lineEOLSize - lineOffset;

    // The selection in cells of this line, as the painting of code page content has it in characters:
    // 'lineOffset' + column, one less before the line, one more behind its last character.
    __int64* sel[2] = {&startSel, &endSel};
    const __int64 x[2] = {startX, endSelX};
    for (int i = 0; i < 2; i++)
    {
        if (*sel[i] < lineOffset)
            *sel[i] = lineOffset - 1;
        else if (*sel[i] >= r.Pos)
            *sel[i] = lineOffset + col + (*sel[i] > r.Pos ? 1 : 0);
        else
            *sel[i] = lineOffset + (x[i] < 0 ? col : x[i]); // -1: inside the last character
    }
    return TRUE;
}

// draws the characters that stand in the columns <from, to) of the visible part of a line
void CViewerWindow::DrawCells(HDC hdc, TDirectArray<CViewerCell>& visible, __int64 from, __int64 to)
{
    WCHAR text[512];
    int dx[512];
    int i = 0;
    while (i < visible.Count && max(0, visible[i].Col) < from)
        i++;
    while (i < visible.Count && visible[i].Col < to)
    {
        // a run without a gap (a tab is a gap); marks stay with their letter
        const int x = visible[i].Col;
        int next = x;
        int n = 0;
        for (; i < visible.Count && visible[i].Col < to; i++)
        {
            const CViewerCell& cell = visible[i];
            if (cell.Cells > 0 && (cell.Col != next || n >= (int)_countof(text) - 64) || n >= (int)_countof(text) - 2)
                break;
            int units = SalTextToUtf16(cell.Char, text + n);
            dx[n] = cell.Cells * CharWidth;
            if (units == 2)
                dx[n + 1] = 0;
            n += units;
            next += cell.Cells;
        }
        ExtTextOutW(hdc, x * CharWidth, 0, 0, NULL, text, n, dx);
    }
}

//
// ****************************************************************************
// CViewerWindow - find
//

// the hit <offset, offset + len) stands alone
BOOL CViewerWindow::IsWholeWordW(HANDLE* hFile, __int64 offset, int len, BOOL& fatalErr)
{
    __int64 begin = max(0, offset - 8);
    __int64 size = Prepare(hFile, begin, min(FileSize, offset + len + 8) - begin, fatalErr);
    if (fatalErr || size < offset + len - begin)
        return FALSE;
    return SalTextIsWholeWord(Buffer + (begin - Seek), (size_t)size, (size_t)(offset - begin), (size_t)(offset + len - begin),
                              ContentEncoding, NULL, true);
}

BOOL CViewerWindow::FindStoppedByUser()
{
    return (GetAsyncKeyState(VK_ESCAPE) & 0x8001) && GetForegroundWindow() == HWindow || GetSafeWaitWindowClosePressed();
}

// Find in UTF-8 and UTF-16 content from FindOffset; TRUE = found (the selection and FindOffset are set).
// FALSE: 'noNotFound' = a message was already shown, 'escPressed' = the user stopped it.
BOOL CViewerWindow::FindTextW(HANDLE* hFile, BOOL forward, BOOL& fatalErr, BOOL& escPressed, BOOL& noNotFound)
{
    uint32_t text[FIND_TEXT_LEN];
    int textLen = SalTextFromU8(FindDialog.Text, (int)strlen(FindDialog.Text), text, _countof(text));
    const int unit = SalTextUnit(ContentEncoding);
    const int block = FIND_LINE_LEN * unit;
    FindOffset = AlignToChar(hFile, FindOffset, fatalErr);
    if (fatalErr)
        return FALSE;

    if (FindDialog.Regular)
    {
        BOOL oldEolNull = Configuration.EOL_NULL;
        Configuration.EOL_NULL = TRUE; // a zero byte ends a line of an expression, as in code page content
        BOOL ret = FindRegExpW(hFile, text, textLen, forward, fatalErr, escPressed, noNotFound);
        Configuration.EOL_NULL = oldEolNull;
        return ret;
    }

    CSalTextPattern pattern;
    if (!pattern.Set(text, textLen, FindDialog.CaseSensitive != FALSE, ContentEncoding))
    {
        SalMessageBox(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_FINDTITLE), MB_OK | MB_ICONEXCLAMATION);
        noNotFound = TRUE;
        return FALSE;
    }
    const int overlap = pattern.GetMaxLen() - unit; // a hit may begin in one block and end in the next
    __int64 pos = unit == 2 ? FindOffset & ~(__int64)1 : FindOffset;
    while (forward ? pos < FileSize : pos > 0)
    {
        __int64 begin = forward ? pos : max(0, pos - block);
        __int64 len = Prepare(hFile, begin, forward ? block : pos - begin, fatalErr);
        if (fatalErr || len <= 0)
            break;
        int hitLen;
        const unsigned char* buf = Buffer + (begin - Seek);
        __int64 hit = forward ? pattern.Forward(buf, (size_t)len, 0, &hitLen) : pattern.Backward(buf, (size_t)len, &hitLen);
        if (hit >= 0)
        {
            hit += begin;
            BOOL whole = !FindDialog.WholeWords || IsWholeWordW(hFile, hit, hitLen, fatalErr);
            if (fatalErr)
                break;
            if (whole)
            {
                StartSelection = hit;
                EndSelection = hit + hitLen;
                FindOffset = forward ? EndSelection : StartSelection;
                SelectionIsFindResult = TRUE;
                return TRUE;
            }
            pos = forward ? hit + unit : hit + hitLen - unit;
        }
        else if (forward)
        {
            if (begin + len >= FileSize)
                break;
            pos = begin + len - overlap;
            if (unit == 2)
                pos &= ~(__int64)1;
        }
        else
        {
            if (begin == 0)
                break;
            pos = begin + overlap;
        }
        if (FindStoppedByUser())
        {
            escPressed = TRUE;
            break;
        }
    }
    return FALSE;
}

void CViewerWindow::ShowRegExpErrorW(int error)
{
    char buf[500];
    char* errU8 = SalLegacyToU8Alloc(RegExpErrorText((CRegExpErrors)error));
    _snprintf_s(buf, _TRUNCATE, LoadStrU8(IDS_INVALIDREGEXP), FindDialog.Text, errU8 != NULL ? errU8 : "");
    SalU8TrimIncompleteTail(buf);
    free(errU8);
    SalMessageBox(HWindow, buf, LoadStrU8(IDS_FINDTITLE), MB_OK | MB_ICONEXCLAMATION);
}

BOOL CViewerWindow::FindRegExpW(HANDLE* hFile, const uint32_t* text, int textLen, BOOL forward, BOOL& fatalErr,
                                BOOL& escPressed, BOOL& noNotFound)
{
    CSalRegExpU re;
    int error = re.Set(text, textLen, FindDialog.CaseSensitive != FALSE, forward != FALSE);
    if (error != SREU_OK)
    {
        ShowRegExpErrorW(error);
        noNotFound = TRUE;
        return FALSE;
    }
    const __int64 maxLine = FIND_LINE_LEN * SalTextUnit(ContentEncoding);
    CSalHeapArray<uint32_t, FIND_LINE_LEN + 1> line; // the characters of a line ...
    CSalHeapArray<int, FIND_LINE_LEN + 1> pos;       // ... and their offsets in it
    if (line.Get() == NULL || pos.Get() == NULL)
    {
        ShowRegExpErrorW(SREU_LOWMEMORY);
        noNotFound = TRUE;
        return FALSE;
    }

    __int64 lineBegin, lineEnd, dummy;
    if (!FindPreviousEOL(hFile, FindOffset, FindOffset - maxLine, lineBegin, dummy, FALSE, TRUE, fatalErr, NULL))
        lineBegin = forward ? FindOffset : max(0, FindOffset - maxLine); // the beginning nowhere in sight
    if (fatalErr)
        return FALSE;
    lineBegin = AlignToChar(hFile, lineBegin, fatalErr);
    while (!fatalErr && (!forward || lineBegin < FileSize))
    {
        __int64 nextLineBegin;
        __int64 maxSeek = min(FileSize, lineBegin + maxLine);
        if (!FindNextEOL(hFile, lineBegin, maxSeek, lineEnd, nextLineBegin, fatalErr) && !fatalErr)
            lineEnd = nextLineBegin = AlignToChar(hFile, maxSeek, fatalErr); // the end nowhere in sight
        if (fatalErr)
            break;
        int len = (int)(lineEnd - lineBegin);
        if (len > 0)
        {
            __int64 loaded = Prepare(hFile, lineBegin, len, fatalErr);
            if (fatalErr || loaded != len)
                break;
            const unsigned char* buf = Buffer + (lineBegin - Seek);
            int count = 0;
            int from = -1; // the first character at or behind FindOffset
            for (int i = 0; i < len && count < FIND_LINE_LEN; count++)
            {
                int l;
                line[count] = SalTextDecode(buf + i, len - i, ContentEncoding, false, &l);
                pos[count] = i;
                if (from < 0 && lineBegin + i >= FindOffset)
                    from = count;
                i += l;
            }
            pos[count] = len;
            if (from < 0)
                from = forward && FindOffset > lineEnd ? count + 1 : count;
            if (forward && lineBegin >= FindOffset)
                from = 0;
            while (from >= 0 && from <= count)
            {
                int foundLen;
                int found = re.Search(line, count, from, &foundLen);
                if (found == -2)
                {
                    ShowRegExpErrorW(SREU_LOWMEMORY);
                    noNotFound = TRUE;
                    return FALSE;
                }
                if (found < 0)
                    break;
                if (FindDialog.WholeWords &&
                    (found > 0 && (line[found - 1] == '_' || SalTextIsWordChar(line[found - 1])) ||
                     found + foundLen < count && (line[found + foundLen] == '_' || SalTextIsWordChar(line[found + foundLen]))))
                {
                    from = forward ? found + 1 : found + foundLen - 1;
                    continue;
                }
                if (foundLen == 0)
                {
                    SalMessageBox(HWindow, LoadStrU8(IDS_EMPTYMATCH), LoadStrU8(IDS_FINDTITLE), MB_OK | MB_ICONINFORMATION);
                    noNotFound = TRUE;
                    return FALSE;
                }
                StartSelection = lineBegin + pos[found];
                EndSelection = lineBegin + pos[found + foundLen];
                FindOffset = forward ? EndSelection : StartSelection;
                SelectionIsFindResult = TRUE;
                return TRUE;
            }
        }
        if (FindStoppedByUser())
        {
            escPressed = TRUE;
            break;
        }
        if (forward)
        {
            if (nextLineBegin <= lineBegin)
                break;
            lineBegin = nextLineBegin;
        }
        else
        { // the line before: its end is in front of the EOL before this line
            if (lineBegin <= 0)
                break;
            __int64 begin, end;
            BOOL eol = FindPreviousEOL(hFile, lineBegin, lineBegin - maxLine, begin, end, FALSE, TRUE, fatalErr, NULL);
            if (fatalErr)
                break;
            __int64 before = eol && begin == lineBegin ? end : lineBegin; // no EOL: a line cut at the limit
            if (!FindPreviousEOL(hFile, before, before - maxLine, begin, end, FALSE, TRUE, fatalErr, NULL))
                begin = max(0, before - maxLine);
            if (fatalErr)
                break;
            begin = AlignToChar(hFile, begin, fatalErr);
            if (begin >= lineBegin)
                break;
            lineBegin = begin;
        }
    }
    return FALSE;
}

//
// ****************************************************************************
// CViewerWindow - the selection as text, the encoding
//

// the length of the mark at the beginning of the file, 0 = none
int CViewerWindow::GetMarkLen(BOOL& fatalErr)
{
    fatalErr = FALSE;
    if (ContentEncoding == VCE_LEGACY)
        return 0;
    __int64 len = Prepare(NULL, 0, 3, fatalErr);
    if (fatalErr || len <= 0)
        return 0;
    int l;
    return SalTextDecode(Buffer + (0 - Seek), (size_t)len, ContentEncoding, false, &l) == 0xFEFF ? l : 0;
}

// The selection as UTF-8 text (null-terminated, 'textLen' bytes) without the mark of the file; every
// broken sequence is U+FFFD. NULL = a read error ('fatalErr') or low memory (a message was shown).
HGLOBAL CViewerWindow::GetSelectedTextU8(__int64& textLen, BOOL& fatalErr)
{
    CALL_STACK_MESSAGE1("CViewerWindow::GetSelectedTextU8()");
    textLen = 0;
    __int64 startSel = max(0, min(StartSelection, EndSelection));
    __int64 endSel = max(0, max(StartSelection, EndSelection));
    __int64 mark = GetMarkLen(fatalErr);
    if (fatalErr)
        return NULL;
    if (startSel < mark)
        startSel = min(mark, endSel);

    SIZE_T size = (SIZE_T)(endSel - startSel) + (SIZE_T)(endSel - startSel) / (SalTextIsUtf16(ContentEncoding) ? 2 : 8) + 100;
    BOOL lowMem = FALSE;
    HGLOBAL h = NOHANDLES(GlobalAlloc(GMEM_MOVEABLE, size));
    char* s = h != NULL ? (char*)HANDLES(GlobalLock(h)) : NULL;
    if (s == NULL)
        lowMem = TRUE;
    SIZE_T used = 0;
    CViewerCharReader r(this, NULL, startSel);
    uint32_t c;
    int len;
    while (!lowMem && r.Pos < endSel && r.Peek(&c, &len))
    {
        if (used + 5 > size) // only a content with many broken bytes needs more
        {
            HANDLES(GlobalUnlock(h));
            s = NULL;
            size += size / 2;
            HGLOBAL h2 = NOHANDLES(GlobalReAlloc(h, size, GMEM_MOVEABLE));
            if (h2 != NULL)
            {
                h = h2;
                s = (char*)HANDLES(GlobalLock(h));
            }
            if (s == NULL)
            {
                lowMem = TRUE;
                break;
            }
        }
        used += SalTextEncode(c, STE_UTF8, (unsigned char*)s + used);
        r.Skip(len);
    }
    if (s != NULL)
    {
        s[used] = 0;
        HANDLES(GlobalUnlock(h));
    }
    fatalErr = r.FatalErr;
    if (!lowMem && !fatalErr && used < INT_MAX) // the clipboard and the drag & drop conversion take an int
    {
        textLen = (__int64)used;
        return h;
    }
    if (h != NULL)
        NOHANDLES(GlobalFree(h));
    if (!fatalErr)
    {
        SalMessageBoxViewerPaintBlocked(HWindow, GetErrorText(ERROR_NOT_ENOUGH_MEMORY), LoadStrU8(IDS_ERRORTITLE),
                                        MB_OK | MB_ICONEXCLAMATION);
    }
    return NULL;
}

// the Convert menu: shows the open file as UTF-8 / UTF-16 without touching it on the disk
void CViewerWindow::SetContentEncoding(int encoding)
{
    CALL_STACK_MESSAGE2("CViewerWindow::SetContentEncoding(%d)", encoding);
    ContentEncoding = encoding;
    CodeType = 0;
    UseCodeTable = FALSE;
    Seek = Loaded = 0; // the buffer holds the bytes after a conversion table
    Type = vtText;
    OriginX = 0;
    BOOL fatalErr = FALSE;
    __int64 newSeekY = FindBegin(SeekY, fatalErr);
    if (!fatalErr && !ExitTextMode)
    {
        SeekY = newSeekY;
        FileChanged(NULL, FALSE, fatalErr, FALSE); // detectFileType=FALSE: keep the user's choice
    }
    if (fatalErr)
        FatalFileErrorOccured();
    if (fatalErr)
        return;
    SetViewerCaption(); // also before a switch to hex mode (no line ends)
    if (ExitTextMode)
        return;
    ResetFindOffsetOnNextPaint = TRUE;
    InvalidateRect(HWindow, NULL, FALSE);
    UpdateWindow(HWindow);
}
