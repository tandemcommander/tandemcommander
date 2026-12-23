// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#pragma once

#include <stdint.h>

#define VIEW_BUFFER_SIZE 60000 // 0.5 * VIEW_BUFFER_SIZE must be > max. length \
                               // of a displayable line
#define BORDER_WIDTH 3         // separates the text from the window edge
#define APROX_LINE_LEN 1000

#define FIND_TEXT_LEN 201                    // +1; WARNING: should match GREP_TEXT_LEN
#define FIND_LINE_LEN 10000                  // must be > FIND_TEXT_LEN and the max line length for REGEXP (different macro for GREP)
#define TEXT_MAX_LINE_LEN 10000              // when a line is longer we ask about switching to hex mode; must be <= FIND_LINE_LEN
#define RECOGNIZE_FILE_TYPE_BUFFER_LEN 10000 // how many characters from the start of the file to use to recognize the file type (RecognizeFileType())

#define VIEWER_HISTORY_SIZE 30 // number of remembered strings

// feature 015 (viewer.md): CViewerWindow::ContentEncoding values (Unicode content)
// (the values of saltextenc.h, which decides the encoding of a file - feature 530)
#define VCE_LEGACY 0  // legacy single-byte (CodeType/CodeTable), one byte per column
#define VCE_UTF8 1    // UTF-8
#define VCE_UTF16LE 2 // UTF-16 little-endian
#define VCE_UTF16BE 3 // UTF-16 big-endian

// menu positions - redo when the menu changes!
#define VIEWER_FILE_MENU_INDEX 0         // in the viewer main menu
#define VIEWER_FILE_MENU_OTHFILESINDEX 3 // in the File submenu of the viewer main menu
#define VIEWER_EDIT_MENU_INDEX 1         // in the viewer main menu
#define VIEW_MENU_INDEX 3                // in the viewer main menu
#define CODING_MENU_INDEX 4              // in the viewer main menu
#define OPTIONS_MENU_INDEX 5             // in the viewer main menu

#define WM_USER_VIEWERREFRESH WM_APP + 201 // [0, 0] - perform a refresh

#ifndef INSIDE_SALAMANDER
char* LoadStr(int resID);
char* GetErrorText(DWORD error);
#endif // INSIDE_SALAMANDER

extern char* ViewerHistory[VIEWER_HISTORY_SIZE];

void HistoryComboBox(HWND hWindow, CTransferInfo& ti, int ctrlID, char* Text,
                     int textLen, BOOL hexMode, int historySize, char* history[],
                     BOOL changeOnlyHistory = FALSE,
                     BOOL stripPasswords = FALSE,         // feature 085: TRUE for a history that can hold addresses
                     CCriticalSection* historyCS = NULL); // feature 432: held while 'history' is read or changed
void DoHexValidation(HWND edit, const int textLen);
void ConvertHexToString(char* text, char* hex, int& len);

int GetHexOffsetMode(unsigned __int64 fileSize, int& hexOffsetLength);
void PrintHexOffset(char* s, unsigned __int64 offset, int mode);

void GetDefaultViewerLogFont(LOGFONT* lf);

// ****************************************************************************

class CFindSetDialog : public CCommonDialog
{
public:
    int Forward, // forward/backward (1/0)
        WholeWords,
        CaseSensitive,
        HexMode,
        Regular;

    char Text[FIND_TEXT_LEN];

    CFindSetDialog(HINSTANCE modul, int resID, UINT helpID)
        : CCommonDialog(modul, resID, helpID, NULL, ooStatic)
    {
        Forward = TRUE;
        WholeWords = FALSE;
        CaseSensitive = FALSE;
        HexMode = FALSE;
        Regular = FALSE;
        Text[0] = 0;
    }

    CFindSetDialog& operator=(CFindSetDialog& d)
    {
        Forward = d.Forward;
        WholeWords = d.WholeWords;
        CaseSensitive = d.CaseSensitive;
        HexMode = d.HexMode;
        Regular = d.Regular;
        memmove(Text, d.Text, FIND_TEXT_LEN);
        return *this;
    }

