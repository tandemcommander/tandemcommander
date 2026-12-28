// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later
// CommentsTranslationProject: TRANSLATED

#pragma once

#include "salanswer.h" // feature 559

// ****************************************************************************
// Constants
//

// feature 524: the buffer of an expanded command line - SAL_MAX_PATH_UTF8 bytes hold every command
// line Windows takes (32,767 UTF-16 units); the line itself is checked by units (PackCmdLineFits).
// It was MAX_PATH * 4 bytes, which refused an archive in a folder of 300 CJK letters.
#define PACK_CMDLINE_MAXLEN SAL_MAX_PATH_UTF8
// feature 524: an archiver's program path - 259 UTF-16 units of any characters (research R9)
#define PACK_PROGRAM_PATH_BYTES (3 * MAX_PATH)
// feature 524: a stored program path, command or its arguments of an archiver or custom (un)packer
// is read with this many bytes - MAX_PATH + 1 UTF-16 units of any characters (the edit fields take
// MAX_PATH units); it was MAX_PATH + 2 bytes, which lost a program in a folder of CJK letters
#define PACK_CFG_VALUE_BYTES (3 * (MAX_PATH + 2))

// indexes of individual packers in the ArchiverConfig array; the same index
// selects the row of PackBrowseTable, PackModifyTable and PackACExtensions and
// is stored in the "Archive Association" records (feature 084: the twelve
// archivers of 0.1.8 were reduced to these two - RAR keeps its old index 1 so
// stored "rar;r##" associations stay valid, index 0 was JAR 1.02 Win32)
#define PACK7ZIPINDEX 0
#define PACKRARINDEX 1
#define PACK_ARCHIVERS_COUNT 2

// ****************************************************************************
// Types
//

// Program type
enum EPackExeType
{
    EXE_INVALID,
    EXE_32BIT,
    EXE_16BIT,
    EXE_END
};

// Class storing information about found programs
class CPackACFound
{
public:
    char* FullName;     // name of the found program including the path
    CQuadWord Size;     // size
    FILETIME LastWrite; // date
    BOOL Selected;

    CPackACFound()
    {
        FullName = NULL;
        Selected = FALSE;
    }
    ~CPackACFound()
    {
        if (FullName != NULL)
            free(FullName);
    }
    BOOL Set(const char* fullName, const CQuadWord& size, FILETIME lastWrite);
    void InvertSelect() { Selected = !Selected; }
    void Select(BOOL newSelect) { Selected = newSelect; }
    BOOL IsSelected() { return Selected; }
    char* GetText(int column);
};

// array of found packers
class CPackACArray : public TIndirectArray<CPackACFound>
{
public:
    CPackACArray(int base, int delta, CDeleteType dt = dtDelete) : TIndirectArray<CPackACFound>(base, delta, dt) {}
    int AddAndCheck(CPackACFound* member);
    void InvertSelect(int index);
    const char* GetSelectedFullName();
};

enum EPackPackerType
{
    Packer_Standalone, // can pack and unpack
    Packer_Packer,     // can only pack
    Packer_Unpacker    // can only unpack
};

// Class holding the list of requested and later found packers
class CPackACPacker
{
protected:
    // source of data
    int Index;                // index into the ArchiversConfig array
    EPackPackerType Unpacker; // is it a packer, an unpacker or both?
    const char* Title;        // title describing the packer
    // what we want to find
    const char* Name;  // program name to search for
    EPackExeType Type; // should it be a 16 or 32 bit exe?
    // array of what we found
    CPackACArray Found;                        // the items we found
    CRITICAL_SECTION FoundDataCriticalSection; // critical section for accessing data

public:
    CPackACPacker(int index, EPackPackerType unpacker, const char* title,
                  const char* name, EPackExeType type) : Found(20, 10)
    {
        Index = index;
        Unpacker = unpacker;
        Title = title;
        Name = name;
        Type = type;
        HANDLES(InitializeCriticalSection(&FoundDataCriticalSection));
    }
    ~CPackACPacker()
    {
        HANDLES(DeleteCriticalSection(&FoundDataCriticalSection));
    }
    int CheckAndInsert(const char* path, const char* fileName, FILETIME lastWriteTime,
                       const CQuadWord& size, EPackExeType type);
    int GetCount();
    const char* GetText(int index, int column);
    BOOL IsTitle(int index) { return index < 0 ? TRUE : FALSE; }
    void InvertSelect(int index);
    int GetSelectState(int index);
    const char* GetSelectedFullName() { return Found.GetSelectedFullName(); }
    int GetArchiverIndex() { return Index; }
    EPackPackerType GetPackerType() { return Unpacker; }
    EPackExeType GetExeType() { return Type; }
};

