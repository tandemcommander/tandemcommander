// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// feature 282: the storage of a built new name (bytes incl. the terminator) and the longest full name
// of an item - the UTF-8 (WTF-8) form of the longest path the file system accepts (32,767 UTF-16
// units, 3 bytes each). A name was built into char[MAX_PATH]: 259 bytes - 90 CJK letters did not fit.
#define REN_MAX_NAME SAL_MAX_PATH_UTF8
// review 1 of 282: the bytes alone do not bound a path - 98,301 ASCII letters fit them; a new path
// is judged by RenNameFitsPath in UTF-16 units against the long form (feature 529: 32,766 units less
// the prefix of its start, salpathfits.h). A longer new name is refused before anything is made on
// disk (folders were).
// feature 529: a pattern of New name / Search for / Replace with: up to 32,767 UTF-16 units (a pattern in
// relative-path mode can name a whole path); its bytes. The fields took 519 / 519 / 259 bytes.
#define REN_MAX_PATTERN_UNITS 32767
#define REN_MAX_PATTERN SAL_MAX_PATH_UTF8
// the limits older versions read a stored pattern with (bytes incl. the terminator) - a longer one is
// stored under a registry name of its own (contracts/registry-values.md of 529, standing rule 525)
#define REN_OLD_NEWNAME_SIZE (2 * MAX_PATH)
#define REN_OLD_SEARCHFOR_SIZE (2 * MAX_PATH)
#define REN_OLD_REPLACEWITH_SIZE MAX_PATH

struct CSourceFile
{
    char* FullName;        // allocated file name (with full path)
    char* Name;            // pointer within FullName after the last backslash or to the start of FullName
    char* Ext;             // for files: pointer in Name after the first dot from the right (except a dot at
                           // the start of the name) or to the end of Name if there is no extension;
                           // for directories: pointer to the end of Name (directories have no extensions)
    CQuadWord Size;        // file size in bytes
    DWORD Attr;            // file attributes - ORed FILE_ATTRIBUTE_XXX constants
    FILETIME LastWrite;    // time of the last write to the file (UTC-based time)
    unsigned NameLen : 29; // length of the FullName string (strlen(FullName)); feature 282: up to
                           // REN_MAX_NAME - 1 (15 bits held 32,767 - less than the longest UTF-8 path)
    unsigned IsDir : 1;
    // unsigned Delete:	1; // the destructor should call free(FullName);
    unsigned State : 1; // 0 -- file not renamed (error, cancel, undo)
                        // 1 -- successfully renamed

    CSourceFile(const CFileData* fileData, const char* path, int pathLen, BOOL isDir);
    CSourceFile(CSourceFile* orig);
    CSourceFile(CSourceFile* orig, const char* newName);
    // 'fd' comes from the W enumeration, 'fileName' is fd.cFileName converted to UTF-8
    // feature 388: 'isDir' for a directory link listed as an item (no extension, a folder row)
    CSourceFile(WIN32_FIND_DATAW& fd, const char* fileName, const char* path, int pathLen, BOOL isDir = FALSE);
    ~CSourceFile();
    CSourceFile* SetName(const char* name);
};

enum CChangeCase
{
    ccDontChange,
    ccLower,
    ccUpper,
    ccMixed,
    ccStripDia
};

enum CRenameSpec
{
    rsFileName,
    rsRelativePath,
    rsFullPath
};

// feature 529: ~295 KB - lives in the global LastOptions and in the heap dialog, never on a stack
struct CRenamerOptions
{
    char NewName[REN_MAX_PATTERN];
    char SearchFor[REN_MAX_PATTERN];
    char ReplaceWith[REN_MAX_PATTERN];
    BOOL CaseSensitive;
    BOOL WholeWords;
    BOOL Global;
    BOOL RegExp;
    BOOL ExcludeExt;
    CChangeCase FileCase;
    CChangeCase ExtCase;
    BOOL IncludePath;
    CRenameSpec Spec;