    virtual void Validate(CTransferInfo& ti); // feature 311: a text that does not fit is refused
    virtual void Transfer(CTransferInfo& ti);

protected:
    virtual INT_PTR DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam);

    int CancelHexMode, // only for the Cancel button to work correctly
        CancelRegular;
};

// ****************************************************************************

class CViewerGoToOffsetDialog : public CCommonDialog
{
public:
    CViewerGoToOffsetDialog(HWND parent, __int64* offset)
        : CCommonDialog(HLanguage, IDD_VIEWERGOTOOFFSET, IDD_VIEWERGOTOOFFSET, parent) { Offset = offset; }

    virtual void Validate(CTransferInfo& ti);
    virtual void Transfer(CTransferInfo& ti);

protected:
    virtual INT_PTR DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam);

protected:
    __int64* Offset;
};

// ****************************************************************************

enum CViewType
{
    vtText,
    vtHex
};

class CViewerWindow;

// feature 530: reads the characters of UTF-8 / UTF-16 content of a viewer one after another through
// its buffer (viewer4.cpp); nothing else may load the buffer between Peek() and Skip()
class CViewerCharReader
{
public:
    CViewerWindow* Viewer;
    HANDLE* HFile; // see CViewerWindow::Prepare()
    __int64 Pos;   // offset of the current character in the file
    BOOL FatalErr; // a read error occurred: Peek() returns FALSE
    const unsigned char* P;
    int Avail; // valid bytes at P

    CViewerCharReader(CViewerWindow* viewer, HANDLE* hFile, __int64 pos)
    {
        Viewer = viewer;
        HFile = hFile;
        Pos = pos;
        FatalErr = FALSE;
        Forget();
    }

    // the buffer was used by somebody else
    void Forget()
    {
        P = NULL;
        Avail = 0;
    }

    BOOL Need(int bytes);
    BOOL Peek(uint32_t* c, int* len); // the current character and its bytes; FALSE = the end or an error
    int GetEOL();                     // bytes of the EOL (by the configuration) that begins here, 0 = none
    void Skip(int len)
    {
        P += len;
        Avail -= len;
        Pos += len;
    }
};

// feature 530: a character in the visible part of a line
struct CViewerCell
{
    uint32_t Char;
    int Col;   // the first visible column is 0; a mark has the column of its letter
    int Cells; // 0 = a mark, 1, 2
};

class CViewerWindow : public CWindow
{
    friend class CViewerCharReader;

public:
    CViewerWindow(const char* fileName, CViewType type, const char* caption,
                  BOOL wholeCaption, CObjectOrigin origin, int enumFileNamesSourceUID,
                  int enumFileNamesLastFileIndex);
    ~CViewerWindow();

    void OpenViewedFile(const char* file, const char* caption, BOOL wholeCaption); // does not manage Lock

    virtual BOOL Is(int type) { return type == otViewerWindow || CWindow::Is(type); }
    BOOL IsGood() { return Buffer != NULL && ViewerFont != NULL; }
    // feature 446: only takes the find state; the search bytes depend on the encoding the viewer
    // shows the content in, which can change before the search (this runs before a new viewer's
    // file is detected, and the Coding menu switches it), so PrepareFindPattern makes them at
    // every search
    void InitFindDialog(CFindSetDialog& dlg) { FindDialog = dlg; }

    // feature 446: sets SearchData / RegExp from FindDialog for the current ContentEncoding (code
    // page content: the text in the ANSI code page the viewer shows it in - salviewfind.h); with
    // 'u8Form' TRUE the text's UTF-8 bytes (the second pass for code page content - a UTF-8 file
    // whose start the detection took for code page content was searched so before 446). Returns in
    // '*cpRefused' TRUE when the text holds a character the shown code page cannot hold exactly
    // (then the UTF-8 bytes are set), in '*u8Pass' TRUE when a second pass with the UTF-8 bytes
    // can find something the first could not or a nearer hit (code page content, the two forms
    // differ), in '*cpForm' TRUE when the code page form was set (review 2: its hits are checked
    // character by character in a double-byte code page)
    void PrepareFindPattern(BOOL u8Form, BOOL* cpRefused, BOOL* u8Pass, BOOL* cpForm);