// Type of table of found programs for autoconfig
typedef TIndirectArray<CPackACPacker> APackACPackersTable;

//*********************************************************************************
//
// CPackACListView
//
class CPackACDialog;

class CPackACListView : public CWindow
{
protected:
    const CPackACDialog* ACDialog;
    APackACPackersTable* PackersTable;

public:
    CPackACListView(const CPackACDialog* acDialog) : CWindow()
    {
        ACDialog = acDialog;
        PackersTable = NULL;
    }
    virtual ~CPackACListView()
    {
        if (PackersTable != NULL)
            delete PackersTable;
    }

    virtual LRESULT WindowProc(UINT uMsg, WPARAM wParam, LPARAM lParam);

    void Initialize(APackACPackersTable* table);
    BOOL FindArchiver(unsigned int listViewIndex,
                      unsigned int* archiver, unsigned int* arcIndex);
    BOOL ConsiderItem(const char* path, const char* fileName, FILETIME lastWriteTime,
                      const CQuadWord& size, EPackExeType type);
    BOOL InitColumns();
    void SetColumnWidth();
    void InvertSelect(int index);
    int GetCount();
    int GetPackersCount() { return PackersTable->Count; }
    CPackACPacker* GetPacker(int item, int* index);
    CPackACPacker* GetPacker(int index)
    {
        return PackersTable != NULL ? PackersTable->At(index) : NULL;
    }
};

//*********************************************************************************
//
// CPackACDialog
//

// dialog for autoconfig
class CPackACDialog : public CCommonDialog
{
public:
    CPackACDialog(HINSTANCE modul, int resID, UINT helpID, HWND parent, CArchiverConfig* archiverConfig,
                  char** drivesList, CObjectOrigin origin = ooStandard)
        : CCommonDialog(modul, resID, helpID, parent, origin)
    {
        ArchiverConfig = archiverConfig;
        SearchRunning = FALSE;
        WillExit = FALSE;
        DrivesList = drivesList;
        HSearchThread = NULL;
        StopSearch = NULL;
        Dpi = 0;
    }

    static DWORD WINAPI PackACDiskSearchThread(LPVOID instance);
    static unsigned int PackACDiskSearchThreadEH(LPVOID instance);
    DWORD DiskSearch();
    BOOL DirectorySearch(char* path);

    virtual INT_PTR DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam);
    virtual void Transfer(CTransferInfo& ti);
    void LayoutControls();
    void GetLayoutParams();
    void UpdateListViewItems(int index);
    void AddToExtensions(int foundIndex, int packerIndex, CPackACPacker* foundPacker);
    void RemoveFromExtensions(int foundIndex, int packerIndex, CPackACPacker* foundPacker);
    void AddToCustom(int foundIndex, int packerIndex, CPackACPacker* foundPacker);
    void RemoveFromCustom(int foundIndex, int packerIndex);
    BOOL MyGetBinaryType(LPCSTR filename, LPDWORD lpBinaryType);
    // feature 084: the registry entries and Program Files folders of 7-Zip and WinRAR
    BOOL ProbeKnownLocations();
    BOOL ConsiderKnownFile(const char* fullName);

protected:
    CArchiverConfig* ArchiverConfig;
    CPackACListView* ListView;
    char** DrivesList;
    HANDLE HSearchThread;
    HWND HStatusBar;
    BOOL SearchRunning;
    HANDLE StopSearch;
    BOOL WillExit;
    // data needed for laying out the dialog
    int HMargin;  // space left and right between the dialog frame and controls
    int VMargin;  // space at the bottom between buttons and the status bar
    int ButtonW1, // button dimensions (they need not all have the same width; e.g. the DE+HU+CHS version has them different)
        ButtonW2,
        ButtonW3,
        ButtonW4;
    int ButtonMargin; // space between buttons
    int ButtonH;
    int StatusHeight; // height of the status bar
    int ListY;        // position of the result list
    int CheckH;       // height of the check box
    int MinDlgW;      // minimal dialog dimensions
    int MinDlgH;
    int Dpi;               // feature 536: the scaling the layout above is for
    CSalDpiFonts DpiFonts; // the font of the controls after a change of the scaling
};

//*********************************************************************************
//
// CPackACDrives
//

// dialog for specifying the disks searched in autoconfig
class CPackACDrives : public CCommonDialog
{
public:
    CPackACDrives(HINSTANCE modul, int resID, UINT helpID, HWND parent, char** drivesList,
                  CObjectOrigin origin = ooStandard)
        : CCommonDialog(modul, resID, helpID, parent, origin)
    {
        DrivesList = drivesList;
        EditLB = NULL;
    }

