// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "spl_base.h"
#include "spl_com.h"
#include "spl_crypt.h"
#include "spl_bzip2.h"
#include "../../common/salexactpath.h" // feature 545: names Windows reads as other ones
#include "splunicode.h"
#include "splloadstru8.h" // feature 130: SplLoadStrU8, SplLegacyToU8

#include "array2.h"

#include "typecons.h"
#include "chicon.h"

// since plugin interface 104 every path crossing the Salamander interface is
// UTF-8 and may be a long path (up to 32767 UTF-16 units); see
// doc\plugin-vnext-migration.md
#define U8_MAX_PATH (3 * 32767 + 1) // full path in UTF-8

#include "../../common/salzippwd.h" // feature 094: the byte forms of a typed password
#define U8_MAX_NAME (3 * MAX_PATH)  // single name component in UTF-8
#define MAX_LONG_PATH_CHARS 32767   // OS limit of a path in UTF-16 units

// UTF-8 -> W wrappers for the file APIs we call ourselves (splunicode.h)
HANDLE CreateFileU8(const char* fileName, DWORD access, DWORD share,
                    LPSECURITY_ATTRIBUTES security, DWORD creation,
                    DWORD attributes, HANDLE templateFile);
BOOL DeleteFileU8(const char* fileName);
BOOL MoveFileU8(const char* oldName, const char* newName);
BOOL SetFileAttributesU8(const char* fileName, DWORD attrs);
BOOL RemoveDirectoryU8(const char* path);
BOOL SetCurrentDirectoryU8(const char* path);
HANDLE FindFirstFileU8(const char* path, WIN32_FIND_DATAW* data);
HINSTANCE LoadLibraryExU8(const char* fileName, DWORD flags);
UINT ExtractIconExU8(const char* fileName, int index, HICON* iconLarge, HICON* iconSmall); // 545
// module file name in UTF-8 (the plugin's own directory)
DWORD GetModuleFileNameU8(HMODULE module, char* buf, DWORD bufSize);
// UTF-16 name from WIN32_FIND_DATAW converted to UTF-8; returns FALSE on failure
BOOL FindDataNameU8(const WIN32_FIND_DATAW* data, char* buf, int bufSize);
// UTF-8 <-> dialog item text (paths must not go through the A text APIs)
BOOL SetDlgItemTextU8(HWND dlg, int item, const char* text);
int GetDlgItemTextU8(HWND dlg, int item, char* buf, int bufSize);
// UTF-8 -> OEM code page (names stored in the SFX header); FALSE on failure
BOOL U8ToOem(const char* u8, char* oem, int oemSize);

extern CSalamanderGeneralAbstract* SalamanderGeneral;
extern CSalamanderSafeFileAbstract* SalamanderSafeFile;
extern CSalamanderCryptAbstract* SalamanderCrypt;
extern CSalamanderBZIP2Abstract* SalamanderBZIP2;

// interface providing customized Windows controls used in Salamander
extern CSalamanderGUIAbstract* SalamanderGUI;

#define SizeOf(x) (sizeof(x) / sizeof(x[0]))

#define INIT_CRC 0L

// used in CFileData.PluginData
class CZIPFileData
{
public:
    CZIPFileData(QWORD qwPackedSize, int nItem, BOOL bUnix) : PackedSize(qwPackedSize), ItemNumber(nItem), Unix(bUnix) {}

    QWORD PackedSize;
    int ItemNumber; // # of item in Cetral Directory, not offset
    BOOL Unix;
};

struct CExtInfo
{
    LPTSTR Name;
    int ItemNumber; // # of item in Cetral Directory, not offset
    bool IsDir;

    CExtInfo(LPCTSTR pName, bool isDir, int nItem);
    ~CExtInfo();
};

// Present config version (Config.Version)
#define CURRENT_CONFIG_VERSION 3

#define CLR_ASK 0
#define CLR_REPLACE 1
#define CLR_PRESERVE 2

#define EM_ZIP20 0
#define EM_AES128 1
#define EM_AES256 2

