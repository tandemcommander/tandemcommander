// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "names.h"
#include "dlldefs.h"
#include "../../common/salpaxheader.h" // feature 306: PAX extended header records
#include "../../common/saltarlink.h"   // feature 309: link members
#include "../../common/salcpiolink.h"  // feature 310: hard-linked files in a cpio
#include "../../common/salrpmbounds.h" // feature 488: a cpio name size of 0 is refused

// possible return codes
#define TAR_OK 0
//#define TAR_FINISHED       1
#define TAR_ERROR 2
#define TAR_NOTAR 3
#define TAR_PREMATURE_END 4
#define TAR_EOF 5
//#define TAR_HEADERERR    6
//#define TAR_CHKSUMERR    7

//
// TAR constants
//
#define BLOCKSIZE 512

// Values used in typeflag field.
#define REGTYPE '0'   // regular file
#define AREGTYPE '\0' // regular file
#define LNKTYPE '1'   // link
#define SYMTYPE '2'   // reserved or GNU symbolic links
#define CHRTYPE '3'   // character special
#define BLKTYPE '4'   // block special
#define DIRTYPE '5'   // directory
#define FIFOTYPE '6'  // FIFO special
#define CONTTYPE '7'  // TODO // reserved or GNU contiguous files
#define CHRSPEC '8'   // character special (verify the constant name)
#define XHDTYPE 'x'   // Extended header referring to the next file in the archive
#define XGLTYPE 'g'   // Global extended header

// GNU extended types
#define GNUTYPE_DUMPDIR 'D'  // TODO // main archive directory in incremental mode
#define GNUTYPE_LONGLINK 'K' // TODO // link with a long name
#define GNUTYPE_LONGNAME 'L' // TODO // file with a long name
#define GNUTYPE_MULTIVOL 'M' // TODO
#define GNUTYPE_NAMES 'N'    // TODO
#define GNUTYPE_SPARSE 'S'   // TODO // sparse file
#define GNUTYPE_VOLHDR 'V'   // TODO

#define EXTRA_H_SPARSES 16
#define SPARSE_H_SPARSES 21
#define OLDGNU_H_SPARSES 4

// archive identification
#define TMAGIC "ustar" // ustar and a null
#define TMAGLEN 6
#define OLDGNU_MAGIC "ustar  " // 7 chars and a null
#define OLDGNU_MAGLEN 8
#define TVERSION "00" // 00 and no null
#define TVERSLEN 2

//
// CPIO constants
//
#define CP_IFMT 0170000 // F000 Mask for all file type bits

#define CP_IFBLK 0060000  // 6000 Block device
#define CP_IFCHR 0020000  // 2000 Char device
#define CP_IFDIR 0040000  // 4000 Directory
#define CP_IFREG 0100000  // 8000 Regular file
#define CP_IFIFO 0010000  // 1000 Fifo
#define CP_IFLNK 0120000  // A000 Link
#define CP_IFSOCK 0140000 // C000 Socket
#define CP_IFNWK 0110000  // 9000 HP/UX network special

// archive file structures - disable data alignment
#pragma pack(push, 1)

//
// TAR structures
//

// description for storing a single record from a sparse file
struct TSparse
{                      // byte offset
    char offset[12];   //   0
    char numbytes[12]; //  12
                       //  24
};

// header according to the POSIX 1003.1-1990 specification
struct TPosixHeader
{                       // byte offset
    char name[100];     //   0
    char mode[8];       // 100
    char uid[8];        // 108
    char gid[8];        // 116
    char size[12];      // 124
    char mtime[12];     // 136
    char chksum[8];     // 148
    char typeflag;      // 156
    char linkname[100]; // 157
    char magic[6];      // 257
    char version[2];    // 263
    char uname[32];     // 265
    char gname[32];     // 297
    char devmajor[8];   // 329
    char devminor[8];   // 337
    char prefix[155];   // 345
                        // 500
};

// GNU extra header with data that is not in the POSIX header. Stored right
// after the POSIX header whenever typeflag is a letter.
struct TExtraHeader
{                                // byte offset
    char atime[12];              //   0
    char ctime[12];              //  12
    char offset[12];             //  24
    char realsize[12];           //  36
    char longnames[4];           //  48
    char unused_pad1[68];        //  52
    TSparse sp[EXTRA_H_SPARSES]; // 120
    char isextended;             // 504
                                 // 505
};