    virtual INT_PTR DialogProc(UINT uMsg, WPARAM wParam, LPARAM lParam);
    virtual void Transfer(CTransferInfo& ti);
    virtual void Validate(CTransferInfo& ti);

protected:
    CEditListBox* EditLB;
    BOOL Dirty;
    char** DrivesList;
};

//*********************************************************************************
//
//
//

// Type of the error code table for external packers
typedef int TPackErrorTable[][2];

// Structure of the supported formats table
struct SPackFormat
{
    const char* FileExtension;  // archive file extension
    const char* MultiExtension; // extension format when using a split archive
                                // (the '?' character stands for any digit)
    int ArchiveBrowseIndex;     // format number; negative value is the index of a format
                                // processed internally (DLL), positive value is
                                // an index into the external packers table (non-modifying part)
    int ArchiveModifyIndex;     // format number; negative value is the index of a format
                                // processed internally (DLL), positive value is
                                // an index into the external packers table (modifying part)
};

// function parsing an archive listing; it gets the complete captured output of
// the listing command (feature 084: the column parser for the 1990s archivers
// is gone, every listing has its own parser)
typedef BOOL (*FPackList)(const char* archiveFileName, const char* output, size_t outputLen,
                          CSalamanderDirectory& dir);

// encoding of the list-of-files file handed to an archiver (feature 084, R7a)
enum EPackListEncoding
{
    PACKLIST_OEM,    // console code page (the historical default)
    PACKLIST_ANSI,   // ANSI code page ("Need list of files in ANSI charset")
    PACKLIST_UNICODE // UTF-16LE with a BOM: the command uses $(ListUnicodeFullName)
};

// the encoding a command line template needs
EPackListEncoding PackGetListEncoding(const char* command, BOOL needANSIListFile);

// writes "a" + "b" + "c" (UTF-8/WTF-8, any of them may be NULL) as one UTF-16LE
// line with CRLF to a list file opened in binary mode; FALSE on error
BOOL PackWriteListLineW(FILE* file, const char* a, const char* b, const char* c);

// constants used for SPackModifyTable::DelEmptyDir
#define PMT_EMPDIRS_DONOTDELETE 0        // no need to delete the empty directory separately
#define PMT_EMPDIRS_DELETE 1             // delete the empty directory explicitly - specify the path only
#define PMT_EMPDIRS_DELETEWITHASTERISK 2 // delete the empty directory explicitly - specify path with '*'

//
// Structure for the table of external packer definitions – modifying operations
//
struct SPackModifyTable
{
    //
    // general items
    //
    TPackErrorTable* ErrorTable; // pointer to the table of return codes
    BOOL SupportLongNames;       // TRUE if long file names are supported

    //
    // items for compression
    //
    const char* CompressInitDir; // directory in which the pack command will run
    const char* CompressCommand; // command used to pack the archive
    BOOL CanPackToDir;           // TRUE if the archiver program supports packing to a directory

    //
    // items for deletion from the archive
    //
    const char* DeleteInitDir; // directory in which the delete command will be executed
    const char* DeleteCommand; // command for deleting a file from the archive
    int DelEmptyDir;           // see constants PMT_EMPDIRS_XXX

    //
    // items for moving to the archive
    //
    const char* MoveInitDir; // directory in which the move command will be executed; NULL if unsupported
    const char* MoveCommand; // command for moving files into the archive; NULL if the program does not support move

    BOOL NeedANSIListFile; // should the list of files remain in ANSI (no conversion to OEM)
};

// Structure for the definition table of external packers - non-modifying operations
struct SPackBrowseTable
{
    //
    // general items
    //
    TPackErrorTable* ErrorTable; // pointer to the table of return codes
    BOOL SupportLongNames;       // TRUE if long file names are supported

    //
    // items for listing archive contents (all NULL when the archiver cannot
    // browse; feature 084: RAR is browsed by the 7zip plug-in, not by Rar.exe)
    //
    const char* ListInitDir; // directory where the listing command is executed
    const char* ListCommand; // command for listing archive contents
    FPackList ListParser;    // parses the complete output of ListCommand

    //
    // items for decompression
    //
    const char* UncompressInitDir; // directory where unpacking the archive begins
    const char* UncompressCommand; // command for unpacking the archive

    //
    // items for extracting a single file without its path
    //
    const char* ExtractInitDir; // directory used when extracting a single file
    const char* ExtractCommand; // command for extracting a single file without path

    BOOL NeedANSIListFile; // should the list of files remain in ANSI (no conversion to OEM)
};

// configuration tables of predefined packers
extern const SPackBrowseTable PackBrowseTable[];
extern const SPackModifyTable PackModifyTable[];

