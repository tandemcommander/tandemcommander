// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "file.h"
#include "hfs.h"

#include "../../common/salisonamefit.h" // feature 328: entries the panel listing left out
#include "../../common/salisotrack.h"   // feature 334: tracks that leave the listing incomplete
#include "../../common/salisounpack.h"  // feature 338: when a whole unpack counts as done
#include "../../common/salisoextent.h"  // feature 368: files stored in several extents

class CUnISOFSAbstract;

#define UNPACK_ERROR 0
#define UNPACK_OK 1
#define UNPACK_CANCEL 2
#define UNPACK_AUDIO_UNSUP 3
static_assert(UNPACK_ERROR == SAL_ISO_UNPACK_ERROR && UNPACK_OK == SAL_ISO_UNPACK_OK &&
                  UNPACK_CANCEL == SAL_ISO_UNPACK_CANCEL && UNPACK_AUDIO_UNSUP == SAL_ISO_UNPACK_AUDIO_UNSUP,
              "salisounpack.h mirrors the unpack results");

// three states for errors; there are situations where TRUE/FALSE is not enough.
// we have an activity during which an error can occur. Sometimes we can and want to continue, sometimes we cannot.
// if we can continue, we return ERR_CONTINUE; if it cannot go on (out of memory, etc.) we return ERR_TERMINATE.
// if everything is OK, ERR_OK
#define ERR_OK 0
#define ERR_CONTINUE 1
#define ERR_TERMINATE 2

#define FS_TYPE_NONE 0
#define FS_TYPE_ISO9660 1
#define FS_TYPE_UDF 2
#define FS_TYPE_HFS 3

// feature 528: does the panel listing take a file / a folder 'name' under 'path' - its own rule
// (sallistingname.h) with the path size this plug-in declares (GetArchivePathBufferSize)
inline bool ListingTakesFile(const char* path, const char* name)
{
    return SalListingAcceptsFileLimitU8(path, path != NULL ? strlen(path) : 0, name, strlen(name), SAL_MAX_PATH_UTF8);
}
inline bool ListingTakesDir(const char* path, const char* name)
{
    return SalListingAcceptsDirLimitU8(path, path != NULL ? strlen(path) : 0, name, strlen(name), SAL_MAX_PATH_UTF8);
}

// ****************************************************************************
//
// CISOImage
//

class CISOImage
{
public:
    CISOImage();
    virtual ~CISOImage();

    enum ETrackFSType
    {
        fsUnknown,
        fsAudio,
        fsISO9660,
        fsUDF_ISO9660,
        fsUDF,
        fsData,
        fsXbox,
        fsHFS,
        fsISO9660_HFS,
        fsUDF_HFS,
        fsUDF_ISO9660_HFS,
        fsAPFS,
        fsISO9660_APFS,
        fsUDF_APFS,
        fsUDF_ISO9660_APFS
    };

    enum ETrackMode
    {
        mNone,
        mMode1,
        mMode2
    };

    // structures
    struct Track
    {
        WORD SectorSize;
        BYTE SectorHeaderSize;
        ETrackMode Mode;
        LONGLONG Start;
        LONGLONG End;
        DWORD ExtentOffset;
        ETrackFSType FSType;
        BOOL Bootable;
        CUnISOFSAbstract* FileSystem;
        // feature 334: no file system was found and the track's sector 16 is not within the image file -
        // nothing of it can be read (it is taken as a raw data track that lists nothing); feature 335:
        // or its sector 16 is not a Mode 2 Form 2 sector (a file system area no reader understands - a
        // Video CD's MPEG stream is Form 2): the track's content is in no listing
        BOOL RawLost;
        // feature 336: no file system was found and the track is a Form 2 stream (RawLost not set) - its
        // content is extracted only through a listed file that starts in it; without one the listing is
        // marked incomplete (MarkUncoveredStreams)
        BOOL Form2Stream;

        Track();
        virtual ~Track();
        virtual const char* GetLabel();
        virtual void SetLabel(const char* label);
    };

