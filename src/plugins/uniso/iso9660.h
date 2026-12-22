// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "fs.h"
#include "../../common/salsusp.h"        // feature 326: Rock Ridge recognised by the root's SP entry too
#include "../../common/sallistingname.h" // feature 326: the listing's rule for the fit check
#include "../../common/salisoextent.h"   // feature 368: files stored in several extents
#include "../../common/salisowalk.h"     // feature 400: the walk after a folder that cannot be read

#include <memory>
#include <set> // feature 328: the directories a walk met
#include <vector>

// ****************************************************************************
//
// CISO9660
//

#define FATTR_HIDDEN 1
#define FATTR_DIRECTORY 2

#define ISO_SEPARATOR1 '.'
#define ISO_SEPARATOR2 ';'

class CISO9660 : public CUnISOFSAbstract
{
protected:
    // structures
    struct CDirectoryRecord
    {
        BYTE LengthOfDirectoryRecord;
        BYTE ExtendedAttributeRecordLength; // Bytes - this field refers to the
                                            // Extended Attribute Record, which provides
                                            // additional information about a file to
                                            // systems that know how to use it. Since
                                            // few systems use it, we will not discuss
                                            // it here. Refer to ISO 9660:1988 for
                                            // more information.
        DWORD LocationOfExtent;             // This is the Logical Block Number of the
        DWORD LocationOfExtentA;            // first Logical Block allocated to the file
        DWORD DataLength;                   // Length of the file section in bytes
        DWORD DataLengthA;
        BYTE RecordingDateAndTime[7]; //
        BYTE FileFlags;               // One Byte, each bit of which is a Flag:
                                      // bit
                                      // 0 File is Hidden if this bit is 1
                                      // 1 Entry is a Directory if this bit is 1
                                      // 2 Entry is an Associated file is this bit is 1
                                      // 3 Information is structured according to
                                      //   the extended attribute record if this
                                      //   bit is 1
                                      // 4 Owner, group and permissions are
                                      //   specified in the extended attribute
                                      //   record if this bit is 1
                                      // 5 Reserved (0)
                                      // 6 Reserved (0)
                                      // 7 File has more than one directory record
                                      //   if this bit is 1
        BYTE FileUnitSize;            // This field is only valid if the file is
                                      // recorded in interleave mode
                                      // Otherwise this field is (00)
        BYTE InterleaveGapSize;       // This field is only valid if the file is
                                      // recorded in interleave mode
                                      // Otherwise this field is (00)
        WORD VolumeSequenceNumber;    // The ordinal number of the volume in the Volume
        WORD VolumeSequenceNumberA;   // Set on which the file described by the
                                      // directory record is recorded.
        BYTE LengthOfFileIdentifier;  // Length of File Identifier (LEN_FI)

        CDirectoryRecord();
    };

    struct CPathTableRecord
    {
        BYTE LengthOfDirectoryIdentifier;   // Length of Directory Identifier (LEN_DI)
        BYTE ExtendedAttributeRecordLength; // If an Extended Attribute Record is
                                            // recorded, this is the length in Bytes.
                                            // Otherwise, this is (00)
        DWORD LocationOfExtent;             // Logical Block Number of the first Logical
                                            // Block allocated to the Directory
        WORD ParentDirectoryNumber;         // The record number in the Path Table for
                                            // the parent directory of this directory
    };

    struct CPrimaryVolumeDescriptor
    {
        BYTE VolumeDescriptorType;
        BYTE StandardIdentifier[5]; // CD001
        BYTE VolumeDescriptorVersion;
        BYTE Ununsed;
        BYTE SystemIdentifier[32];
        BYTE VolumeIdentifier[32];
        BYTE Unused2[8];
        DWORD VolumeSpaceSize; // Number of logical blocks in the Volume
        DWORD VolumeSpaceSizeA;
        BYTE Unused3[32];
        WORD VolumeSetSize; // The assigned Volume Set size of the Volume
        WORD VolumeSetSizeA;
        WORD VolumeSequenceNumber;  // The ordinal number of the volume in
        WORD VolumeSequenceNumberA; // the Volume Set