// stored as "Packer UID" in "Predefined Packers"; a stored row with an unknown
// UID is ignored on load. Retired in feature 084, never reuse: 1 JAR32,
// 3 ARJ16, 4 LHA16, 5 UC216, 6 JAR16, 7 RAR16, 8 ZIP32, 9 ZIP16, 10 ARJ32,
// 11 ACE32, 12 ACE16.
#define ARC_UID_RAR32 2
#define ARC_UID_7ZIP 13

// class for storing data
class CArchiverConfigData
{
public:
    DWORD UID;                      // unique identifier of the archiver (see ARC_UID_XXX)
    char* Title;                    // name under which it appears in the configuration
    const char* PackerVariable;     // name of the variable expanded as the packer
    const char* UnpackerVariable;   // name of the variable expanded as the unpacker (NULL when it's a packer)
    const char* PackerExecutable;   // packer program name for searching on disk
    const char* UnpackerExecutable; // unpacker program name or NULL
    EPackExeType Type;              // archiver type (16bit, 32bit)
    BOOL ExesAreSame;               // true if PackExeFile is used for both pack and unpack
    char* PackExeFile;              // path to the pack program
    char* UnpackExeFile;            // path to the unpack program or NULL
    BOOL Available;                 // runtime only (feature 084): the program was found, see RefreshAvailability()

public:
    CArchiverConfigData()
    {
        Empty();
    }

    ~CArchiverConfigData()
    {
        Destroy();
    }

    void Destroy()
    {
        if (Title != NULL)
            free(Title);
        if (PackExeFile != NULL)
            free(PackExeFile);
        if (UnpackExeFile != NULL)
            free(UnpackExeFile);
        Empty();
    }

    void Empty()
    {
        UID = 0;
        Title = NULL;
        PackerVariable = NULL;
        UnpackerVariable = NULL;
        PackerExecutable = NULL;
        UnpackerExecutable = NULL;
        Type = EXE_END;
        ExesAreSame = FALSE;
        PackExeFile = NULL;
        UnpackExeFile = NULL;
        Available = FALSE;
    }

    BOOL IsValid()
    {
        if (Title == NULL || PackerVariable == NULL || PackerExecutable == NULL ||
            Type >= EXE_END || PackExeFile == NULL ||
            (!ExesAreSame && (UnpackerVariable == NULL || UnpackerExecutable == NULL ||
                              UnpackExeFile == NULL)))
            return FALSE;
        return TRUE;
    }
};

// configuration class
class CArchiverConfig
{
protected:
    TIndirectArray<CArchiverConfigData> Archivers;

public:
    CArchiverConfig(/*BOOL disableDefaultValues*/);
    void InitializeDefaultValues(); // replaces the original constructor call (j.r.)
    BOOL Load(CArchiverConfig& src);

    void DeleteAllArchivers() { Archivers.DestroyMembers(); }

    int AddArchiver();                 // returns the index of the created item or -1 on error
    void AddDefault(int SalamVersion); // adds archivers introduced since SalamVersion; when SalamVersion = -1 adds all of them (default configuration)

    // sets attributes; if something goes wrong, the item is removed from the array, destroyed and FALSE is returned
    BOOL SetArchiver(int index, DWORD uid, const char* title, EPackExeType type, BOOL exesAreSame,
                     const char* packerVariable, const char* unpackerVariable,
                     const char* packerExecutable, const char* unpackerExecutable,
                     const char* packExeFile, const char* unpackExeFile);

    int GetArchiversCount() { return Archivers.Count; } // returns the number of items in the array

    DWORD GetArchiverUID(int index) { return Archivers[index]->UID; }
    const char* GetArchiverTitle(int index) { return Archivers[index]->Title; }
    const char* GetPackerVariable(int index) { return Archivers[index]->PackerVariable; }
    const char* GetUnpackerVariable(int index) { return Archivers[index]->UnpackerVariable; }
    const char* GetPackerExecutable(int index) { return Archivers[index]->PackerExecutable; }
    const char* GetUnpackerExecutable(int index) { return Archivers[index]->UnpackerExecutable; }
    EPackExeType GetArchiverType(int index) { return Archivers[index]->Type; }
    void SetPackerExeFile(int index, const char* filename);
    void SetUnpackerExeFile(int index, const char* filename);
    const char* GetPackerExeFile(int index) { return Archivers[index]->PackExeFile; }
    const char* GetUnpackerExeFile(int index) { return Archivers[index]->UnpackExeFile; }
    const SPackModifyTable* GetPackerConfigTable(int index) { return &PackModifyTable[index]; }
    const SPackBrowseTable* GetUnpackerConfigTable(int index) { return &PackBrowseTable[index]; }
    BOOL ArchiverExesAreSame(int index) { return Archivers[index]->ExesAreSame; }