    // feature 367: CFilePos::Form2 of a file whose sectors are of both forms
    enum
    {
        FORM2_MIXED = 2
    };

    struct CFilePos
    {
        DWORD Extent;
        WORD Partition;
        BYTE Type; // used in UDF/ISO bridge
        // feature 366: an ISO 9660 file stored in Mode 2 Form 2 sectors (a Video CD's video) - listed and read
        // 2324 bytes a sector (CISOImage::FileIsForm2, ReadForm2Block); feature 367: FORM2_MIXED = its sectors
        // are of both forms - listed with the sum and read sector by sector (ReadMixedBlock)
        BYTE Form2;
        // feature 367: the file was examined at listing (CISOImage::ExamineFileSectors) - its stream coverage
        // counts its first WholeSectors sectors (what the readers read whole, SalIsoSectorScanAdd)
        BYTE Scanned;
        DWORD WholeSectors;
        // feature 368: an ISO 9660 file stored in several extents (multi-extent records, salisoextent.h) - its
        // ExtentCount extents in record order (owned; Extent = the first one's location); NULL / 0 for a file of
        // one extent
        SalIsoExtent* Extents;
        DWORD ExtentCount;
        // feature 505: the track the file was listed from (CISOImage::GetOpenedTrack while its reader listed
        // it); -1 = unknown. A file whose Extent is not a disc address (HFS+, UDF, Xbox) is read by that
        // track's file system (SalIsoReadTrack); unknown = refused
        int ListedTrack;

        CFilePos()
        {
            Extent = 0;
            ListedTrack = -1;
            Type = FS_TYPE_NONE;
            Form2 = FALSE;
            Scanned = FALSE;
            WholeSectors = 0;
            Extents = NULL;
            ExtentCount = 0;
        }
        ~CFilePos() { free(Extents); } // feature 368: malloc-ed (AddFileDir)
        CFilePos(const CFilePos&) = delete;
        CFilePos& operator=(const CFilePos&) = delete;
    };

    // GUI
    BOOL DisplayMissingCCDWarning;

    // feature 328: the entries the panel listing refused while ListImage built it (a file system leaves
    // such an entry out and goes on; ListArchive reports them, UnpackWholeArchive then fails)
    CSalListingLeftOut ListingLeftOut;

protected:
    // feature 353: an .img whose .ccd could not be opened (missing, or not readable) - set by
    // ReadSessionCCD, read by Open's detection without a track table (salisotrack.h)
    BOOL CcdMissing;

    enum ESectorType
    {
        stISO,
        stMode1,
        stMode2Form1,
        stMode2Form2,
        stMode2Form12336,
        stCIF
    };

    CFile* File;
    ESectorType SectorType;

    LONGLONG DataOffset; // Start of current track
    LONGLONG DataEnd;    // End of current track
    // feature 337 (review 2): where the image's sector data ends - an NRG image's chunks start there (its
    // NER5 footer); -1 = the file's end. The last stream track is checked up to it (a track-table end that
    // is too small fails closed).
    LONGLONG ImageDataEnd;

    // image parameters
    DWORD SectorHeaderSize;
    DWORD SectorRawSize;
    DWORD SectorUserSize;

    DWORD ExtentOffset; // for multisession images
    int LastTrack;      // the last track we can read
    int OpenedTrack;    // the opened track

    FILETIME LastWrite;

    char* Label;