        WORD LogicalBlockSize; // The size in bytes of a Logical Block
        WORD LogicalBlockSizeA;
        DWORD PathTableSize; // Length in bytes of the path table
        DWORD PathTableSizeA;
        DWORD LocationOfTypeLPathTable;              // Logical Block Number of first Block allocated
                                                     // to the Type L Path Table
        DWORD LocationOfOptionalTypeLPathTable;      // 0 if Optional Path Table was not recorded,
                                                     // otherwise, Logical Block Number of first
                                                     // Block allocated to the Optional Type L
                                                     // Path Table
        DWORD LocationOfTypeMPathTable;              // Logical Block Number of first Block
                                                     // allocated to the Type M
        DWORD LocationOfOptionalTypeMPathTable;      // 0 if Optional Path Table was not
                                                     // recorded, otherwise, Logical Path Table,
                                                     // Block Number of first Block allocated to the
                                                     // Type M Path Table.
        BYTE DirectoryRecordForRootDirectory[34];    // This is the actual directory record for
                                                     // the top of the directory structure
        BYTE VolumeSetIdentifier[128];               // Name of the multiple volume set of which
                                                     // this volume is a member.
        BYTE PublisherIdentifier[128];               // Identifies who provided the actual data
                                                     // contained in the files. acharacters allowed.
        BYTE DataPreparerIdentifier[128];            // Identifies who performed the actual
                                                     // creation of the current volume.
        BYTE ApplicationIdentifier[128];             // Identifies the specification of how the
                                                     // data in the files are recorded.
        BYTE CopyrightFileIdentifier[37];            // Identifies the file in the root directory
                                                     // that contains the copyright notice for
                                                     // this volume
        BYTE AbstractFileIdentifier[37];             // Identifies the file in the root directory
                                                     // that contains the abstract statement for
                                                     // this volume
        BYTE BibliographicFileIdentifier[37];        // Identifies the file in the root directory
                                                     // that contains bibliographic records.
        BYTE VolumeCreationDateAndTime[17];          // Date and time at which the volume was created
        BYTE VolumeModificationDateAndTime[17];      // Date and time at which the volume was
                                                     // last modified
        BYTE VolumeExpirationDateAndTime[17];        // Date and Time at which the information in
                                                     // the volume may be considered obsolete.
        BYTE VolumeEffectiveDateAndTime[17];         // Date and Time at which the information
                                                     // in the volume may be used
        BYTE FileStructureVersion;                   // 1
        BYTE ReservedForFutureStandardization;       // 0
        BYTE ApplicationUse[512];                    // This field is reserved for application use.
                                                     // Its content is not specified by ISO-9660.
        BYTE ReservedForFutureStandardization2[653]; // 0
    }; // sizeof(PrimaryVolumeDescriptor) must be 2048

    struct CSuplementaryVolumeDescriptor
    {
        BYTE VolumeDescriptorType;  // 2
        BYTE StandardIdentifier[5]; // CD001
        BYTE VolumeDescriptorVersion;
        BYTE VolumeFlags;
        BYTE SystemIdentifier[32];
        BYTE VolumeIdentifier[32];
        BYTE Unused2[8];
        DWORD VolumeSpaceSize; // Number of logical blocks in the Volume
        DWORD VolumeSpaceSizeA;
        BYTE EscapeSequences[32];
        WORD VolumeSetSize; // The assigned Volume Set size of the Volume
        WORD VolumeSetSizeA;
        WORD VolumeSequenceNumber;  // The ordinal number of the volume in
        WORD VolumeSequenceNumberA; // the Volume Set