struct CConfiguration
{
    int Level;                         // Compression level
    int EncryptMethod;                 // EM_ZIP20/EM_AES128/EM_AES256
    bool NoEmptyDirs;                  //don't add empty directories to zip
    bool BackupZip;                    //create temporary backup of zip before
                                       //any modification of it
    bool ShowExOptions;                //display exteded pack options dialog
    bool TimeToNewestFile;             //set zip file time to the newest file time
    char VolSizeCache[5][MAX_VOL_STR]; //volume sizes
    unsigned VolSizeUnits[5];          //MB if nozero
                                       //KB if zero
    bool LastUsedAuto;                 //automatic volume size last used
    bool AutoExpandMV;                 //automatically expand multi-volume archives
                                       //on non-removable disks
    int Version;                       //config version (0 - default; 1 - beta 3; 2 - beta 4)
    char DefSfxFile[MAX_PATH];         //default sfx package
    char LastExportPath[MAX_PATH];     //default path to export sfx settings to
    int CurSalamanderVersion;          //current version of Altap Salamnder
    int ChangeLangReaction;            //viz CLR_xxx
    BOOL WinZipNames;                  // winzip compatible multi-volume archive names

    // Custom columns:
    BOOL ListInfoPackedSize;          // Show custom column Packed Size
    DWORD ColumnPackedSizeWidth;      // LO/HI-WORD: left/right panel: Width for Packed Size column
    DWORD ColumnPackedSizeFixedWidth; // LO/HI-WORD: left/right panel: FixedWidth for Packed Size column
};

//pack action
#define PA_NORMAL 0      //just add files to an archive
#define PA_SELFEXTRACT 1 //create self extracting archive
#define PA_MULTIVOL 2    //create multi-volume archive

//#define MAX_PACKED_SFXSETTINGS (sizeof(CSfxSettings) + 10 * sizeof(DWORD))

struct CExtendedOptions
{
    char Action;
    __INT64 VolumeSize; // -1 means automatic size
    bool SeqNames;
    bool Encrypt;
    WCHAR Password[MAX_PASSWORD]; // feature 094: the typed text; byte form: CZipPack::PackPassword
    //for self extractor
    CSfxSettings SfxSettings;
    char About[SE_MAX_ABOUT];
    CIcon* Icons;
    int IconsCount;

    CExtendedOptions()
    {
        Action = PA_NORMAL;
        VolumeSize = 0;
        SeqNames = false;
        Encrypt = false;
        *Password = 0;
        *About = 0;
        Icons = NULL;
        IconsCount = 0;
    }
    ~CExtendedOptions()
    {
        SecureZeroMemory(Password, sizeof(Password)); // feature 094
    }
    CExtendedOptions& operator=(const CExtendedOptions& origin)
    {
        Action = origin.Action;
        VolumeSize = origin.VolumeSize;
        SeqNames = origin.SeqNames;
        Encrypt = origin.Encrypt;
        wcscpy(Password, origin.Password);
        SfxSettings = origin.SfxSettings;
        strcpy(About, origin.About);
        Icons = origin.Icons;
        IconsCount = origin.IconsCount;
        return *this;
    }
};

// feature 131: room (with the terminator) for the translated prefix of a progress line ("adding: ",
// "extracting: ") in front of the name
#define PROGRESS_PREFIX_SIZE 128

#define MAX_FAVNAME 50 // a favourite's name has at most MAX_FAVNAME - 1 UTF-16 units (the limit of the edit line)
// feature 131: the name is UTF-8 from the dialog to the configuration and back (it was code page in
// the session it was typed in and UTF-8 after a restart); 3 bytes for each UTF-16 unit
#define MAX_FAVNAME_U8 (3 * (MAX_FAVNAME - 1) + 1)

struct CFavoriteSfx
{
    char Name[MAX_FAVNAME_U8]; // UTF-8
    CSfxSettings Settings;
};

struct CFile
{
    HANDLE File;
    QWORD Size;
    QWORD FilePointer;
    QWORD RealFilePointer;
    char* FileName;
    int Flags;
    char* OutputBuffer;
    unsigned BufferPosition;
    char* InputBuffer;
    // unsigned  InputPosition;
    unsigned BigFile : 1; // the file can be larger than 4GB
};