    //
    TIndirectArray<Track> Tracks; // tracks
    TDirectArray<int> Session;    // number of tracks in the session

public:
    DWORD ReadBlock(DWORD block, DWORD size, void* data);
    // feature 403: the bytes ReadBlock takes from each sector of the open track
    DWORD GetSectorUserSize() { return SectorUserSize; }
    // feature 366: reads the 2324 bytes of Form 2 user data of sector 'block' of the open track into 'data';
    // returns 2324, or 0 when the open track does not store Form 2 data where its user data is read
    // (SalIsoTrackStoresForm2) or the sector cannot be read whole
    DWORD ReadForm2Block(DWORD block, void* data);
    // feature 366: is a file whose record's CD-XA attributes say Form 2 (SalIsoXaIsForm2File) and whose first
    // sector is at disc address 'extent' read 2324 bytes a sector - the track of the extent stores Form 2
    // data where its user data is read, and the first sector is a Mode 2 Form 2 sector (SalIsoSectorIsForm2)?
    BOOL FileIsForm2(DWORD extent);
    // feature 367: a file that feature 366 does not read as Form 2, with its first sector at disc address
    // 'extent' and a record of 'dataLength' bytes ('xaKnown', 'xaAttrs': its CD-XA attributes) - examined when
    // SalIsoFileNeedsSectorScan says so: the subheaders of all its sectors are read and decide 'form'
    // (SAL_ISO_SCAN_*), the listed 'size' (SalIsoSectorScanSize) and 'wholeSectors'. FALSE = not examined (the
    // outputs untouched; out of memory also marks the listing incomplete).
    BOOL ExamineFileSectors(DWORD extent, unsigned long long dataLength, BOOL xaKnown, unsigned xaAttrs, int* form,
                            unsigned long long* size, DWORD* wholeSectors);
    // feature 367: reads sector 'block' of the open track as its subheader says - 2324 bytes of a Form 2
    // sector (ReadForm2Block), 2048 of any other (ReadBlock); returns the bytes read, 0 on a read error
    DWORD ReadMixedBlock(DWORD block, void* data);
    // feature 368: can the ISO 9660 reader read a file stored in the 'n' extents 'e' - all in the track of the
    // first one, at or after its first disc address, a track that does not store Form 2 data (SalIsoChainReadable)?
    BOOL ChainReadable(const SalIsoExtent* e, size_t n);

    // Opens the ISO image named 'fileName'. The 'quiet' parameter determines whether
    // message boxes with errors will pop up
    BOOL Open(const char* fileName, BOOL quiet = FALSE);
    BOOL OpenTrack(int track, BOOL quiet = FALSE);
    BOOL DetectTrackFS(int track);

    BOOL ListImage(CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData);
    // feature 334: marks ListingLeftOut incomplete when what the listing did with 'track'
    // (SAL_ISO_TRACK_NOT_TRIED / ...) leaves it incomplete (salisotrack.h)
    void MarkTrack(int track, int outcome);
    // returns one of the UNPACK_XXX constants
    int UnpackFile(CSalamanderForOperationsAbstract* salamander, const char* srcPath, const char* name, const CFileData* fileData,
                   DWORD& silent, BOOL& toSkip);
    // returns one of the UNPACK_XXX constants
    int UnpackDir(const char* dirName, const CFileData* fileData);

    // feature 338: a whole unpack - every result goes into 'tally' (a file or folder not extracted whole,
    // a file written over one this unpack wrote - 'written' holds their identities); returns
    // UNPACK_CANCEL when the unpack stops, else UNPACK_OK (the tally decides the outcome)
    // feature 528: a loop, not a recursion (a listing may be SAL_LISTING_MAX_DEPTH folders deep); 'srcPath' and
    // 'path' are the two buffers of the whole walk ('pathBufSize' bytes each)
    int ExtractAllItems(CSalamanderForOperationsAbstract* salamander, char* srcPath, CSalamanderDirectoryAbstract const* dir,
                        const char* mask, char* path, int pathBufSize, DWORD& silent, BOOL& toSkip,
                        CSalIsoWholeUnpackTally& tally, CSalIsoWrittenFiles& written);

    BOOL DumpInfo(FILE* outStream);
    // feature 370: one track of DumpInfo's text (its number, type, size, label and file system details)
    void DumpTrackInfo(FILE* outStream, int track);

    void SetLabel(const char* label);
    const char* GetLabel();

    // track things
    void AddTrack(Track* track);
    void AddSessionTracks(int tracks);

    int GetTrackCount() { return Tracks.Count; }
    Track* GetTrack(int track);
    // feature 505: the open track - while CISOImage::ListDirectory runs, the track being listed (each
    // reader records it in the CFilePos it creates: CFilePos::ListedTrack)
    int GetOpenedTrack() { return OpenedTrack; }
    int GetLastTrack() { return LastTrack; }

