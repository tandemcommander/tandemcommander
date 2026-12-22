// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#ifndef QWORD
typedef unsigned __int64 QWORD;
typedef QWORD* LPQWORD;
#define LODWORD(qw) ((DWORD)qw)
#define HIDWORD(qw) ((DWORD)(qw >> 32))
#define MAKEQWORD(lo, hi) (((QWORD)hi << 32) + lo)
#endif

// feature 529: 'oldSize' - the bytes an older version reads the entry with (0 = no long names); an entry
// that does not fit it is stored under 'longPattern' ("... Long %d") and only there, and loading reads
// the old name first, then the long one (contracts/registry-values.md of 529, standing rule 525)
void LoadHistory(HKEY regKey, const char* keyPattern, char** history,
                 char* buffer, int bufferSize,
                 CSalamanderRegistryAbstract* registry, const char* longPattern = NULL);
void SaveHistory(HKEY regKey, const char* keyPattern, char** history,
                 CSalamanderRegistryAbstract* registry, const char* longPattern = NULL, int oldSize = 0);
// feature 529: deletes entry 'i' under both names
void DeleteHistoryEntry(HKEY regKey, const char* keyPattern, const char* longPattern, int i,
                        CSalamanderRegistryAbstract* registry);
// feature 529: a value of 'oldName' (an older version reads it with 'oldSize' bytes) or, when it does
// not fit there, of 'longName' - only one of the two exists afterwards
void SaveLongValue(HKEY regKey, const char* oldName, const char* longName, const char* value, int oldSize,
                   CSalamanderRegistryAbstract* registry);
// feature 529: reads 'oldName', else 'longName', into 'buffer' of 'bufferSize' bytes; FALSE = neither
BOOL LoadLongValue(HKEY regKey, const char* oldName, const char* longName, char* buffer, int bufferSize,
                   CSalamanderRegistryAbstract* registry);

// feature 529: a heap copy of a text (NULL on low memory), freed with the object
class CRenHeapText
{
    char* Text;

    CRenHeapText(const CRenHeapText&);
    CRenHeapText& operator=(const CRenHeapText&);

public:
    explicit CRenHeapText(const char* text) { Text = text != NULL ? _strdup(text) : NULL; }
    ~CRenHeapText() { free(Text); }
    char* Get() { return Text; }
};

BOOL FileError(HWND parent, const char* fileName, int error,
               BOOL retry, BOOL* skip, BOOL* skipAll, int title);

// feature 131: TRUE when the message 'error' of FileError() reports a failed system call - the
// Windows reason (the last error) belongs behind it. FALSE for an error of the renaming itself
// ("Duplicate name.", "Not valid filename.", ...): the last error is then a stale value of some
// earlier call and must not be shown. A new message is "no reason" until it is added here.
inline BOOL FileErrorHasSystemReason(int error)
{
    switch (error)
    {
    case IDS_ERRREADDIR:
    case IDS_OVERWRITEERROR:
    case IDS_MOVEERROR:
    case IDS_DELETEERROR:
    case IDS_WRITEERROR:
    case IDS_READERROR:
    case IDS_OPENFILEERROR:
    case IDS_DIRCASEERROR:
    case IDS_CREATEDIR:
    case IDS_REMOVEDIR:
        return TRUE;
    }
    return FALSE;
}

// ****************************************************************************
//
// File APIs for the UTF-8 paths coming from the Salamander interface (version 104);
// they call the W variants of the Win32 functions (Unicode names + long paths).
//

HANDLE CreateFileU8(const char* fileName, DWORD desiredAccess, DWORD shareMode,
                    DWORD creationDisposition, DWORD flagsAndAttributes);
BOOL DeleteFileU8(const char* fileName);
BOOL SetFileAttributesU8(const char* fileName, DWORD attr);
BOOL CreateDirectoryU8(const char* pathName);
BOOL RemoveDirectoryU8(const char* pathName);

// feature 104: text of the dialog's edit controls as UTF-8. The controls are Unicode
// windows (comctl32 6) and stay so (CWindow::AttachToWindowKeepKind); the former code-page
// calls (WM_SETTEXT A of UTF-8 bytes, GetDlgItemText A, EM_GETLINE A) showed the names as
// mojibake and read typed text through the code page ('?', best-fit look-alikes).
// SetWindowTextU8: UTF-8 (WTF-8) text set wide, text that is not UTF-8 as code-page text.
void SetWindowTextU8(HWND hWnd, const char* text);
// the window's whole text as UTF-8 (WTF-8); free() the result; NULL on lack of memory
char* GetWindowTextU8Alloc(HWND hWnd);
// feature 529: the lines of manual mode's edit as the user typed them. The edit wraps a line longer
// than its display limit (1,024 units) into several display lines, so EM_GETLINECOUNT / EM_LINEINDEX /
// EM_GETLINE count display lines and a long name was split into two; the whole text is read once and
// split at its line breaks (CR LF, a lone CR or LF too - EM_FMTLINES is off, no soft breaks).
// Rebuilt when the text changes: Invalidate() on EN_CHANGE and wherever the text is set (WM_SETTEXT
// of a multi-line edit sends no EN_CHANGE); Load() also rereads when the text's length changed.
class CManualLines
{
public:
    CManualLines() : Text(NULL), Starts(NULL), Count(0), TextLen(-1) {}
    ~CManualLines() { Clear(); }