    HANDLE GetLockObject(); // object for the disk cache - viewing from a ZIP
    void CloseLockObject();

    void ConfigHasChanged(); // called after OK in the configuration dialog

    // returns text for Find - the (null-terminated) beginning of the selected block, at most
    // 'bufSize' - 1 bytes (feature 398: the caller decodes them by GetContentEncoding(), so it reads
    // enough for the field's 200 UTF-16 units); returns TRUE if the buffer is filled (a block exists,
    // etc.); returns the number of written bytes without the null terminator into 'len'
    BOOL GetFindText(char* buf, int bufSize, int& len);

    // feature 398: the content encoding the viewer shows the file in (VCE_*)
    int GetContentEncoding() const { return ContentEncoding; }

protected:
    void FatalFileErrorOccured(DWORD repeatCmd = -1); // called when a file error occurs (viewer refresh/clear is required)

    void OnVScroll();

    void CodeCharacters(unsigned char* start, unsigned char* end);
    // if 'hFile' is NULL, Prepare/LoadBefore/LoadBehind open and close the file themselves
    // if 'hFile' points to a variable (initialize its value to NULL at the start),
    // the methods open the file and store the file handle into that variable (when opening succeeds).
    // On the next call they do not open the file again and reuse the handle from that variable.
    // They also do not close the handle when exiting; the caller must handle that.
    // This is an optimization for network drives where repeatedly opening/closing the file
    // slowed down searching terribly.
    BOOL LoadBefore(HANDLE* hFile);
    BOOL LoadBehind(HANDLE* hFile);

    // if a read error occurs, fatalErr == TRUE; ExitTextMode does not arise here (it does not become TRUE)
    __int64 Prepare(HANDLE* hFile, __int64 offset, __int64 bytes, BOOL& fatalErr);

    void GoToEnd() { SeekY = MaxSeekY; }
    // if a read error occurs, fatalErr == TRUE; ExitTextMode is TRUE when switching to hex mode
    void FileChanged(HANDLE file, BOOL testOnlyFileSize, BOOL& fatalErr, BOOL detectFileType,
                     BOOL* calledHeightChanged = NULL);
    // if a read error occurs, fatalErr == TRUE; ExitTextMode is TRUE when switching to hex mode
    void HeightChanged(BOOL& fatalErr);
    // if a read error occurs, fatalErr == TRUE; ExitTextMode is TRUE when switching to hex mode
    __int64 ZeroLineSize(BOOL& fatalErr, __int64* firstLineEndOff = NULL, __int64* firstLineCharLen = NULL);

    // text view only; if a read error occurs, fatalErr == TRUE; ExitTextMode is TRUE
    // when switching to hex mode
    __int64 FindSeekBefore(__int64 seek, int lines, BOOL& fatalErr, __int64* firstLineEndOff = NULL,
                           __int64* firstLineCharLen = NULL, BOOL addLineIfSeekIsWrap = FALSE);
    // 'hFile' parameter, see the comment for Prepare(); if a read error occurs, fatalErr == TRUE;
    // ExitTextMode does not arise here (it does not become TRUE)
    BOOL FindNextEOL(HANDLE* hFile, __int64 seek, __int64 maxSeek, __int64& lineEnd, __int64& nextLineBegin, BOOL& fatalErr);
    // if a read error occurs, fatalErr == TRUE; ExitTextMode is TRUE when switching to hex mode
    BOOL FindPreviousEOL(HANDLE* hFile, __int64 seek, __int64 minSeek, __int64& lineBegin,
                         __int64& previousLineEnd, BOOL allowWrap,
                         BOOL takeLineBegin, BOOL& fatalErr, int* lines, __int64* firstLineEndOff = NULL,
                         __int64* firstLineCharLen = NULL, BOOL addLineIfSeekIsWrap = FALSE);

    // if a read error occurs, fatalErr == TRUE; ExitTextMode is TRUE when switching to hex mode
    __int64 FindBegin(__int64 seek, BOOL& fatalErr);
    void ChangeType(CViewType type);