    // feature 084 (FR-017): looks up the configured programs once (call after the
    // configuration is loaded or changed); an archiver whose program is not found
    // is hidden from the dialogs and its formats are ordinary files
    void RefreshAvailability();
    BOOL IsArchiverAvailable(int index);
    // available and able to list an archive (RAR is browsed by the 7zip plug-in)
    BOOL CanBrowse(int index);
    // feature 089: TRUE when the external archiver 'index' has no list command by design
    // (RAR's console program since feature 084) - it can never show an archive in a panel,
    // whether it is installed or not
    BOOL NeverBrowses(int index);
    BOOL Save(int index, HKEY hKey);
    BOOL Load(HKEY hKey);
};

// Class holding the configuration of archive formats and the association of packers with them.
// Modified direct array that sorts unique strings alphabetically.
class CExtItem
{
public:
    CExtItem() { Ext = NULL; }
    ~CExtItem()
    {
        if (Ext != NULL)
            free(Ext);
    }
    char* GetExt() { return Ext; }
    int GetIndex() { return Index; }
    void Set(char* ext, int index)
    {
        Ext = ext;
        Index = index;
    }

protected:
    char* Ext;
    int Index;
};

class CStringArray : public TDirectArray<CExtItem>
{
public:
    CStringArray() : TDirectArray<CExtItem>(2, 3) {}

    BOOL SIns(CExtItem& item)
    {
        if (Count == 0)
        {
            Add(item);
            return TRUE;
        }
        int i = 0;
        while (i < Count && strcmp(At(i).GetExt(), item.GetExt()) > 0)
            i++;
        if (i == Count)
            Add(item);
        else if (!strcmp(At(i).GetExt(), item.GetExt()))
            return FALSE;
        else
            Insert(i, item);
        return TRUE;
    }
};

// data item
class CPackerFormatConfigData
{
public:
    char* Ext;         // list of extensions the archive can have
    BOOL UsePacker;    // true if PackerIndex is valid (we can also pack)
    int PackerIndex;   // reference to the packer table
    int UnpackerIndex; // reference to the unpacker table

    BOOL OldType; // indicates old data (version < 6) - assumes internal ZIP+TAR+PAK?

public:
    CPackerFormatConfigData()
    {
        Empty();
    }

    ~CPackerFormatConfigData()
    {
        Destroy();
    }

    void Destroy()
    {
        if (Ext != NULL)
            free(Ext);
        Empty();
    }

    void Empty()
    {
        OldType = FALSE;
        Ext = NULL;
        UsePacker = FALSE;
        PackerIndex = 500;
        UnpackerIndex = 500;
    }

    BOOL IsValid()
    {
        if (Ext == NULL || UnpackerIndex == 500 || UsePacker && PackerIndex == 500)
            return FALSE;
        return TRUE;
    }
};

// configuration class
class CPackerFormatConfig
{
protected:
    TIndirectArray<CPackerFormatConfigData> Formats;
    CStringArray Extensions[256];

public:
    CPackerFormatConfig(/*BOOL disableDefaultValues*/);
    void InitializeDefaultValues(); // replaces the original constructor call (j.r.)
    BOOL Load(CPackerFormatConfig& src);

    void DeleteAllFormats() { Formats.DestroyMembers(); }

    int AddFormat();                   // returns the index of the created item or -1 on error
    void AddDefault(int SalamVersion); // adds archivers introduced since SalamVersion; when SalamVersion = -1 adds all of them (default configuration)

    // sets attributes; if something goes wrong, the item is removed from the array, destroyed and FALSE is returned
    BOOL SetFormat(int index, const char* ext, BOOL usePacker,
                   const int packerIndex, const int unpackerIndex, BOOL old);
    void SetOldType(int index, BOOL old) { Formats[index]->OldType = old; }
    void SetUnpackerIndex(int index, int unpackerIndex) { Formats[index]->UnpackerIndex = unpackerIndex; }
    void SetUsePacker(int index, BOOL usePacker) { Formats[index]->UsePacker = usePacker; }
    void SetPackerIndex(int index, int packerIndex) { Formats[index]->PackerIndex = packerIndex; }

    // creates search data; if anything goes wrong, it returns false and may also provide the error line and column
    BOOL BuildArray(int* line = NULL, int* column = NULL);

    // archiveNameLen serves only as an optimization; if it is -1, the function measures the string itself
    int PackIsArchive(const char* archiveName, int archiveNameLen = -1);

    int GetFormatsCount() { return Formats.Count; } // returns the number of items in the array

    //    BOOL SwapFormats(int index1, int index2);         // swaps two items in the array
    BOOL MoveFormat(int srcIndex, int dstIndex); // moves the item
    void DeleteFormat(int index);