        WORD LogicalBlockSize; // The size in bytes of a Logical Block
        WORD LogicalBlockSizeA;
        DWORD PathTableSize; // Length in bytes of the path table
        DWORD PathTableSizeA;
        DWORD LocationOfTypeLPathTable;              // Logical Block Number of first Block allocated
                                                     // to the Type L Path Table
        DWORD LocationOfOptionalTypeLPathTable;      // 0 if Optional Path Table was not recorded,
                                                     // otherwise, Logical Block Number of first
                                                     // Block allocated to the Optional Type L
                                                     // Path Table
        DWORD LocationOfTypeMPathTable;              // Logical Block Number of first Block
                                                     // allocated to the Type M
        DWORD LocationOfOptionalTypeMPathTable;      // 0 if Optional Path Table was not
                                                     // recorded, otherwise, Logical Path Table,
                                                     // Block Number of first Block allocated to the
                                                     // Type M Path Table.
        BYTE DirectoryRecordForRootDirectory[34];    // This is the actual directory record for
                                                     // the top of the directory structure
        BYTE VolumeSetIdentifier[128];               // Name of the multiple volume set of which
                                                     // this volume is a member.
        BYTE PublisherIdentifier[128];               // Identifies who provided the actual data
                                                     // contained in the files. acharacters allowed.
        BYTE DataPreparerIdentifier[128];            // Identifies who performed the actual
                                                     // creation of the current volume.
        BYTE ApplicationIdentifier[128];             // Identifies the specification of how the
                                                     // data in the files are recorded.
        BYTE CopyrightFileIdentifier[37];            // Identifies the file in the root directory
                                                     // that contains the copyright notice for
                                                     // this volume
        BYTE AbstractFileIdentifier[37];             // Identifies the file in the root directory
                                                     // that contains the abstract statement for
                                                     // this volume
        BYTE BibliographicFileIdentifier[37];        // Identifies the file in the root directory
                                                     // that contains bibliographic records.
        BYTE VolumeCreationDateAndTime[17];          // Date and time at which the volume was created
        BYTE VolumeModificationDateAndTime[17];      // Date and time at which the volume was
                                                     // last modified
        BYTE VolumeExpirationDateAndTime[17];        // Date and Time at which the information in
                                                     // the volume may be considered obsolete.
        BYTE VolumeEffectiveDateAndTime[17];         // Date and Time at which the information
                                                     // in the volume may be used
        BYTE FileStructureVersion;                   // 1
        BYTE ReservedForFutureStandardization;       // 0
        BYTE ApplicationUse[512];                    // This field is reserved for application use.
                                                     // Its content is not specified by ISO-9660.
        BYTE ReservedForFutureStandardization2[653]; // 0
    }; // sizeof(PrimaryVolumeDescriptor) must be 2048

    struct CBootRecordVolumeDescriptor
    {
        BYTE VolumeDescriptorType;  // 0
        BYTE StandardIdentifier[5]; // CD001
        BYTE VolumeDescriptorVersion;
        BYTE BootSystemIdentifier[32];
        BYTE BootIdentifier[32];
    };

    struct CPathRecord
    {
        CPathTableRecord Record;
        char FilePath[MAX_PATH];
    };

    enum EExt
    {
        extNone,
        extRockRidge,
        extJoliet
    };

    struct CRRExtHeader
    {
        BYTE Signature[2];
        BYTE Length;
        BYTE Version;
    };

    struct CRRExtNM
    {
        CRRExtHeader Header;
        char Name[MAX_PATH];
    };

    enum EBootRecordType
    {
        biNoEmul,
        bi120,
        bi144,
        bi288,
        biHDD
    };

    struct CBootRecordInfo
    {
        //      WORD SectorCount;
        DWORD LoadRBA;
        EBootRecordType Type;
        DWORD Length;
    };