class CZipCommon
{
public:
    CFile* ZipFile; //zip file hanndle
    char* ZipName;  //name of zip file, UTF-8, U8_MAX_PATH bytes (heap - long paths)
    const char* ZipRoot;
    int RootLen; //length of ZipRoot
    bool ZeroZip;
    QWORD EOCentrDirOffs;           //offset of end of central directory record
    QWORD Zip64EOCentrDirOffs;      //offset of zip 64 end of central directory record
    CEOCentrDirRecordEx EOCentrDir; //end of central directory record
    QWORD CentrDirSize;
    QWORD CentrDirOffs;
    int CentrDirStartDisk; //jen pro list a extract
                           // number of the disk with the start of the central directory
    bool Zip64;
    QWORD ExtraBytes;
    CSalamanderForOperationsAbstract* Salamander;
    int ErrorID;
    CQuadWord MatchedTotalSize; //total uncopressed size of all files
                                //that are about to be extracted
    CQuadWord ProgressTotalSize;
    bool Fatal;
    bool UserBreak;
    char OriginalCurrentDir[U8_MAX_NAME + 1]; // UTF-8; the current directory is limited to MAX_PATH chars by the OS
    bool Extract;
    //bool                MenuSfx;//this is set when creating self extracting archive from menu
    char* Comment;

    //multi-volume archives
    bool Removable;
    bool MultiVol;
    int DiskNum;
    unsigned CHDiskFlags;
    CConfiguration Config;

    BOOL Unix; // at least one file has the HS_UNIX flag

    // AES Encryption
    CSalAES AESContext;
    BOOL AESContextValid; // is it necessary to call fcrypt_end?

    TIndirectArray2<char>* ArchiveVolumes;

    CZipCommon(const char* zipName, const char* zipRoot,
               CSalamanderForOperationsAbstract* salamander,
               TIndirectArray2<char>* archiveVolumes);

    ~CZipCommon();

    int CheckZip();

    //file IO
    int Read(CFile* file, void* buffer, unsigned bytesToRead,
             unsigned* bytesRead, bool* skipAll);
    int Write(CFile* file, const void* buffer, unsigned bytesToWrite, bool* skipAll);
    int Flush(CFile* file, const void* buffer, unsigned bytesToWrite, bool* skipAll);
    // if 'useReadCache' is TRUE, InputBuffer is allocated inside 'file'
    int CreateCFile(CFile** file, LPCTSTR fileName, unsigned int access,
                    unsigned int share, unsigned int creation, unsigned int attributes,
                    int flags, bool* skipAll, bool bigFile, bool useReadCache);

    int CloseCFile(CFile* file);

    int ProcessError(int errorID, int lastError, const char* fileName,
                     int flags, bool* skipAll, char* extText = NULL);

    //zip processing functions
    int CheckZipFormat();
    int FindEOCentrDirSig(BOOL* success);
    int FindZip64EOCentrDirLocator();
    int CheckForExtraBytes();
    int ReadCentralHeader(CFileHeader* fileHeader, LPQWORD offset, unsigned int* size);
    void ProcessHeader(CFileHeader* fileHeader, CFileInfo* fileInfo);
    bool IsDirByHeader(CFileHeader* fileHeader);
    // feature 481: the stored name -> UTF-8 -> made safe (SalZipCleanMemberName: no "." / ".." component,
    // no trailing dot, no device name); the name the panel shows and every operation uses.
    // 'outputName' must hold ZIP_NAME_BUFFER_SIZE bytes. Sets FILE_ATTRIBUTE_DIRECTORY for "dir/".
    int ProcessName(CFileHeader* fileHeader, char* outputName);
    int ReadLocalHeader(CLocalFileHeader* fileHeader, QWORD offset);
    void ProcessLocalHeader(CLocalFileHeader* fileHeader,
                            CFileInfo* fileInfo, CAESExtraField* aesExtraField);
    void SplitPath(char** path, char** name, const char* pathToSplit);
    void QuickSortHeaders(int left, int right, TIndirectArray2<CFileInfo>& headers);
    int EnumFiles(TIndirectArray2<CExtInfo>& namesArray, int& dirs, SalEnumSelection next, void* param);
    int MatchFiles(TIndirectArray2<CFileInfo>& files, TIndirectArray2<CExtInfo>& namesArray, int dirs, char* centrDir);
    /*HWND GetParent()
    {
      HWND parent = Salamander->ProgressGetHWND();
      return parent ? parent : SalamanderGeneral->GetMainWindowHWND();
    }*/
    void DetectRemovable();
    int TestIfExist(const char* name);

#ifndef SSZIP
    int ChangeDisk();
    void FindLastFile(char* lastFile);
#else  //SSZIP
    int ChangeDisk()
    {
        TRACE_E("ChangeDisk() - dummy, tato funkce by nemnela byt nikdy volana");
        return -1;
    }
    void FindLastFile(char* lastFile)
    {
        TRACE_E("FindLastFile() - dummy, tato funkce by nemnela byt nikdy volana");
        *lastFile = 0;
    }
#endif //SSZIP
};