    int GetUnpackerIndex(int index) { return Formats[index]->UnpackerIndex; }
    BOOL GetUsePacker(int index) { return Formats[index]->UsePacker; } // the stored setting
    // feature 084: packing is possible right now - the stored setting and, for an
    // external packer, its program was found (use this one outside the configuration)
    BOOL CanPack(int index);
    int GetPackerIndex(int index) { return Formats[index]->PackerIndex; }
    const char* GetExt(int index) { return Formats[index]->Ext; }
    BOOL GetOldType(int index) { return Formats[index]->OldType; }

    BOOL Save(int index, HKEY hKey);
    BOOL Load(HKEY hKey);
};

// ****************************************************************************
// Running an external archiver (feature 084, contract
// specs/084-archiver-cleanup/contracts/archiver-launch.md)
//
// The archiver is the process that is created - no helper program. It runs in
// a job object that kills it (and anything it started) when the job handle is
// closed, so Cancel and the end of Tandem Commander both stop it.

// result of one run
enum EPackRunResult
{
    PACKRUN_EXITED,    // the archiver ran and ended; the exit code is valid
    PACKRUN_CANCELLED, // the user pressed Cancel; the archiver was stopped
    PACKRUN_FAILED     // it could not be started or waited for; already reported
};

// growable buffer for the captured stdout/stderr of a listing run
class CPackOutput
{
public:
    char* Data;
    size_t Len;
    size_t Cap;

    CPackOutput()
    {
        Data = NULL;
        Len = 0;
        Cap = 0;
    }
    ~CPackOutput()
    {
        if (Data != NULL)
            free(Data);
    }
    // FALSE when out of memory or the output exceeds PACK_OUTPUT_MAXLEN
    BOOL Append(const char* data, size_t len);
};

// a listing larger than this is refused (no archive listing is anywhere near)
#define PACK_OUTPUT_MAXLEN ((size_t)512 * 1024 * 1024)

// Runs 'cmdLine' (UTF-8) in 'currentDir'. With 'output' != NULL it is a
// listing run: hidden console, stdin = NUL, stdout+stderr captured into
// 'output'; otherwise the archiver's console starts minimized and is restored
// after PackWinTimeout so the user can answer a question. While it runs, the
// main window is disabled and a wait window with a Cancel button is shown (for
// a listing only when it takes longer than half a second).
// 'mark' (feature 557, may be NULL) gives what the program writes the mark of the archive while the wait window is shown
EPackRunResult PackRunArchiver(HWND parent, const char* cmdLine, const char* currentDir,
                               CPackOutput* output, DWORD* exitCode, class CArchiveMarkRun* mark = NULL);

void PackAnswerThread(void (*body)(void*), void* param); // feature 559: for CSalAnswering, runs the body of its thread
BOOL IsPathOnServer(const char* path);
UINT GetDriveTypeNotAsking(const char* path); // MyGetDriveType, a path on a server is DRIVE_REMOTE and the server is not asked

// feature 559: while it exists, the calls of this thread to a disk or a server that take longer than a moment are waited for with a window that has
// Cancel (src/common/salanswer.h); 'path' is shown in it
class CPackAnswering
{
public:
    CPackAnswering(const char* path);

private:
    CSalHeapString Path;
    CSalAnswering Answering;
};

// the same for a function that anybody calls: nothing when the calls go through a scope already or this is not the main thread. With 'other' it is for
// many calls: only when 'path' or 'other' (NULL = none) is on a server
class CPackAnsweringHere
{
public:
    CPackAnsweringHere(const char* path);
    CPackAnsweringHere(const char* path, const char* other);

private:
    std::optional<CPackAnswering> Answering;
};

// reports a non-zero exit code through the error table (or as a plain number)
// and returns the error handler's result
BOOL PackReportExitCode(HWND parent, const char* cmdLine, DWORD exitCode,
                        TPackErrorTable* const errorTable);

// the program part of a command line (first token, quotes removed)
void PackGetProgramName(const char* cmdLine, char* program, int programSize);

// TRUE when the last PackExecute() returned FALSE because the user cancelled it
// (the callers then show no error; packing reports the archive may be incomplete)
extern BOOL PackLastRunCancelled;

// ****************************************************************************
// Variables
//

struct CExecuteItem;
extern CExecuteItem ArgsCustomPackers[];
extern CExecuteItem CmdCustomPackers[];

extern CPackerFormatConfig PackerFormatConfig;
extern CArchiverConfig ArchiverConfig;

extern const TPackErrorTable RARErrors;
extern const TPackErrorTable SevenZipErrors;
extern BOOL (*PackErrorHandlerPtr)(HWND parent, const WORD errNum, ...);