// if the sparse file entries in the GNU extra header are insufficient,
// one or more of these extra headers with additional entries are attached
struct TSparseHeader
{                                 // byte offset
    TSparse sp[SPARSE_H_SPARSES]; //   0
    char isextended;              // 504
                                  // 505
};

// the old GNU header uses the POSIX prefix field for extra data
struct TOldGnuHeader
{                                 // byte offset
    char unused_pad1[345];        //   0
    char atime[12];               // 345
    char ctime[12];               // 357
    char offset[12];              // 369
    char longnames[4];            // 381
    char unused_pad2;             // 385
    TSparse sp[OLDGNU_H_SPARSES]; // 386
    char isextended;              // 482
    char realsize[12];            // 483
                                  // 495
};

// TAR archive block (containing either data or a header of one of the types)
union TTarBlock
{
    unsigned char RawBlock[BLOCKSIZE];
    TPosixHeader Header;
    TExtraHeader ExtraHeader;
    TOldGnuHeader OldGnuHeader;
    TSparseHeader SparseHeader;
};

//
// CPIO structures
//

struct old_cpio_header
{
    unsigned short c_magic;
    short c_dev;
    unsigned short c_ino;
    unsigned short c_mode;
    unsigned short c_uid;
    unsigned short c_gid;
    unsigned short c_nlink;
    short c_rdev;
    unsigned short c_mtimes[2];
    unsigned short c_namesize;
    unsigned short c_filesizes[2];
    uint32_t c_mtime;    // Long-aligned copy of `c_mtimes'.
    uint32_t c_filesize; // Long-aligned copy of `c_filesizes'.
    char* c_name;
};

struct new_cpio_header
{
    unsigned short c_magic;
    uint32_t c_ino;
    uint32_t c_mode;
    uint32_t c_uid;
    uint32_t c_gid;
    uint32_t c_nlink;
    uint32_t c_mtime;
    uint32_t c_filesize;
    int32_t c_dev_maj;
    int32_t c_dev_min;
    int32_t c_rdev_maj;
    int32_t c_rdev_min;
    uint32_t c_namesize;
    uint32_t c_chksum;
    char* c_name;
    char* c_tar_linkname;
};

#pragma pack(pop)

/* "New" portable format and CRC format:

   Each file has a 110 byte header,
   a variable length, NUL terminated filename,
   and variable length file data.
   A header for a filename "TRAILER!!!" indicates the end of the archive.  */

/* All the fields in the header are ISO 646 (approximately ASCII) strings
   of hexadecimal numbers, left padded, not NUL terminated.

   Field Name Length in Bytes Notes
   c_magic    6               "070701" for "new" portable format
                              "070702" for CRC format
   c_ino      8
   c_mode     8
   c_uid      8
   c_gid      8
   c_nlink    8
   c_mtime    8
   c_filesize 8               must be 0 for FIFOs and directories
   c_maj      8
   c_min      8
   c_rmaj     8               only valid for chr and blk special files
   c_rmin     8               only valid for chr and blk special files
   c_namesize 8               count includes terminating NUL in pathname
   c_chksum   8               0 for "new" portable format; for CRC format
                              the sum of all the bytes in the file  */

enum EArchiveFormat
{
    e_CRCASCII,
    e_NewASCII,
    e_OldASCII,
    e_Binary,
    e_SwapBinary,
    e_TarPosix,
    e_TarOldGnu,
    e_TarV7,
    e_Unknown,
};

struct SCommonHeader
{
    SCommonHeader();
    ~SCommonHeader();
    void Initialize();