    void Paint(HDC dc);
    void SetScrollBar();
    virtual LRESULT WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam);
    LRESULT WindowProcBody(UINT uMsg, WPARAM wParam, LPARAM lParam);

    // feature 515: a close request (WM_CLOSE, Exit) while the viewer's own code is deeper on the
    // thread's stack (inside a box, dialog or menu it opened) is pending instead of destroying the
    // window under that code; TRUE = the window may close now; 'forExit': asked by the program's exit
    BOOL CloseRequestAllowed(BOOL forExit);
    // a pending close ends the viewer's own menu and its dialogs on the thread (contract 515)
    void EndOwnLoopsForClose();

    // posts WM_MOUSEMOVE (used to move the block end to new mouse coordinates or
    // to recalculate the block end when the view shifts)
    void PostMouseMove();

    // scroll the view one line up
    BOOL ScrollViewLineUp(DWORD repeatCmd = -1, BOOL* scrolled = NULL, BOOL repaint = TRUE,
                          __int64* firstLineEndOff = NULL, __int64* firstLineCharLen = NULL);

    // scroll the view one line down
    BOOL ScrollViewLineDown(BOOL fullRedraw = FALSE);

    // invalidate + optionally update selected rows of the view
    void InvalidateRows(int minRow, int maxRow, BOOL update = TRUE);

    // adjust OriginX if needed so that the x coordinate 'x' is visible in the view
    void EnsureXVisibleInView(__int64 x, BOOL showPrevChar, BOOL& fullRedraw,
                              __int64 newFirstLineLen = -1, BOOL ignoreFirstLine = FALSE,
                              __int64 maxLineLen = -1);

    // determine the maximum length of a visible line in the view (text mode: must be repainted,
    // otherwise LineOffset is outdated)
    __int64 GetMaxVisibleLineLen(__int64 newFirstLineLen = -1, BOOL ignoreFirstLine = FALSE);

    // determine the maximum OriginX for the current view (text mode: must be repainted,
    // otherwise LineOffset is outdated)
    __int64 GetMaxOriginX(__int64 newFirstLineLen = -1, BOOL ignoreFirstLine = FALSE, __int64 maxLineLen = -1);

    // determine the x coordinate 'x' of position 'offset' in the file on the line; if 'lineInView' is not -1,
    // use the line 'lineInView' from LineOffset and ignore 'lineBegOff', 'lineCharLen',
    // and 'lineEndOff'
    BOOL GetXFromOffsetInText(__int64* x, __int64 offset, int lineInView, __int64 lineBegOff = -1,
                              __int64 lineCharLen = -1, __int64 lineEndOff = -1);

    // find the closest file position 'offset' for the suggested x coordinate 'suggestedX' on the line;
    // returns in 'x' the x coordinate of position 'offset' in the file on the line; if 'lineInView' is not -1,
    // use the line 'lineInView' from LineOffset and ignore 'lineBegOff', 'lineCharLen',
    // and 'lineEndOff'
    BOOL GetOffsetFromXInText(__int64* x, __int64* offset, __int64 suggestedX, int lineInView,
                              __int64 lineBegOff = -1, __int64 lineCharLen = -1,
                              __int64 lineEndOff = -1);

    // return the file offset based on the [x, y] coordinates on the screen; if 'leftMost'
    // is FALSE the left and right halves of a character correspond to different offsets, if TRUE any point on the character
    // shares the same offset (the offset of that character) - used when detecting a click inside a block;
    // if 'onHexNum' != NULL and we are in hex mode and [x, y] is on a hex digit or a character,
    // '*onHexNum' becomes TRUE
    // if a read error occurs, fatalErr == TRUE; ExitTextMode does not arise here (it does not become TRUE)
    BOOL GetOffset(__int64 x, __int64 y, __int64& offset, BOOL& fatalErr, BOOL leftMost = FALSE,
                   BOOL* onHexNum = NULL);

    // return the file offset 'offset' at x coordinate 'x' on a line beginning at the offset
    // 'lineBegOff' with a length of 'lineCharLen' displayed characters (expanded tabs; this is
    // not used in hex mode, set to 0) and ending at 'lineEndOff' (not used in hex mode, set to 0);
    // returns in 'offsetX' the x coordinate of 'offset' (implemented only for text mode and
    // not necessarily equal to 'x'); if 'onHexNum' != NULL and we are in hex mode and the x coordinate 'x' is on
    // a hex digit or character, '*onHexNum' becomes TRUE; if a read error occurs, fatalErr == TRUE;
    // ExitTextMode does not arise here (it does not become TRUE); if 'getXFromOffset' is TRUE (we support it only for
    // the text view; set 'offset', 'offsetX', and 'onHexNum' to NULL), return the X coordinate (in 'foundX')
    // of the character at offset 'findOffset' instead of offset
    BOOL GetOffsetOrXAbs(__int64 x, __int64* offset, __int64* offsetX, __int64 lineBegOff, __int64 lineCharLen,
                         __int64 lineEndOff, BOOL& fatalErr, BOOL* onHexNum, BOOL getXFromOffset = FALSE,
                         __int64 findOffset = -1, __int64* foundX = NULL);

    // for a large selection (over 100 MB) ask the user whether they really want to allocate the selection
    // for drag & drop or the clipboard
    BOOL CheckSelectionIsNotTooBig(HWND parent, BOOL* msgBoxDisplayed = NULL);

    // if a read error occurs, fatalErr == TRUE; ExitTextMode does not arise here (it does not become TRUE)
    HGLOBAL GetSelectedText(BOOL& fatalErr); // text for clipboard and drag & drop operations

    // feature 530 (viewer4.cpp): UTF-8 and UTF-16 content (ContentEncoding != VCE_LEGACY); the xxxW
    // methods have the contract of the method they are called from
    int GetWrapColumns(); // columns of a wrapped line, 0 = lines are not wrapped
    int GetUnitAt(HANDLE* hFile, __int64 offset, BOOL& fatalErr);
    __int64 AlignToChar(HANDLE* hFile, __int64 offset, BOOL& fatalErr); // start of the character 'offset' lies in
    __int64 GetCharBefore(__int64 offset, uint32_t* c, BOOL& fatalErr);
    // the position one step to the left / right for the keyboard selection
    __int64 GetPrevPosition(__int64 offset, __int64 minOffset, BOOL& fatalErr);
    __int64 GetNextPosition(__int64 offset, __int64 maxOffset, BOOL& fatalErr);
    BOOL MovePosition(__int64* offset, int dir, __int64 limit);
    BOOL IsSelectionUnicode();
    BOOL IsEOLBefore(__int64 offset, BOOL& fatalErr);
    void GetWordOrLine(__int64 offset, BOOL wholeLine, __int64* begin, __int64* end, BOOL& fatalErr);
    BOOL FindNextEOLW(HANDLE* hFile, __int64 seek, __int64 maxSeek, __int64& lineEnd, __int64& nextLineBegin, BOOL& fatalErr);
    BOOL FindPreviousEOLW(HANDLE* hFile, __int64 seek, __int64 minSeek, __int64& lineBegin,
                          __int64& previousLineEnd, BOOL allowWrap, BOOL takeLineBegin,
                          BOOL& fatalErr, int* lines, __int64* firstLineEndOff,
                          __int64* firstLineCharLen, BOOL addLineIfSeekIsWrap);
    BOOL GetOffsetOrXAbsW(__int64 x, __int64* offset, __int64* offsetX, __int64 lineBegOff,
                          __int64 lineEndOff, BOOL& fatalErr, BOOL getXFromOffset, __int64 findOffset, __int64* foundX);
    // one line for Paint(): its visible characters, its lengths and the selection in its columns;
    // FALSE = a read error or a switch to hex mode (ExitTextMode)
    BOOL LayoutLineForPaint(__int64 lineOffset, int columns, __int64& startSel, __int64& endSel,
                            TDirectArray<CViewerCell>& visible, __int64& lineLen, __int64& fullLineLen,
                            int& lineEOLSize, BOOL& lineEndIsWrapped, BOOL& fatalErr);
    void DrawCells(HDC hdc, TDirectArray<CViewerCell>& visible, __int64 from, __int64 to);
    BOOL IsWholeWordW(HANDLE* hFile, __int64 offset, int len, BOOL& fatalErr);
    BOOL FindStoppedByUser();
    BOOL FindTextW(HANDLE* hFile, BOOL forward, BOOL& fatalErr, BOOL& escPressed, BOOL& noNotFound);
    BOOL FindRegExpW(HANDLE* hFile, const uint32_t* text, int textLen, BOOL forward, BOOL& fatalErr,
                     BOOL& escPressed, BOOL& noNotFound);
    void ShowRegExpErrorW(int error);
    int GetMarkLen(BOOL& fatalErr);
    HGLOBAL GetSelectedTextU8(__int64& textLen, BOOL& fatalErr);
    void SetContentEncoding(int encoding);

    void SetToolTipOffset(__int64 offset);

    void SetViewerCaption();

    // set CodeType + UseCodeTable + CodeTable + window caption
    // WARNING: CodeTables.Valid(c) must return TRUE
    void SetCodeType(int c);

    BOOL CreateViewerBrushs();
    void ReleaseViewerBrushs();
    void SetViewerFont();

    void ResetMouseWheelAccumulator()
    {
        MouseWheelAccumulator = 0;
        MouseHWheelAccumulator = 0;
    }

    void ReleaseMouseDrag();

    void FindNewSeekY(__int64 newSeekY, BOOL& fatalErr);

    // calls SalMessageBox internally and blocks Paint just for it (only clears the viewer background, does not touch the file)
    int SalMessageBoxViewerPaintBlocked(HWND hParent, LPCTSTR lpText, LPCTSTR lpCaption, UINT uType);

    unsigned char* Buffer; // buffer with size VIEW_BUFFER_SIZE
    char* FileName;        // currently viewed file
    __int64 Seek,          // offset of byte 0 in Buffer within the file
        Loaded,            // number of valid bytes in Buffer
        OriginX,           // first displayed column (in characters)
        SeekY,             // seek of the first displayed line
        MaxSeekY,          // seek of the end of the viewed file
        FileSize,          // file size
        ViewSize,          // size of the displayed portion of the file (in bytes)
        FirstLineSize,     // size of the first displayed line (in bytes)
        LastLineSize;      // size of the last fully displayed line (in bytes)

    __int64 StartSelection,           // seek of the selection start (including that character) (-1 = no selection yet)
        EndSelection;                 // seek of the selection end (up to but not including that character) (-1 = no selection yet)
    int TooBigSelAction;              // D&D or auto-/copy-to-clip of blocks over 100 MB: 0 = ask, 1 = YES, 2 = NO
    int EndSelectionRow;              // y offset of the line containing EndSelection (relative to the client area)
                                      // valid only during block dragging; used to optimize painting
                                      // if it is -1, the optimization is skipped
    __int64 EndSelectionPrefX;        // preferred x coordinate when dragging the block end via Shift+up/down arrows (-1 = none)
    TDirectArray<__int64> LineOffset; // array with offsets of line beginnings and ends (without EOL) + lengths in displayed characters (a triple per line)
    BOOL WrapIsBeforeFirstLine;       // text view only in wrap mode: the line before the first view line is a wrap (not an EOL)
    BOOL MouseDrag;                   // is the block being dragged with the mouse?
    BOOL ChangingSelWithShiftKey;     // is the selection being changed via Shift+key (arrows, End, Home)

    CFindSetDialog FindDialog;
    CSearchData SearchData;
    CRegularExpression RegExp;
    __int64 FindOffset,              // seek from which to search
        LastFindSeekY,               // seek of the first screen line after searching, for detecting back-and-forth movement
        LastFindOffset;              // seek from which to search (set after searching), for detecting back-and-forth movement
    BOOL ResetFindOffsetOnNextPaint; // TRUE = set FindOffset during the next WM_PAINT (the visible page size is known only after drawing, enabling FindOffset to be set even for backward searches)
    BOOL SelectionIsFindResult;      // TRUE = the selection was created as a search result

    int DefViewMode; // 0 = Auto-Select, 1 = Text, 2 = Hex
    CViewType Type;  // display type
    BOOL EraseBkgnd; // ensure the background is cleared once at the beginning

    int Width,  // window width (in points)
        Height; // window height (in points)

    BOOL EnablePaint; // for recursive Paint calls on errors: FALSE = only clear the viewer background (leave the file alone)

    BOOL ScrollToSelection; // during the next drawing shift to the selection position (OriginX)

    double ScrollScaleX,  // horizontal scrollbar coefficient
        ScrollScaleY;     // vertical scrollbar coefficient
    BOOL EnableSetScroll; // do not refresh scrollbar data while dragging

    __int64 ToolTipOffset; // hex mode: file offset (shown in the tooltip)
    HWND HToolTip;         // tooltip window

    HANDLE Lock; // handle for the disk cache

    BOOL WrapText; // local copy of Configuration.WrapText

    BOOL CodePageAutoSelect;  // local copy of Configuration.CodePageAutoSelect
    char DefaultConvert[200]; // local copy of Configuration.DefaultConvert

    BOOL ExitTextMode;  // TRUE = the current message processing must end quickly; switching to hex mode
                        //         (the file is unsuitable for text mode, it lacks EOLs)
    BOOL ForceTextMode; // TRUE = the user insists on text mode at any cost (they will wait)

    int CodeType;        // numeric encoding identifier; CodeTables memory for this viewer window
    BOOL UseCodeTable;   // should CodeTable be used for recoding?
    char CodeTable[256]; // code table

    // feature 015 (viewer.md), 530: Unicode content encoding. VCE_LEGACY = the CodeType/CodeTable path
    // above, one byte per column; otherwise the content is decoded to characters and drawn wide
    // (viewer4.cpp). Byte offsets remain the seek/selection/search anchor; they stand at the starts
    // of characters.
    int ContentEncoding;

    CSalHeapString CurrentDir; // path for the open dialog (feature 525: any length; empty = none)

    BOOL WaitForViewerRefresh;   // TRUE - waiting for WM_USER_VIEWERREFRESH; other commands are skipped
    __int64 LastSeekY;           // SeekY before the error
    __int64 LastOriginX;         // OriginX before the error
    DWORD RepeatCmdAfterRefresh; // command to repeat after refresh (-1 = no command)

    char* Caption;     // if not NULL, contains the proposed viewer window caption
    BOOL WholeCaption; // meaningful if Caption != NULL. TRUE -> only
                       // Caption is displayed in the viewer title; FALSE -> append
                       // the standard " - Viewer" to Caption.

    BOOL CanSwitchToHex,           // TRUE if switching to hex is possible when there are more than 10000 characters per line
        CanSwitchQuietlyToHex,     // TRUE if switching does not need confirmation (while loading a file)
        FindingSoDonotSwitchToHex; // TRUE if switching to hex should be blocked when there are more than 10000 characters per line (undesirable during text searching)

    int HexOffsetLength; // hex mode: number of characters in the offset (in the leftmost column)

    // GDI objects (each thread has its own)
    HBRUSH BkgndBrush;    // solid brush with the window background color
    HBRUSH BkgndBrushSel; // solid brush with the window background color - selected text

    CBitmap Bitmap;
    HFONT ViewerFont;
    int CharWidth;  // character width (in points); we divide by this value, so we will never set it to zero
    int CharHeight; // character height (in points); feature 536: per window, windows may differ in scaling

    int EnumFileNamesSourceUID;     // UID of our source for enumerating names in the viewer
    int EnumFileNamesLastFileIndex; // index of the currently viewed file

    WPARAM VScrollWParam; // wParam from WM_VSCROLL/SB_THUMB*; -1 if dragging is not in progress
    WPARAM VScrollWParamOld;

    int MouseWheelAccumulator;  // vertical
    int MouseHWheelAccumulator; // horizontal
};