// feature 184: a name for an external archiver's list file, whole or not at all (pack1.cpp)
BOOL PackListName(const char* name, int listEnc, char* out, int outSize);
// feature 526: reports a name PackListName refused; 'err' is GetLastError() after it. Returns what
// the error handler returns
BOOL PackListNameError(HWND parent, const char* name, DWORD err);
extern const SPackFormat PackFormat[];

// ****************************************************************************
// Functions
//

// setting error handling
void PackSetErrorHandler(BOOL (*handler)(HWND parent, const WORD errNum, ...));

// feature 097: the length of an archive's full name against what its handler takes
// (SalArchiveNameFitsHandler in salplugver.h). 'builtForVersion' is the interface version of
// the plug-in that handles the archive or SAL_ARCHIVE_HANDLER_EXTERNAL. Returns TRUE when the
// name may be handed over; otherwise shows "The path specified is too long." and returns FALSE.
BOOL PackArchiveNameFitsHandler(HWND parent, const char* archiveFileName, int builtForVersion);
// feature 524: the name rule of an external archiver ('archiverUID' = ARC_UID_*, 0 = not known by
// name): 7-Zip takes Windows' limit, every other one 259 UTF-16 units (SalExternalArchiveNameFits);
// otherwise shows "The path specified is too long." and returns FALSE
BOOL PackExternalArchiveNameFits(HWND parent, const char* archiveFileName, int archiverUID);
// feature 542: FALSE (after the message that names 'path') when an external archiver would read 'path' - the
// archive, the source or working folder, a packed item - as another one ('twin.' as 'twin')
BOOL PackExternalPathIsExact(HWND parent, const char* path);
// feature 524: TRUE when whoever lists and unpacks 'archiveFileName' takes the name (an external
// archiver by what it takes, a plug-in by its interface version); 'isArchive' gets FALSE (and TRUE
// is returned) when no one handles it. No message.
BOOL PackArchiveNameFitsUnpacker(const char* archiveFileName, BOOL* isArchive);
// feature 524: TRUE when 'archiveFileName' is unpacked by an external archiver - the target folder may
// then be as long as Windows allows (PackUniversalUncompress checks it by what the archiver takes); a
// plug-in keeps the target limit of its interface (MAX_PATH bytes)
BOOL PackUnpackerTakesLongTarget(const char* archiveFileName);

// feature 524 (review 3): may the Pack archive name for packer 'index' of 'config' be longer than
// MAX_PATH bytes? An external archiver: yes (PackCompress checks the name by what it takes); a plug-in:
// yes unless it is loaded and built for an interface older than 107 (097: spl_arc.h hands a plug-in
// archive names of SAL_MAX_PATH_UTF8 bytes) - a plug-in not loaded yet is checked again at the call
// (CPluginData::PackToArchive, PackArchiveNameFitsHandler)
class CPackerConfig;
BOOL PackPackerTakesLongName(CPackerConfig* config, int index);
// feature 524: TRUE when the expanded command line fits Windows' 32,767 UTF-16 units; otherwise
// reports IDS_PACKERR_CMDLNLEN through the error handler and returns FALSE
BOOL PackCmdLineFits(HWND parent, const char* cmdLine);
// feature 524: the archiver's working folder (SalFitWorkingDirU8: the folder, its short form, with
// 'allowAncestor' the deepest folder above that fits) into 'out'; otherwise shows "The path
// specified is too long." and returns FALSE
BOOL PackFitWorkingDir(HWND parent, const char* folder, char* out, int outSize, BOOL allowAncestor);
// feature 098: TRUE when 'text' (a source folder or a path inside an archive for an external
// archiver) plus 'extra' characters fits the longest path Windows opens (feature 525: in UTF-16
// units; was MAX_PATH bytes), so SAL_MAX_PATH_UTF8 bytes hold it; otherwise shows "The path
// specified is too long." (as PackArchiveNameFitsHandler) and returns FALSE - refused, never cut
BOOL PackPathFitsLongest(HWND parent, const char* text, int extra);
// feature 528: an external archiver takes the path inside an archive of the old limit (below MAX_PATH bytes);
// a longer one - an archive listed by a plug-in with long paths, changed by an external program - is
// refused with the same message before the archive is touched
BOOL PackExternalInnerPathFits(HWND parent, const char* pathInArchive);
// feature 528: TRUE when whoever lists 'archiveFileName' takes the path 'pathInArchive' (below MAX_PATH bytes
// everyone; a longer one only a plug-in that declared long paths - it is loaded for the question). No message.
BOOL PackInnerPathFitsUnpacker(const char* archiveFileName, const char* pathInArchive);
// feature 160 / 528: may the packer of 'archive' get this name and the path 'archiveRoot' inside it? With the
// message when not; asked BEFORE anything is done to the archive (fileswna.cpp)
BOOL ArchiveNameFitsPacker160(HWND parent, const char* archive, const char* archiveRoot);
// who lists and unpacks the archive 'archiveFileName' (by its extension): returns the value for
// SalArchiveNameFitsHandler - the interface version of the plug-in (the plug-in is loaded for it;
// 0 when it cannot be loaded) or SAL_ARCHIVE_HANDLER_EXTERNAL; 'isArchive' gets FALSE (and the
// result is 0) when the name is not a known archive or has no usable handler
int PackGetUnpackerVersion(const char* archiveFileName, BOOL* isArchive);

