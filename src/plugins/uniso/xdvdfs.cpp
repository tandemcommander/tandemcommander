// SPDX-FileCopyrightText: 2023 Open Salamander Authors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "precomp.h"
#include "dbg.h"

#include "uniso.h"
#include "isoimage.h"
#include "xdvdfs.h"
#include "../../common/salisoxboxentry.h" // feature 402: the bounds of a directory entry

#include <new>

// feature 400: the walk results of salisowalk.h are the plug-in's
static_assert(ERR_OK == SAL_ISO_WALK_OK && ERR_CONTINUE == SAL_ISO_WALK_CONTINUE &&
                  ERR_TERMINATE == SAL_ISO_WALK_TERMINATE,
              "salisowalk.h results");

#include "uniso.rh"
#include "uniso.rh2"
#include "lang/lang.rh"

#define SECTOR_SIZE 0x0800

#define XBOX_READONLY 0x0001
#define XBOX_HIDDEN 0x0002
#define XBOX_SYSTEM 0x0004
#define XBOX_DIRECTORY 0x0010
#define XBOX_ARCHIVE 0x0020
#define XBOX_NORMAL 0x0080

/* For direct data access, LSB first */
#define GET_BYTE(data, p) ((Uint8)data[p])
#define GET_WORD(data, p) ((Uint16)data[p] | ((Uint16)data[(p) + 1] << 8))
#define GET_DWORD(data, p) ((Uint32)data[p] | ((Uint32)data[(p) + 1] << 8) | ((Uint32)data[(p) + 2] << 16) | ((Uint32)data[(p) + 3] << 24))
#define GET_QWORD(data, p) ((Uint64)data[p] | ((Uint64)data[(p) + 1] << 8) | ((Uint64)data[(p) + 2] << 16) | ((Uint64)data[(p) + 3] << 24) | ((Uint64)data[(p) + 4] << 32) | ((Uint64)data[(p) + 5] << 40) | ((Uint64)data[(p) + 6] << 48) | ((Uint64)data[(p) + 7] << 56))
/* This is wrong with regard to endianess */
#define GETN(data, p, n, target) memcpy(target, &data[p], n)

// ****************************************************************************
//
// CXDVDFS
//

CXDVDFS::CXDVDFS(CISOImage* image, DWORD extent) : CUnISOFSAbstract(image)
{
    ExtentOffset = extent;
    Visited = NULL;
}

CXDVDFS::~CXDVDFS()
{
}

BOOL CXDVDFS::ReadBlockPhys(Uint32 lbNum, size_t blocks, unsigned char* data)
{
    DWORD len = (DWORD)(blocks * SECTOR_SIZE);

    if (Image->ReadBlock(lbNum, len, data) == len)
        return TRUE;
    else
        return FALSE;
}

BOOL CXDVDFS::Open(BOOL quiet)
{
    CALL_STACK_MESSAGE2("CXDVDFS::Open(%d)", quiet);

    BOOL ret = TRUE;

    BYTE sector[SECTOR_SIZE]; // (2k)
    int errorID = 0;

    // Try to read a volume descriptor
    if (Image->ReadBlock(0x20, SECTOR_SIZE, sector) == SECTOR_SIZE)
    {
        VD.RootSector = GET_DWORD(sector, 0x14);
        VD.RootDirectorySize = GET_DWORD(sector, 0x18);
        GETN(sector, 0x1C, 8, &VD.CreationTime);
    }
    else
    {
        Error(IDS_ERROR_READING_SECTOR, quiet, 0x20);
        ret = FALSE;
    }

    return ret;
}