    void Invalidate() { Clear(); }
    // reads the edit's text when it is not read yet; FALSE on lack of memory (no lines then)
    BOOL Load(HWND edit);
    // the real lines; an empty text is one empty line (as EM_GETLINECOUNT)
    int GetCount() const { return Count; }
    // the lines without the empty ones at the end (manual mode ignores them)
    int GetCountWithoutTrailingEmpty() const;
    // offset of the line's first character in the edit's text (for EM_SETSEL), -1 when it does not exist
    int GetLineStart(int line) const;
    // the line holding the character at 'offset' (a caret position); 0 when there are no lines
    int GetLineFromChar(int offset) const;
    // line 'line' as UTF-8 into 'buf' (no terminator counted); returns the byte length, -1 when it
    // does not fit 'bufSize' (incl. the terminator), -2 when the line does not exist - 'buf' is
    // then empty; never cut
    int GetLineU8(int line, char* buf, int bufSize) const;

private:
    void Clear();

    WCHAR* Text; // the edit's text, every line break replaced by terminators
    int* Starts; // offsets of the lines in the text
    int Count;
    int TextLen; // the text's length in units when it was read, -1 when not read
};
// replaces the selection of an edit with 'bytes' (an external program's output or a file
// edited outside): a leading UTF-8 byte-order mark is dropped; UTF-8 (WTF-8) is taken as
// such, anything else as code-page text
void ReplaceEditSelBytes(HWND edit, const char* bytes, BOOL canUndo);

// feature 199: does 'targetName' exist only as the SHORT (8.3) name of another entry (its long name
// in 'longName')? (rendlg3.cpp)
BOOL TargetIsOnlyShortNameOfOther(const char* targetName, char* longName, int longNameSize);

// feature 206: the first byte of 'path' below the folder 'root' ('rootLen' bytes, the panel's path the
// Renamer works in), or NULL when 'path' does not lie below it (rendlg3.cpp)
const char* PathBelowRoot(const char* path, const char* root, int rootLen);

// feature 206: is one of the folders of 'path' below 'root' (its last component excluded) only the
// short (8.3) name of ANOTHER entry ("LONGDI~1" of "longdirname")? Such a folder does not exist for
// the new name - the rename makes a folder of its own (rendlg3.cpp)
BOOL FolderPartIsShortNameOfOther(const char* path, const char* root, int rootLen);

BOOL FileOverwrite(HWND parent, const char* fileName1, const char* fileData1,
                   const char* fileName2, const char* fileData2, DWORD attr,
                   int shquestion, int shtitle, BOOL* skip, DWORD* silent);

// ****************************************************************************

class CBuffer
{
public:
    CBuffer(BOOL persistent = FALSE)
    {
        Buffer = NULL;
        Allocated = 0;
        Persistent = persistent;
    }
    ~CBuffer() { Release(); }
    BOOL Reserve(size_t size);
    void Release()
    {
        if (Buffer)
            free(Buffer);
        Buffer = NULL;
        Allocated = 0;
    }
    size_t GetSize() { return Allocated; }

protected:
    void* Buffer;
    size_t Allocated;
    BOOL Persistent;
};

template <class DATA_TYPE>
class TBuffer : public CBuffer
{
public:
    TBuffer(BOOL persistent = FALSE) : CBuffer(persistent) { ; }
    BOOL Reserve(size_t size) { return CBuffer::Reserve(size * sizeof(DATA_TYPE)); }
    DATA_TYPE* Get() { return (DATA_TYPE*)Buffer; }
    size_t GetSize() { return Allocated / sizeof(DATA_TYPE); }
};

// ****************************************************************************

struct CVarStrHelpMenuItem
{
    int MenuItemStringID;
    const char* VariableName;
    BOOL(*FParameterGetValue)
    (HWND parent, char* buffer);
    CVarStrHelpMenuItem* SubMenu;
};

BOOL SelectVarStrVariable(HWND parent, int x, int y,
                          CVarStrHelpMenuItem* helpMenu, char* buffer, BOOL varStr);

// ****************************************************************************

const char* StrQChr(const char* start, const char* end, char q, char c);
BOOL IsValidInt(const char* begin, const char* end, BOOL isSigned);
BOOL IsValidFloat(const char* begin, const char* end);
int GetRegExpErrorID(CRegExpErrors err);
char* StripRoot(char* path, int rootLen);
enum CRenameSpec;
BOOL ValidateFileName(const char* name, int len, CRenameSpec spec,
                      BOOL* skip, BOOL* skipAll);
int CutTrailingDots(char* name, int len, CRenameSpec spec);
inline const char* GetNextPathComponent(const char* name)
{
    while (*name != '\\' && *name != 0)
        name++;
    return name;
}
BOOL AskForFileName(HWND parent, const char* title, const char* filter,
                    char* buffer, BOOL save = FALSE);