    // persistent fields
    CFileData FileInfo;
    char* Path;
    CQuadWord Checksum;
    BOOL IsDir;
    EArchiveFormat Format;
    BOOL IsExtendedTar;
    BOOL Finished;
    BOOL Ignored;
    // temporary fields that will be converted to persistent ones
    char* Name;
    CQuadWord Mode;
    CQuadWord MTime;
    DWORD MTimeFrac;  // feature 306: 100-ns part of a PAX mtime, added after the FILETIME conversion
    BOOL NameFromPax; // feature 306: Name is a PAX 'path' (a component no file system takes is refused)
    BOOL NameFromGnu; // feature 321: Name is a GNU long name ('L') - the same refusal as a PAX path
    BOOL NameRefused; // feature 308: Name cannot be used in this pass (also Ignored); an extraction asked for it fails
    BOOL NameEmpty;   // feature 394: a cpio name that normalizes to nothing ("." ...; also Ignored, Name stays raw):
                      // never asked, but it may carry a hard-linked file's data (it stays in its group)
    char LinkType;    // feature 309: LNKTYPE / SYMTYPE for a link member (also Ignored), else 0
    char* LinkName;   // feature 309: malloc'd UTF-8 name the link refers to, normalized like Name; NULL = none
    // feature 310: newc / crc cpio - c_ino, c_nlink, c_devmajor, c_devminor; the names of one file share
    // the inode and the device, the data is stored with one of them. Feature 395: also odc and binary
    // (the device in CpioDevMinor; the data repeated with every name); 0 otherwise
    DWORD CpioIno;
    DWORD CpioNLink;
    DWORD CpioDevMajor;
    DWORD CpioDevMinor;
    // feature 395: the name normalizes to nothing (also Ignored) and the member is a regular file (cpio by
    // its mode, tar by its type; any format) - its data, if any, reaches no name of its own: an
    // extraction asked for it reports it
    BOOL NameEmptyRegular;
};

class CArchiveAbstract
{
public:
    virtual ~CArchiveAbstract() {};

    virtual BOOL ListArchive(const char* prefix, CSalamanderDirectoryAbstract* dir) = 0;
    virtual BOOL UnpackOneFile(const char* nameInArchive, const CFileData* fileData,
                               const char* targetPath, const char* newFileName) = 0;
    virtual BOOL UnpackArchive(const char* targetPath, const char* archiveRoot,
                               SalEnumSelection nextName, void* param) = 0;
    virtual BOOL UnpackWholeArchive(const char* mask, const char* targetPath) = 0;

    virtual BOOL IsOk() = 0;
};

class CArchive : public CArchiveAbstract
{
private:
    // feature 325: the archive the stream reads (the stream keeps a pointer to this name), its offset
    // and size - ReopenStream reads it again from the start (a .deb sub-archive too)
    std::string ArchiveFileName;
    DWORD InputOffset;
    CQuadWord InputSize;
    CDecompressFile* Stream;
    CSalamanderForOperationsAbstract* SalamanderIf;
    BOOL Ok;
    CQuadWord Offset;
    DWORD Silent;
    // feature 306: values of the PAX global ('g') headers read so far in this pass (reset at the
    // first header of every pass); a refused PAX path is reported once per operation - by the
    // listing, and by an extraction only for a member it was asked to extract (feature 308)
    SalPaxValues GlobalPax;
    BOOL Listing; // feature 308: this pass builds the panel listing
    BOOL RefusedNameShown;
    BOOL LinkReportShown; // feature 309: a link member left out is reported once per operation
    BOOL RepeatPass;      // feature 325: a further pass (ReopenStream) - "Unknown block signature" not again
    BOOL TargetRefused; // feature 528: a member was left out because its target path is longer than Windows takes
    // feature 395: a file stored under a name that normalizes to nothing is reported once per operation
    BOOL EmptyNameShown;

    BOOL ListStream(CSalamanderDirectoryAbstract* dir);
    BOOL UnpackStream(const char* targetPath, BOOL doProgress,
                      const char* nameInArchive, CNames* names, const char* newName);
    BOOL GetStreamHeader(SCommonHeader& header);