int CXDVDFS::AddFileDir(const char* path, char* fileName, CDirectoryEntry* de,
                        CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData)
{
    // feature 329: the panel listing's own rule first (sallistingname.h, CSalamanderDirectory::AddFile /
    // AddDir) - a refused entry is left out alone and named in the report (ListArchive, 328); it showed
    // "Error", and the walk dropped the rest of the folder and descended no later folder
    bool fits = (de->Attr & XBOX_DIRECTORY) ? ListingTakesDir(path, fileName) : ListingTakesFile(path, fileName);
    if (!fits)
    {
        Image->ListingLeftOut.Add(path, fileName);
        return ADD_LEFT_OUT;
    }

    CFileData fd;
    CISOImage::CFilePos* filePos = NULL;
    int ret = ADD_LISTED;

    fd.Name = NULL;
    try
    {
        fd.Name = SalamanderGeneral->DupStr(fileName);
        if (fd.Name == NULL)
        {
            Image->ListingLeftOut.SetIncomplete(); // feature 329: a whole unpack then fails
            WalkOutOfMemory(); // feature 400: no later folder descended, the walk's one box
            throw (int)ADD_FAILED;
        } // if

        fd.NameLen = strlen(fd.Name);
        char* s = strrchr(fd.Name, '.');
        if (s != NULL)
            fd.Ext = s + 1; // ".cvspass" is extension in Windows
        else
            fd.Ext = fd.Name + fd.NameLen;

        filePos = new CISOImage::CFilePos;
        if (filePos == NULL)
        {
            Image->ListingLeftOut.SetIncomplete();
            WalkOutOfMemory(); // feature 400: no later folder descended, the walk's one box
            throw (int)ADD_FAILED;
        }

        filePos->Extent = (DWORD)de->StartSector;
        filePos->ListedTrack = Image->GetOpenedTrack(); // feature 505: a volume-relative sector - read by this track's reader

        /*
    char u[1024];
    sprintf(u, "CUDF::AddFileDir(): opening Extent: %x", icb->Location);
    TRACE_I(u);
*/

        fd.PluginData = (DWORD_PTR)filePos;

        fd.LastWrite = VD.CreationTime;
        fd.DosName = NULL;

        fd.Attr = FILE_ATTRIBUTE_READONLY; // everything is read-only by default
        fd.Hidden = 0;
        fd.IsOffline = 0;

        if (de->Attr & XBOX_HIDDEN)
        {
            fd.Attr |= FILE_ATTRIBUTE_HIDDEN;
            fd.Hidden = 1;
        }

        if (de->Attr & XBOX_DIRECTORY)
        {
            fd.Size = CQuadWord(0, 0);
            fd.Attr |= FILE_ATTRIBUTE_DIRECTORY;
            fd.IsLink = 0;

            if (!SortByExtDirsAsFiles)
                fd.Ext = fd.Name + fd.NameLen; // directories do not have an extension

            if (dir && !dir->AddDir(path, fd, pluginData))
            {
                // feature 329: refused although the rule took it - the listing is kept, only marked
                // incomplete (a whole unpack fails), as CISO9660 (328)
                throw NotAdded(GetLastError(), path, fileName);
            }
        }
        else
        {
            fd.Size.Value = de->FileSize;

            // file
            fd.IsLink = SalamanderGeneral->IsFileLink(fd.Ext);
            if (dir && !dir->AddFile(path, fd, pluginData))
            {
                throw NotAdded(GetLastError(), path, fileName); // feature 329: as for a folder above
            }
        }
    }
    catch (int e)
    {
        if (fd.Name != NULL)
            SalamanderGeneral->Free(fd.Name); // feature 329: the listing did not take it (it leaked)
        delete filePos;

        ret = e;
    }

    return ret;
}

// feature 528 (interface 113): the listing did not take the entry, 'err' = GetLastError() read right after
// it - too long or too deep: left out and named; else out of memory: the directory ends, no later folder is
// descended
int CXDVDFS::NotAdded(DWORD err, const char* path, const char* name)
{
    if (err == ERROR_FILENAME_EXCED_RANGE)
    {
        Image->ListingLeftOut.Add(path, name);
        return ADD_LEFT_OUT;
    }
    Image->ListingLeftOut.SetIncomplete();
    WalkOutOfMemory();
    return ADD_FAILED;
}