    BYTE GetTrackFromExtent(DWORD extent);
    static BYTE GetHeaderSizeFromMode(ETrackMode mode, DWORD sectorRawSize);

    FILETIME GetLastWrite() { return LastWrite; }
    LONGLONG GetCurrentTrackEnd(int trackno);

protected:
    DWORD ReadDataByPos(LONGLONG position, DWORD size, void* data);
    BOOL ListDirectory(char* path, int session, CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData);
    // the listing of the tracks (ListImage before feature 336)
    BOOL ListTracks(CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData);
    // feature 336: marks ListingLeftOut incomplete for each Form 2 stream track no listed file of more than
    // zero bytes starts in (salisotrack.h); 'dir' = the listing ListTracks built
    // feature 337: and for each stream track whose listed files leave sectors with data uncovered
    void MarkUncoveredStreams(const CSalamanderDirectoryAbstract* dir);
    // feature 337: also collects in 'spans' the sectors each file reads of the stream track it starts in
    // ('trackSectors' per track)
    void NoteListedFileStarts(const CSalamanderDirectoryAbstract* dir, bool* covered,
                              TDirectArray<SalIsoStreamSpan>& spans, const long long* trackSectors);
    // feature 337: is every sector of stream track 'track' that no merged span covers an empty Form 2 sector?
    BOOL StreamGapsEmpty(int track, const SalIsoStreamSpan* merged, int n, long long trackSectors);
    // feature 356: does a cooked UDF-only image of 'fileSize' bytes (2048-byte sectors from offset 0) hold
    // more than its UDF volume - or can its volume's end not be read? (salisotrack.h, SalIsoUdfRestDecision)
    BOOL UdfRestMarks(LONGLONG fileSize);

    // support
    void DetectSectorType();
    BOOL SetSectorFormat(ESectorType format);
    LONGLONG GetSectorOffset(int nSector);

    BOOL CheckForISO(BOOL quiet = FALSE);
    BOOL CheckForNRG(BOOL quiet = FALSE);
    BOOL CheckFor2336(BOOL quiet = FALSE);
    BOOL CheckForNCD(BOOL quiet = FALSE);
    BOOL CheckForPDI(BOOL quiet = FALSE);
    BOOL CheckForECDC(BOOL quiet = FALSE);
    BOOL CheckForCIF(BOOL quiet = FALSE);
    BOOL CheckForC2D(BOOL quiet = FALSE);
    BOOL CheckForXbox(BOOL quiet = FALSE);
    BOOL CheckForMDF(BOOL quiet = FALSE);
    BOOL CheckForHFS(BOOL quiet = FALSE);
    BOOL CheckForAPFS(BOOL quiet = FALSE);

    BOOL CheckForCIF2332(BOOL quiet = FALSE);

    BOOL ReadSessionInfo(BOOL quiet = FALSE);
    BOOL ReadSessionNRG(BOOL quiet = FALSE);
    BOOL ReadSessionCCD(char* fileName, BOOL quiet = FALSE);
    //    BOOL ProcessReadSessionCCD(char *fileName, BOOL quiet = FALSE);

    void SetTrackParams(int trackno);
    //    void SetTrackFromMode(ETrackMode mode);

    char* FileName;

    friend class CUDF;
    friend class CHFS;

public:
    BOOL CheckForBootSectorOrMBR();
};

// helpers
void ISODateTimeToFileTime(BYTE isodt[], FILETIME* ft);
void ISODateTimeStrToSystemTime(BYTE isodt[], SYSTEMTIME* st);
void GetInfo(char* buffer, FILETIME* lastWrite, CQuadWord size);
void SetFileAttrs(const char* name, DWORD attrs, BOOL quiet = FALSE);

// viewer
char* ViewerPrintSystemTime(SYSTEMTIME* st);
char* ViewerStrNcpy(char data[], int count);