    int ReadArchiveHeader(SCommonHeader& header, BOOL probe);
    void ReportRefusedName(const char* name); // the system's "(206)" text with the name (over 1,000 bytes its middle as "..."), once
    // feature 528: can a file be created at 'targetName'? FALSE = longer than Windows takes: reported as
    // ReportRefusedName, TargetRefused set - the caller leaves the member out and the rest goes on
    BOOL CheckTargetFits(const char* targetName);
    // feature 395: a file whose data is stored under a name that normalizes to nothing - the system's
    // "(123)" text with the raw name in quotes, once per operation
    void ReportEmptyName(const char* rawName);
    // feature 309: a link member left out - the system's text for 'err' with "name -> link name", once
    void ReportLinkMember(const SCommonHeader& header, DWORD err);
    // 'written' (optional): set to TRUE when a file was created and completed (not skipped, not simulated);
    // 'openedFile' (feature 325): the target already created by the caller (SafeFileCreate) - written and
    // closed here (deleted on an error), no overwrite question
    int WriteOutData(const SCommonHeader& header, const char* targetPath,
                     const char* nameInArchive, BOOL simulate, BOOL doProgress, BOOL* written = NULL,
                     HANDLE openedFile = INVALID_HANDLE_VALUE);
    // feature 309: extracts a hard-link member as a copy of 'sourceName' (a file written by this
    // operation, relative to 'targetPath' like 'targetName'); TAR_OK (also after Skip; 'refused' set
    // when the source could not be read - reported) / TAR_ERROR (Cancel, a write error - shown)
    int WriteOutLinkCopy(const SCommonHeader& header, const char* targetPath, const char* targetName,
                         const char* sourceName, BOOL* written, BOOL* refused);

    // feature 325: an asked hard link whose target's data passed unwritten (saltarlink.h
    // CSalTarLinkResolver: the data member it stands for)
    struct SDeferredLink
    {
        std::string Name;     // the link's archive name (UTF-8)
        std::string LinkName; // the name it refers to, as read (the report)
        std::string Target;   // where it goes, relative to the target path (as WriteOutData takes it)
        std::string DataName; // the data member it stands for: the Ordinal-th data member of DataName
        unsigned Ordinal = 0;
        bool Superseded = false; // a later asked member of the same name replaced it (tar keeps the last)
    };
    // opens the archive again at its start (the pass before is over); FALSE = an error was shown
    BOOL ReopenStream();
    // the further pass of an extraction: writes the deferred links from their data members (the overwrite
    // question for each link of a group before the data is read), reports the rest ('refused'); TAR_OK /
    // TAR_ERROR (Cancel, a write error - shown). The progress dialog stays open
    int ExtractDeferredLinks(const char* targetPath, const std::vector<SDeferredLink>& deferred, BOOL& refused);
    // one pass of UnpackOneFile; 'dataOrdinal' != 0: extract the dataOrdinal-th data member named
    // 'nameInArchive'. UNPACK_ONE_LINK (only with 'linkTarget'): 'nameInArchive' is a hard link whose
    // data member passed earlier - the caller reads the archive again for '*linkTarget' and writes it as
    // '*linkFileName'
    int UnpackOneFilePass(const char* nameInArchive, const char* targetPath, const char* newFileName,
                          unsigned dataOrdinal, CSalTarLinkTarget* linkTarget, std::string* linkFileName);

    // feature 310: the hard-link groups of one cpio extraction (salcpiolink.h); key: device
    // (major << 32 | minor) and inode
    struct SCpioWaiting // an asked name stored with size 0, waiting for its group's data
    {
        std::string Name;   // the member's archive name (UTF-8)
        std::string Target; // where it goes, relative to the target path (as WriteOutData takes it)
        FILETIME LastWrite;
        DWORD Attr;
    };
    struct SCpioGroup
    {
        int State = SAL_CPIO_GROUP_NONE;
        std::string WrittenTarget; // SAL_CPIO_GROUP_WRITTEN: the file the copies are made from
        std::string DataName;      // the archive name of the member that carried the data (reports)
        std::vector<SCpioWaiting> Waiting;
        // feature 395: an asked member whose name normalizes to nothing carried the data and it passed
        // unwritten (SAL_EMPTY_NAME_PENDING); cleared when a later member writes or reports it
        bool EmptyLost = false;
        std::string EmptyLostName; // that member's raw name (the report)
    };
    typedef std::map<std::pair<unsigned __int64, DWORD>, SCpioGroup> CCpioGroups;
    static BOOL IsCpioGroupMember(const SCommonHeader& header);
    static std::pair<unsigned __int64, DWORD> CpioGroupKey(const SCommonHeader& header);
    // UnpackOneFile of a name stored with size 0: reads on to the member of its group carrying the data
    // and writes it as 'targetName'; empty when no later member carries data
    BOOL UnpackOneCpioGroupName(SCommonHeader& header, const char* targetPath, const char* targetName);
    // a header standing for a waiting name (no data, no padding); FALSE = out of memory (shown)
    static BOOL MakeCpioWaitingHeader(SCommonHeader& h, const SCpioWaiting& w, const char* linkName);
    // extracts a member of a group as SalCpioLinkDecide says; the result of WriteOutData (TAR_OK /
    // TAR_EOF) or TAR_ERROR (stop: an error shown, Cancel); 'refused' set when a name was left out.
    // 'emptyAsked' (feature 395): a regular member whose name normalizes to nothing, matched by the
    // operation's names under its raw name - its data passing unwritten makes the group's loss pending
    int WriteOutCpioGroupMember(SCommonHeader& header, const char* targetPath, const char* targetName,
                                BOOL found, CCpioGroups& groups, BOOL& refused, BOOL emptyAsked = FALSE);
    // feature 395: at the end of the archive, a group whose empty-named data passed unwritten and was
    // never settled is reported ('refused' set) - also the odc / binary files of DoUnpackArchive
    // (SalCpioRepeatsLinkedData; State SAL_CPIO_GROUP_WRITTEN once another name of the file was extracted)
    void ReportCpioEmptyLost(const CCpioGroups& groups, BOOL& refused);
    // the names waiting for 'group' after its data was handled: copies of WrittenTarget, or reported
    int FinishCpioWaiting(SCpioGroup& group, const char* targetPath, BOOL& refused);
    // at the end of the archive: the waiting names of groups that never carried data, as empty files
    int WriteOutCpioEmptyNames(CCpioGroups& groups, const char* targetPath);