BOOL CXDVDFS::ListDirectory(char* path, int session, CSalamanderDirectoryAbstract* dir,
                            CPluginDataInterfaceAbstract*& pluginData)
{
    CALL_STACK_MESSAGE3("CXDVDFS::ListDirectory(%s, %d, , )", path, session);

    // feature 400: a fresh walk; each folder walked once (the root marked first)
    Walk = SalIsoWalk();
    std::set<unsigned long long> visited;
    Visited = &visited;
    VisitFolder(VD.RootSector, VD.RootDirectorySize);
    int walked = ScanDir(VD.RootSector, VD.RootDirectorySize, path, dir, pluginData);
    Visited = NULL;
    // feature 330: a folder that could not be read (or out of memory) ends its walk (feature 400: later
    // folders are still descended), and its result reaches the top as ERR_CONTINUE / ERR_TERMINATE - the
    // listing is incomplete, so a whole unpack fails and "Delete archive after unpacking" keeps the image
    // (it was deleted)
    if (walked != ERR_OK)
        Image->ListingLeftOut.SetIncomplete();
    return walked != ERR_TERMINATE;
}

// feature 400: out of memory in the walk - no later folder is descended (as every failure did before), the
// walk's one box
void CXDVDFS::WalkOutOfMemory()
{
    Walk.Stopped = true;
    Error(IDS_INSUFFICIENT_MEMORY, SalIsoWalkBoxQuiet(Walk, false));
}

// feature 400: the walk meets the folder of 'size' bytes starting at 'sector' - 1 the first time, 0 met again
// in this walk (not descended: listed empty; review 2: the listing marked incomplete, as CUDF::VisitFolder),
// -1 out of memory. Review 1:
// by the start sector and the size together - each entry gives its own size, and a folder met again by its
// sector alone with a larger size was listed empty without a mark (its later files lost, the image deleted
// by a whole unpack); a loop still meets its pairs once (they come from the image's entries)
int CXDVDFS::VisitFolder(DWORD sector, DWORD size)
{
    if (Visited == NULL)
        return 1;
    try
    {
        if (Visited->insert(SalIsoFolderVisitKey(sector, size)).second) // feature 401: the shared key
            return 1;
        Image->ListingLeftOut.SetIncomplete(); // review 2: the second path is listed empty - fail closed
        return 0;
    }
    catch (...)
    {
        WalkOutOfMemory();
        return -1;
    }
}

// feature 528: one folder of the walk - the walk is a loop with its levels on the heap (a listing may be
// SAL_LISTING_MAX_DEPTH folders deep, a recursion would exhaust the stack); one path buffer for all of them
struct CXDVDFS::CFolderWalk
{
    unsigned long long& Held; // the bytes of the walk's directory buffers together
    BYTE* Data;
    DWORD Sector;
    DWORD Size;
    DWORD Offset;
    int Ret;
    size_t PathLen; // length of the folder's path while a subfolder is walked

    CFolderWalk(unsigned long long& held, DWORD sector, DWORD size) : Held(held)
    {
        Data = NULL;
        Sector = sector;
        Size = size;
        Offset = 0;
        Ret = ERR_OK;
        PathLen = 0;
    }
    ~CFolderWalk()
    {
        if (Data != NULL)
            SalIsoDirGive(Held, Size);
        free(Data);
    }
    CFolderWalk(const CFolderWalk&) = delete;
    CFolderWalk& operator=(const CFolderWalk&) = delete;
};

int CXDVDFS::ScanDir(DWORD sector, DWORD size, char* path, CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData)
{
    unsigned long long held = 0;
    std::vector<std::unique_ptr<CFolderWalk>> levels;
    int res = OpenFolder(sector, size, held, levels);
    if (levels.empty())
        return res;
    for (;;)
    {
        CDirectoryEntry sub;
        if (ScanFolder(*levels.back(), path, dir, pluginData, sub))
        {
            size_t depth = levels.size();
            res = OpenFolder(sub.StartSector, sub.FileSize, held, levels);
            if (levels.size() > depth)
                continue;
        }
        else
        {
            res = levels.back()->Ret;
            levels.pop_back();
            if (levels.empty())
                return res;
        }
        // back in the folder above
        CFolderWalk& up = *levels.back();
        up.Ret = SalIsoWalkAfterChild(up.Ret, res);
        path[up.PathLen] = '\0';
    }
}