// ****************************************************************************

BOOL InitializeViewer();
void ReleaseViewer();
void ClearViewerHistory(BOOL dataOnly); // clears histories; for dataOnly==FALSE also clears the Find dialog combobox (if any)
void UpdateViewerColors(SALCOLOR* colors);

extern const char* CVIEWERWINDOW_CLASSNAME; // viewer window class

extern CWindowQueue ViewerWindowQueue; // list of all viewer windows

// feature 515: the nesting state of the viewer thread's own code (one viewer window per thread)
struct CSalNestedCloseState;
CSalNestedCloseState* ViewerThreadNestedClose();
// lParam of the WM_CLOSE the main window's exit posts to every viewer: a pending close then ends also a
// box with only OK (the exit waits for viewers only a moment, then ends their threads - review 3 of 515)
#define VIEWER_WMCLOSE_PROGRAMEXIT ((LPARAM)0x515E)
// counts a frame of the viewer's own code for its scope (the window procedure, the first OpenViewedFile)
class CViewerNestedScope
{
public:
    CViewerNestedScope();
    ~CViewerNestedScope();
};

extern CFindSetDialog GlobalFindDialog; // for initializing a new viewer window

// feature 432: the viewer find state (GlobalFindDialog) and ViewerHistory are shared by the
// threads of the program - the Find window's, every built-in viewer window's, the main thread -
// and, through GetViewerFindStateW / SetViewerFindStateW (plugin interface 110), by plugin viewers
// of any thread. Every access holds ViewerFindStateCS; it is never held across a message box or a
// message sent to another thread's window.
extern CCriticalSection ViewerFindStateCS;
void ViewerFindStateGet(CFindSetDialog& out);  // a copy of GlobalFindDialog's values
void ViewerFindStateStore(CFindSetDialog& in); // GlobalFindDialog = 'in' (values only)