    int SkipBlockPadding(const SCommonHeader& header);
    void GetArchiveType(const unsigned char* buffer, const unsigned short preRead, SCommonHeader& header);
    int ReadNewASCIIHeader(SCommonHeader& header);
    int ReadOldASCIIHeader(SCommonHeader& header);
    int ReadBinaryHeader(SCommonHeader& header);
    int ReadTarHeader(const unsigned char* buffer, SCommonHeader& header);
    BOOL IsTarHeader(const unsigned char* buffer, BOOL& finished,
                     EArchiveFormat& format);
    int ReadCpioName(unsigned long namesize, SCommonHeader& header);
    // 'arcfilename' must be able to hold the archive path (which may be a long UTF-8
    // path since interface 104) plus the name inside the archive -> pass its size
    // 'size' (feature 309): the size to show instead of the header's (a hard link's copy)
    void MakeFileInfo(const SCommonHeader& header, char* arcfiledata, char* arcfilename,
                      int arcfilenameSize, const CQuadWord* size = NULL);
    // allocates the "<archive>\<name in archive>" string for MakeFileInfo; free() it
    char* AllocArcFileName(const SCommonHeader& header, int& size);

public:
    CArchive(LPCTSTR fileName, CSalamanderForOperationsAbstract* salamander, DWORD offset, CQuadWord inputSize);
    ~CArchive();

    BOOL IsOk() { return Ok; }

    BOOL ListArchive(const char* prefix, CSalamanderDirectoryAbstract* dir);
    BOOL UnpackOneFile(const char* nameInArchive, const CFileData* fileData,
                       const char* targetPath, const char* newFileName);
    BOOL UnpackArchive(const char* targetPath, const char* archiveRoot,
                       SalEnumSelection nextName, void* param);
    BOOL UnpackWholeArchive(const char* mask, const char* targetPath);

    BOOL DoUnpackArchive(const char* targetPath, const char* archiveRoot, CNames& names);
};

BOOL FromOctalQ(const unsigned char* ptr, const int length, CQuadWord& result);
void GetFileInfo(const CFileData* newfile, BOOL isDir, char* arcfiledata, char* arcfilename,
                 const char* archiveFileName, const char* fullname);
void namecpy(char* destName, const char* srcName, const unsigned int bufSize);

int CpioDoUnpackArchive(CDecompressFile* stream, CSalamanderForOperationsAbstract* salamander,
                        const char* archiveFileName, const char* targetPath,
                        const char* archiveRoot, CNames& names);
int CpioUnpackOneFile(CDecompressFile* stream, CSalamanderForOperationsAbstract* salamander,
                      const char* archiveFileName, const char* nameInArchive,
                      const char* targetPath);

CArchiveAbstract* CreateArchive(LPCTSTR fileName, CSalamanderForOperationsAbstract* salamander);