// feature 528: reads the folder's data and puts it on 'levels'; when it cannot, 'levels' stays and the
// folder's result is returned
int CXDVDFS::OpenFolder(DWORD sector, DWORD size, unsigned long long& held, std::vector<std::unique_ptr<CFolderWalk>>& levels)
{
    try
    {
        std::unique_ptr<CFolderWalk> w(new CFolderWalk(held, sector, size));
        // the size comes from the image: the buffers of the walk together have the bound of the ISO 9660
        // walk (feature 403), a larger folder is one that cannot be read
        bool readable = size == 0 || SalIsoDirTake(held, size);
        if (readable)
        {
            w->Data = (BYTE*)malloc(size + (size_t)1);
            if (w->Data == NULL)
            {
                SalIsoDirGive(held, size);
                throw std::bad_alloc();
            }
            readable = Image->ReadBlock(sector, size, w->Data) == size;
        }
        if (!readable)
        {
            Error(IDS_ERROR_LISTING_IMAGE, SalIsoWalkBoxQuiet(Walk, false), sector); // feature 400: once
            // if reading the sector with the root fails
            return (sector == VD.RootSector) ? ERR_CONTINUE : ERR_TERMINATE;
        }
        levels.push_back(std::move(w));
        return ERR_OK;
    }
    catch (const std::bad_alloc&)
    {
        WalkOutOfMemory(); // feature 400
        return ERR_TERMINATE;
    }
}

// feature 528: goes on with the entries of folder 'w'. TRUE = a listed subfolder 'sub' is to be walked now
// ('path' is its path); FALSE = the folder ends with the result w.Ret
BOOL CXDVDFS::ScanFolder(CFolderWalk& w, char* path, CSalamanderDirectoryAbstract* dir, CPluginDataInterfaceAbstract*& pluginData,
                         CDirectoryEntry& sub)
{
    const BYTE* data = w.Data;
    const DWORD size = w.Size;
    const DWORD sector = w.Sector;
    DWORD& offset = w.Offset;
    int& ret = w.Ret;
    while (SalIsoXboxEntryHeadFits(size, offset) && (ret != ERR_TERMINATE)) // feature 402: no wrap
    {
        if (*(Uint32*)(data + offset) == 0xFFFFFFFF)
        {
            // Looks like end of sector, the next entry wouldn't fit -> skip padding and start the new sector. See mk7-xbox-iso.iso.
            // NOTE: As offset is multiple of 4, the minimum padding size is 4.
            while ((offset < size) && (data[offset] == 0xFF) && (0 != (offset & (SECTOR_SIZE - 1))))
            {
                offset++;
            }
            if (!SalIsoXboxEntryHeadFits(size, offset) || (0 != (offset & (SECTOR_SIZE - 1))))
            {
                // Unexpected: either the rest of the data was padded or the padding didn't reach the end of the sector
                // -> bail out to prevent unpredictable behavior
                break;
            }
        }

        // get data
        CDirectoryEntry de;
        de.StartSector = GET_DWORD(data, offset + 0x0004);
        de.FileSize = GET_DWORD(data, offset + 0x0008);
        de.Attr = GET_BYTE(data, offset + 0x000C);

        // get filename
        BYTE len = GET_BYTE(data, offset + 0x000D);
        // feature 402: the name lies whole in the directory's data - else a damaged record (the name was
        // copied from past the buffer: bytes of the heap in a listed name, the listing not marked, the image
        // deleted by a whole unpack); the walk of this directory ends there - its entries so far stay listed,
        // the walk's one box, the listing marked incomplete (ERR_CONTINUE: in the root too, the image opens)
        unsigned long long next;
        if (!SalIsoXboxEntryFits(size, offset, len, next))
        {
            Error(IDS_ERROR_LISTING_IMAGE, SalIsoWalkBoxQuiet(Walk, false), sector);
            ret = SalIsoWalkAfterChild(ret, ERR_TERMINATE);
            break;
        }
        char fileName[2 * MAX_PATH + 1];
        strncpy_s(fileName, (char*)data + offset + 0x000E, len);
        // format boundary (interface 104): XDVDFS stores the name as plain bytes
        EnsureU8Name(fileName, sizeof(fileName));
        MakeSafeName(fileName, sizeof(fileName)); // feature 327: listed and descended with

        int added = AddFileDir(path, fileName, &de, dir, pluginData);
        if (added == ADD_FAILED)
        {
            ret = ERR_CONTINUE;
            return FALSE;
        }

        // feature 329: a left-out entry is skipped alone - a left-out folder is not descended
        if (added == ADD_LISTED && (de.Attr & XBOX_DIRECTORY) && de.FileSize != 0 && de.StartSector != 0)
        {
            // feature 400: descended also after a folder that could not be read ("descend only when
            // everything is OK" listed every later folder empty) - only out of memory stops the walk; a
            // failure below keeps this directory incomplete; a folder met again in this walk is listed
            // empty (a crafted image: a folder inside itself - it doubled the walk per level)
            int visit = SalIsoWalkDescends(Walk) ? VisitFolder(de.StartSector, de.FileSize) : 0;
            if (visit < 0)
                ret = SalIsoWalkAfterChild(ret, ERR_TERMINATE);
            else if (visit > 0)
            {
                // the listing took the folder: its path fits the walk's buffer (U8_MAX_PATH bytes)
                w.PathLen = strlen(path);
                path[w.PathLen] = '\\';
                strcpy(path + w.PathLen + 1, fileName);
                sub = de;
                offset = next > size ? size : (DWORD)next; // as below, for the way back
                return TRUE;
            }
        }

        // the next entry, aligned to a DWORD (feature 402: from the rule - past the data ends the walk)
        if (next > size)
            break;
        offset = (DWORD)next;
    }
    return FALSE;
}