struct CSfxLang
{
    char FileName[MAX_PATH];
    DWORD LangID;
    char* DlgTitle;
    char* DlgText;
    char* AboutLicenced;
    char* ButtonText;
    char* Vendor;
    char* WWW;

    CSfxLang() { DlgTitle = NULL; }
    ~CSfxLang()
    {
        if (DlgTitle)
            free(DlgTitle);
    }
};

extern const CExtendedOptions DefOptions;

extern HINSTANCE DLLInstance; // handle of the SPL - language-independent resources
extern HINSTANCE HLanguage;   // handle of the SLG - language-dependent resources

extern const CConfiguration DefConfig;
extern CConfiguration Config;

WCHAR* LoadStrW(int resID);
// feature 130: the text as UTF-8 - for a template that meets a file name or another UTF-8 text
// (then every other piece of the sentence and its sink must be UTF-8 too)
const char* LoadStrU8(int resID);
// feature 546: a text of the program that is STORED with the user's texts kept in the code page (the settings
// of the self-extractor, its settings file): in the code page, cut only at a whole letter
void LoadStrCpBuf(int resID, char* buf, int bufSize);
// feature 130: opens the core's progress dialog with the title 'titleID' (a template with one
// %s) + 'name' (UTF-8), composed as UTF-8
void OpenProgressDialogU8(CSalamanderForOperationsAbstract* salamander, int titleID,
                          const char* name, BOOL twoProgressBars);

int InflateBuffer(char* sour, int sourSize, char* dest, int* destSize);
int LoadSfxFileData(char* fileName, CSfxLang** lang);
void GetInfo(char* buffer, FILETIME* lastWrite, QWORD size);
int MakeFileName(int number, bool seqNames, const char* archive, char* name,
                 BOOL winZipNames);

int RenumberName(int number, const char* oldName, char* newName,
                 bool lastFile, BOOL winzip);
void SplitPath2(const char* pathToSplit, char* path, char* name, char* ext);

//bool HasExtension(const char * filename, const char * extension);
bool Atod(const char* string, char* decSep, double* val);
DWORD ExpandSfxSettings(CSfxSettings* settings, void* buffer, DWORD size);
DWORD PackSfxSettings(CSfxSettings* settings, char*& buffer, DWORD& size);
char* ErrorTextU8(char* buffer, int errorID, int lastError);
LPTSTR StrNChr(LPCTSTR lpStart, int nChar, char wMatch);
LPTSTR StrRChr(LPCTSTR lpStart, LPCTSTR lpEnd, char wMatch);
LPTSTR TrimTralingSpaces(LPTSTR lpString);
//***********************************************************************************
//
// Routines from SHLWAPI.DLL
//

//BOOL PathAppend(LPTSTR pPath, LPCTSTR pMore);
//BOOL PathAddExtension(LPTSTR pszPath, LPCTSTR pszExtension);
//BOOL PathRenameExtension(LPTSTR pszPath, LPCTSTR pszExt);
//LPTSTR PathFindFileName(LPCTSTR pPath);
//void PathRemoveExtension(LPTSTR pszPath);
//BOOL PathRemoveFileSpec(LPTSTR pszPath);
//LPTSTR PathAddBackslash(LPTSTR pszPath);
//LPTSTR PathStripPath(LPTSTR pszPath);