// holds ViewerFindStateCS for its scope when 'on' (code shared by several histories)
class CViewerFindHistoryLock
{
    BOOL On;

public:
    CViewerFindHistoryLock(BOOL on) : On(on)
    {
        if (On)
            ViewerFindStateCS.Enter();
    }
    ~CViewerFindHistoryLock()
    {
        if (On)
            ViewerFindStateCS.Leave();
    }
};

extern BOOL UseCustomViewerFont; // if TRUE, use the ViewerLogFont structure stored in the configuration; otherwise default values
extern LOGFONT ViewerLogFont;
extern HMENU ViewerMenu;
extern HACCEL ViewerTable;

// Feature 512 (F-03): the Dark look of the viewer windows' native menus (src/common/themes_darkmenu.h).
// ViewerMenu is one menu shared by every viewer window (each on its own thread): it is converted
// while Dark is active and given its native items back on a switch to Default.
void ViewerMenuSyncTheme();                          // before a viewer window is created; on WM_USER_CFGCHANGED
void ViewerMenuPrepare(HWND hwnd);                   // WM_INITMENU: items added since (the coding submenu), DPI
void ViewerMenuWindowCreated(HWND hwnd);             // after CreateEx: the bar measured by the window's own code
BOOL ViewerMenuIsDark();                             // ViewerMenu is drawn by the program now
void ViewerMenuPaintBarLine(HWND hwnd, HDC printDC); // after WM_NCPAINT / WM_NCACTIVATE (F-02)
void ViewerMenuApplyPopup(HMENU popup);              // a context menu before TrackPopupMenu (Dark only)
void ViewerMenuReleasePopup(HMENU popup);            // ... and after it, before DestroyMenu
BOOL ViewerMenuHandleMessage(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam, LRESULT& result);

// Vista: the fixedsys font contains characters that do not have the expected width (even though it is a fixed-width font), therefore
// measure individual characters and map those with an incorrect width to a replacement character with the correct width
extern CRITICAL_SECTION ViewerFontMeasureCS; // critical section for measuring the font
extern BOOL ViewerFontMeasured;              // TRUE = the font created from ViewerLogFont was already measured; FALSE = the font must be measured
extern BOOL ViewerFontNeedsMapping;          // TRUE = ViewerFontMapping must be used; FALSE = the font is OK and mapping is unnecessary
extern char ViewerFontMapping[256];          // remapping to characters that have the expected fixed width

extern HANDLE ViewerContinue; // helper event - waiting for the message-loop thread to start

BOOL OpenViewer(const char* name, CViewType mode, int left, int top, int width, int height,
                UINT showCmd, BOOL returnLock, HANDLE* lock, BOOL* lockOwner,
                CSalamanderPluginViewerData* viewerData, int enumFileNamesSourceUID,
                int enumFileNamesLastFileIndex);