int CXDVDFS::UnpackFile(CSalamanderForOperationsAbstract* salamander, const char* srcPath, const char* path,
                        const char* nameInArc, const CFileData* fileData, DWORD& silent, BOOL& toSkip)
{
    CALL_STACK_MESSAGE7("CXDVDFS::UnpackFile(, %s, %s, %s, %p, %u, %d)", srcPath, path, nameInArc, fileData, silent, toSkip);

    if (fileData == NULL)
        return UNPACK_ERROR;

    BOOL ret = UNPACK_OK;
    BYTE* sector = NULL;
    try
    {
        CISOImage::CFilePos* fp = (CISOImage::CFilePos*)fileData->PluginData;

        // unpack file
        sector = new BYTE[SECTOR_SIZE];
        if (!sector)
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            throw UNPACK_ERROR;
        }

        // the target path is UTF-8 and may be long (interface 104) -> heap buffer
        CU8PathBuf name;
        if (!name.IsOk())
        {
            Error(IDS_INSUFFICIENT_MEMORY);
            throw UNPACK_ERROR;
        }
        lstrcpyn(name, path, U8_MAX_PATH);
        if (!AppendSafeName(name, fileData->Name, U8_MAX_PATH)) // feature 327: made safe again
        {
            Error(IDS_ERR_TOO_LONG_NAME);
            throw UNPACK_ERROR;
        }

        char fileInfo[100];
        FILETIME ft = fileData->LastWrite;
        GetInfo(fileInfo, &ft, fileData->Size);

        DWORD attrs = fileData->Attr;

        HANDLE hFile = SalamanderSafeFile->SafeFileCreate(name, GENERIC_WRITE, FILE_SHARE_READ, attrs, FALSE,
                                                          SalamanderGeneral->GetMainWindowHWND(), nameInArc, fileInfo,
                                                          &silent, TRUE, &toSkip, NULL, 0, NULL, NULL);

        CBufferedFile file(hFile, GENERIC_WRITE);
        // set file time
        file.SetFileTime(&ft, &ft, &ft);

        // the overall operation can continue further: skip only
        if (toSkip)
            throw UNPACK_ERROR;

        // the overall operation cannot continue any further: cancel
        if (hFile == INVALID_HANDLE_VALUE)
            throw UNPACK_CANCEL;

        BOOL bFileComplete = TRUE;

        /*
    BYTE track = Image->GetTrackFromExtent(fp->Extent);
    if (!Image->OpenTrack(track)) {
      // it is necessary to open the track we will read from (setting the track parameters)
      Error(IDS_CANT_OPEN_TRACK, silent == 1, track);
      throw UNPACK_ERROR;
    }
*/
        DWORD block = fp->Extent; // - extentOfs
        CQuadWord remain = fileData->Size;

        DWORD nbytes = SECTOR_SIZE;
        while (remain.Value > 0)
        {
            if (remain.Value < nbytes)
                nbytes = remain.LoDWord; // !!! the buffer size must not exceed DWORD

            if (!ReadBlockPhys(block, 1, sector))
            {
                if (silent == 0)
                {
                    char error[1024];
                    sprintf(error, LoadStrU8(IDS_ERROR_READING_SECTOR), block);
                    int userAction = SalamanderGeneral->DialogError(SalamanderGeneral->GetMsgBoxParent(), BUTTONS_SKIPCANCEL,
                                                                    fileData->Name, error, LoadStrU8(IDS_READERROR));

                    switch (userAction)
                    {
                    case DIALOG_CANCEL:
                        ret = UNPACK_CANCEL;
                        break;
                    case DIALOG_SKIP:
                        ret = UNPACK_ERROR;
                        break;
                    case DIALOG_SKIPALL:
                        ret = UNPACK_ERROR;
                        silent = 1;
                        break;
                    }
                }

                bFileComplete = FALSE;
                break;
            }

            if (!salamander->ProgressAddSize(nbytes, TRUE)) // delayedPaint==TRUE, so we do not slow things down
            {
                salamander->ProgressDialogAddText(LoadStrU8(IDS_CANCELING_OPERATION), FALSE);
                salamander->ProgressEnableCancel(FALSE);

                ret = UNPACK_CANCEL;
                bFileComplete = FALSE;
                break; // action interrupted
            }

            ULONG written;
            if (!file.Write(sector, nbytes, &written, name, NULL))
            {
                // Error message was already displayed by SafeWriteFile()
                ret = UNPACK_CANCEL;
                bFileComplete = FALSE;
                break;
            }

            remain.Value -= nbytes;

            block++;
        } // while

        //    sprintf(u, "CISOImage::UnpackFile(): ret: %d, bFileComplete: %d", ret, bFileComplete);
        //    TRACE_I(u);

        if (!file.Close(name, NULL))
        {
            // Flushing cache may fail
            ret = UNPACK_CANCEL;
            bFileComplete = FALSE;
        }

        if (!bFileComplete)
        {
            // because it was created with the read-only attribute, we must clear
            // the R attribute so the file can be deleted
            attrs &= ~FILE_ATTRIBUTE_READONLY;
            if (!SetFileAttributesU8(name, attrs))
                Error(LoadStrU8(IDS_CANT_SET_ATTRS), GetLastError());

            // the user cancelled the operation
            // delete the incomplete file afterwards
            if (!DeleteFileU8(name))
                Error(LoadStrU8(IDS_CANT_DELETE_TEMP_FILE), GetLastError());
        }
        else
            SetFileAttrs(name, attrs);

        // feature 338: a read error met without a box (after Skip all) left 'ret' at UNPACK_OK
        ret = SalIsoFileUnpackResult(ret, bFileComplete);
    }
    catch (int e)
    {
        ret = e;
    }

    delete[] sector;

    return ret;
}

BOOL CXDVDFS::DumpInfo(FILE* outStream)
{
    CALL_STACK_MESSAGE1("CXDVDFS::DumpInfo( )");

    SYSTEMTIME st;
    FileTimeToSystemTime(&VD.CreationTime, &st);
    fprintf(outStream, "    Creation Date:                %s\n", ViewerPrintSystemTime(&st));

    return TRUE;
}