    EExt Ext;
    // feature 326: the root's '.' record carries the SUSP SP entry (RRIP 1.12 images - xorriso -
    // write no RR entry); SuspSkip = its LEN_SKP
    BOOL SuspVolume;
    BYTE SuspSkip;
    // feature 326 (review): the fit check pass of ListDirectory (AddFileDir only asks the listing's
    // rule) and whether it found an entry the listing refuses. Feature 328: such a count walk also
    // counts the entries the listing would take (FitCount) and may list Rock Ridge records under their
    // ISO 9660 names (FitIsoNames); Decide = the listing picks each Rock Ridge folder's name
    // (salisonamefit.h) because the volume's Rock Ridge names do not all fit
    BOOL FitCheck;
    BOOL FitRefused;
    BOOL FitIsoNames;
    size_t FitCount;
    BOOL Decide;
    // feature 328 (review): the directories the current walk met (each is walked once - a crafted image
    // can point a folder back to its ancestor); NULL outside ListDirectory. Feature 401: keyed by the block
    // and the record's data length together (SalIsoFolderVisitKey) - a folder at a block met before with
    // another length is walked for its own length (it was listed empty, the image deleted by a whole unpack)
    std::set<unsigned long long>* Visited;
    // feature 328 (review 2): a count walk notes the directories it adds to Visited (CountUnder takes them out)
    std::vector<unsigned long long>* VisitedLog;
    // feature 400: the current walk - later folders are descended after a folder that cannot be read
    // (only out of memory stops it), its error box is shown once; a count walk keeps its own
    SalIsoWalk Walk;
    // feature 403 (review 1): the bytes of the directory buffers the walk holds at once (a folder's buffer
    // is held while its subfolders are walked, count walks included) - at most SAL_ISO_DIR_MAX_LENGTH
    // together (SalIsoDirTake / SalIsoDirGive)
    unsigned long long DirBytesHeld;
    unsigned long long CountWork; // feature 528: the work of the listing's count walks (COUNT_WORK_MAX)
    CDirectoryRecord Root;
    WORD LogicalBlockSize;
    DWORD ExtentOffset;
    CBootRecordInfo* BootRecordInfo;

public:
    //    CISO9660();
    //    CISO9660(CISOImage *image, EExt ext, BYTE *root, WORD LogicalBlockSize);
    CISO9660(CISOImage* image, DWORD extent);
    virtual ~CISO9660();
    // methods

    virtual BOOL Open(BOOL quiet);
    virtual BOOL DumpInfo(FILE* outStream);

    //    virtual WORD GetLogicalBlockSize();
    //    virtual DWORD GetRootLocationOfExtent();
    //    virtual DWORD GetRootDataLength();
    //    virtual BOOL ListDirectory(int track, char *data, DWORD size, char *path);
    virtual BOOL ListDirectory(char* path, int session,
                               CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData);
    //    virtual int UnpackFile(CFilePos *fp, CSalamanderForOperationsAbstract *salamander);
    ///    virtual int UnpackFile(CSalamanderForOperationsAbstract *salamander, HANDLE outFile, CQuadWord fileSize, DWORD block, BOOL &whole);
    virtual int UnpackFile(CSalamanderForOperationsAbstract* salamander, const char* srcPath, const char* path,
                           const char* nameInArc, const CFileData* fileData, DWORD& silent, BOOL& toSkip);

protected:
    void FillDirectoryRecord(CDirectoryRecord& root, BYTE bytes[]);
    void FillPathTableRecord(CPathTableRecord& record, BYTE bytes[]);

    // 'path' = a buffer of U8_MAX_PATH bytes, appended to in place
    int ListDirectoryRe(char* path, CDirectoryRecord* root,
                        CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData);
    struct CDirWalk; // feature 528: a directory of the walk (iso9660.cpp)
    int OpenDirectory(CDirectoryRecord* root, std::vector<std::unique_ptr<CDirWalk>>& levels);
    BOOL ListRecords(CDirWalk& w, char* path, char* names, CSalamanderDirectoryAbstract* dir,
                     CPluginDataInterfaceAbstract*& pluginData, CDirectoryRecord& child);
    int NotAdded(DWORD err, const char* path, const char* name); // feature 528

    void ConvJolietName(char* dest, const char* src, int nLen);