    CRenamerOptions() { Reset(FALSE); }
    void Reset(BOOL soft);
    BOOL Load(HKEY regKey, CSalamanderRegistryAbstract* registry);
    BOOL Save(HKEY regKey, CSalamanderRegistryAbstract* registry);
};

// ****************************************************************************

extern const char* VarOriginalName;
extern const char* VarDrive;
extern const char* VarPath;
extern const char* VarRelativePath;
extern const char* VarName;
extern const char* VarNamePart;
extern const char* VarExtPart;
extern const char* VarSize;
extern const char* VarTime;
extern const char* VarDate;
extern const char* VarCounter;

class CRenamer;

struct CExecuteNewNameParam
{
    CRenameSpec Spec;
    const CSourceFile* File;
    int Counter;
    int RootLen;
};

extern CVarString::CVariableEntry NewNameVariables[];

enum CRenamerErrorType
{
    retGenericError,
    retNewName,
    retBMSearch,
    retRegExp,
    retReplacePattern
};

// ****************************************************************************

class CRenamer
{
protected:
    const char* Root; // feature 529: the dialog's Root (REN_MAX_NAME bytes; it was char[MAX_PATH])
    int& RootLen;

    // information about the last error
    int Error, ErrorPos1, ErrorPos2;
    CRenamerErrorType ErrorType;

    CRenameSpec Spec;
    CVarString NewName;
    CChangeCase FileCase;
    CChangeCase ExtCase;
    BOOL IncludePath;

    BOOL Substitute;
    CSalamanderBMSearchData* BMSearch;
    CRegExpAbstract* RegExp;
    int ExecError;     // feature 529: see GetExecError
    char* ReplaceWith; // feature 529: on the heap (CRenamer lives on the stack of BuildScript; it was MAX_PATH)
    int ReplaceWithLen;
    BOOL UseRegExp;
    BOOL WholeWords;
    BOOL Global;
    BOOL ExcludeExt;
    // feature 210: a case-insensitive search runs case-sensitively over a copy of the name folded by
    // characters (salu8fold.h) - the code-page fold of the bytes matched another letter
    BOOL FoldSearch;        // Boyer-Moore: the pattern and the name folded
    BOOL FoldRegex;         // regular expression: their non-ASCII characters folded
    const char* ExecSource; // RESubst: the name whose folded copy the expression runs over,
    const char* ExecFolded; // and that copy (the subexpressions are copied from the name)

public:
    CRenamer(const char* root, int& rootLen);
    ~CRenamer();

    BOOL IsGood() { return Error == 0; }
    void GetError(int& error, int& errorPos1, int& errorPos2,
                  CRenamerErrorType& errorType)
    {
        error = Error;
        errorPos1 = ErrorPos1;
        errorPos2 = ErrorPos2;
        errorType = ErrorType;
    }

    BOOL SetOptions(CRenamerOptions* options);

    // feature 529: the message of the last Rename that failed because of an error other than "too
    // large" (a regular expression that could not finish); 0 = none
    int GetExecError() { return ExecError; }

    // builds the new name into 'newName' ('newNameSize' bytes, REN_MAX_NAME as a rule); -1 when it
    // does not fit (never cut) or on an error
    int Rename(CSourceFile* file, int counter, char* newName, int newNameSize,
               char** newPart);

protected:
    int BMSearchForward(const char* string, int length, int offset);
    int BMSubst(const char* source, int len, char* dest, int max);
    BOOL ValidetaReplacePattern(); // must be called before SafeSubst, but only after RegCompile
    int SafeSubst(char* dest, int max, int& pos);
    int RESubst(const char* source, int len, char* dest, int max);
};

int ChangeCase(CChangeCase change, char* dst, int dstSize, const char* src,
               const char* start, const char* end);

// feature 282 (review 1): does the new name 'name' ('nameLen' bytes, without the folder part the
// mode puts before it - the item's folder, Root + '\', or nothing) fit the long form of a
// path (SAL_EXTENDED_PATH_MAX_UNITS less the prefix of its start, UTF-16 units; feature 529)?
BOOL RenNameFitsPath(CRenameSpec spec, const CSourceFile* file, const char* root, int rootLen,
                     const char* name, int nameLen);