// determine the contents of the archive
BOOL PackList(CFilesWindow* panel, const char* archiveFileName, CSalamanderDirectory& dir,
              CPluginDataInterfaceAbstract*& pluginData, CPluginData*& plugin);

// extract the selected files from the archive (calls UniversalUncompress)
BOOL PackUncompress(HWND parent, CFilesWindow* panel, const char* archiveFileName,
                    CPluginDataInterfaceAbstract* pluginData,
                    const char* targetDir, const char* archiveRoot,
                    SalEnumSelection nextName, void* param);

// universal archive extraction (for unpacking the entire archive)
BOOL PackUniversalUncompress(HWND parent, const char* command, TPackErrorTable* const errorTable,
                             const char* initDir, BOOL expandInitDir, CFilesWindow* panel,
                             const BOOL supportLongNames, const char* archiveFileName,
                             const char* targetDir, const char* archiveRoot,
                             SalEnumSelection nextName, void* param, BOOL needANSIListFile,
                             BOOL ownCommand = FALSE, // feature 524: TRUE = the program's own command (every path absolute)
                             class CArchiveMarkRun* mark = NULL); // feature 557: gives the files the mark of the archive

// extract a single file from the archive (for viewer)
BOOL PackUnpackOneFile(CFilesWindow* panel, const char* archiveFileName,
                       CPluginDataInterfaceAbstract* pluginData, const char* nameInArchive,
                       CFileData* fileData, const char* targetPath, const char* newFileName,
                       BOOL* renamingNotSupported);

// pack the selected files into the archive (calls UniversalCompress)
BOOL PackCompress(HWND parent, CFilesWindow* panel, const char* archiveFileName,
                  const char* archiveRoot, BOOL move, const char* sourceDir,
                  SalEnumSelection2 nextName, void* param);

// universal archive packing (for creating a new archive)
BOOL PackUniversalCompress(HWND parent, const char* command, TPackErrorTable* const errorTable,
                           const char* initDir, BOOL expandInitDir, const BOOL supportLongNames,
                           const char* archiveFileName, const char* sourceDir,
                           const char* archiveRoot, SalEnumSelection2 nextName,
                           void* param, BOOL needANSIListFile);

// delete the selected files from the archive
BOOL PackDelFromArc(HWND parent, CFilesWindow* panel, const char* archiveFileName,
                    CPluginDataInterfaceAbstract* pluginData,
                    const char* archiveRoot, SalEnumSelection nextName,
                    void* param);

// automatic configuration of packers
void PackAutoconfig(HWND parent);

// feature 084: one-time migration of the archiver configuration to version 106
// (removes what refers to the removed archivers; see packers.cpp)
void PackMigrateArchiversTo106();

// feature 561: converts the variables with short (8.3) names in the loaded commands of external
// archivers (salarcdosvar.h); TRUE = a command changed, so the settings are to be saved
BOOL PackConvertDosVariables();
extern BOOL PackDosVariablesConverted; // TRUE = the settings read at the start held such a command

// runs the external program cmdLine and interprets the return code according to errorTable
BOOL PackExecute(HWND parent, char* cmdLine, const char* currentDir, TPackErrorTable* const errorTable,
                 class CArchiveMarkRun* mark = NULL);

// callback for enumeration by mask (used to extract all files matching the mask)
const char* WINAPI PackEnumMask(HWND parent, int enumFiles, BOOL* isDir, CQuadWord* size,
                                const CFileData** fileData, void* param, int* errorOccured);

// performs variable substitution in the command line string
BOOL PackExpandCmdLine(const char* archiveName, const char* tgtDir, const char* lstName,
                       const char* extName, const char* varText, char* buffer,
                       const int bufferLen);

// performs variable substitution in the current directory string
BOOL PackExpandInitDir(const char* archiveName, const char* srcDir, const char* tgtDir,
                       const char* varText, char* buffer, const int bufferLen);

// default error handling function - only does TRACE_E
BOOL EmptyErrorHandler(HWND parent, const WORD err, ...);

// parser of the 7-Zip technical listing (7z l -slt), see src/common/sal7zlist.h
BOOL Pack7zList(const char* archiveFileName, const char* output, size_t outputLen,
                CSalamanderDirectory& dir);