    BOOL ExtractExtFileName(char* fileName, const char* src, CDirectoryRecord& dr);
    BOOL ExtractFileName(char* fileName, const char* src, CDirectoryRecord& dr);
    void MakeListedName(char* name, int size, BOOL rockRidge, const char* src, CDirectoryRecord& dr, BOOL file);
    void MakeIsoName(char* name, int size, const char* src, CDirectoryRecord& dr, BOOL file);

    // feature 328: AddFileDir results - listed, left out (refused by the listing: noted on the image,
    // the walk goes on), failed (out of memory: the directory ends)
    enum
    {
        ADD_FAILED = 0,
        ADD_LISTED = 1,
        ADD_LEFT_OUT = 2
    };
    // feature 366: 'xaForm2' = the record's CD-XA attributes say Form 2 (SalIsoXaIsForm2File) - a file then
    // confirmed by CISOImage::FileIsForm2 is listed with sectors x 2324 bytes and read 2324 bytes a sector;
    // feature 367: 'examine' = a file record of the directory (not a folder, not the boot record's virtual
    // record) - when it is not such a Form 2 file, CISOImage::ExamineFileSectors decides by its sectors
    // ('xaKnown', 'xaAttrs': the record's CD-XA attributes)
    // feature 368: 'extents' / 'extentCount' (more than one) = a file stored in several extents - listed with the sum
    // of their lengths, read extent by extent (never as Form 2, never examined)
    int AddFileDir(const char* path, char* fileName, CDirectoryRecord& dr,
                   CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData,
                   BOOL xaForm2 = FALSE, BOOL examine = FALSE, BOOL xaKnown = FALSE, unsigned xaAttrs = 0,
                   const SalIsoExtent* extents = NULL, size_t extentCount = 0);
    // feature 368: lists the file record at 'record' (its directory record 'dr', read from it) under 'path' - its
    // name (Rock Ridge / Joliet / ISO 9660, the listing's fit rules), its XA attributes, AddFileDir; 'names' = the
    // walk's two name buffers; 'extents' as AddFileDir. Returns AddFileDir's result.
    int AddFileRecord(char* path, char* names, const char* record, CDirectoryRecord& dr,
                      CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData,
                      const SalIsoExtent* extents = NULL, size_t extentCount = 0);
    // feature 368: a file stored in several extents that cannot be listed (its chain broken, or not readable):
    // left out - the listing-error box (quiet in a fit check walk) and, outside fit checks, the listing marked
    // incomplete (a whole unpack fails, the image is kept); the walk goes on
    void ChainNotListed(DWORD block);
    void WalkOutOfMemory(); // feature 400
    // feature 328: the name a folder record is listed under ('rrName' NULL = it has no Rock Ridge name);
    // 'below' = whether its subtree is listed in decision mode
    char* PickDirName(char* path, CDirectoryRecord& dr, char* rrName, char* isoName, BOOL& below);
    // feature 328: for folder 'dr' named 'name' under 'path' - the folder itself and its subtree, Rock
    // Ridge or ISO 9660 names below - the entries the listing takes; 'refused' (may be NULL) = it
    // refuses one of them
    void CountUnder(char* path, CDirectoryRecord& dr, const char* name, BOOL isoNames, size_t* listed,
                    BOOL* refused);

    BOOL ReadBootRecord(BYTE* data, BOOL quiet);

    CPrimaryVolumeDescriptor PVD;
    CSuplementaryVolumeDescriptor SVD;
    CBootRecordVolumeDescriptor BR;

    // boot extensions
    char* GetBootRecordTypeStr(EBootRecordType type);
    BOOL ReadElTorito(BYTE* catalog, DWORD size, BOOL quiet);
    BOOL FillBootRecordInfoElTorito(CBootRecordInfo* bri, BYTE bootMedia, WORD sectorCount, DWORD loadRBA);
    BOOL AddBootRecord(char* path, int session, CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData);

    friend class CUDFISO;
};
